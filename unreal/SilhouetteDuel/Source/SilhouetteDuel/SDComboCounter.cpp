#include "SDComboCounter.h"

namespace
{
	constexpr float kShowFor = 1.6f;    // seconds after the last hit
	constexpr float kCallFor = 1.f;
}

void USDComboCounter::Hit(int32 InHits, int32 ComboDamage)
{
	Hits = InHits;
	Damage = ComboDamage;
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
	const FLinearColor Gold(1.f, 0.8f, 0.45f);
	if (CallLeft > 0.f)
	{
		const float A = FMath::Min(1.f, CallLeft * 4.f);
		C.ShadowText(CallWord, Font(32), FVector2D(X, 0.f), FLinearColor(1.f, 0.4f, 0.15f, A), Align, 2.f);
	}
	if (Fade <= 0.f || Hits < 2)
	{
		return;
	}
	// the combo's damage, big; it jumps a little bigger on each hit
	const float Top = 40.f;
	const FSlateFontInfo DamageFont = Font(64 + int32(12.f * Pop));
	const FString DamageText = FString::FromInt(Damage);
	const FVector2D DamageSize = FSDHudCanvas::Measure(DamageText, DamageFont);
	FLinearColor Lit(1.f, 0.92f, 0.7f, Fade);
	FLinearColor Deep(0.85f, 0.55f, 0.2f, Fade);
	C.ShadedText(DamageText, DamageFont, FVector2D(X, Top), Deep, Lit, Deep, Align);
	// under it "28 HITS": the number, then the smaller word, the pair against the outer edge
	const FSlateFontInfo NumberFont = Font(40);
	const FSlateFontInfo WordFont = Font(26);
	const FString Number = FString::FromInt(Hits);
	const FVector2D NumberSize = FSDHudCanvas::Measure(Number, NumberFont);
	const FVector2D WordSize = FSDHudCanvas::Measure(TEXT("HITS"), WordFont);
	const float PairX = Side == 0 ? 0.f : W - (NumberSize.X + 8.f + WordSize.X);
	const float Y = Top + DamageSize.Y * 0.95f;
	FLinearColor NumberColor = Gold;
	NumberColor.A = Fade;
	C.ShadowText(Number, NumberFont, FVector2D(PairX, Y), NumberColor, FVector2D::ZeroVector, 2.f);
	C.ShadowText(TEXT("HITS"), WordFont, FVector2D(PairX + NumberSize.X + 8.f, Y + NumberSize.Y - WordSize.Y - 2.f),
		FLinearColor(0.96f, 0.9f, 0.78f, Fade), FVector2D::ZeroVector, 2.f);
}
