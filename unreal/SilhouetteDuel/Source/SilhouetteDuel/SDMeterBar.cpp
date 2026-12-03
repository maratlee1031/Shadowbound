#include "SDMeterBar.h"

#include "SDFightInterfaces.h"

namespace
{
	constexpr float kBarHeight = 9.f;
	constexpr float kGap = 5.f;
	constexpr float kTop = 30.f;   // room above the bars for "FATAL BLOW"
}

void USDMeterBar::Show(const FSDFighterStatus& Fighter)
{
	Bars = FMath::Clamp(Fighter.MeterBars, 1, 4);
	const float Now = float(Fighter.Meter) / float(FMath::Max(1, Fighter.MeterPerBar));
	for (int32 b = 0; b < Bars; ++b)
	{
		if (Now >= b + 1 && Filled < b + 1)
		{
			Glow[b] = 1.f;   // this bar just filled
		}
	}
	Filled = FMath::Clamp(Now, 0.f, float(Bars));
	bFatalBlow = Fighter.bFatalBlowReady;
}

void USDMeterBar::Advance(float DeltaSeconds)
{
	Time += DeltaSeconds;
	Shown = FMath::FInterpTo(Shown, Filled, DeltaSeconds, 10.f);
	for (float& G : Glow)
	{
		G = FMath::Max(0.f, G - DeltaSeconds * 2.f);
	}
}

void USDMeterBar::Draw(const FSDHudCanvas& C) const
{
	const float W = float(C.Size().X);
	const float BarW = (W - kGap * (Bars - 1)) / Bars;
	// the bars count from the outer edge inwards
	for (int32 b = 0; b < Bars; ++b)
	{
		const float X = FromOuter(C, b * (BarW + kGap), BarW);
		const float Part = FMath::Clamp(Shown - b, 0.f, 1.f);
		C.Box(FVector2D(X - 3.f, kTop - 3.f), FVector2D(BarW + 6.f, kBarHeight + 6.f), Srgb(156, 122, 85, 0.85f));
		C.Box(FVector2D(X - 2.f, kTop - 2.f), FVector2D(BarW + 4.f, kBarHeight + 4.f), Srgb(26, 15, 8, 0.92f));
		C.Box(FVector2D(X, kTop), FVector2D(BarW, kBarHeight), Srgb(46, 28, 20, 0.9f));
		const bool bFull = Part >= 1.f;
		FLinearColor Color = bFull ? Srgb(240, 168, 64) : Srgb(154, 100, 40);
		Color = FMath::Lerp(Color, FLinearColor::White, Glow[b] * 0.8f);
		Color.A = 1.f;
		const float Len = BarW * Part;
		C.Box(FVector2D(Side == 0 ? X : X + BarW - Len, kTop), FVector2D(Len, kBarHeight), Color);
	}
	if (bFatalBlow)
	{
		const float Blink = 0.55f + 0.45f * FMath::Abs(FMath::Sin(Time * 5.f));
		C.ShadowText(TEXT("FATAL BLOW"), Font(24), FVector2D(Side == 0 ? 0.f : W, 0.f), FLinearColor(1.f, 0.18f, 0.08f, Blink),
			FVector2D(Side == 0 ? 0.f : 1.f, 0.f), 2.f);
	}
}
