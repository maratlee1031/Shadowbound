#include "SDOnlineDesk.h"

#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/TextBlock.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "SDControls.h"
#include "SDOnline.h"
#include "SDTitlePage.h"

using namespace SDTitleLook;

namespace
{
	constexpr double kColumn = 170.0;
	constexpr double kTitleY = 330.0;
	constexpr double kChoicesTop = 560.0;
	constexpr double kChoiceStep = 66.0;
	constexpr int32 kMost = 3;
	constexpr double kLateAfter = 0.7;   // s without the other one's buttons before it says so
	const FLinearColor kVeil(0.f, 0.f, 0.f, 0.72f);
}

// ---- the desk ----

void ASDOnlineDesk::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	USDOnline* Online = USDOnline::Get(this);
	if (!Online || IsLeaving())
	{
		return;
	}
	if (!Widget)
	{
		USDOnlineDeskWidget* Words = CreateWidget<USDOnlineDeskWidget>(GetWorld()->GetFirstPlayerController(), USDOnlineDeskWidget::StaticClass());
		Words->Init(this);
		Words->AddToViewport(45);
		Widget = Words;
		Show(Mode);
	}
	USDOnlineDeskWidget* Words = CastChecked<USDOnlineDeskWidget>(Widget);
	if (Mode != EMode::Trouble && !Online->Trouble().IsEmpty())
	{
		Show(EMode::Trouble);
	}
	FSDControls& Controls = FSDControls::Get();
	PauseForTest();
	// the fight stands still, or goes on again: whatever was open goes
	const bool bFighting = Mode != EMode::Result && Mode != EMode::Trouble;
	const int32 By = Online->PausedBy();
	const double GoesOn = Online->GoesOnIn();
	const EMode Now = By < 0 ? EMode::Fight : GoesOn >= 0.0 ? EMode::Counting : By == Online->Self() ? EMode::Paused : EMode::Stopped;
	if (bFighting && Now != Mode && !(Now == EMode::Fight && Mode == EMode::Asking))
	{
		Show(Now);
	}
	switch (Mode)
	{
	case EMode::Fight:
	{
		LoadsFor = Online->OtherLoads() ? LoadsFor + DeltaSeconds : 0.f;
		Words->Say(LoadsFor > kLateAfter ? FString::Printf(TEXT("%s IS STILL LOADING THE STAGE   %d"), *Rival(), FMath::FloorToInt(LoadsFor))
			: Online->WaitingFor() > kLateAfter ? FString::Printf(TEXT("WAITING FOR %s"), *Rival())
			: Online->OtherWantsSkip() ? FString::Printf(TEXT("%s WANTS TO SKIP THIS"), *Rival()) : FString());
		// (a pad unplugged stops the fight too, if it may)
		const bool bLost = Controls.TakeLost() && Online->InRound() && Online->PausesLeft() > 0;
		if (Controls.Start(0) || bLost)
		{
			Online->AskPause(Online->PausesLeft() > 0);
			if (!Online->InRound() || Online->PausesLeft() == 0)
			{
				Show(EMode::Asking);
			}
			return;
		}
		break;
	}
	case EMode::Paused:
	case EMode::Stopped:
		if (const int32 Left = FMath::CeilToInt(Online->PauseLeft()); Left != Shown)
		{
			Shown = Left;
			Words->SetNote(Mode == EMode::Paused
				? FString::Printf(TEXT("The fight has stopped for both of you.   %d s\nPauses left after this one: %d"), Left, Online->PausesLeft())
				: FString::Printf(TEXT("%s has stopped the fight and is back in at most %d s."), *Rival(), Left));
		}
		break;
	case EMode::Counting:
		if (const int32 Left = FMath::Max(1, FMath::CeilToInt(GoesOn)); Left != Shown)
		{
			Shown = Left;
			Words->SetTitle(FString::FromInt(Left));
		}
		return;
	case EMode::Result:
	{
		const sd::net::LobbyState* Mine = Online->Mine();
		const sd::net::LobbyState* Theirs = Online->Theirs();
		const bool bChoosing = Theirs && Mine && Theirs->chosen == 0 && Theirs->match == Mine->match;   // (it went back to choose)
		if (bChoosing && Mine->ready)
		{
			Choose(TEXT("room"));
			return;
		}
		Words->Say(bChoosing ? FString::Printf(TEXT("%s WANTS TO CHOOSE AGAIN"), *Rival()) : Mine && Mine->ready ? FString::Printf(TEXT("READY.  WAITING FOR %s"), *Rival())
			: Theirs && Theirs->ready ? FString::Printf(TEXT("%s IS READY FOR ANOTHER FIGHT"), *Rival()) : FString());
		break;
	}
	default: break;
	}
	if (TakesButtons())
	{
		ReadPlayer(0);
	}
}

void ASDOnlineDesk::Show(EMode InMode)
{
	Mode = InMode;
	USDOnlineDeskWidget* Words = Cast<USDOnlineDeskWidget>(Widget);
	const USDOnline* Online = USDOnline::Get(this);
	if (!Words || !Online)
	{
		return;
	}
	Words->Say(FString());
	Shown = -1;
	if (Mode == EMode::Counting || Mode == EMode::Fight || Mode == EMode::Trouble)
	{
		CloseSettings();   // (still open as the time ran out)
	}
	using FChoice = TPair<FString, FString>;
	switch (Mode)
	{
	case EMode::Fight: Words->Set(FString(), FString(), {}); break;
	case EMode::Asking:
		Words->Set(TEXT("ONLINE"), Online->PausesLeft() > 0 ? TEXT("The fight stops as soon as the round is on.") : TEXT("You have no pauses left: the fight goes on."), {FChoice(TEXT("stay"), TEXT("Back to the fight")), FChoice(TEXT("settings"), TEXT("Settings")), FChoice(TEXT("leave"), TEXT("Leave the match"))});
		break;
	case EMode::Paused:
		Words->Set(TEXT("PAUSED"), FString(), {FChoice(TEXT("resume"), TEXT("Back to the fight")), FChoice(TEXT("settings"), TEXT("Settings")), FChoice(TEXT("leave"), TEXT("Leave the match"))});
		break;
	case EMode::Stopped:
		Words->Set(TEXT("OPPONENT PAUSED"), FString(), {FChoice(TEXT("settings"), TEXT("Settings")), FChoice(TEXT("leave"), TEXT("Leave the match"))});
		break;
	case EMode::Counting: Words->Set(TEXT("3"), TEXT("The fight goes on."), {}); break;
	case EMode::Result:
		Words->Set(Outcome, Score, {FChoice(TEXT("again"), TEXT("Fight again")), FChoice(TEXT("room"), TEXT("Choose again")), FChoice(TEXT("leave"), TEXT("Leave the room"))});
		break;
	case EMode::Trouble:
		Words->Set(TEXT("STOPPED"), Online->Trouble(), {FChoice(TEXT("leave"), TEXT("Main menu"))});
		break;
	}
}

FString ASDOnlineDesk::Rival() const
{
	const USDOnline* Online = USDOnline::Get(this);
	const sd::net::LobbyState* Theirs = Online ? Online->Theirs() : nullptr;
	return Theirs && !Theirs->name.empty() ? FString(UTF8_TO_TCHAR(Theirs->name.c_str())).ToUpper() : FString(TEXT("THE OTHER PLAYER"));
}

// -sdnetpause=S[,H]: this player asks for a pause S seconds into the match's fighting, and ends it after H
void ASDOnlineDesk::PauseForTest()
{
#if !UE_BUILD_SHIPPING
	USDOnline* Online = USDOnline::Get(this);
	FString Text, At, For;
	if (!FParse::Value(FCommandLine::Get(), TEXT("sdnetpause="), Text, false) || !Online->InRound() || TestTime < 0.f)
	{
		return;
	}
	if (!Text.Split(TEXT(","), &At, &For)) At = Text;
	TestTime += GetWorld()->GetDeltaSeconds();
	if (Mode == EMode::Fight && TestTime > FCString::Atof(*At)) Online->AskPause(true);
	if (Mode == EMode::Paused && Online->PauseLeft() < sd::net::Session::kPauseFor - FMath::Max(1.f, FCString::Atof(*For)))
	{
		Online->Resume();
		TestTime = -1.f;
	}
#endif
}

void ASDOnlineDesk::ShowResult(const FSDMatchResult& Result)
{
	const USDOnline* Online = USDOnline::Get(this);
	const int32 Self = Online ? Online->Self() : 0;
	Outcome = Result.Winner < 0 ? TEXT("DRAW") : Result.Winner == Self ? TEXT("YOU WIN") : TEXT("YOU LOSE");
	Score = FString::Printf(TEXT("%d  -  %d"), Result.RoundsWon[Self], Result.RoundsWon[1 - Self]);
	Show(EMode::Result);
}

void ASDOnlineDesk::Choose(const FString& What)
{
	USDOnline* Online = USDOnline::Get(this);
	USDGameInstance* GI = USDGameInstance::Get(this);
	if (!Online || !GI)
	{
		return;
	}
	const sd::net::LobbyState* Mine = Online->Mine();
	const sd::net::LobbyState* Theirs = Online->Theirs();
	const bool bReady = Mine && Mine->ready;
	const bool bBothReady = bReady && Theirs && Theirs->ready;
	if (What == TEXT("stay"))
	{
		Online->AskPause(false);
		Show(EMode::Fight);
	}
	else if (What == TEXT("resume"))
	{
		Online->Resume();
	}
	else if (What == TEXT("again"))
	{
		Online->SetReady();   // (the next match starts by itself once both are)
	}
	else if (What == TEXT("room") && !bBothReady)
	{
		Online->ChooseAgain();
		CharacterSelect();
	}
	else if (What == TEXT("settings"))
	{
		OpenSettings();
	}
	else if (What == TEXT("leave"))
	{
		Online->Leave();
		MainMenu();
	}
}

// ---- its widget ----

void USDOnlineDeskWidget::BuildLayout(UCanvasPanel* Root)
{
	Veil = AddBox(Root, FLinearColor::Transparent, FVector2D(0.5, 0.5), FVector2D::ZeroVector, FVector2D(6000.0, 4000.0));
	Title = AddText(Root, TEXT(""), MenuFont(76, true, 300), kWhite, kTopLeft, FVector2D(kColumn - 4.0, kTitleY), kLeft);
	Line = AddBox(Root, FLinearColor::Transparent, kTopLeft, FVector2D(kColumn, kTitleY + 66.0), FVector2D(70.0, 4.0), kLeft);
	Note = AddText(Root, TEXT(""), MenuFont(24, false, 20), kWhite, kTopLeft, FVector2D(kColumn, kTitleY + 118.0), kLeft);
	Note->SetAutoWrapText(false);
	Note->SetWrapTextAt(1100.f);
	for (int32 i = 0; i < kMost; ++i)
	{
		const double Y = kChoicesTop + i * kChoiceStep;
		Bars.Add(AddBox(Root, FLinearColor::Transparent, kTopLeft, FVector2D(kColumn, Y), FVector2D(5.0, 30.0), kLeft));
		Choices.Add(AddText(Root, TEXT(""), MenuFont(28, true, 60), kWhite, kTopLeft, FVector2D(kColumn + 24.0, Y), kLeft));
	}
	Notice = AddText(Root, TEXT(""), MenuFont(22, true, 200), kWhite, FVector2D(0.5, 1.0), FVector2D(0.0, -56.0), FVector2D(0.5, 0.5));
}

void USDOnlineDeskWidget::Set(const FString& InTitle, const FString& InNote, const TArray<TPair<FString, FString>>& InChoices)
{
	Whats = InChoices;
	Choice = 0;
	SetText(Title, InTitle);
	SetText(Note, InNote);
	Veil->SetBrushColor(InTitle.IsEmpty() ? FLinearColor::Transparent : kVeil);
	Line->SetBrushColor(InTitle.IsEmpty() ? FLinearColor::Transparent : kRed);
	Refresh();
}

void USDOnlineDeskWidget::SetTitle(const FString& Words) { SetText(Title, Words); }

void USDOnlineDeskWidget::SetNote(const FString& Words) { SetText(Note, Words); }

void USDOnlineDeskWidget::Say(const FString& Words) { SetText(Notice, Words); }

void USDOnlineDeskWidget::Refresh()
{
	for (int32 i = 0; i < Choices.Num(); ++i)
	{
		const bool bThere = Whats.IsValidIndex(i);
		SetText(Choices[i], bThere ? Whats[i].Value : FString());
		SetTextColor(Choices[i], i == Choice ? kRed : kWhite);
		Bars[i]->SetBrushColor(bThere && i == Choice ? kRed : FLinearColor::Transparent);
	}
}

bool USDOnlineDeskWidget::OnMenuInput(int32 Player, ESDMenuInput Input)
{
	ASDOnlineDesk* D = Desk.Get();
	if (!D || !Whats.Num())
	{
		return false;
	}
	switch (Input)
	{
	case ESDMenuInput::Up: Choice = (Choice + Whats.Num() - 1) % Whats.Num(); break;
	case ESDMenuInput::Down: Choice = (Choice + 1) % Whats.Num(); break;
	case ESDMenuInput::Confirm: D->Choose(Whats[Choice].Key); return true;
	case ESDMenuInput::Back:
		if (Whats[0].Key == TEXT("stay") || Whats[0].Key == TEXT("resume")) D->Choose(Whats[0].Key);
		return true;
	default: return false;
	}
	Refresh();
	return true;
}
