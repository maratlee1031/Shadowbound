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
	for (int32 b = 0; b < 4; ++b)
	{
		Glow[b] = FMath::Max(0.f, Glow[b] - DeltaSeconds * 1.5f);
		Swell[b] = FMath::FInterpTo(Swell[b], b < Bars && Filled >= b + 1 ? 1.f : 0.f, DeltaSeconds, 8.f);
	}
	// the smoke: new puffs along the meter while it is all full; old ones rise and go
	for (int32 i = Puffs.Num() - 1; i >= 0; --i)
	{
		FSDMeterPuff& P = Puffs[i];
		P.Age += DeltaSeconds;
		P.At += P.Speed * DeltaSeconds;
		P.Speed.Y *= 1.f - 0.6f * DeltaSeconds;   // slows as it rises
		if (P.Age >= P.Life)
		{
			Puffs.RemoveAtSwap(i);
		}
	}
	const float W = GetCachedGeometry().GetLocalSize().X;
	if (Filled >= Bars && W > 0.f)
	{
		PuffDue -= DeltaSeconds;
		while (PuffDue <= 0.f)
		{
			PuffDue += 1.f / 26.f;
			FSDMeterPuff P;
			P.At = FVector2D(Random.FRandRange(0.f, W), kTop + kBarHeight / 2.f);
			P.Speed = FVector2D(Random.FRandRange(-18.f, 18.f), Random.FRandRange(-95.f, -55.f));
			P.Life = Random.FRandRange(1.2f, 2.f);
			P.Size = Random.FRandRange(16.f, 28.f);
			Puffs.Add(P);
		}
	}
	else
	{
		PuffDue = 0.f;
	}
}

void USDMeterBar::Draw(const FSDHudCanvas& C) const
{
	const float W = float(C.Size().X);
	const float BarW = (W - kGap * (Bars - 1)) / Bars;
	// the smoke behind it all: each puff a few soft rings, growing and fading as it rises
	for (const FSDMeterPuff& P : Puffs)
	{
		const float T = P.Age / P.Life;
		const float A = FMath::Min(1.f, T * 6.f) * (1.f - T);
		const float D = P.Size * (1.f + 2.6f * T);
		// many faint rings, so its edge is soft
		for (int32 r = 0; r < 6; ++r)
		{
			C.Circle(P.At, D * (1.f - r * 0.15f), FLinearColor(0.8f, 0.82f, 0.86f, 0.045f * A), 0);
		}
	}
	// the bars count from the outer edge inwards
	for (int32 b = 0; b < Bars; ++b)
	{
		const float X = FromOuter(C, b * (BarW + kGap), BarW);
		const float Part = FMath::Clamp(Shown - b, 0.f, 1.f);
		// a full bar swells (a little taller each way) and glows white round it, breathing; it flares the
		// moment it fills
		const float Grow = 3.f * Swell[b] + 3.f * Glow[b];
		const float Breath = 0.75f + 0.25f * FMath::Sin(Time * 4.f + b);
		const float Halo = Swell[b] * Breath + Glow[b];
		if (Halo > 0.f)
		{
			for (int32 g = 3; g >= 1; --g)
			{
				const float Out = Grow + g * 6.f + 8.f * Glow[b];
				C.Box(FVector2D(X - Out, kTop - Out), FVector2D(BarW + 2.f * Out, kBarHeight + 2.f * Out),
					FLinearColor(0.92f, 0.96f, 1.f, FMath::Min(0.7f, 0.16f * Halo * (4 - g))), 0);
			}
		}
		const float Top = kTop - Grow, Height = kBarHeight + 2.f * Grow;
		C.Box(FVector2D(X - 3.f, Top - 3.f), FVector2D(BarW + 6.f, Height + 6.f), Srgb(156, 122, 85, 0.85f), 1);
		C.Box(FVector2D(X - 2.f, Top - 2.f), FVector2D(BarW + 4.f, Height + 4.f), Srgb(26, 15, 8, 0.92f), 2);
		C.Box(FVector2D(X, Top), FVector2D(BarW, Height), Srgb(46, 28, 20, 0.9f), 3);
		// filling: a dim white; full: bright white
		const FLinearColor Color = Part >= 1.f ? FLinearColor(0.92f, 0.94f, 0.97f) : FLinearColor(0.42f, 0.42f, 0.44f);
		const float Len = BarW * Part;
		C.Box(FVector2D(Side == 0 ? X : X + BarW - Len, Top), FVector2D(Len, Height), Color, 4);
		// a full bar has a gleam running along it, from the outer end in, over and over
		if (Part >= 1.f)
		{
			constexpr float kGleam = 30.f;
			const float T = FMath::Fmod(Time * 0.8f + b * 0.35f, 1.6f) - 0.2f;   // runs 0..1, then rests
			const float Along = T * (BarW + kGleam) - kGleam;                     // from the outer end
			const float G0 = FMath::Clamp(Along, 0.f, BarW), G1 = FMath::Clamp(Along + kGleam, 0.f, BarW);
			if (G1 > G0)
			{
				C.Box(FVector2D(Side == 0 ? X + G0 : X + BarW - G1, Top), FVector2D(G1 - G0, Height), FLinearColor::White, 5);
			}
			// and a white line along its top
			C.Box(FVector2D(X, Top), FVector2D(BarW, 2.f), FLinearColor::White, 5);
		}
	}
	if (bFatalBlow)
	{
		// a red diamond beating at the outer end, then the words
		const float Blink = 0.55f + 0.45f * FMath::Abs(FMath::Sin(Time * 5.f));
		const FVector2D Gem(Side == 0 ? 8.f : W - 8.f, 12.f);
		C.Diamond(Gem, 18.f, 18.f, FLinearColor(0.01f, 0.01f, 0.01f, 0.9f), 1);
		C.Diamond(Gem, 13.f + 3.f * Blink, 13.f + 3.f * Blink, FLinearColor(1.f, 0.12f, 0.05f), 2);
		C.Diamond(Gem, 5.f, 5.f, FLinearColor(1.f, 0.85f, 0.7f, Blink), 3);
		C.ShadowText(TEXT("FATAL BLOW"), Font(19), FVector2D(Side == 0 ? 24.f : W - 24.f, 3.f), FLinearColor(1.f, 1.f, 1.f, Blink),
			FVector2D(Side == 0 ? 0.f : 1.f, 0.f), 2.f);
	}
}
