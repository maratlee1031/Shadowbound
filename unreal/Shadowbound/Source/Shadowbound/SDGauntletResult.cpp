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
#include "SDProfile.h"
#include "SDTitlePage.h"

using namespace SDTitleLook;
using sd::story::GauntletPrize;
using sd::story::GauntletRun;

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
		UE_LOG(LogTemp, Log, TEXT("[SD] gauntlet: %d won, health %.2f, %d to choose from"), Gauntlet->Run()->wins(), Gauntlet->Run()->health(), int32(Gauntlet->Run()->prizes().size()));
	}
	else if (TestFrames == 130)
	{
		if (Gauntlet->Run()->prizes().empty())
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
	if (What == kNewRun)
	{
		Gauntlet->Again();
	}
	else if (What >= 0)
	{
		Gauntlet->Take(What);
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
	const GauntletRun& Run = *Gauntlet->Run();
	const bool bOn = !Run.prizes().empty();   // (the run goes on)
	const bool bLost = !bOn && !Gauntlet->HasWon();
	Column = bLost ? kColumnLost : kColumn;
	for (UWidget* Shade : AddRightShade(Root, 860.0, 420.0, 0.88f))
	{
		if (UCanvasPanelSlot* S = bLost ? Cast<UCanvasPanelSlot>(Shade->Slot) : nullptr)
		{
			S->SetPosition(FVector2D::ZeroVector);   // the same one, the other way round
			Shade->SetRenderScale(FVector2D(-1.0, 1.0));
		}
	}
	AddText(Root, TEXT("CONQUEST"), MenuFont(20, true, 300), kGrey, kTopLeft, FVector2D(Column, 170.0), kLeft);
	const FString Title = bOn ? FString::Printf(TEXT("%d OF %d"), Run.wins(), GauntletRun::kFights) : Gauntlet->HasWon() ? FString(TEXT("ALL BEATEN")) : FString(TEXT("RUN OVER"));
	AddText(Root, Title, MenuFont(96, true, 40), kWhite, kTopLeft, FVector2D(Column - 6.0, 255.0), kLeft);
	AddBox(Root, kRed, kTopLeft, FVector2D(Column, 340.0), FVector2D(70.0, 4.0), kLeft);
	if (bOn)
	{
		AddText(Root, FString::Printf(TEXT("Health %d%%"), FMath::RoundToInt(Run.health() * 100.0)), MenuFont(24, true, 60), kWhite, kTopLeft, FVector2D(Column, 380.0), kLeft);
		AddText(Root, TEXT("CHOOSE ONE"), MenuFont(18, true, 260), kGrey, kTopLeft, FVector2D(Column, 470.0), kLeft);
		NextY = 530.0;
		for (int32 i = 0; i < int32(Run.prizes().size()); ++i)
		{
			const GauntletPrize& P = Run.prizes()[i];
			if (P.power.empty())
			{
				AddChoice(Root, i, TEXT("REST"), FString::Printf(TEXT("Win back %d%% of your health."), FMath::RoundToInt(GauntletRun::kRest * 100.0)));
			}
			else
			{
				AddChoice(Root, i, USDGauntlet::NameOf(P.power, P.level), USDGauntlet::TextOf(P.power, P.level));
			}
		}
		// who is next, and with what
		const FSDCharacterInfo* Rival = nullptr;
		if (USDGameInstance* GI = USDGameInstance::Get(this))
		{
			Rival = GI->GetRoster().FindByPredicate([&](const FSDCharacterInfo& C) { return C.Id == UTF8_TO_TCHAR(Run.next().rival.c_str()); });
		}
		FString With;
		for (const sd::story::HeldPower& P : Run.next().powers)
		{
			With += (With.IsEmpty() ? TEXT("") : TEXT("  +  ")) + USDGauntlet::NameOf(P.id, P.level);
		}
		AddText(Root, FString::Printf(TEXT("NEXT    %s    %s"), Rival ? *Rival->DisplayName().ToUpper() : TEXT(""), *With), MenuFont(19, true, 80), kGrey, kTopLeft,
			FVector2D(Column, NextY + 34.0), kLeft);
	}
	else
	{
		const USDProfile* Profile = USDProfile::Get(this);
		const int32 Best = Profile ? Profile->Record().bestRun(Run.hero()) : 0;
		AddText(Root, FString::Printf(TEXT("%d beaten      best %d"), Run.wins(), Best), MenuFont(24, true, 60), kWhite, kTopLeft, FVector2D(Column, 380.0), kLeft);
		NextY = 480.0;
		AddChoice(Root, ASDGauntletResult::kNewRun, TEXT("New Run"));
		AddChoice(Root, ASDGauntletResult::kLeave, TEXT("Main Menu"));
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
