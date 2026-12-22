#include "SDSelectStrip.h"

#include "SDScreenWidget.h"

const FLinearColor USDSelectStrip::White(0.95f, 0.95f, 0.95f);
const FLinearColor USDSelectStrip::Grey(0.6f, 0.6f, 0.62f);
const FLinearColor USDSelectStrip::Red(0.9f, 0.1f, 0.08f);

namespace
{
	// in the screen's own units (1920 x 1080 at 1080p), up from its bottom edge
	constexpr float kBandAlpha = 0.96f;
	constexpr float kFadeHeight = 64.f;    // its top edge fading into the screen above
	constexpr float kTitleDown = 30.f;     // the title, down from the band's top
	constexpr float kCountUp = 342.f;      // "2 / 6"
	constexpr float kItemsUp = 205.f;      // the middle of the things to choose
	constexpr float kHintUp = 24.f;        // the buttons
	constexpr float kStep = 400.f;         // from one's middle to the next
	constexpr float kSlide = 10.f;         // how fast the strip slides to the choice
}

void USDSelectStrip::ShowChoice(int32 Index)
{
	if (Index < 0 || Index >= Count())
	{
		Chosen = -1;
		return;
	}
	// newly shown: straight on the choice; after that the strip slides to it
	if (Chosen < 0)
	{
		Scroll = float(Index);
	}
	Chosen = Index;
}

void USDSelectStrip::Advance(float DeltaSeconds)
{
	Time += DeltaSeconds;
	if (Chosen >= 0)
	{
		Scroll = FMath::FInterpTo(Scroll, float(Chosen), DeltaSeconds, kSlide);
	}
}

float USDSelectStrip::Pulse() const
{
	return 0.85f + 0.15f * FMath::Sin(Time * 4.f);
}

void USDSelectStrip::Draw(const FSDHudCanvas& Canvas) const
{
	if (Chosen < 0 || Chosen >= Count())
	{
		return;
	}
	const FVector2D Size = Canvas.Size();
	const float W = Size.X;
	const float H = Size.Y;
	const float Tall = BandHeight();
	const float Middle = W / 2.f;

	// the band, its top edge fading out
	Canvas.Box(FVector2D(0.f, H - Tall), FVector2D(W, Tall), FLinearColor(0.f, 0.f, 0.f, kBandAlpha));
	constexpr int32 kFadeSteps = 8;
	for (int32 k = 1; k <= kFadeSteps; ++k)
	{
		const float Step = kFadeHeight / kFadeSteps;
		Canvas.Box(FVector2D(0.f, H - Tall - k * Step), FVector2D(W, Step), FLinearColor(0.f, 0.f, 0.f, kBandAlpha * (1.f - float(k) / (kFadeSteps + 1))));
	}
	Canvas.Text(Title(), USDScreenWidget::MenuFont(20, true, 200), FVector2D(Middle, H - Tall + kTitleDown), Grey, FVector2D(0.5, 0.5));
	DrawChoices(Canvas);
	Canvas.Text(USDScreenWidget::WithButtons(FString::Printf(TEXT("< >   CHOOSE          {A}   %s          {B}   BACK"), *Confirms())), USDScreenWidget::MenuFont(16, false, 40),
		FVector2D(Middle, H - kHintUp), Grey, FVector2D(0.5, 0.5));
}

void USDSelectStrip::DrawChoices(const FSDHudCanvas& Canvas) const
{
	const float W = Canvas.Size().X;
	const float H = Canvas.Size().Y;
	const float Middle = W / 2.f;
	Canvas.Text(FString::Printf(TEXT("%d / %d"), Chosen + 1, Count()), USDScreenWidget::MenuFont(16, true, 120), FVector2D(Middle, H - kCountUp), Grey,
		FVector2D(0.5, 0.5));

	// the ones furthest from the middle first (the chosen one over its neighbours)
	TArray<int32> Order;
	for (int32 i = 0; i < Count(); ++i)
	{
		Order.Add(i);
	}
	Order.Sort([this](int32 A, int32 B) { return FMath::Abs(A - Scroll) > FMath::Abs(B - Scroll); });
	for (const int32 i : Order)
	{
		const float D = float(i) - Scroll;
		const float Alpha = FMath::Clamp(1.f - (FMath::Abs(D) - 1.6f) / 0.8f, 0.f, 1.f);
		if (Alpha > 0.f)
		{
			DrawItem(Canvas, i, FVector2D(Middle + D * kStep, H - kItemsUp), FMath::Clamp(1.f - FMath::Abs(D), 0.f, 1.f), Alpha);
		}
	}

	// arrows at the strip's ends when there is another one to go to
	if (Count() > 1)
	{
		constexpr float kArrowHeight = 34.f;
		constexpr float kArrowLength = 20.f;
		Canvas.Wedge(FVector2D(36.f, H - kItemsUp - kArrowHeight / 2.f), kArrowHeight, kArrowLength, false, Grey, 2);
		Canvas.Wedge(FVector2D(W - 36.f - kArrowLength, H - kItemsUp - kArrowHeight / 2.f), kArrowHeight, kArrowLength, true, Grey, 2);
	}
}
