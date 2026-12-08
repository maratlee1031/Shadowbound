#include "SDRoundClock.h"

namespace
{
	constexpr float kRing = 96.f;     // the clock's ring, across
	constexpr float kMark = 13.f;
	constexpr float kMarkGap = 7.f;
}

void USDRoundClock::SetRounds(int32 Won0, int32 Won1, int32 InToWin)
{
	Won[0] = Won0;
	Won[1] = Won1;
	ToWin = InToWin;
}

void USDRoundClock::Draw(const FSDHudCanvas& C) const
{
	const float W = float(C.Size().X);
	const FVector2D Centre(W / 2.f, kRing / 2.f);
	const bool bHurry = Seconds >= 0 && Seconds <= 10;
	const float Blink = FMath::Abs(FMath::Cos(Time * 3.14f));
	// the last ten seconds: a red glow round the whole ring, beating with the seconds
	if (bHurry)
	{
		for (int32 g = 3; g >= 1; --g)
		{
			C.Circle(Centre, kRing + 4.f + g * 8.f, FLinearColor(1.f, 0.05f, 0.f, (0.06f + 0.14f * Blink) * (4 - g) / 3.f), 0);
		}
	}
	// a light rim, a dark ring, a light inner line and the dark face
	C.Circle(Centre, kRing + 2.f, Srgb(156, 122, 85, 0.95f), 1);
	C.Circle(Centre, kRing - 2.f, Srgb(26, 15, 8, 0.95f), 2);
	C.Circle(Centre, kRing - 14.f, Srgb(138, 104, 68, 0.95f), 3);
	C.Circle(Centre, kRing - 18.f, Srgb(30, 18, 10, 0.92f), 4);
	// the ticks round the dark ring: one for each part of the round's time, going dark as it runs out
	// (clockwise from the top, the first ones go first)
	if (Seconds >= 0 && Total > 0)
	{
		constexpr int32 kTicks = 30;
		const int32 Lit = FMath::CeilToInt(float(kTicks) * Seconds / Total);
		const float Radius = (kRing - 8.f) / 2.f;
		for (int32 t = 0; t < kTicks; ++t)
		{
			const float A = 2.f * PI * t / kTicks;
			const FVector2D At = Centre + FVector2D(FMath::Sin(A), -FMath::Cos(A)) * Radius;
			const bool bOn = t >= kTicks - Lit;
			C.Circle(At, 3.5f, bOn ? (bHurry ? FLinearColor(1.f, 0.3f, 0.15f) : FLinearColor::White) : Srgb(70, 48, 30, 0.9f), 3);
		}
	}
	// the number: red in the last ten seconds, blinking
	FLinearColor Color = FLinearColor::White;
	if (bHurry)
	{
		Color = FLinearColor(1.f, 0.25f, 0.1f, 0.6f + 0.4f * Blink);
	}
	const FString Text = Seconds >= 0 ? FString::Printf(TEXT("%02d"), Seconds) : FString(TEXT("--"));
	C.ShadowText(Text, Font(38), Centre + FVector2D(0.f, 3.f), Color, FVector2D(0.5f, 0.5f), 2.f);
	// the round marks: under the ring, the left side's going left from the middle, the right side's right
	for (int32 s = 0; s < 2; ++s)
	{
		for (int32 r = 0; r < ToWin; ++r)
		{
			const float Step = r * (kMark + kMarkGap);
			const float X = s == 0 ? W / 2.f - 6.f - kMark / 2.f - Step : W / 2.f + 6.f + kMark / 2.f + Step;
			const FVector2D At(X, kRing + 14.f);
			C.Circle(At, kMark + 4.f, Srgb(156, 122, 85, 0.9f), 1);
			C.Circle(At, kMark, r < Won[s] ? Srgb(242, 190, 90) : Srgb(30, 18, 10, 0.92f), 2);
		}
	}
}
