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
	constexpr int32 kTextLayer = 4;   // text goes over the boxes and circles (layers 0 to 3)
}

void FSDHudCanvas::Box(const FVector2D& At, const FVector2D& BoxSize, const FLinearColor& Color, int32 LayerUp) const
{
	if (BoxSize.X <= 0.0 || BoxSize.Y <= 0.0)
	{
		return;
	}
	FLinearColor C = Color;
	C.A *= Opacity;
	FSlateDrawElement::MakeBox(Out, Layer + LayerUp, Geometry.ToPaintGeometry(BoxSize, FSlateLayoutTransform(At)),
		FCoreStyle::Get().GetBrush("WhiteBrush"), ESlateDrawEffect::None, C);
}

void FSDHudCanvas::Circle(const FVector2D& Centre, float Diameter, const FLinearColor& Color, int32 LayerUp) const
{
	// a rounded box rounded by half its height is a circle
	static const FSlateRoundedBoxBrush Round(FLinearColor::White);
	FLinearColor C = Color;
	C.A *= Opacity;
	FSlateDrawElement::MakeBox(Out, Layer + LayerUp, Geometry.ToPaintGeometry(FVector2D(Diameter, Diameter), FSlateLayoutTransform(Centre - FVector2D(Diameter / 2.f))),
		&Round, ESlateDrawEffect::None, C);
}

FVector2D FSDHudCanvas::Measure(const FString& Line, const FSlateFontInfo& Font)
{
	if (!FSlateApplication::IsInitialized())
	{
		return FVector2D::ZeroVector;
	}
	FVector2D Size = FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Line, Font);
	Size.X *= USDHudPart::TextSqueeze();
	return Size;
}

void FSDHudCanvas::DrawLine(const FString& Line, const FSlateFontInfo& Font, const FVector2D& TopLeft, const FLinearColor& Color, int32 LayerUp) const
{
	// laid out at full width, then squeezed sideways from its left edge
	const float Squeeze = USDHudPart::TextSqueeze();
	FVector2D Full = Measure(Line, Font);
	Full.X /= Squeeze;
	FLinearColor C = Color;
	C.A *= Opacity;
	FSlateDrawElement::MakeText(Out, Layer + LayerUp,
		Geometry.ToPaintGeometry(Full, FSlateLayoutTransform(TopLeft), FSlateRenderTransform(FScale2D(Squeeze, 1.f)), FVector2D::ZeroVector),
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
	F.LetterSpacing = 70;        // in thousandths of the size: room for the thicker strokes
	return F;
}

void FSDHudCanvas::StyledText(const FString& Line, const FSlateFontInfo& InFont, const FVector2D& At, float Alpha,
	const FVector2D& Align) const
{
	const FSlateFontInfo Font = Styled(InFont);
	const FVector2D Size = Measure(Line, Font);
	const FVector2D TopLeft = At - Size * Align;
	// bolder: the word is filled several times, side by side
	const float Thick = FMath::Max(1.f, Font.Size * 0.018f);
	const float Offsets[] = {-Thick, 0.f, Thick};
	// the dark edge round the thickened word, and a drop shadow under it
	const float Edge = Thick + FMath::Max(2.f, Font.Size * 0.025f);
	DrawLine(Line, Font, TopLeft + FVector2D(Edge * 1.5f, Edge * 2.f), FLinearColor(0.f, 0.f, 0.f, 0.55f * Alpha), kTextLayer);
	for (int32 i = 0; i < 12; ++i)
	{
		const float A = i * PI / 6.f;
		DrawLine(Line, Font, TopLeft + FVector2D(FMath::Cos(A), FMath::Sin(A)) * Edge, FLinearColor(0.01f, 0.01f, 0.015f, 0.95f * Alpha), kTextLayer);
	}
	// the steel: white fading a little down to a sharp line at 54%, then grey brightening to the foot
	auto Steel = [](float T)
	{
		constexpr float kLine = 0.54f;
		return T < kLine ? FMath::Lerp(1.f, 0.82f, T / kLine) : FMath::Lerp(0.42f, 0.9f, (T - kLine) / (1.f - kLine));
	};
	constexpr int32 kBands = 14;
	for (int32 b = 0; b < kBands; ++b)
	{
		const float T0 = float(b) / kBands, T1 = float(b + 1) / kBands;
		const float L = Steel((T0 + T1) / 2.f);
		const FLinearColor C(L, L, L * 1.04f, Alpha);   // a touch cool
		const FVector2D StripAt(TopLeft.X - Edge * 3.f, TopLeft.Y + Size.Y * T0);
		const FVector2D StripSize(Size.X + Edge * 6.f, Size.Y * (T1 - T0) + 0.5f);
		Out.PushClip(FSlateClippingZone(Geometry.ToPaintGeometry(StripSize, FSlateLayoutTransform(StripAt))));
		for (float X : Offsets)
		{
			DrawLine(Line, Font, TopLeft + FVector2D(X, 0.f), C, kTextLayer + 1);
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

float USDHudPart::TextSqueeze()
{
	return Trajan(true) ? kSqueeze : 1.f;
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
	Draw(FSDHudCanvas{AllottedGeometry, OutDrawElements, Layer + 1, InWidgetStyle.GetColorAndOpacityTint().A});
	return Layer + 7;
}

float USDHudPart::FromOuter(const FSDHudCanvas& Canvas, float X, float Width) const
{
	return Side == 0 ? X : float(Canvas.Size().X) - X - Width;
}
