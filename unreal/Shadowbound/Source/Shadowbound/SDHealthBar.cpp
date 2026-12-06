#include "SDHealthBar.h"

#include "SDFightInterfaces.h"

namespace
{
	constexpr float kBarHeight = 12.f;     // a thin, long bar
	constexpr float kFrame = 3.f;          // the dark frame round the bar
	constexpr float kTrailHold = 0.6f;     // seconds the red stretch holds before it drains
	constexpr float kTrailSpeed = 0.55f;   // bar lengths a second it drains at
	constexpr float kLow = 0.25f;          // below this the bar turns red and pulses
}

void USDHealthBar::Show(const FSDFighterStatus& Fighter)
{
	Name = Fighter.Id.ToUpper();
	bDazed = Fighter.bDazed;
	Points = Fighter.Health;
	MaxPoints = Fighter.MaxHealth;
	const float Now = Fighter.HealthFraction();
	if (!bShown)
	{
		bShown = true;
		Health = Trail = Now;
	}
	if (Now < Health)
	{
		// a blow: the red stretch starts where the health was (if it isn't already further out)
		Trail = FMath::Max(Trail, Health);
		TrailWait = kTrailHold;
		Flash = 1.f;
	}
	else if (Now > Health)
	{
		// a new round (or the training dummy refilled): no stretch
		Trail = Now;
	}
	Health = Now;
}

void USDHealthBar::Advance(float DeltaSeconds)
{
	Time += DeltaSeconds;
	Flash = FMath::Max(0.f, Flash - DeltaSeconds * 6.f);
	if (TrailWait > 0.f)
	{
		TrailWait -= DeltaSeconds;
	}
	else
	{
		Trail = FMath::Max(Health, Trail - kTrailSpeed * DeltaSeconds);
	}
}

void USDHealthBar::Draw(const FSDHudCanvas& C) const
{
	const float W = float(C.Size().X);
	const float Inner = W - 2.f * kFrame;
	const float FrameH = kBarHeight + 2.f * kFrame;
	// a thin light rim, the dark frame in it, and the empty bar
	C.Box(FVector2D(-1.f, -1.f), FVector2D(W + 2.f, FrameH + 2.f), Srgb(156, 122, 85, 0.9f));
	C.Box(FVector2D(0.f, 0.f), FVector2D(W, FrameH), Srgb(26, 15, 8, 0.92f));
	C.Box(FVector2D(kFrame, kFrame), FVector2D(Inner, kBarHeight), Srgb(46, 28, 20, 0.9f));
	// filled from the outer edge: the red stretch, then the health over it
	auto Fill = [&](float Fraction, const FLinearColor& Color, float Top, float Height)
	{
		const float Len = Inner * FMath::Clamp(Fraction, 0.f, 1.f);
		const float X = Side == 0 ? kFrame : kFrame + Inner - Len;
		C.Box(FVector2D(X, kFrame + Top), FVector2D(Len, Height), Color);
	};
	Fill(Trail, Srgb(170, 22, 12), 0.f, kBarHeight);
	const bool bLow = Health < kLow;
	const float Pulse = bLow ? 0.75f + 0.25f * FMath::Sin(Time * 9.f) : 1.f;
	FLinearColor Body = bLow ? Srgb(230, 84, 44) * Pulse : Srgb(237, 224, 200);
	Body = FMath::Lerp(Body, FLinearColor::White, Flash * 0.7f);
	Body.A = 1.f;
	Fill(Health, Body, 0.f, kBarHeight);
	// a lighter line along its top and a darker one along its bottom, so it reads as a rounded bar
	FLinearColor Shine = FMath::Lerp(Body, FLinearColor::White, 0.5f);
	Shine.A = 1.f;
	Fill(Health, Shine, 1.f, 3.f);
	FLinearColor Under = Body * 0.78f;
	Under.A = 1.f;
	Fill(Health, Under, kBarHeight - 3.f, 3.f);
	// the name under it at the outer end (red while dazed), the health points at the inner end
	const float Below = FrameH + 6.f;
	const FLinearColor NameColor = bDazed ? Srgb(255, 90, 50) : FLinearColor::White;
	C.ShadowText(Name, Font(24), FVector2D(Side == 0 ? 6.f : W - 6.f, Below), NameColor, FVector2D(Side == 0 ? 0.f : 1.f, 0.f), 2.f);
	const FString Numbers = FString::Printf(TEXT("%d / %d"), FMath::Max(0, Points), MaxPoints);
	C.ShadowText(Numbers, Font(14, false), FVector2D(Side == 0 ? W - 6.f : 6.f, Below), FLinearColor(1.f, 1.f, 1.f, 0.85f),
		FVector2D(Side == 0 ? 1.f : 0.f, 0.f), 1.5f);
}
