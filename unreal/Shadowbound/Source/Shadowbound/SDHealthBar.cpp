#include "SDHealthBar.h"

#include "SDFightInterfaces.h"

namespace
{
	constexpr float kBarHeight = 14.f;     // a thin, long bar
	constexpr float kFrame = 4.f;          // the frame round the bar: a gold bevel, then a dark line
	constexpr int32 kStuds = 4;            // the studs along the frame's foot, evenly spaced
	constexpr float kGlintEvery = 4.5f;    // seconds between the glints running along the bar
	constexpr float kTrailHold = 0.6f;     // seconds the red stretch holds before it drains
	constexpr float kTrailSpeed = 0.55f;   // bar lengths a second it drains at
	constexpr float kLow = 0.25f;          // below this the bar turns red and pulses
	constexpr float kTip = 18.f;           // the point the bar ends in, next to the clock
	constexpr float kBigBlow = 0.08f;      // a blow taking this much of the bar at once shakes it
}

void USDHealthBar::Show(const FSDFighterStatus& Fighter)
{
	Name = Fighter.Name.ToUpper();
	Player = Fighter.Player;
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
		if (Health - Now >= kBigBlow)
		{
			Shake = 1.f;
		}
	}
	else if (Now > Health)
	{
		// a new round (or the training dummy refilled): no stretch
		Trail = FMath::Max(Now, Now - Health < kBigBlow ? Trail : 0.f);
		if (Now - Health < kBigBlow)
		{
			Before = Won > 0.4f ? Before : Health;
			Won = 1.f;
		}
	}
	Health = Now;
}

void USDHealthBar::Advance(float DeltaSeconds)
{
	Time += DeltaSeconds;
	Flash = FMath::Max(0.f, Flash - DeltaSeconds * 6.f);
	Won = FMath::Max(0.f, Won - DeltaSeconds * 1.4f);
	Shake = FMath::Max(0.f, Shake - DeltaSeconds * 3.f);
	// a quick rattle that dies away
	Jolt = Shake > 0.f ? FVector2D(FMath::Sin(Time * 71.f), FMath::Sin(Time * 53.f + 1.f) * 0.6f) * 7.f * Shake * Shake : FVector2D::ZeroVector;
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
	// the bar runs from the outer edge to its point next to the clock
	const float W = float(C.Size().X) - kTip;
	const float BarX = Side == 0 ? 0.f : kTip;          // the bar's left edge
	const float Inner = W - 2.f * kFrame;
	const float FrameH = kBarHeight + 2.f * kFrame;
	const bool bLow = Health < kLow;
	const bool bPointRight = Side == 0;
	const float Pulse = 0.5f + 0.5f * FMath::Sin(Time * 6.f);   // a heartbeat
	const float OuterX = Side == 0 ? BarX : BarX + W;            // the bar's outer end
	const float Out = Side == 0 ? 1.f : -1.f;                    // from the outer end inwards
	const FLinearColor Gold = Srgb(176, 136, 82), GoldLight = Srgb(240, 208, 146), GoldDark = Srgb(92, 64, 34);
	const FLinearColor Dark = Srgb(18, 10, 6, 0.95f);
	// low on health: a red glow round the frame, beating
	if (bLow && Health > 0.f)
	{
		for (int32 g = 3; g >= 1; --g)
		{
			const float Grow = g * 4.f;
			C.Box(FVector2D(BarX - Grow, -Grow), FVector2D(W + 2.f * Grow, FrameH + 2.f * Grow), FLinearColor(1.f, 0.05f, 0.f, (0.05f + 0.1f * Pulse) * (4 - g) / 3.f), 0);
		}
	}
	// a soft shadow under it all, so it reads over a bright stage
	C.Box(FVector2D(BarX - 3.f, -2.f), FVector2D(W + 6.f, FrameH + 6.f), FLinearColor(0.f, 0.f, 0.f, 0.35f), 0);
	// a few studs hanging from the frame's foot (MK1): a gold point with a dark heart, evenly along the bar
	for (int32 i = 1; i <= kStuds; ++i)
	{
		const float d = W * float(i) / float(kStuds + 1);
		const FVector2D At(OuterX + Out * d, FrameH + 1.f);
		C.Diamond(At, 9.f, 12.f, GoldDark, 1);
		C.Diamond(At + FVector2D(0.f, -0.5f), 6.f, 8.f, Gold, 2);
		C.Diamond(At + FVector2D(0.f, 0.5f), 2.5f, 4.f, Dark, 3);
	}
	// the frame: a gold bevel (light along its top, dark along its foot), a dark line in it, the empty channel
	C.Box(FVector2D(BarX, 0.f), FVector2D(W, FrameH), Gold, 4);
	C.Box(FVector2D(BarX, 0.f), FVector2D(W, 1.5f), GoldLight, 5);
	C.Box(FVector2D(BarX, FrameH - 1.5f), FVector2D(W, 1.5f), GoldDark, 5);
	C.Wedge(FVector2D(Side == 0 ? W - 1.f : 0.f, 0.f), FrameH, kTip + 1.f, bPointRight, Gold, 4);
	C.Box(FVector2D(BarX + 2.f, 2.f), FVector2D(W - 4.f, FrameH - 4.f), Dark, 6);
	C.Wedge(FVector2D(Side == 0 ? W - 2.f : 3.f, 2.f), FrameH - 4.f, kTip - 4.f, bPointRight, Dark, 6);
	C.Box(FVector2D(BarX + kFrame, kFrame), FVector2D(Inner, kBarHeight), Srgb(44, 26, 18), 7);
	C.Box(FVector2D(BarX + kFrame, kFrame), FVector2D(Inner, 3.f), Srgb(24, 13, 9), 8);   // the channel's top in shadow
	// the outer end's ornament: a gold diamond over the frame, a dark one in it, a red stone in that
	const FVector2D Cap(OuterX, FrameH / 2.f);
	C.Diamond(Cap, 22.f, FrameH + 14.f, GoldDark, 13);
	C.Diamond(Cap, 18.f, FrameH + 9.f, Gold, 14);
	C.Diamond(Cap + FVector2D(0.f, -1.f), 10.f, FrameH - 2.f, GoldLight, 15);
	C.Diamond(Cap, 8.f, FrameH - 6.f, Dark, 16);
	C.Diamond(Cap, 4.f, 8.f, bLow ? Srgb(255, 60, 30) * (0.7f + 0.3f * Pulse) : Srgb(190, 20, 12), 17);
	// filled from the outer edge: the red stretch, then the health over it
	auto Span = [&](float Fraction, float From, float Top, float Height, const FLinearColor& Color, int32 LayerUp)
	{
		// From..Fraction of the bar, measured from the outer end
		const float A = Inner * FMath::Clamp(From, 0.f, 1.f), B = Inner * FMath::Clamp(Fraction, 0.f, 1.f);
		if (B <= A)
		{
			return;
		}
		const float X = Side == 0 ? BarX + kFrame + A : BarX + kFrame + Inner - B;
		C.Box(FVector2D(X, kFrame + Top), FVector2D(B - A, Height), Color, LayerUp);
	};
	auto Fill = [&](float Fraction, float Top, float Height, const FLinearColor& Color, int32 LayerUp)
	{
		Span(Fraction, 0.f, Top, Height, Color, LayerUp);
	};
	auto Shade = [](FLinearColor Color, float By) { Color = Color * By; Color.A = 1.f; return Color; };
	// the red stretch: deep red, a brighter line along its top
	const FLinearColor Red = Srgb(168, 20, 12);
	Fill(Trail, 0.f, kBarHeight, Red, 9);
	Fill(Trail, 0.f, 2.f, Srgb(232, 70, 46), 10);
	Fill(Trail, kBarHeight - 3.f, 3.f, Shade(Red, 0.6f), 10);
	// the health: shaded top to foot like a rounded bar (a bright line, the body, a darker lower half, a
	// dark foot), a white flash when hit
	FLinearColor Body = bLow ? Srgb(230, 84, 44) * (0.75f + 0.25f * Pulse) : Srgb(238, 226, 202);
	Body = FMath::Lerp(Body, FLinearColor::White, Flash * 0.7f);
	Body.A = 1.f;
	FLinearColor Shine = FMath::Lerp(Body, FLinearColor::White, 0.7f);
	Shine.A = 1.f;
	Fill(Health, 0.f, kBarHeight, Body, 11);
	Fill(Health, 1.f, 2.f, Shine, 12);
	Fill(Health, kBarHeight * 0.55f, kBarHeight * 0.45f, Shade(Body, 0.88f), 12);
	Fill(Health, kBarHeight - 2.f, 2.f, Shade(Body, 0.62f), 13);
	if (Won > 0.f && Before < Health)
	{
		// (the bar is nearly white itself: the light stands out over its top and foot, and is never too narrow to see)
		const float From = FMath::Min(Before, Health - 12.f / Inner), Halo = 5.f / Inner;
		Span(Health + Halo, From - Halo, -7.f, kBarHeight + 14.f, FLinearColor(1.f, 0.35f, 0.25f, 0.4f * Won), 18);
		Span(Health, From, -4.f, kBarHeight + 8.f, FLinearColor(1.f, 1.f, 1.f, Won), 19);
	}
	// fine marks across it every tenth, faint, so its length reads at a glance
	for (int32 k = 1; k < 10; ++k)
	{
		if (k / 10.f < Health)
		{
			Span(k / 10.f + 1.5f / Inner, k / 10.f, 2.f, kBarHeight - 3.f, FLinearColor(0.16f, 0.1f, 0.05f, 0.28f), 14);
		}
	}
	// its end: a bright edge
	if (Health > 0.f)
	{
		Span(Health, Health - 2.5f / Inner, 0.f, kBarHeight, FLinearColor(1.f, 1.f, 1.f, 0.9f), 14);
	}
	// now and then a soft glint runs along it from the outer end to its end
	const float Run = FMath::Fmod(Time + Side * 1.7f, kGlintEvery) / 1.1f;
	if (Run < 1.f && Health > 0.f)
	{
		const float At = Run * Health;
		for (int32 k = -3; k <= 3; ++k)
		{
			const float Mid = At + k * 7.f / Inner;
			const float Alpha = 0.28f * (1.f - FMath::Abs(k) / 4.f) * FMath::Sin(Run * PI);
			Span(FMath::Min(Health, Mid + 3.5f / Inner), FMath::Max(0.f, Mid - 3.5f / Inner), 1.f, kBarHeight - 2.f, FLinearColor(1.f, 1.f, 1.f, Alpha), 15);
		}
	}
	// the name under it at the outer end, after the portrait (red while dazed); the health points at the inner end
	const float Below = FrameH + 9.f;   // (clear of the studs)
	const float NameX = Side == 0 ? BarX + 6.f + NameInset : BarX + W - 6.f - NameInset;
	const FLinearColor NameColor = bDazed ? Srgb(255, 90, 50) : FLinearColor::White;
	C.ShadowText(Name, Font(24), FVector2D(NameX, Below), NameColor, FVector2D(Side == 0 ? 0.f : 1.f, 0.f), 2.f);
	if (!Player.IsEmpty())
	{
		const float After = float(C.Measure(Name, Font(24)).X) + 16.f;
		C.ShadowText(Player, Font(17), FVector2D(NameX + (Side == 0 ? After : -After), Below + 7.f), Srgb(240, 208, 146), FVector2D(Side == 0 ? 0.f : 1.f, 0.f), 1.5f);
	}
	const FString Numbers = FString::Printf(TEXT("%d / %d"), FMath::Max(0, Points), MaxPoints);
	C.ShadowText(Numbers, Font(14, false), FVector2D(Side == 0 ? BarX + W - 6.f : BarX + 6.f, Below), FLinearColor(1.f, 1.f, 1.f, 0.85f),
		FVector2D(Side == 0 ? 1.f : 0.f, 0.f), 1.5f);
}
