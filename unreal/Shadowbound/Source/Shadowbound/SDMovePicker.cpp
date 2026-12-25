#include "SDMovePicker.h"

#include "SDScreenWidget.h"

namespace
{
	// in the HUD's 1080-high frame
	constexpr float kLeft = 60.f;
	constexpr float kTop = 400.f;
	constexpr float kWidth = 420.f;
	constexpr float kHeader = 84.f;
	constexpr float kRow = 36.f;
	constexpr int32 kShownRows = 12;
	constexpr float kShutAfter = 2.2f;   // seconds after the last move
	constexpr float kUnfold = 8.f;       // the list opens in 1/8 s

	const FLinearColor kPanel(0.02f, 0.02f, 0.025f, 0.78f);
	const FLinearColor kWhite(0.95f, 0.95f, 0.95f);
	const FLinearColor kGrey(0.58f, 0.58f, 0.6f);
	const FLinearColor kRed(0.9f, 0.1f, 0.08f);
}

void USDMovePicker::SetItems(const TArray<FSDPickerItem>& InItems)
{
	Items = InItems;
	Choice = 0;
	Top = 0;
}

TArray<USDMovePicker::FRow> USDMovePicker::Rows() const
{
	TArray<FRow> Out;
	for (int32 i = 0; i < Items.Num(); ++i)
	{
		if (i == 0 || Items[i].Heading != Items[i - 1].Heading)
		{
			Out.Add({-1, Items[i].Heading.ToUpper()});
		}
		Out.Add({i, Items[i].Title});
	}
	return Out;
}

void USDMovePicker::Step(int32 Delta)
{
	if (Items.Num() == 0)
	{
		return;
	}
	// the first step only opens it, on the move already chosen
	if (bOpen)
	{
		Choice = FMath::Clamp(Choice + Delta, 0, Items.Num() - 1);   // (it ends at both ends)
	}
	bOpen = true;
	Idle = 0.f;
	// scroll so the chosen row (and the heading just above it) is in sight
	const TArray<FRow> All = Rows();
	int32 Row = 0;
	while (Row < All.Num() && All[Row].Item != Choice)
	{
		++Row;
	}
	if (Row - 1 < Top)
	{
		Top = FMath::Max(0, Row - 1);
	}
	if (Row >= Top + kShownRows)
	{
		Top = Row - kShownRows + 1;
	}
	Top = FMath::Clamp(Top, 0, FMath::Max(0, All.Num() - kShownRows));
}

void USDMovePicker::Toggle()
{
	if (bOpen)
	{
		bOpen = false;
	}
	else
	{
		Step(0);
	}
}

void USDMovePicker::Advance(float DeltaSeconds)
{
	Idle += DeltaSeconds;
	if (bOpen && Idle > kShutAfter)
	{
		bOpen = false;
	}
	Open = FMath::Clamp(Open + (bOpen ? 1.f : -1.f) * DeltaSeconds * kUnfold, 0.f, 1.f);
}

void USDMovePicker::Draw(const FSDHudCanvas& Canvas) const
{
	if (Items.Num() == 0)
	{
		return;
	}
	// the header: what it is, the chosen move, and how to open the list
	Canvas.Box(FVector2D(kLeft, kTop), FVector2D(kWidth, kHeader), kPanel);
	Canvas.Box(FVector2D(kLeft, kTop), FVector2D(4.f, kHeader), kRed, 1);
	Canvas.Text(TEXT("HOW TO PLAY"), USDScreenWidget::MenuFont(15, true, 120), FVector2D(kLeft + 22.f, kTop + 12.f), kGrey);
	Canvas.Text(Items[Choice].Title, USDScreenWidget::MenuFont(28, true), FVector2D(kLeft + 22.f, kTop + 34.f), kWhite);
	// a chevron pointing down (up while open), and the stick that opens it
	Canvas.Text(bOpen ? TEXT("\xE70E") : TEXT("\xE70D"), USDScreenWidget::IconFont(16), FVector2D(kLeft + kWidth - 26.f, kTop + kHeader / 2), kWhite, FVector2D(0.5f, 0.5f));
	Canvas.Text(TEXT("RS"), USDScreenWidget::MenuFont(15, true), FVector2D(kLeft + kWidth - 52.f, kTop + kHeader / 2), kGrey, FVector2D(1.f, 0.5f));
	if (Open <= 0.f)
	{
		Canvas.Text(TEXT("Right stick or Page Up / Down: choose a move"), USDScreenWidget::MenuFont(15), FVector2D(kLeft + 4.f, kTop + kHeader + 10.f), kGrey);
		return;
	}
	// the list, unfolding a row at a time
	const TArray<FRow> All = Rows();
	const int32 Shown = FMath::Min(kShownRows, All.Num() - Top);
	const int32 Unfolded = FMath::CeilToInt(Shown * Open);
	const float ListTop = kTop + kHeader + 6.f;
	Canvas.Box(FVector2D(kLeft, ListTop), FVector2D(kWidth, Unfolded * kRow + 12.f), kPanel);
	for (int32 r = 0; r < Unfolded; ++r)
	{
		const FRow& Row = All[Top + r];
		const float Y = ListTop + 6.f + r * kRow;
		if (Row.Item < 0)
		{
			Canvas.Text(Row.Text, USDScreenWidget::MenuFont(14, true, 160), FVector2D(kLeft + 22.f, Y + kRow - 8.f), kGrey, FVector2D(0.f, 1.f));
			continue;
		}
		const bool bChosen = Row.Item == Choice;
		if (bChosen)
		{
			Canvas.Box(FVector2D(kLeft + 8.f, Y + 2.f), FVector2D(kWidth - 16.f, kRow - 4.f), FLinearColor(1.f, 1.f, 1.f, 0.1f), 1);
			Canvas.Box(FVector2D(kLeft + 8.f, Y + 2.f), FVector2D(4.f, kRow - 4.f), kRed, 2);
		}
		Canvas.Text(Row.Text, USDScreenWidget::MenuFont(20, bChosen), FVector2D(kLeft + 30.f, Y + kRow / 2), bChosen ? kWhite : FLinearColor(0.8f, 0.8f, 0.82f), FVector2D(0.f, 0.5f));
	}
	// more above or below: a small chevron at that edge
	if (Top > 0)
	{
		Canvas.Text(TEXT("\xE70E"), USDScreenWidget::IconFont(11), FVector2D(kLeft + kWidth - 22.f, ListTop + 10.f), kGrey, FVector2D(0.5f, 0.5f));
	}
	if (Top + Shown < All.Num() && Unfolded == Shown)
	{
		Canvas.Text(TEXT("\xE70D"), USDScreenWidget::IconFont(11), FVector2D(kLeft + kWidth - 22.f, ListTop + Unfolded * kRow + 2.f), kGrey, FVector2D(0.5f, 0.5f));
	}
}
