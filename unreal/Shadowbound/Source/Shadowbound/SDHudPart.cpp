#include "SDHudPart.h"

#include "Brushes/SlateRoundedBoxBrush.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "SDScreenWidget.h"
#include "Styling/CoreStyle.h"

namespace
{
	// a capital: from 15% to 82% of its line's height
	constexpr float kCapTop = 0.15f;
	constexpr float kCapBottom = 0.82f;

	// the fills, T from the top (0) to the foot (1) of the letters
	FLinearColor Fire(float T)
	{
		struct FStop { float At; FLinearColor C; };
		static const FStop Stops[] = {
			{0.f, FLinearColor(0.80f, 0.13f, 0.01f)}, {0.3f, FLinearColor(1.f, 0.55f, 0.08f)},
			{0.5f, FLinearColor(1.f, 0.82f, 0.36f)}, {0.68f, FLinearColor(1.f, 0.5f, 0.06f)}, {1.f, FLinearColor(0.62f, 0.05f, 0.005f)}};
		for (int32 i = 1; i < UE_ARRAY_COUNT(Stops); ++i)
		{
			if (T <= Stops[i].At)
			{
				return FMath::Lerp(Stops[i - 1].C, Stops[i].C, (T - Stops[i - 1].At) / (Stops[i].At - Stops[i - 1].At));
			}
		}
		return Stops[UE_ARRAY_COUNT(Stops) - 1].C;
	}

	constexpr int32 kTextLayer = 8;   // text goes over the boxes and circles (layers 0 to 7)
}

void FSDHudCanvas::Box(const FVector2D& At, const FVector2D& BoxSize, const FLinearColor& Color, int32 LayerUp) const
{
	if (BoxSize.X <= 0.0 || BoxSize.Y <= 0.0)
	{
		return;
	}
	FLinearColor C = Color;
	C.A *= Opacity;
	FSlateDrawElement::MakeBox(Out, Layer + LayerUp, Geometry.ToPaintGeometry(BoxSize, FSlateLayoutTransform(At + Shift)),
		FCoreStyle::Get().GetBrush("WhiteBrush"), ESlateDrawEffect::None, C);
}

void FSDHudCanvas::Circle(const FVector2D& Centre, float Diameter, const FLinearColor& Color, int32 LayerUp) const
{
	// a rounded box rounded by half its height is a circle
	static const FSlateRoundedBoxBrush Round(FLinearColor::White);
	FLinearColor C = Color;
	C.A *= Opacity;
	FSlateDrawElement::MakeBox(Out, Layer + LayerUp, Geometry.ToPaintGeometry(FVector2D(Diameter, Diameter), FSlateLayoutTransform(Centre + Shift - FVector2D(Diameter / 2.f))),
		&Round, ESlateDrawEffect::None, C);
}

void FSDHudCanvas::Ring(const FVector2D& Centre, float Radius, float From, float To, float Thick, const FLinearColor& Color, int32 LayerUp) const
{
	if (To <= From)
	{
		return;
	}
	const int32 Pieces = FMath::Max(2, FMath::CeilToInt(96.f * (To - From)));
	TArray<FVector2f> Points;
	for (int32 i = 0; i <= Pieces; ++i)
	{
		const float Angle = FMath::Lerp(From, To, i / float(Pieces)) * UE_TWO_PI;
		Points.Add(FVector2f(Centre + Shift) + Radius * FVector2f(FMath::Sin(Angle), -FMath::Cos(Angle)));
	}
	FSlateDrawElement::MakeLines(Out, Layer + LayerUp, Geometry.ToPaintGeometry(), MoveTemp(Points), ESlateDrawEffect::None,
		Color.CopyWithNewOpacity(Color.A * Opacity), true, Thick);
}

void FSDHudCanvas::Wedge(const FVector2D& At, float Height, float Length, bool bPointRight, const FLinearColor& Color, int32 LayerUp) const
{
	// one pixel row at a time, each as long as the wedge is wide there
	const int32 Rows = FMath::Max(1, FMath::RoundToInt(Height));
	for (int32 r = 0; r < Rows; ++r)
	{
		const float Mid = (r + 0.5f) / Rows * 2.f - 1.f;   // -1 at the top, 1 at the bottom
		const float Len = Length * (1.f - FMath::Abs(Mid));
		const float X = bPointRight ? At.X : At.X + Length - Len;
		Box(FVector2D(X, At.Y + r * Height / Rows), FVector2D(Len, Height / Rows + 0.25f), Color, LayerUp);
	}
}

void FSDHudCanvas::Diamond(const FVector2D& Centre, float Width, float Height, const FLinearColor& Color, int32 LayerUp) const
{
	Wedge(FVector2D(Centre.X - Width / 2.f, Centre.Y - Height / 2.f), Height, Width / 2.f, false, Color, LayerUp);
	Wedge(FVector2D(Centre.X, Centre.Y - Height / 2.f), Height, Width / 2.f, true, Color, LayerUp);
}

void FSDHudCanvas::Image(const FSlateBrush& Brush, const FVector2D& At, const FVector2D& ImageSize, const FLinearColor& Tint, int32 LayerUp) const
{
	FLinearColor C = Tint;
	C.A *= Opacity;
	FSlateDrawElement::MakeBox(Out, Layer + LayerUp, Geometry.ToPaintGeometry(ImageSize, FSlateLayoutTransform(At + Shift)), &Brush,
		ESlateDrawEffect::None, C);
}

FVector2D FSDHudCanvas::Measure(const FString& Line, const FSlateFontInfo& Font)
{
	if (!FSlateApplication::IsInitialized())
	{
		return FVector2D::ZeroVector;
	}
	return FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Line, Font);
}

void FSDHudCanvas::DrawLine(const FString& Line, const FSlateFontInfo& Font, const FVector2D& TopLeft, const FLinearColor& Color, int32 LayerUp) const
{
	FLinearColor C = Color;
	C.A *= Opacity;
	FSlateDrawElement::MakeText(Out, Layer + LayerUp, Geometry.ToPaintGeometry(Measure(Line, Font), FSlateLayoutTransform(TopLeft + Shift)),
		Line, Font, ESlateDrawEffect::None, C);
}

void FSDHudCanvas::Text(const FString& Line, const FSlateFontInfo& Font, const FVector2D& At, const FLinearColor& Color,
	const FVector2D& Align) const
{
	DrawLine(Line, Font, At - Measure(Line, Font) * Align, Color, kTextLayer + 1);
}

void FSDHudCanvas::ShadowText(const FString& Line, const FSlateFontInfo& Font, const FVector2D& At, const FLinearColor& Color,
	const FVector2D& Align, float Shadow) const
{
	const FVector2D TopLeft = At - Measure(Line, Font) * Align;
	DrawLine(Line, Font, TopLeft + FVector2D(Shadow, Shadow), FLinearColor(0.f, 0.f, 0.f, 0.75f * Color.A), kTextLayer);
	DrawLine(Line, Font, TopLeft, Color, kTextLayer + 1);
}

FSlateFontInfo FSDHudCanvas::Styled(const FSlateFontInfo& Font)
{
	FSlateFontInfo F = Font;
	F.SkewAmount = 0.12f;        // a forward lean
	if (F.LetterSpacing == 0)
	{
		F.LetterSpacing = 70;    // in thousandths of the size: room for the thicker strokes (unless spaced already)
	}
	return F;
}

void FSDHudCanvas::StyledText(const FString& Line, const FSlateFontInfo& InFont, const FVector2D& At, float Alpha,
	const FVector2D& Align, float Sweep, ESDTextFill Fill, const FLinearColor& Glow) const
{
	const FSlateFontInfo Font = Styled(InFont);
	const FVector2D Size = Measure(Line, Font);
	const FVector2D TopLeft = At - Size * Align;
	// bolder: the word is filled several times, side by side
	const float Thick = FMath::Max(1.f, Font.Size * 0.018f);
	const float Offsets[] = {-Thick, 0.f, Thick};
	// the dark edge round the thickened word, and a drop shadow under it
	// (the fire words, as in MK, have a thinner edge, dark red-brown)
	const bool bWarm = Fill == ESDTextFill::Fire;
	const float Edge = Thick + FMath::Max(2.f, Font.Size * (bWarm ? 0.014f : 0.025f));
	const FLinearColor EdgeColor = bWarm ? FLinearColor(0.045f, 0.006f, 0.f) : FLinearColor(0.01f, 0.01f, 0.015f);
	const bool bGlow = Glow.A > 0.f;
	// the glow: faint copies of the word ringed round it, further out and fainter, under everything else
	if (bGlow)
	{
		constexpr int32 kRings = 4, kAround = 16;
		for (int32 r = 1; r <= kRings; ++r)
		{
			const float Radius = Font.Size * 0.055f * r;
			const float A = FMath::Min(1.f, Glow.A * Alpha * 0.32f / r);   // above 1: a flare
			for (int32 i = 0; i < kAround; ++i)
			{
				const float Angle = (i + 0.5f * r) * 2.f * PI / kAround;
				DrawLine(Line, Font, TopLeft + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * Radius, FLinearColor(Glow.R, Glow.G, Glow.B, A), kTextLayer - 1);
			}
		}
	}
	else
	{
		DrawLine(Line, Font, TopLeft + FVector2D(Edge * 1.5f, Edge * 2.f), FLinearColor(0.f, 0.f, 0.f, 0.55f * Alpha), kTextLayer);
	}
	// a glowing word has no dark edge, so the light seems to come off the letters
	if (!bGlow)
	{
		for (int32 i = 0; i < 12; ++i)
		{
			const float A = i * PI / 6.f;
			DrawLine(Line, Font, TopLeft + FVector2D(FMath::Cos(A), FMath::Sin(A)) * Edge, FLinearColor(EdgeColor.R, EdgeColor.G, EdgeColor.B, 0.95f * Alpha), kTextLayer);
		}
	}
	// the steel: white fading a little down to a sharp line at 54%, then grey brightening to the foot
	auto Steel = [](float T)
	{
		constexpr float kLine = 0.54f;
		return T < kLine ? FMath::Lerp(1.f, 0.82f, T / kLine) : FMath::Lerp(0.42f, 0.9f, (T - kLine) / (1.f - kLine));
	};
	// (the fire runs through more colours: finer bands)
	const int32 kBands = bWarm ? 44 : 14;
	for (int32 b = 0; b < kBands; ++b)
	{
		const float T0 = float(b) / kBands, T1 = float(b + 1) / kBands;
		const float Mid = (T0 + T1) / 2.f;
		const float L = Steel(Mid);
		const float OnCaps = FMath::Clamp((Mid - kCapTop) / (kCapBottom - kCapTop), 0.f, 1.f);
		FLinearColor C = bWarm ? Fire(OnCaps) : FLinearColor(L, L, L * 1.04f);   // steel: a touch cool
		C.A = Alpha;
		const FVector2D StripAt(TopLeft.X - Edge * 3.f, TopLeft.Y + Size.Y * T0);
		const FVector2D StripSize(Size.X + Edge * 6.f, Size.Y * (T1 - T0) + 0.5f);
		Out.PushClip(FSlateClippingZone(Geometry.ToPaintGeometry(StripSize, FSlateLayoutTransform(StripAt + Shift))));
		for (const float Offset : Offsets)
		{
			DrawLine(Line, Font, TopLeft + FVector2D(Offset, 0.f), C, kTextLayer + 1);
		}
		Out.PopClip();
	}
	// the light crossing it: the word again in warm white, seen only through a slanted band
	if (Sweep >= 0.f && Sweep <= 1.f)
	{
		const float Band = FMath::Max(14.f, Font.Size * 0.35f);
		const float Lean = Size.Y * 0.4f;
		const float X = FMath::Lerp(TopLeft.X - Band - Lean, TopLeft.X + Size.X + Lean, Sweep);
		auto Abs = [&](float LX, float LY) { return Geometry.LocalToAbsolute(FVector2D(LX, LY) + Shift); };
		const float Y0 = TopLeft.Y - Edge, Y1 = TopLeft.Y + Size.Y + Edge;
		Out.PushClip(FSlateClippingZone(Abs(X + Lean, Y0), Abs(X + Lean + Band, Y0), Abs(X, Y1), Abs(X + Band, Y1)));
		for (const float Offset : Offsets)
		{
			DrawLine(Line, Font, TopLeft + FVector2D(Offset, 0.f), FLinearColor(1.f, 0.97f, 0.9f, Alpha), kTextLayer + 2);
		}
		Out.PopClip();
	}
}

FLinearColor USDHudPart::Srgb(uint8 R, uint8 G, uint8 B, float A)
{
	FLinearColor C(FColor(R, G, B));
	C.A = A;
	return C;
}

FSlateFontInfo USDHudPart::Font(int32 Size, bool bBold)
{
	return USDScreenWidget::MenuFont(Size, bBold);
}

int32 USDHudPart::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const int32 Layer = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	if (Shown <= 0.01f)
	{
		return Layer;
	}
	Draw(FSDHudCanvas{AllottedGeometry, OutDrawElements, Layer + 1, InWidgetStyle.GetColorAndOpacityTint().A * Shown, Jolt});
	return Layer + 12;
}

float USDHudPart::FromOuter(const FSDHudCanvas& Canvas, float X, float Width) const
{
	return Side == 0 ? X : float(Canvas.Size().X) - X - Width;
}
