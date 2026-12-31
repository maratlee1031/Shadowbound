#include "SDTrialSign.h"

#include "SDScreenWidget.h"

namespace
{
	const FLinearColor kWhite(0.95f, 0.95f, 0.95f);
	const FLinearColor kRed(0.75f, 0.03f, 0.03f);
	const FLinearColor kDark(0.012f, 0.012f, 0.014f, 0.86f);
	constexpr float kHelpUp = 165.f;   // the middle's words, from the screen's foot
}

float USDTrialSign::DrawLine(const FSDHudCanvas& Canvas, const FString& Line, const FVector2D& At, int32 Size, const FLinearColor& Color, bool bMiddle)
{
	FString Key, Words = Line;
	if (Line.StartsWith(TEXT("[")))
	{
		Line.Mid(1).Split(TEXT("]"), &Key, &Words);
		Words.TrimStartInline();
	}
	const FSlateFontInfo Font = USDScreenWidget::MenuFont(Size, true, 60);
	const FVector2D WordSize = FSDHudCanvas::Measure(Words, Font);
	const float Cap = Key.IsEmpty() ? 0.f : FMath::Max(Size * 1.9f, float(FSDHudCanvas::Measure(Key, Font).X) + Size * 0.9f);
	const float Gap = Key.IsEmpty() ? 0.f : Size * 0.6f;
	const float Wide = Cap + Gap + WordSize.X;
	float X = bMiddle ? At.X - Wide / 2.f : At.X;
	if (Cap > 0.f)
	{
		// the button: a light key with dark letters
		const float Tall = Size * 1.9f;
		Canvas.Box(FVector2D(X, At.Y - Tall / 2.f + 4.f), FVector2D(Cap, Tall), FLinearColor(0.f, 0.f, 0.f, 0.7f * Color.A), 1);
		Canvas.Box(FVector2D(X, At.Y - Tall / 2.f), FVector2D(Cap, Tall), kWhite.CopyWithNewOpacity(Color.A), 2);
		FSDHudCanvas Over{Canvas.Geometry, Canvas.Out, Canvas.Layer + 3, Canvas.Opacity, Canvas.Shift};
		Over.Text(Key, Font, FVector2D(X + Cap / 2.f, At.Y), FLinearColor(0.01f, 0.01f, 0.012f, Color.A), FVector2D(0.5, 0.5));
		X += Cap + Gap;
	}
	FSDHudCanvas Over{Canvas.Geometry, Canvas.Out, Canvas.Layer + 3, Canvas.Opacity, Canvas.Shift};
	Over.Text(Words, Font, FVector2D(X, At.Y), Color, FVector2D(0.0, 0.5));
	return Wide;
}

void USDTrialSign::Advance(float DeltaSeconds)
{
	Time += DeltaSeconds;
	if (Next.Says != Now.Says)
	{
		Pop = 1.f;
	}
	if (Next.Wrongs > Now.Wrongs)
	{
		Shake = 1.f;
	}
	Now = Next;
	Pop = FMath::Max(0.f, Pop - DeltaSeconds * 3.f);
	Shake = FMath::Max(0.f, Shake - DeltaSeconds * 3.f);
	if (!Now.Helps.IsEmpty())
	{
		Said = Now.Helps;
	}
	Help = FMath::FInterpConstantTo(Help, Now.Helps.IsEmpty() ? 0.f : 1.f, DeltaSeconds, 7.f);
}

void USDTrialSign::Draw(const FSDHudCanvas& Canvas) const
{
	if (!Now.Says.IsEmpty())
	{
		const bool bOpen = Now.Mood == 2;
		const int32 Size = 28 + FMath::RoundToInt(8.f * Pop);
		const FSlateFontInfo Font = USDScreenWidget::MenuFont(Size, true, 90);
		const FVector2D Words = FSDHudCanvas::Measure(Now.Says, Font);
		const FVector2D Box(Words.X + 44.f, 52.f + 8.f * Pop);
		const FVector2D At(Canvas.Size().X + UnderBar.X - Box.X + FMath::Sin(Time * 70.f) * 9.f * Shake, UnderBar.Y);
		const float Beat = bOpen ? 0.75f + 0.25f * FMath::Sin(Time * 11.f) : 1.f;
		Canvas.Box(At, Box, bOpen ? (kRed * Beat).CopyWithNewOpacity(1.f) : kDark);
		Canvas.Box(At, FVector2D(5.f, Box.Y), kRed, 1);
		FSDHudCanvas Over{Canvas.Geometry, Canvas.Out, Canvas.Layer + 2, Canvas.Opacity, Canvas.Shift};
		Over.Text(Now.Says, Font, At + FVector2D(Box.X / 2.f + 2.f, Box.Y / 2.f), bOpen || Now.Mood == 0 ? kWhite : FLinearColor(1.f, 0.16f, 0.12f), FVector2D(0.5, 0.5));
		if (Now.Left >= 0.f)
		{
			Canvas.Box(At + FVector2D(0.f, Box.Y), FVector2D(Box.X, 5.f), FLinearColor(0.f, 0.f, 0.f, 0.7f), 1);
			Canvas.Box(At + FVector2D(Box.X * (1.f - FMath::Min(1.f, Now.Left)), Box.Y), FVector2D(Box.X * FMath::Min(1.f, Now.Left), 5.f), kWhite, 2);
		}
	}
	if (Help > 0.f)
	{
		const FVector2D At(Canvas.Size().X / 2.f, Canvas.Size().Y - kHelpUp);
		const int32 Size = 40 + FMath::RoundToInt(10.f * (1.f - Help));
		Canvas.Box(FVector2D(At.X - 330.f, At.Y - 56.f), FVector2D(660.f, 112.f), FLinearColor(0.f, 0.f, 0.f, 0.6f * Help));
		DrawLine(Canvas, Said, At, Size, kWhite.CopyWithNewOpacity(Help));
	}
}
