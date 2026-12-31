#pragma once

#include "Components/Widget.h"
#include "CoreMinimal.h"
#include "Styling/SlateBrush.h"
#include "Widgets/SLeafWidget.h"
#include "SDLivingPicture.generated.h"

class UTexture2D;

// A round part of a picture, soft at its edge: where and how big (as parts of the picture), and how much
struct FSDSoftSpot
{
	FVector2f At = FVector2f::ZeroVector;
	FVector2f Half = FVector2f(0.1f);
	float Much = 1.f;
};

// What stirs in a painted picture (data/redmoon.json, "moves")
struct FSDPictureMoves
{
	TArray<FSDSoftSpot> Sway;      // hair and cloth
	TArray<FSDSoftSpot> Breath;    // a chest that lifts
	TArray<FSDSoftSpot> Mist;      // wash that drifts a little
	TArray<FSDSoftSpot> Still;     // faces and hands: never
	float Fog = 1.f;               // how thick the thin wash is that goes past
	bool bPetals = false;          // red petals go past, not only drops of ink
};

// Draws the picture on a fine grid whose points are pushed about a little, and over it what the wind carries
class SSDLivingPicture : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SSDLivingPicture) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& Args);
	void Show(UTexture2D* Picture, UTexture2D* Fog, UTexture2D* Flecks, const FSDPictureMoves& Moves);
	void SetTime(float Seconds) { Time = Seconds; }
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Clip, FSlateWindowElementList& Out,
		int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1920.0, 1080.0); }

private:
	static constexpr int32 kAcross = 80, kDown = 45;

	FSlateBrush Paper, Wash, Drops;
	TArray<FVector3f> Weights;     // of each point of the grid: sway, breath, mist
	TArray<FSDSoftSpot> Still;     // nothing flies over a face
	float Fog = 1.f;
	bool bPetals = false;
	float Time = 0.f;
};

// A painted picture that is not quite still: cloth and hair stir, a chest breathes, thin wash and drops of ink go past.
UCLASS()
class USDLivingPicture : public UWidget
{
	GENERATED_BODY()

public:
	void Show(UTexture2D* InPicture, UTexture2D* InFog, UTexture2D* InFlecks, const FSDPictureMoves& InMoves);
	void SetTime(float Seconds);
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> Picture;
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> Fog;
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> Flecks;
	FSDPictureMoves Moves;
	TSharedPtr<SSDLivingPicture> Drawn;
};
