#include "SDResultWidget.h"

#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/TextBlock.h"
#include "Engine/World.h"
#include "SDResultGameMode.h"

namespace
{
	const FLinearColor kWhite(0.95f, 0.95f, 0.95f);
	const FLinearColor kGrey(0.58f, 0.58f, 0.6f);
	const FLinearColor kDim(0.36f, 0.36f, 0.38f);
	const FLinearColor kRed(0.9f, 0.1f, 0.08f);
	const FLinearColor kRule(1.f, 1.f, 1.f, 0.14f);
	const FVector2D kTopLeft(0.0, 0.0);
	const FVector2D kLeft(0.0, 0.5);    // text hung by its left edge

	// the right of the 1920 x 1080 frame (the winner stands in the left)
	constexpr double kColumn = 1080.0;          // everything's left edge
	constexpr double kTableRight = 1790.0;
	constexpr double kSideX[2] = {1530.0, 1700.0};   // the table's two columns (left side, right side)
	constexpr double kChoicesTop = 820.0;
	constexpr double kChoiceStep = 50.0;
	constexpr float kShowAt = 0.7f;      // seconds of the winner alone before the words come in
	constexpr float kFadeIn = 0.8f;

	const TCHAR* kChoices[] = {TEXT("Rematch"), TEXT("Character Select"), TEXT("Main Menu")};
	constexpr int32 kChoiceCount = UE_ARRAY_COUNT(kChoices);
}

void USDResultWidget::Init(const FSDMatchResult& InResult, const FString& LeftName, const FString& RightName, bool bVersusCpu)
{
	Result = InResult;
	Names[0] = LeftName;
	Names[1] = RightName;
	bCpu = bVersusCpu;
}

void USDResultWidget::BuildLayout(UCanvasPanel* Root)
{
	const int32 W = Result.Winner == 1 ? 1 : 0;
	const FString Side = W == 0 ? TEXT("PLAYER 1") : bCpu ? TEXT("CPU") : TEXT("PLAYER 2");
	const TCHAR* How = Result.Finish == ESDFinishKind::Fatality ? TEXT("WINS BY FATALITY")
		: Result.Finish == ESDFinishKind::TimeOver ? TEXT("WINS ON TIME") : TEXT("WINS BY KNOCKOUT");

	// the words over a shade (the stage behind them is only a little out of focus)
	AddRightShade(Root, 800.0, 420.0, 0.6f);

	// who won
	AddText(Root, Side, MenuFont(20, true, 300), kGrey, kTopLeft, FVector2D(kColumn, 250.0), kLeft);
	AddText(Root, Names[W], MenuFont(120, true, 40), kWhite, kTopLeft, FVector2D(kColumn - 6.0, 345.0), kLeft);
	AddBox(Root, kRed, kTopLeft, FVector2D(kColumn, 440.0), FVector2D(70.0, 4.0), kLeft);
	AddText(Root, How, MenuFont(24, true, 260), kWhite, kTopLeft, FVector2D(kColumn, 482.0), kLeft);

	// the match in numbers: a column for each side, the winner's brighter
	constexpr double kHeadY = 585.0;
	AddText(Root, TEXT("MATCH"), MenuFont(16, true, 260), kDim, kTopLeft, FVector2D(kColumn, kHeadY), kLeft);
	for (int32 s = 0; s < 2; ++s)
	{
		AddText(Root, Names[s], MenuFont(17, true, 160), s == W ? kWhite : kGrey, kTopLeft, FVector2D(kSideX[s], kHeadY));
	}
	auto Row = [&](double Y, const TCHAR* Label, const FString Values[2])
	{
		AddBox(Root, kRule, kTopLeft, FVector2D(kColumn, Y - 27.0), FVector2D(kTableRight - kColumn, 1.0), kLeft);
		AddText(Root, Label, MenuFont(17, false, 220), kGrey, kTopLeft, FVector2D(kColumn, Y), kLeft);
		for (int32 s = 0; s < 2; ++s)
		{
			AddText(Root, Values[s], MenuFont(30, true), s == W ? kWhite : kGrey, kTopLeft, FVector2D(kSideX[s], Y));
		}
	};
	const FString Rounds[2] = {FString::FromInt(Result.RoundsWon[0]), FString::FromInt(Result.RoundsWon[1])};
	auto Combo = [](int32 Hits) { return Hits >= 2 ? FString::Printf(TEXT("%d HITS"), Hits) : FString(TEXT("-")); };
	const FString Combos[2] = {Combo(Result.MaxCombo[0]), Combo(Result.MaxCombo[1])};
	Row(640.0, TEXT("ROUNDS WON"), Rounds);
	Row(694.0, TEXT("BEST COMBO"), Combos);
	// the length, once, under both columns
	const int32 Seconds = FMath::RoundToInt(Result.Seconds);
	constexpr double kTimeY = 748.0;
	AddBox(Root, kRule, kTopLeft, FVector2D(kColumn, kTimeY - 27.0), FVector2D(kTableRight - kColumn, 1.0), kLeft);
	AddText(Root, TEXT("MATCH TIME"), MenuFont(17, false, 220), kGrey, kTopLeft, FVector2D(kColumn, kTimeY), kLeft);
	AddText(Root, FString::Printf(TEXT("%d:%02d"), Seconds / 60, Seconds % 60), MenuFont(30, true), kWhite, kTopLeft,
		FVector2D((kSideX[0] + kSideX[1]) / 2, kTimeY));

	// what next
	for (int32 i = 0; i < kChoiceCount; ++i)
	{
		const double Y = kChoicesTop + 40.0 + i * kChoiceStep;
		ChoiceBars.Add(AddBox(Root, kRed, kTopLeft, FVector2D(kColumn, Y), FVector2D(5.0, 28.0), kLeft));
		Choices.Add(AddText(Root, kChoices[i], MenuFont(24, true), kWhite, kTopLeft, FVector2D(kColumn + 24.0, Y), kLeft));
	}

	AddText(Root, TEXT("UP DOWN   CHOOSE          A / ENTER   CONFIRM"), MenuFont(17, false, 40), kGrey, FVector2D(0.0, 1.0),
		FVector2D(80.0, -36.0), FVector2D(0.0, 0.5));
	Refresh();
	Root->SetRenderOpacity(0.f);
}

void USDResultWidget::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
	Super::NativeTick(Geometry, DeltaTime);
	Time += DeltaTime;
	if (RootPanel)
	{
		RootPanel->SetRenderOpacity(FMath::SmoothStep(0.f, 1.f, (Time - kShowAt) / kFadeIn));
	}
}

void USDResultWidget::Refresh()
{
	for (int32 i = 0; i < Choices.Num(); ++i)
	{
		SetTextColor(Choices[i], i == Choice ? kRed : kWhite);
		ChoiceBars[i]->SetBrushColor(i == Choice ? kRed : FLinearColor::Transparent);
	}
}

bool USDResultWidget::OnMenuInput(int32 Player, ESDMenuInput Input)
{
	// not before the words are there (a button still held from the fight's end)
	if (Time < kShowAt + kFadeIn * 0.5f)
	{
		return true;
	}
	ASDResultGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ASDResultGameMode>() : nullptr;
	switch (Input)
	{
	case ESDMenuInput::Up: Choice = (Choice + kChoiceCount - 1) % kChoiceCount; break;
	case ESDMenuInput::Down: Choice = (Choice + 1) % kChoiceCount; break;
	case ESDMenuInput::Confirm:
		if (GM)
		{
			switch (Choice)
			{
			case 0: GM->Rematch(); break;
			case 1: GM->CharacterSelect(); break;
			default: GM->MainMenu(); break;
			}
		}
		return true;
	default: return false;
	}
	Refresh();
	return true;
}
