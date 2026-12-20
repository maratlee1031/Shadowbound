#include "SDMoveCoach.h"

#include "Blueprint/UserWidget.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "SDFightGameMode.h"
#include "SDMovePicker.h"
#include "SDPadLesson.h"

using namespace sd::fight;

namespace
{
	constexpr float kRepeatAfter = 0.4f;   // a step held down moves again after this ...
	constexpr float kRepeatEvery = 0.09f;  // ... and then this often
}

void USDMoveCoach::Begin(ASDFightGameMode* InMode, APlayerController* InPlayer)
{
	Mode = InMode;
	Player = InPlayer;
	const Fight* F = InMode ? InMode->GetFight() : nullptr;
	if (!F || !InMode->GetLibrary() || !InPlayer)
	{
		return;
	}
	Guide = MakeUnique<MoveGuide>(*InMode->GetLibrary(), F->fighter(0).data().id);
	Picker = CreateWidget<USDMovePicker>(InPlayer, USDMovePicker::StaticClass());
	Pad = CreateWidget<USDPadLesson>(InPlayer, USDPadLesson::StaticClass());
	TArray<FSDPickerItem> Items;
	for (const MoveLesson& L : Guide->lessons())
	{
		Items.Add({UTF8_TO_TCHAR(L.title.c_str()), UTF8_TO_TCHAR(MoveLesson::heading(L.kind))});
	}
	for (USDHudPart* Part : {static_cast<USDHudPart*>(Picker), static_cast<USDHudPart*>(Pad)})
	{
		Part->SetVisibility(ESlateVisibility::HitTestInvisible);
		Part->AddToViewport(2);
	}
	Picker->SetItems(Items);
	Facing = F->fighter(0).facing();
	// -sdlesson=N: start on lesson N, the list open on it (to film one)
	int32 First = 0;
	const bool bFirst = FParse::Value(FCommandLine::Get(), TEXT("sdlesson="), First);
	First = FMath::Clamp(First, 0, Items.Num() - 1);
	for (int32 i = 0; i < First; ++i)
	{
		Picker->Step(i == 0 ? 0 : 1);
	}
	if (bFirst)
	{
		Picker->Step(First > 0 ? 1 : 0);
	}
	Choose(Picker->Chosen());
}

void USDMoveCoach::End()
{
	for (USDHudPart* Part : {static_cast<USDHudPart*>(Picker), static_cast<USDHudPart*>(Pad)})
	{
		if (Part)
		{
			Part->RemoveFromParent();
		}
	}
	Picker = nullptr;
	Pad = nullptr;
	if (ASDFightGameMode* M = Mode.Get())
	{
		M->SetLesson(nullptr);
	}
	Guide.Reset();
}

const MoveLesson* USDMoveCoach::Current() const
{
	return Guide && Lesson >= 0 && Lesson < int32(Guide->lessons().size()) ? &Guide->lessons()[size_t(Lesson)] : nullptr;
}

void USDMoveCoach::Choose(int32 Index)
{
	Lesson = Index;
	Done = 0;
	bWasDoing = false;
	Playback.start(Current());
	if (ASDFightGameMode* M = Mode.Get())
	{
		M->SetLesson(Current());
	}
	ShowMove();
}

void USDMoveCoach::ShowMove()
{
	const MoveLesson* L = Current();
	if (!L || !Pad)
	{
		return;
	}
	TArray<FSDPadPress> Notation;
	for (const PressPart& P : L->notation)
	{
		Notation.Add(OnScreen(P.dir, P.buttons, Facing));
	}
	Pad->SetMove(UTF8_TO_TCHAR(L->title.c_str()), Notation, NoteFor(*L));
}

void USDMoveCoach::Tick(float DeltaSeconds)
{
	ASDFightGameMode* M = Mode.Get();
	const MoveLesson* L = Current();
	if (!M || !M->GetFight() || !L || !Picker || !Pad)
	{
		return;
	}
	if (!M->IsFightPaused())
	{
		ReadControls(DeltaSeconds);
		L = Current();
	}
	const Fighter& F = M->GetFight()->fighter(0);
	// the notation is in screen terms: drawn again when the fighter turns round
	if (F.facing() != Facing)
	{
		Facing = F.facing();
		ShowMove();
	}
	// the lesson played on the pad
	Playback.advance(DeltaSeconds);
	const PressMoment* Now = Playback.moment();
	Pad->ShowPress(Now ? OnScreen(Now->dir, Now->held, Facing) : FSDPadPress(), Now ? Now->part : -1);
	Pad->SetPace(Playback.slowPass());
	// the player did it: a cheer, once each time
	const bool bDoing = L->doneBy(F);
	if (bDoing && !bWasDoing)
	{
		Pad->Cheer(++Done);
	}
	bWasDoing = bDoing;
	Picker->Advance(DeltaSeconds);
	Pad->Advance(DeltaSeconds);
	// nothing over an execution's film
	const float Seen = M->GetFightStatus().bExecuting ? 0.f : 1.f;
	Picker->SetRenderOpacity(Seen);
	Pad->SetRenderOpacity(Seen);
}

void USDMoveCoach::ReadControls(float DeltaSeconds)
{
	APlayerController* PC = Player.Get();
	if (!PC)
	{
		return;
	}
	auto Pressed = [PC](std::initializer_list<FKey> Keys)
	{
		for (const FKey& K : Keys)
		{
			if (PC->WasInputKeyJustPressed(K)) return true;
		}
		return false;
	};
	auto Down = [PC](std::initializer_list<FKey> Keys)
	{
		for (const FKey& K : Keys)
		{
			if (PC->IsInputKeyDown(K)) return true;
		}
		return false;
	};
	const std::initializer_list<FKey> Up = {EKeys::Gamepad_RightStick_Up, EKeys::PageUp};
	const std::initializer_list<FKey> Dn = {EKeys::Gamepad_RightStick_Down, EKeys::PageDown};
	// (the boost is that same click: while it is being taught the list stays as it is)
	if (Pressed({EKeys::Gamepad_RightThumbstick}) && !(Current() && Current()->kind == MoveLesson::Kind::Boost))
	{
		Picker->Toggle();
	}
	int32 Step = 0;
	if (Pressed(Up) || Pressed({EKeys::MouseScrollUp}))
	{
		Step = -1;
	}
	else if (Pressed(Dn) || Pressed({EKeys::MouseScrollDown}))
	{
		Step = 1;
	}
	// held: again after a moment, then often
	const int32 Held = Down(Up) ? -1 : Down(Dn) ? 1 : 0;
	if (Held != 0 && Held == HeldStep && Step == 0)
	{
		const float Before = HeldFor;
		HeldFor += DeltaSeconds;
		if (HeldFor > kRepeatAfter && FMath::FloorToInt((HeldFor - kRepeatAfter) / kRepeatEvery) != FMath::FloorToInt((Before - kRepeatAfter) / kRepeatEvery))
		{
			Step = Held;
		}
	}
	else if (Held != HeldStep || Step != 0)
	{
		HeldFor = 0.f;
	}
	HeldStep = Held;
	if (Step != 0)
	{
		const int32 Before = Picker->Chosen();
		Picker->Step(Step);
		if (Picker->Chosen() != Before)
		{
			Choose(Picker->Chosen());
		}
	}
}

FSDPadPress USDMoveCoach::OnScreen(int32 Dir, uint8 Buttons, int32 InFacing)
{
	// numpad, relative to the facing: 6 towards the other fighter, 8 up
	FSDPadPress P;
	P.StickX = ((Dir - 1) % 3 - 1) * (InFacing >= 0 ? 1 : -1);
	P.StickY = (Dir - 1) / 3 - 1;
	P.Buttons = Buttons;
	return P;
}

FString USDMoveCoach::NoteFor(const MoveLesson& L)
{
	switch (L.kind)
	{
	case MoveLesson::Kind::Movement:
		return L.notation.size() > 1 ? TEXT("Tap the stick twice, quickly: a fast glide")
			: L.notation[0].dir == 2 ? TEXT("Hold the stick down: high blows go over you")
			: TEXT("Flick the stick up");
	case MoveLesson::Kind::Defence: return TEXT("The dummy attacks: hold the guard till its blow lands on it");
	case MoveLesson::Kind::Execution: return TEXT("The dummy is finished: press the button to execute it");
	case MoveLesson::Kind::Boost: return TEXT("Click the right stick: one bar of meter, and every blow hits harder");
	case MoveLesson::Kind::Special: return TEXT("Roll the stick through the arrows, then the button");
	case MoveLesson::Kind::Kombo: return TEXT("Each button as the blow before it comes out");
	case MoveLesson::Kind::Throw: return TEXT("Up close to the dummy");
	case MoveLesson::Kind::Dash: return TEXT("Forward twice to run, then the button");
	case MoveLesson::Kind::Jump: return TEXT("Jump, then the button in the air");
	default: return FString();
	}
}
