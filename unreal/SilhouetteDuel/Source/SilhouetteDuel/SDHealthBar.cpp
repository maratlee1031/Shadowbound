#include "SDHealthBar.h"

#include "SDFightInterfaces.h"

namespace
{
	constexpr float kBarHeight = 34.f;
	constexpr float kFrame = 3.f;          // the dark frame round the bar
	constexpr float kTrailHold = 0.6f;     // seconds the red stretch holds before it drains
	constexpr float kTrailSpeed = 0.55f;   // bar lengths a second it drains at
	constexpr float kLow = 0.25f;          // below this the bar turns red and pulses
}

void USDHealthBar::Show(const FSDFighterStatus& Fighter)
{
	Name = Fighter.Id.ToUpper();
	bDazed = Fighter.bDazed;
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
	// the frame and the empty bar
	C.Box(FVector2D(0.f, 0.f), FVector2D(W, kBarHeight + 2.f * kFrame), FLinearColor(0.f, 0.f, 0.f, 0.85f));
	C.Box(FVector2D(kFrame, kFrame), FVector2D(Inner, kBarHeight), FLinearColor(0.08f, 0.06f, 0.06f, 0.9f));
	// filled from the outer edge: the red stretch, then the health over it
	auto Fill = [&](float Fraction, const FLinearColor& Color, float Top, float Height)
	{
		const float Len = Inner * FMath::Clamp(Fraction, 0.f, 1.f);
		const float X = Side == 0 ? kFrame : kFrame + Inner - Len;
		C.Box(FVector2D(X, kFrame + Top), FVector2D(Len, Height), Color);
	};
	Fill(Trail, FLinearColor(0.75f, 0.06f, 0.04f), 0.f, kBarHeight);
	const bool bLow = Health < kLow;
	const float Pulse = bLow ? 0.75f + 0.25f * FMath::Sin(Time * 9.f) : 1.f;
	FLinearColor Body = bLow ? FLinearColor(0.95f, 0.25f, 0.08f) * Pulse : FLinearColor(0.96f, 0.74f, 0.16f);
	Body = FMath::Lerp(Body, FLinearColor::White, Flash * 0.6f);
	Body.A = 1.f;
	Fill(Health, Body, 0.f, kBarHeight);
	// a lighter band along its top, so it reads as a bar and not a flat box
	FLinearColor Shine = FMath::Lerp(Body, FLinearColor::White, 0.35f);
	Shine.A = 1.f;
	Fill(Health, Shine, 0.f, kBarHeight * 0.3f);
	// the name under it, at the outer end; red while dazed
	const FLinearColor NameColor = bDazed ? FLinearColor(1.f, 0.2f, 0.1f) : FLinearColor::White;
	C.ShadowText(Name, Font(26), FVector2D(Side == 0 ? 4.f : W - 4.f, kBarHeight + 2.f * kFrame + 4.f), NameColor,
		FVector2D(Side == 0 ? 0.f : 1.f, 0.f), 2.f);
}
