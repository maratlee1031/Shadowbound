#include "SDStoryResult.h"

#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/TextBlock.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "SDGameInstance.h"
#include "SDStoryMode.h"
#include "SDTitlePage.h"

using namespace SDTitleLook;

namespace
{
	constexpr double kColumn = 1080.0;
	constexpr float kShowAt = 0.5f, kFadeIn = 0.7f;
	const TCHAR* kStarFull = TEXT("\xE735");
	const TCHAR* kStarEmpty = TEXT("\xE734");
}

// ---- the actor ----

void ASDStoryResult::Show()
{
	USDStoryResultWidget* Words = CreateWidget<USDStoryResultWidget>(GetWorld()->GetFirstPlayerController(), USDStoryResultWidget::StaticClass());
	if (Words)
	{
		Words->Init(this);
		Words->AddToViewport(40);
	}
	Widget = Words;
}

void ASDStoryResult::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ReadPlayer(0);
}

void ASDStoryResult::Choose(const FString& What)
{
	USDStoryMode* Solo = USDStoryMode::Get(this);
	if (!Solo || bLeft)
	{
		return;
	}
	bLeft = true;
	if (What == TEXT("next"))
	{
		Solo->Next();
	}
	else if (What == TEXT("again"))
	{
		Solo->Again();
	}
	else
	{
		if (USDGameInstance* GI = USDGameInstance::Get(this))
		{
			GI->TitlePage = TEXT("story");
		}
		MainMenu();
	}
}

// ---- the widget ----

void USDStoryResultWidget::BuildLayout(UCanvasPanel* Root)
{
	const USDStoryMode* Solo = USDStoryMode::Get(this);
	const bool bBlack = Solo && Solo->Fight() && Solo->Outcome().bChapterDone;   // (the last film has just gone to black)
	AddBox(Root, bBlack ? FLinearColor::Black : FLinearColor::Transparent, FVector2D(0.5, 0.5), FVector2D::ZeroVector, FVector2D(6000.0, 4000.0));
	AddRightShade(Root, 860.0, 420.0, 0.88f);
	if (Solo && Solo->Fight())
	{
		BuildStory(Root);
	}
	AddHint(AddText(Root, TEXT(""), MenuFont(17, false, 40), kGrey, FVector2D(0.0, 1.0), FVector2D(80.0, -36.0), kLeft),
		TEXT("UP DOWN   CHOOSE          {A}   CONFIRM"));
	Refresh();
	Root->SetRenderOpacity(0.f);
}

void USDStoryResultWidget::BuildStory(UCanvasPanel* Root)
{
	const USDStoryMode& Solo = *USDStoryMode::Get(this);
	const FSDSoloOutcome& What = Solo.Outcome();
	const sd::story::StoryFight& F = *Solo.Fight();
	const sd::story::Chapter* C = Solo.Book().chapterOf(F.id);
	AddText(Root, FString(UTF8_TO_TCHAR(C->title.c_str())).ToUpper(), MenuFont(20, true, 300), kGrey, kTopLeft, FVector2D(kColumn, 200.0), kLeft);
	AddText(Root, What.bStoryDone ? TEXT("THE END") : What.bChapterDone ? TEXT("COMPLETE") : What.bWon ? TEXT("VICTORY") : TEXT("DEFEAT"), MenuFont(108, true, 40), kWhite, kTopLeft, FVector2D(kColumn - 6.0, 290.0), kLeft);
	AddBox(Root, kRed, kTopLeft, FVector2D(kColumn, 380.0), FVector2D(70.0, 4.0), kLeft);
	AddText(Root, FString(UTF8_TO_TCHAR(F.title.c_str())), MenuFont(26, true, 60), kWhite, kTopLeft, FVector2D(kColumn, 420.0), kLeft);
	for (int32 i = 0; i < What.Goals.Num(); ++i)
	{
		const double Y = 500.0 + i * 52.0;
		const bool bMet = (What.Stars >> i & 1) != 0;
		AddText(Root, bMet ? kStarFull : kStarEmpty, IconFont(24), bMet ? kRed : kGrey, kTopLeft, FVector2D(kColumn + 14.0, Y));
		AddText(Root, What.Goals[i], MenuFont(25, true), bMet ? kWhite : kGrey, kTopLeft, FVector2D(kColumn + 50.0, Y), kLeft);
		if (What.NewStars >> i & 1)
		{
			AddText(Root, TEXT("NEW"), MenuFont(15, true, 200), kRed, kTopLeft, FVector2D(1700.0, Y), kLeft);
		}
	}
	NextY = 700.0;
	if (What.bChapterDone)
	{
		if (Solo.HasNext())
		{
			AddChoice(Root, TEXT("next"), TEXT("Next Chapter"));
		}
	}
	else
	{
		AddChoice(Root, TEXT("again"), What.bWon ? TEXT("Fight Again") : TEXT("Try Again"));
	}
	AddChoice(Root, TEXT("story"), TEXT("Back to the Story"));
}

void USDStoryResultWidget::AddChoice(UCanvasPanel* Root, const FString& What, const FString& Words, const FString& Note)
{
	Whats.Add(What);
	Bars.Add(AddBox(Root, kRed, kTopLeft, FVector2D(kColumn, NextY), FVector2D(5.0, 30.0), kLeft));
	Choices.Add(AddText(Root, Words, MenuFont(27, true), kWhite, kTopLeft, FVector2D(kColumn + 24.0, NextY), kLeft));
	if (!Note.IsEmpty())
	{
		AddText(Root, Note, MenuFont(20, false, 20), kGrey, kTopLeft, FVector2D(kColumn + 24.0, NextY + 36.0), kLeft);
	}
	NextY += Note.IsEmpty() ? 54.0 : 98.0;
}

void USDStoryResultWidget::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
	Super::NativeTick(Geometry, DeltaTime);
	Time += DeltaTime;
	if (RootPanel)
	{
		RootPanel->SetRenderOpacity(FMath::SmoothStep(0.f, 1.f, (Time - kShowAt) / kFadeIn));
	}
}

void USDStoryResultWidget::Refresh()
{
	for (int32 i = 0; i < Choices.Num(); ++i)
	{
		SetTextColor(Choices[i], i == Choice ? kRed : kWhite);
		Bars[i]->SetBrushColor(i == Choice ? kRed : FLinearColor::Transparent);
	}
}

bool USDStoryResultWidget::OnMenuInput(int32 Player, ESDMenuInput Input)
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
			Menu->Choose(FString(Whats[Choice]));
		}
		return true;
	default: return false;
	}
	Refresh();
	return true;
}
