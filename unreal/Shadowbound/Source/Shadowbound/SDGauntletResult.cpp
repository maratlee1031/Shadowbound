#include "SDGauntletResult.h"

#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "SDGameInstance.h"
#include "SDGauntlet.h"
#include "SDPictures.h"
#include "SDTitlePage.h"

using namespace SDTitleLook;
using sd::story::DuelsRun;

namespace
{
	constexpr double kColumn = 1080.0, kColumnLost = 150.0;   // on the other side from whoever won, who stands behind the words
	constexpr float kShowAt = 0.5f, kFadeIn = 0.7f;
}

// ---- the actor ----

void ASDGauntletResult::Show()
{
	USDGauntletResultWidget* Words = CreateWidget<USDGauntletResultWidget>(GetWorld()->GetFirstPlayerController(), USDGauntletResultWidget::StaticClass());
	if (Words)
	{
		Words->Init(this);
		Words->AddToViewport(40);
	}
	Widget = Words;
}

void ASDGauntletResult::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ReadPlayer(0);
#if !UE_BUILD_SHIPPING
	PressForTest();
#endif
}

void ASDGauntletResult::PressForTest()
{
	static const bool bOn = FParse::Param(FCommandLine::Get(), TEXT("sdresultpress"));
	const USDGauntlet* Gauntlet = USDGauntlet::Get(this);
	if (!bOn || !Gauntlet || !Gauntlet->Run())
	{
		return;
	}
	++TestFrames;
	if (TestFrames == 110)
	{
		FString Folder = FPaths::ProjectSavedDir() / TEXT("Shots");
		FParse::Value(FCommandLine::Get(), TEXT("sdshotdir="), Folder);
		FSDPictures::Take(Folder / FString::Printf(TEXT("r%02d.png"), Gauntlet->Run()->wins()), true);
		UE_LOG(LogTemp, Log, TEXT("[SD] duels: %d won, %s"), Gauntlet->Run()->wins(), Gauntlet->HasWon() ? TEXT("won") : *Gauntlet->Why());
	}
	else if (TestFrames == 130)
	{
		if (Gauntlet->Run()->finished() || !Gauntlet->HasWon())
		{
			FPlatformMisc::RequestExit(false, TEXT("SD run over"));
			return;
		}
		Press(0, ESDMenuInput::Confirm);
	}
}

void ASDGauntletResult::Choose(int32 What)
{
	USDGauntlet* Gauntlet = USDGauntlet::Get(this);
	if (!Gauntlet || bLeft)
	{
		return;
	}
	bLeft = true;
	const DuelsRun& Run = *Gauntlet->Run();
	if (What == kNewRun)
	{
		Gauntlet->Again();
	}
	else if (What == kAgain)
	{
		Gauntlet->Fight(Run.rival());
	}
	else if (What >= kSwap)   // the new power for one of the two; then the same screen, with who is left
	{
		bLeft = false;
		Gauntlet->Swap(What - kSwap < DuelsRun::kHands ? What - kSwap : -1);
		if (Widget)
		{
			Widget->RemoveFromParent();
		}
		Show();
	}
	else if (What >= 0)
	{
		Gauntlet->Fight(Run.rivals()[What]);
	}
	else
	{
		if (USDGameInstance* GI = USDGameInstance::Get(this))
		{
			GI->TitlePage = TEXT("gauntlet");
		}
		MainMenu();
	}
}

// ---- the widget ----

void USDGauntletResultWidget::BuildLayout(UCanvasPanel* Root)
{
	const USDGauntlet* Gauntlet = USDGauntlet::Get(this);
	const DuelsRun& Run = *Gauntlet->Run();
	const bool bLost = !Gauntlet->HasWon();
	Column = bLost ? kColumnLost : kColumn;
	for (UWidget* Shade : AddRightShade(Root, 860.0, 420.0, 0.88f))
	{
		if (UCanvasPanelSlot* S = bLost ? Cast<UCanvasPanelSlot>(Shade->Slot) : nullptr)
		{
			S->SetPosition(FVector2D::ZeroVector);   // the same one, the other way round
			Shade->SetRenderScale(FVector2D(-1.0, 1.0));
		}
	}
	const auto NameOf = [this](const std::string& Id)
	{
		USDGameInstance* GI = USDGameInstance::Get(this);
		const FSDCharacterInfo* Who = GI ? GI->GetRoster().FindByPredicate([&](const FSDCharacterInfo& C) { return C.Id == UTF8_TO_TCHAR(Id.c_str()); }) : nullptr;
		return Who ? Who->DisplayName().ToUpper() : FString();
	};
	const int32 All = int32(Run.rivals().size());
	AddText(Root, FString::Printf(TEXT("DUELS    %d OF %d"), Run.wins(), All), MenuFont(20, true, 300), kGrey, kTopLeft, FVector2D(Column, 170.0), kLeft);
	const FString Title = bLost ? FString(TEXT("DEFEATED")) : Run.finished() ? FString(TEXT("ALL BEATEN")) : FString::Printf(TEXT("%s FALLS"), *NameOf(Run.rival()));
	AddText(Root, Title, MenuFont(Title.Len() > 12 ? 72 : 92, true, 40), kWhite, kTopLeft, FVector2D(Column - 6.0, 255.0), kLeft);
	AddBox(Root, kRed, kTopLeft, FVector2D(Column, 340.0), FVector2D(70.0, 4.0), kLeft);
	NextY = Gauntlet->HasWon() ? 500.0 : 530.0;   // (the reason may take two lines)
	if (bLost)
	{
		// what cost it, and what helps
		FString Cause = WithButtons(Gauntlet->Why()), Advice;
		if (Cause.Split(TEXT(".  "), &Cause, &Advice)) Cause += TEXT(".\n") + Advice;
		UTextBlock* Why = AddText(Root, Cause, MenuFont(28, true, 30), kWhite, kTopLeft, FVector2D(Column, 372.0), kTopLeft);
		Why->SetWrapTextAt(760.f);
		AddChoice(Root, ASDGauntletResult::kAgain, FString::Printf(TEXT("Fight %s again"), *NameOf(Run.rival())));
		for (int32 i = 0; i < All; ++i)
		{
			if (!Run.beaten(Run.rivals()[i]) && Run.rivals()[i] != Run.rival())
			{
				AddChoice(Root, i, FString::Printf(TEXT("Fight %s instead"), *NameOf(Run.rivals()[i])));
			}
		}
		AddChoice(Root, ASDGauntletResult::kLeave, TEXT("Main menu"));
	}
	else if (!Run.offered().empty())
	{
		AddText(Root, FString::Printf(TEXT("%s IS YOURS, BUT YOU CARRY TWO."), *USDGauntlet::NameOf(Run.offered(), 1)), MenuFont(26, true, 40), kWhite, kTopLeft, FVector2D(Column, 390.0), kLeft);
		AddText(Root, USDGauntlet::TextOf(Run.offered(), 1), MenuFont(22, false, 20), kGrey, kTopLeft, FVector2D(Column, 426.0), kLeft);
		for (int32 i = 0; i < int32(Run.powers().size()); ++i)
		{
			AddChoice(Root, ASDGauntletResult::kSwap + i, FString::Printf(TEXT("Give up %s"), *USDGauntlet::NameOf(Run.powers()[i], 1)), USDGauntlet::TextOf(Run.powers()[i], 1));
		}
		AddChoice(Root, ASDGauntletResult::kSwap + DuelsRun::kHands, TEXT("Leave it"));
	}
	else
	{
		const sd::fight::Trial::Info* Rule = sd::fight::Trial::find(Run.rival());
		if (Rule)
		{
			AddText(Root, FString::Printf(TEXT("YOU TAKE %s %s"), *FString(UTF8_TO_TCHAR(Rule->his.c_str())).ToUpper(), *USDGauntlet::NameOf(Rule->prize, 1)), MenuFont(30, true, 60), kRed, kTopLeft, FVector2D(Column, 386.0), kLeft);
			AddText(Root, USDGauntlet::TextOf(Rule->prize, 1), MenuFont(23, false, 20), kWhite, kTopLeft, FVector2D(Column, 426.0), kLeft);
		}
		for (int32 i = 0; i < All; ++i)
		{
			if (const sd::fight::Trial::Info* Next = sd::fight::Trial::find(Run.rivals()[i]); Next && !Run.beaten(Run.rivals()[i]))
			{
				AddChoice(Root, i, FString::Printf(TEXT("Fight %s"), *NameOf(Run.rivals()[i])), FString(UTF8_TO_TCHAR(Next->does.c_str())));
			}
		}
		if (Run.finished())
		{
			AddChoice(Root, ASDGauntletResult::kNewRun, TEXT("Begin again"));
		}
		AddChoice(Root, ASDGauntletResult::kLeave, TEXT("Main menu"));
	}
	AddHint(AddText(Root, TEXT(""), MenuFont(17, false, 40), kGrey, FVector2D(0.0, 1.0), FVector2D(80.0, -36.0), kLeft),
		TEXT("UP DOWN   CHOOSE          {A}   CONFIRM"));
	Refresh();
	Root->SetRenderOpacity(0.f);
}

void USDGauntletResultWidget::AddChoice(UCanvasPanel* Root, int32 What, const FString& Words, const FString& Note)
{
	Whats.Add(What);
	Bars.Add(AddBox(Root, kRed, kTopLeft, FVector2D(Column, NextY), FVector2D(5.0, 30.0), kLeft));
	Choices.Add(AddText(Root, Words, MenuFont(27, true), kWhite, kTopLeft, FVector2D(Column + 24.0, NextY), kLeft));
	if (!Note.IsEmpty())
	{
		AddText(Root, Note, MenuFont(20, false, 20), kGrey, kTopLeft, FVector2D(Column + 24.0, NextY + 36.0), kLeft);
	}
	NextY += Note.IsEmpty() ? 54.0 : 98.0;
}

void USDGauntletResultWidget::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
	Super::NativeTick(Geometry, DeltaTime);
	Time += DeltaTime;
	if (RootPanel)
	{
		RootPanel->SetRenderOpacity(FMath::SmoothStep(0.f, 1.f, (Time - kShowAt) / kFadeIn));
	}
}

void USDGauntletResultWidget::Refresh()
{
	for (int32 i = 0; i < Choices.Num(); ++i)
	{
		SetTextColor(Choices[i], i == Choice ? kRed : kWhite);
		Bars[i]->SetBrushColor(i == Choice ? kRed : FLinearColor::Transparent);
	}
}

bool USDGauntletResultWidget::OnMenuInput(int32 Player, ESDMenuInput Input)
{
	if (Time < kShowAt + kFadeIn * 0.5f || Whats.IsEmpty())
	{
		return false;
	}
	switch (Input)
	{
	case ESDMenuInput::Up: Choice = (Choice + Whats.Num() - 1) % Whats.Num(); break;
	case ESDMenuInput::Down: Choice = (Choice + 1) % Whats.Num(); break;
	case ESDMenuInput::Confirm:
		if (Menu.IsValid())
		{
			Menu->Choose(Whats[Choice]);
		}
		return true;
	default: return false;
	}
	Refresh();
	return true;
}
