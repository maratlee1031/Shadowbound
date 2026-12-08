#include "SDHudPart.h"

#include "Brushes/SlateRoundedBoxBrush.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/PlatformMisc.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

namespace
{
	TSharedPtr<const FCompositeFont> LoadFontFile(const FString& Path, int32 SubFace)
	{
		if (!FPaths::FileExists(Path))
		{
			UE_LOG(LogTemp, Warning, TEXT("[SD] HUD font not found (%s): using the engine's"), *Path);
			return nullptr;
		}
		TSharedRef<FStandaloneCompositeFont> Font = MakeShared<FStandaloneCompositeFont>(NAME_None, Path, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
		Font->DefaultTypeface.Fonts[0].Font.SetSubFaceIndex(SubFace);
		return Font;
	}
}

namespace
{
	FString FontDir()
	{
		return FString(UTF8_TO_TCHAR(SD_REPO_DIR)) / TEXT("raw_assets/font/trajan");
	}

	// Trajan Pro, regular and bold; null when raw_assets is not there
	const TSharedPtr<const FCompositeFont>& Trajan(bool bBold)
	{
		static const TSharedPtr<const FCompositeFont> Faces[2] = {
			LoadFontFile(FontDir() / TEXT("TrajanPro-Regular.ttf"), 0),
			LoadFontFile(FontDir() / TEXT("TrajanPro-Bold.otf"), 0)};
		return Faces[bBold];
	}

	constexpr float kSqueeze = 0.72f;
	constexpr float kBigSqueeze = 0.86f;   // Playbill, a little narrower still

	const TSharedPtr<const FCompositeFont>& Playbill()
	{
		static const TSharedPtr<const FCompositeFont> Face =
			LoadFontFile(FPlatformMisc::GetEnvironmentVariable(TEXT("WINDIR")) / TEXT("Fonts/PLAYBILL.TTF"), 0);
		return Face;
	}

	// Playbill's capitals: from 15% to 82% of its line's height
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

	FLinearColor Blood(float T)
	{
		return T < 0.45f ? FMath::Lerp(FLinearColor(1.f, 0.12f, 0.06f), FLinearColor(0.7f, 0.015f, 0.008f), T / 0.45f)
			: FMath::Lerp(FLinearColor(0.7f, 0.015f, 0.008f), FLinearColor(0.32f, 0.f, 0.f), (T - 0.45f) / 0.55f);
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
	// the big face's letters are spaced by hand (DrawLine), as Slate leaves them unspaced
	const bool bByHand = USDHudPart::IsBigFont(Font);
	FSlateFontInfo Plain = Font;
	if (bByHand)
	{
		Plain.LetterSpacing = 0;
	}
	FVector2D Size = FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Line, Plain);
	Size.X *= USDHudPart::SqueezeOf(Font);
	if (bByHand && Line.Len() > 1)
	{
		Size.X += (Line.Len() - 1) * SpacingOf(Font);
	}
	return Size;
}

float FSDHudCanvas::LetterAt(const FString& Line, const FSlateFontInfo& Font, int32 Index)
{
	if (Index <= 0)
	{
		return 0.f;
	}
	// the measure of the letters before it leaves out the spacing after the last of them
	const float X = Measure(Line.Left(Index), Font).X;
	return USDHudPart::IsBigFont(Font) ? X + SpacingOf(Font) : X;
}

float FSDHudCanvas::SpacingOf(const FSlateFontInfo& Font)
{
	// LetterSpacing is in thousandths of the font's em (its size in points, at 96 dots an inch)
	return Font.LetterSpacing / 1000.f * Font.Size * 96.f / 72.f;
}

void FSDHudCanvas::DrawLine(const FString& Line, const FSlateFontInfo& Font, const FVector2D& TopLeft, const FLinearColor& Color, int32 LayerUp) const
{
	FLinearColor C = Color;
	C.A *= Opacity;
	if (Font.LetterSpacing == 0 || Line.Len() < 2 || !USDHudPart::IsBigFont(Font))
	{
		DrawGlyphs(Line, Font, TopLeft, C, LayerUp);
		return;
	}
	// Slate leaves the big face's letters unspaced, so a spaced line is drawn a letter at a time, each
	// where it would be on the unspaced line plus the spacing so far. The places are kept for the line
	// last asked for, as a big word draws the same line many times over
	static FString LastLine;
	static FSlateFontInfo LastFont;
	static TArray<float> Places;
	if (Line != LastLine || !(Font == LastFont))
	{
		LastLine = Line;
		LastFont = Font;
		FSlateFontInfo Plain = Font;
		Plain.LetterSpacing = 0;
		const float Spacing = SpacingOf(Font);
		Places.SetNum(Line.Len());
		for (int32 i = 0; i < Line.Len(); ++i)
		{
			Places[i] = Measure(Line.Left(i), Plain).X + i * Spacing;
		}
	}
	FSlateFontInfo Plain = Font;
	Plain.LetterSpacing = 0;
	for (int32 i = 0; i < Line.Len(); ++i)
	{
		if (Line[i] != TEXT(' '))
		{
			DrawGlyphs(Line.Mid(i, 1), Plain, TopLeft + FVector2D(Places[i], 0.f), C, LayerUp);
		}
	}
}

void FSDHudCanvas::DrawGlyphs(const FString& Line, const FSlateFontInfo& Font, const FVector2D& TopLeft, const FLinearColor& Color, int32 LayerUp) const
{
	// laid out at full width, then squeezed sideways from its left edge
	const float Squeeze = USDHudPart::SqueezeOf(Font);
	FVector2D Full = Measure(Line, Font);
	Full.X /= Squeeze;
	FSlateDrawElement::MakeText(Out, Layer + LayerUp,
		Geometry.ToPaintGeometry(Full, FSlateLayoutTransform(TopLeft + Shift), FSlateRenderTransform(FScale2D(Squeeze, 1.f)), FVector2D::ZeroVector),
		Line, Font, ESlateDrawEffect::None, Color);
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
	if (USDHudPart::IsBigFont(F))
	{
		// the big words stand upright, as the face is drawn, with room between the letters
		if (F.LetterSpacing == 0)
		{
			F.LetterSpacing = 90;
		}
		return F;
	}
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
	// bolder: the word is filled several times, side by side (not the big words: their face is heavy enough)
	const bool bBig = USDHudPart::IsBigFont(Font);
	const float Thick = bBig ? 0.f : FMath::Max(1.f, Font.Size * 0.018f);
	const float Offsets[] = {-Thick, 0.f, Thick};
	const int32 kFills = bBig ? 1 : 3;   // the middle one alone, for the big words
	// the dark edge round the thickened word, and a drop shadow under it
	// (the fire and blood words, as in MK, have a thinner edge, dark red-brown)
	const bool bWarm = Fill != ESDTextFill::Steel;
	const float Edge = Thick + FMath::Max(2.f, Font.Size * (bBig ? 0.008f : bWarm ? 0.014f : 0.025f));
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
	// (the fire and blood run through more colours: finer bands)
	const int32 kBands = bWarm ? 44 : 14;
	for (int32 b = 0; b < kBands; ++b)
	{
		const float T0 = float(b) / kBands, T1 = float(b + 1) / kBands;
		const float Mid = (T0 + T1) / 2.f;
		const float L = Steel(Mid);
		const float OnCaps = FMath::Clamp((Mid - kCapTop) / (kCapBottom - kCapTop), 0.f, 1.f);
		FLinearColor C = Fill == ESDTextFill::Fire ? Fire(OnCaps) : Fill == ESDTextFill::Blood ? Blood(OnCaps)
			: FLinearColor(L, L, L * 1.04f);   // steel: a touch cool
		C.A = Alpha;
		const FVector2D StripAt(TopLeft.X - Edge * 3.f, TopLeft.Y + Size.Y * T0);
		const FVector2D StripSize(Size.X + Edge * 6.f, Size.Y * (T1 - T0) + 0.5f);
		Out.PushClip(FSlateClippingZone(Geometry.ToPaintGeometry(StripSize, FSlateLayoutTransform(StripAt + Shift))));
		for (int32 o = 0; o < kFills; ++o)
		{
			DrawLine(Line, Font, TopLeft + FVector2D(Offsets[bBig ? 1 : o], 0.f), C, kTextLayer + 1);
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
		for (int32 o = 0; o < kFills; ++o)
		{
			DrawLine(Line, Font, TopLeft + FVector2D(Offsets[bBig ? 1 : o], 0.f), FLinearColor(1.f, 0.97f, 0.9f, Alpha), kTextLayer + 2);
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

float USDHudPart::SqueezeOf(const FSlateFontInfo& Font)
{
	const TSharedPtr<const FCompositeFont> Face = Font.CompositeFont;
	if (Face && Face == Playbill())
	{
		return kBigSqueeze;
	}
	if (Face && (Face == Trajan(true) || Face == Trajan(false)))
	{
		return kSqueeze;
	}
	return 1.f;
}

bool USDHudPart::IsBigFont(const FSlateFontInfo& Font)
{
	return Font.CompositeFont && Font.CompositeFont == Playbill();
}

FSlateFontInfo USDHudPart::BigFont(int32 Size)
{
	return Playbill() ? FSlateFontInfo(Playbill(), Size) : Font(Size);
}

FSlateFontInfo USDHudPart::PlateFont(int32 Size)
{
	// loaded apart from Font's Trajan, so SqueezeOf leaves it at its own width
	static const TSharedPtr<const FCompositeFont> Face = FPaths::FileExists(FontDir() / TEXT("TrajanPro-Regular.ttf"))
		? LoadFontFile(FontDir() / TEXT("TrajanPro-Regular.ttf"), 0)
		: LoadFontFile(FPlatformMisc::GetEnvironmentVariable(TEXT("WINDIR")) / TEXT("Fonts/pala.ttf"), 0);
	return Face ? FSlateFontInfo(Face, Size) : Font(Size, false);
}

FSlateFontInfo USDHudPart::Font(int32 Size, bool bBold)
{
	if (const TSharedPtr<const FCompositeFont>& Face = Trajan(bBold))
	{
		return FSlateFontInfo(Face, Size);
	}
	// Bahnschrift is one variable font file: its "SemiLight Condensed" and "SemiBold Condensed" styles are
	// named styles 12 and 14, picked by the sub-face index's upper 16 bits
	static const TSharedPtr<const FCompositeFont> Condensed[2] = {
		LoadFontFile(FPlatformMisc::GetEnvironmentVariable(TEXT("WINDIR")) / TEXT("Fonts/bahnschrift.ttf"), 12 << 16),
		LoadFontFile(FPlatformMisc::GetEnvironmentVariable(TEXT("WINDIR")) / TEXT("Fonts/bahnschrift.ttf"), 14 << 16)};
	return Condensed[bBold] ? FSlateFontInfo(Condensed[bBold], Size) : FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size);
}

int32 USDHudPart::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const int32 Layer = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	Draw(FSDHudCanvas{AllottedGeometry, OutDrawElements, Layer + 1, InWidgetStyle.GetColorAndOpacityTint().A, Jolt});
	return Layer + 12;
}

float USDHudPart::FromOuter(const FSDHudCanvas& Canvas, float X, float Width) const
{
	return Side == 0 ? X : float(Canvas.Size().X) - X - Width;
}
