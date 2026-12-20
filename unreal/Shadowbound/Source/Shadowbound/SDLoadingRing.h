#pragma once

#include "CoreMinimal.h"
#include "Widgets/SLeafWidget.h"

// A thin ring with a bright arc going round it, its tail fading out. It turns by the real clock: the world behind a
// loading screen stands still, and while a map is read it is drawn from the engine's loading thread.
class SSDLoadingRing : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SSDLoadingRing) : _Radius(26.f), _Thickness(4.f), _Color(FLinearColor::White) {}
		SLATE_ARGUMENT(float, Radius)
		SLATE_ARGUMENT(float, Thickness)
		SLATE_ARGUMENT(FLinearColor, Color)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args);
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Clip, FSlateWindowElementList& Out,
		int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(2.0 * (Radius + Thickness)); }

private:
	static constexpr double kTurn = 1.1;     // seconds to go round once
	static constexpr float kArc = 0.7f;      // the share of the ring the arc and its tail are long
	static constexpr int32 kPieces = 64;

	float Radius = 26.f;
	float Thickness = 4.f;
	FLinearColor Color = FLinearColor::White;
};
