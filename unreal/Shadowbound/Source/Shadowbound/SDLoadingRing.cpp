#include "SDLoadingRing.h"

#include "Rendering/DrawElements.h"

void SSDLoadingRing::Construct(const FArguments& Args)
{
	Radius = Args._Radius;
	Thickness = Args._Thickness;
	Color = Args._Color;
	ForceVolatile(true);   // (drawn anew each frame)
}

int32 SSDLoadingRing::OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Clip, FSlateWindowElementList& Out,
	int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const
{
	const FVector2f Middle = FVector2f(Geometry.GetLocalSize()) * 0.5f;
	const float Head = float(FMath::Frac(FPlatformTime::Seconds() / kTurn)) * UE_TWO_PI;
	const auto At = [this, &Middle](float Angle) { return Middle + Radius * FVector2f(FMath::Sin(Angle), -FMath::Cos(Angle)); };
	const FLinearColor Tint = Color * Style.GetColorAndOpacityTint();
	TArray<FVector2f> Ring, Arc;
	TArray<FLinearColor> Fades;
	for (int32 i = 0; i <= kPieces; ++i)
	{
		const float Share = i / float(kPieces);
		Ring.Add(At(Share * UE_TWO_PI));
		Arc.Add(At(Head - (1.f - Share) * kArc * UE_TWO_PI));
		Fades.Add(Tint.CopyWithNewOpacity(Tint.A * Share * Share));
	}
	FSlateDrawElement::MakeLines(Out, Layer, Geometry.ToPaintGeometry(), MoveTemp(Ring), ESlateDrawEffect::None,
		Tint.CopyWithNewOpacity(Tint.A * 0.12f), true, Thickness);
	FSlateDrawElement::MakeLines(Out, Layer + 1, Geometry.ToPaintGeometry(), MoveTemp(Arc), MoveTemp(Fades), ESlateDrawEffect::None,
		FLinearColor::White, true, Thickness);
	return Layer + 1;
}
