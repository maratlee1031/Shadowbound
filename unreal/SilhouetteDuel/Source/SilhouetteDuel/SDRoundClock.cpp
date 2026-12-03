#include "SDRoundClock.h"

namespace
{
	constexpr float kBoxWidth = 104.f;
	constexpr float kBoxHeight = 78.f;
	constexpr float kMark = 16.f;
	constexpr float kMarkGap = 8.f;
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
	const float BoxX = (W - kBoxWidth) / 2.f;
	C.Box(FVector2D(BoxX, 0.f), FVector2D(kBoxWidth, kBoxHeight), FLinearColor(0.f, 0.f, 0.f, 0.85f));
	C.Box(FVector2D(BoxX + 3.f, 3.f), FVector2D(kBoxWidth - 6.f, kBoxHeight - 6.f), FLinearColor(0.1f, 0.08f, 0.07f, 0.9f));
	// the last ten seconds in red, blinking
	FLinearColor Color = FLinearColor::White;
	if (Seconds >= 0 && Seconds <= 10)
	{
		Color = FLinearColor(1.f, 0.2f, 0.1f, 0.6f + 0.4f * FMath::Abs(FMath::Cos(Time * 3.14f)));
	}
	const FString Text = Seconds >= 0 ? FString::Printf(TEXT("%02d"), Seconds) : FString(TEXT("--"));
	C.ShadowText(Text, Font(54), FVector2D(W / 2.f, kBoxHeight / 2.f), Color, FVector2D(0.5f, 0.5f), 2.f);
	// the round marks: under the box, the left side's going left from the middle, the right side's right
	for (int32 s = 0; s < 2; ++s)
	{
		for (int32 r = 0; r < ToWin; ++r)
		{
			const float Step = r * (kMark + kMarkGap);
			const float X = s == 0 ? W / 2.f - 8.f - kMark - Step : W / 2.f + 8.f + Step;
			const FVector2D At(X, kBoxHeight + 8.f);
			C.Box(At - FVector2D(2.f, 2.f), FVector2D(kMark + 4.f, kMark + 4.f), FLinearColor(0.f, 0.f, 0.f, 0.85f));
			const bool bLit = r < Won[s];
			C.Box(At, FVector2D(kMark, kMark), bLit ? FLinearColor(0.96f, 0.74f, 0.16f) : FLinearColor(0.15f, 0.13f, 0.12f, 0.9f));
		}
	}
}
