#include "SDComboCounter.h"

namespace
{
	constexpr float kShowFor = 1.6f;    // seconds after the last hit
	constexpr float kCallFor = 1.f;
}

void USDComboCounter::Hit(int32 InHits, int32 DamagePercent)
{
	Hits = InHits;
	Damage = DamagePercent;
	Left = kShowFor;
	Fade = 1.f;
	Pop = 1.f;
}

void USDComboCounter::Call(const FString& Word)
{
	CallWord = Word;
	CallLeft = kCallFor;
}

void USDComboCounter::Clear()
{
	Left = Fade = Pop = CallLeft = 0.f;
}

void USDComboCounter::Advance(float DeltaSeconds)
{
	Pop = FMath::Max(0.f, Pop - DeltaSeconds * 7.f);
	CallLeft = FMath::Max(0.f, CallLeft - DeltaSeconds);
	if (Left > 0.f)
	{
		Left -= DeltaSeconds;
	}
	else
	{
		Fade = FMath::Max(0.f, Fade - DeltaSeconds * 3.f);
	}
}

void USDComboCounter::Draw(const FSDHudCanvas& C) const
{
	const float W = float(C.Size().X);
	const float X = Side == 0 ? 0.f : W;
	const FVector2D Align(Side == 0 ? 0.f : 1.f, 0.f);
	if (CallLeft > 0.f)
	{
		const float A = FMath::Min(1.f, CallLeft * 4.f);
		C.ShadowText(CallWord, Font(34), FVector2D(X, 0.f), FLinearColor(1.f, 0.85f, 0.2f, A), Align, 2.f);
	}
	if (Fade <= 0.f || Hits < 2)
	{
		return;
	}
	// the number jumps a little bigger on each hit
	const int32 Size = 62 + int32(14.f * Pop);
	const FString Number = FString::FromInt(Hits);
	const FSlateFontInfo NumberFont = Font(Size);
	const FVector2D NumberSize = FSDHudCanvas::Measure(Number, NumberFont);
	const float Top = 46.f;
	// "5 HITS" on both sides: the number, then the word after it; the pair starts at the left part's left
	// edge, or ends at the right part's right edge
	const FSlateFontInfo WordFont = Font(34);
	const FVector2D WordSize = FSDHudCanvas::Measure(TEXT("HITS"), WordFont);
	const float PairX = Side == 0 ? 0.f : W - (NumberSize.X + 10.f + WordSize.X);
	C.ShadowText(Number, NumberFont, FVector2D(PairX, Top), FLinearColor(1.f, 0.82f, 0.18f, Fade), FVector2D::ZeroVector, 3.f);
	C.ShadowText(TEXT("HITS"), WordFont, FVector2D(PairX + NumberSize.X + 10.f, Top + NumberSize.Y * 0.38f), FLinearColor(1.f, 1.f, 1.f, Fade),
		FVector2D::ZeroVector, 2.f);
	C.ShadowText(FString::Printf(TEXT("%d%% DAMAGE"), Damage), Font(24, false), FVector2D(X, Top + NumberSize.Y + 2.f),
		FLinearColor(1.f, 1.f, 1.f, 0.85f * Fade), Align, 2.f);
}
