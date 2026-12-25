#include "SDMoveCoach.h"

#include "SDControls.h"

#include "Blueprint/UserWidget.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "SDFightGameMode.h"
#include "SDGameInstance.h"
#include "SDMovePicker.h"
#include "SDPadLesson.h"

using namespace sd::fight;

namespace
{
	constexpr float kRepeatAfter = 0.4f;   // a step held down moves again after this ...
	constexpr float kRepeatEvery = 0.09f;  // ... and then this often
	constexpr float kSkipAll = 0.9f;       // seconds the skip button is held to be through with the course
	constexpr float kCueStays = 0.2f;     // the moment to press may be a tenth of a second: shown a little longer
	constexpr float kStepStays = 1.1f;     // a step of the course that is done, before the next one comes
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
	Pad = CreateWidget<USDPadLesson>(InPlayer, USDPadLesson::StaticClass());
	Facing = F->fighter(0).facing();
	if (InMode->bTutorial)
	{
		Course = Guide->course();
		Pad->SetVisibility(ESlateVisibility::HitTestInvisible);
		Pad->AddToViewport(2);
		int32 From = 0;   // -sdlesson=N: from step N on (to film one)
		FParse::Value(FCommandLine::Get(), TEXT("sdlesson="), From);
		Choose(FMath::Clamp(From, 0, int32(Course.size()) - 1));
		return;
	}
	Picker = CreateWidget<USDMovePicker>(InPlayer, USDMovePicker::StaticClass());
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
	if (!Course.empty())
	{
		return Lesson >= 0 && Lesson < int32(Course.size()) ? &Course[size_t(Lesson)].lesson : nullptr;
	}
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
	Pad->SetMove(UTF8_TO_TCHAR(L->title.c_str()), Notation, Course.empty() ? NoteFor(*L) : FString());
	if (!Course.empty())
	{
		const CourseStep& Step = Course[size_t(Lesson)];
		Pad->SetCourse(Lesson + 1, int32(Course.size()), UTF8_TO_TCHAR(Step.why.c_str()), FMath::Min(Done, Step.times), Step.times);
	}
}

void USDMoveCoach::Tick(float DeltaSeconds)
{
	ASDFightGameMode* M = Mode.Get();
	const MoveLesson* L = Current();
	if (!M || !M->GetFight() || !L || !Pad || (Course.empty() && !Picker))
	{
		return;
	}
	if (Course.empty() && !M->IsFightPaused())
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
	if (L->needs.when != MoveLesson::Needs::When::Any)
	{
		// one that has its moment: the pad lights up when it comes, not round and round
		CueFor = M->IsLessonMoment() ? kCueStays : FMath::Max(0.f, CueFor - DeltaSeconds);
		const PressPart& Press = L->notation[0];
		Pad->ShowPress(CueFor > 0.f ? OnScreen(Press.dir, Press.buttons, Facing) : FSDPadPress(), CueFor > 0.f ? 0 : -1);
	}
	else
	{
		Pad->ShowPress(Now ? OnScreen(Now->dir, Now->held, Facing) : FSDPadPress(), Now ? Now->part : -1);
	}
	// the player did it: a cheer, once each time
	const bool bDoing = L->doneBy(F);
	const bool bJustDone = bDoing && !bWasDoing && !bCourseOver;
	if (bJustDone)
	{
		Pad->Cheer(++Done);
	}
	bWasDoing = bDoing;
	if (!Course.empty())
	{
		CountCourse(DeltaSeconds, bJustDone);
	}
	if (Picker)
	{
		Picker->Advance(DeltaSeconds);
	}
	Pad->Advance(DeltaSeconds);
	// nothing over an execution's film
	const float Seen = M->GetFightStatus().bExecuting ? 0.f : 1.f;
	if (Picker)
	{
		Picker->SetRenderOpacity(Seen);
	}
	Pad->SetRenderOpacity(Seen);
}

void USDMoveCoach::CountCourse(float DeltaSeconds, bool bJustDone)
{
	const FSDControls& Controls = FSDControls::Get();
	const APlayerController* PC = Player.Get();
	USDGameInstance* GI = USDGameInstance::Get(Mode.Get());
	if (bCourseOver)
	{
		if (GI && Controls.Menu(0, ESDMenuInput::Confirm))
		{
			// a first match, against the computer at its easiest
			FSDMatchSetup Setup = GI->GetMatchSetup();
			Setup.bVersusCpu = true;
			Setup.bPractice = Setup.bTutorial = false;
			Setup.CpuLevel = 0;
			GI->SetMatchSetup(Setup);
			GI->OpenScreen(ESDScreen::Select);
		}
		else if (GI && Controls.Menu(0, ESDMenuInput::Back))
		{
			GI->OpenScreen(ESDScreen::Title);
		}
		return;
	}
	const int32 Times = Course[size_t(Lesson)].times;
	if (bJustDone && Done <= Times)
	{
		ShowMove();   // (its count)
		if (Done == Times)
		{
			Leave = kStepStays;
		}
	}
	if (Leave > 0.f && (Leave -= DeltaSeconds) <= 0.f)
	{
		NextStep();
		return;
	}
	// the skip button: a tap is over with this step (as it is let go), held it is over with them all
	if (Controls.PadDown(0, ESDPadButton::View) || (PC && PC->IsInputKeyDown(EKeys::Tab)))
	{
		SkipHeld += DeltaSeconds;
		Pad->SetSkipping(FMath::Clamp(SkipHeld / kSkipAll, 0.f, 1.f));
		if (SkipHeld >= kSkipAll)
		{
			EndCourse();
		}
	}
	else if (SkipHeld > 0.f)
	{
		SkipHeld = 0.f;
		Pad->SetSkipping(0.f);
		NextStep();
	}
}

void USDMoveCoach::NextStep()
{
	Leave = 0.f;
	if (Lesson + 1 < int32(Course.size()))
	{
		Choose(Lesson + 1);
		return;
	}
	EndCourse();
}

void USDMoveCoach::EndCourse()
{
	bCourseOver = true;
	if (ASDFightGameMode* M = Mode.Get())
	{
		M->SetLesson(nullptr);
	}
	Pad->EndCourse();
}

void USDMoveCoach::ReadControls(float DeltaSeconds)
{
	const FSDControls& Controls = FSDControls::Get();
	const APlayerController* PC = Player.Get();
	auto Key = [PC](const FKey& K) { return PC && PC->WasInputKeyJustPressed(K); };
	auto KeyDown = [PC](const FKey& K) { return PC && PC->IsInputKeyDown(K); };
	// (the boost may be that same click: while it is being taught the list stays as it is)
	const bool bBoost = Current() && Current()->kind == MoveLesson::Kind::Boost;
	if ((Controls.PadPressed(0, ESDPadButton::View) || Key(EKeys::Tab)) && !bBoost)
	{
		Picker->Toggle();
	}
	int32 Step = 0;
	if (Controls.PadPressed(0, ESDPadButton::RightUp) || Key(EKeys::PageUp) || Key(EKeys::MouseScrollUp))
	{
		Step = -1;
	}
	else if (Controls.PadPressed(0, ESDPadButton::RightDown) || Key(EKeys::PageDown) || Key(EKeys::MouseScrollDown))
	{
		Step = 1;
	}
	// held: again after a moment, then often
	const int32 Held = Controls.PadDown(0, ESDPadButton::RightUp) || KeyDown(EKeys::PageUp) ? -1
		: Controls.PadDown(0, ESDPadButton::RightDown) || KeyDown(EKeys::PageDown) ? 1 : 0;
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
	case MoveLesson::Kind::Defence:
		switch (L.needs.when)
		{
		case MoveLesson::Needs::When::BlowComes: return TEXT("Tap the guard just before the blow lands: you are free to strike back at once");
		case MoveLesson::Needs::When::Grabbed: return TEXT("The dummy throws you: press throw as it takes hold of you");
		case MoveLesson::Needs::When::Down: return TEXT("The dummy sweeps you off your feet: get up with a blow");
		default: return TEXT("The dummy attacks: hold the guard till its blow lands on it");
		}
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
