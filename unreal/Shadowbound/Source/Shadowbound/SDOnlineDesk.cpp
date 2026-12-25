#include "SDOnlineDesk.h"

#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/TextBlock.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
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
	const FSDControls& Controls = FSDControls::Get();
	switch (Mode)
	{
	case EMode::Fight:
		Words->Say(Online->WaitingFor() > kLateAfter ? TEXT("WAITING FOR THE OTHER PLAYER") : TEXT(""));
		if (Controls.Start(0))
		{
			Show(EMode::Asking);
			return;
		}
		break;
	case EMode::Result:
	{
		const sd::net::LobbyState* Mine = Online->Mine();
		const sd::net::LobbyState* Theirs = Online->Theirs();
		Words->Say(Mine && Mine->ready ? TEXT("READY.  WAITING FOR THE OTHER PLAYER") : Theirs && Theirs->ready ? TEXT("THE OTHER PLAYER IS READY FOR ANOTHER FIGHT") : TEXT(""));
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
	using FChoice = TPair<FString, FString>;
	switch (Mode)
	{
	case EMode::Fight: Words->Set(FString(), FString(), {}); break;
	case EMode::Asking:
		Words->Set(TEXT("ONLINE"), TEXT("The fight goes on."), {FChoice(TEXT("stay"), TEXT("Back to the fight")), FChoice(TEXT("settings"), TEXT("Settings")), FChoice(TEXT("leave"), TEXT("Leave the match"))});
		break;
	case EMode::Result:
		Words->Set(Outcome, Score, {FChoice(TEXT("again"), TEXT("Fight again")), FChoice(TEXT("room"), TEXT("Back to the room")), FChoice(TEXT("leave"), TEXT("Leave the room"))});
		break;
	case EMode::Trouble:
		Words->Set(TEXT("STOPPED"), Online->Trouble(), {FChoice(TEXT("leave"), TEXT("Main menu"))});
		break;
	}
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
	const bool bReady = Mode == EMode::Result && Online->Mine() && Online->Mine()->ready;
	if (What == TEXT("stay"))
	{
		Show(EMode::Fight);
	}
	else if (What == TEXT("again"))
	{
		Online->SetReady();   // (the next match starts by itself once both are)
	}
	else if (What == TEXT("room") && !bReady)
	{
		GI->TitlePage = TEXT("online");
		MainMenu();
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
		if (Whats[0].Key == TEXT("stay")) D->Choose(TEXT("stay"));
		return true;
	default: return false;
	}
	Refresh();
	return true;
}
