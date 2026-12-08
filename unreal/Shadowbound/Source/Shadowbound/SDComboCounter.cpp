#include "SDComboCounter.h"

namespace
{
	constexpr float kShowFor = 1.6f;    // seconds after the last hit
	constexpr float kCallFor = 1.f;
}

void USDComboCounter::Hit(int32 InHits, int32 ComboDamage)
{
	if (Fade <= 0.f || InHits < Hits)
	{
		// a new combo: it slides in, and its damage counts up from nothing
		Slide = 0.f;
		ShownDamage = 0.f;
	}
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
	ShownDamage = 0.f;
}

void USDComboCounter::Advance(float DeltaSeconds)
{
	Pop = FMath::Max(0.f, Pop - DeltaSeconds * 7.f);
	CallLeft = FMath::Max(0.f, CallLeft - DeltaSeconds);
	Slide = FMath::Min(1.f, Slide + DeltaSeconds / 0.22f);
	// counts up quickly, at least a few points a frame
	const float Gap = float(Damage) - ShownDamage;
	ShownDamage = Gap > 0.f ? FMath::Min(float(Damage), ShownDamage + FMath::Max(Gap * DeltaSeconds * 12.f, 400.f * DeltaSeconds)) : float(Damage);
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
	const float Out = Side == 0 ? -1.f : 1.f;   // towards the fighter's screen edge
	const float X = Side == 0 ? 0.f : W;
	const FVector2D Align(Side == 0 ? 0.f : 1.f, 0.f);
	if (CallLeft > 0.f)
	{
		const float A = FMath::Min(1.f, CallLeft * 4.f);
		const float In = FMath::Clamp((kCallFor - CallLeft) / 0.15f, 0.f, 1.f);
		C.StyledText(CallWord, Font(26), FVector2D(X + Out * 60.f * (1.f - In), 0.f), A, Align);
	}
	if (Fade <= 0.f || Hits < 2)
	{
		return;
	}
	// in from the fighter's side as it starts, back out that way as it fades
	const float Ease = 1.f - FMath::Square(1.f - Slide);
	const float Dx = Out * (110.f * (1.f - Ease) + 80.f * (1.f - Fade));
	// the combo's damage, big, counting up; it jumps a little bigger on each hit
	const float Top = 32.f;
	const FSlateFontInfo DamageFont = Font(46 + int32(9.f * Pop));
	const FString DamageText = FString::FromInt(FMath::RoundToInt(ShownDamage));
	const FVector2D DamageSize = FSDHudCanvas::Measure(DamageText, FSDHudCanvas::Styled(DamageFont));
	C.StyledText(DamageText, DamageFont, FVector2D(X + Dx, Top), Fade, Align);
	// under it "28 HITS": the number, then the smaller word, the pair against the outer edge
	const FSlateFontInfo NumberFont = Font(30);
	const FSlateFontInfo WordFont = Font(20);
	const FString Number = FString::FromInt(Hits);
	const FVector2D NumberSize = FSDHudCanvas::Measure(Number, NumberFont);
	const FVector2D WordSize = FSDHudCanvas::Measure(TEXT("HITS"), WordFont);
	const float PairX = (Side == 0 ? 0.f : W - (NumberSize.X + 8.f + WordSize.X)) + Dx;
	const float Y = Top + DamageSize.Y * 0.95f;
	const FLinearColor White(1.f, 1.f, 1.f, Fade);
	C.ShadowText(Number, NumberFont, FVector2D(PairX, Y), White, FVector2D::ZeroVector, 2.f);
	C.ShadowText(TEXT("HITS"), WordFont, FVector2D(PairX + NumberSize.X + 8.f, Y + NumberSize.Y - WordSize.Y - 2.f), White, FVector2D::ZeroVector, 2.f);
}
