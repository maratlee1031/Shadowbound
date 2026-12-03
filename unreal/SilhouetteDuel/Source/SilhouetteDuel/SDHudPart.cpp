#include "SDHudPart.h"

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

void FSDHudCanvas::Box(const FVector2D& At, const FVector2D& BoxSize, const FLinearColor& Color) const
{
	if (BoxSize.X <= 0.0 || BoxSize.Y <= 0.0)
	{
		return;
	}
	FLinearColor C = Color;
	C.A *= Opacity;
	FSlateDrawElement::MakeBox(Out, Layer, Geometry.ToPaintGeometry(BoxSize, FSlateLayoutTransform(At)),
		FCoreStyle::Get().GetBrush("WhiteBrush"), ESlateDrawEffect::None, C);
}

FVector2D FSDHudCanvas::Measure(const FString& Line, const FSlateFontInfo& Font)
{
	if (!FSlateApplication::IsInitialized())
	{
		return FVector2D::ZeroVector;
	}
	return FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Line, Font);
}

void FSDHudCanvas::Text(const FString& Line, const FSlateFontInfo& Font, const FVector2D& At, const FLinearColor& Color,
	const FVector2D& Align) const
{
	const FVector2D TextSize = Measure(Line, Font);
	FLinearColor C = Color;
	C.A *= Opacity;
	FSlateDrawElement::MakeText(Out, Layer + 1, Geometry.ToPaintGeometry(TextSize, FSlateLayoutTransform(At - TextSize * Align)),
		Line, Font, ESlateDrawEffect::None, C);
}

void FSDHudCanvas::ShadowText(const FString& Line, const FSlateFontInfo& Font, const FVector2D& At, const FLinearColor& Color,
	const FVector2D& Align, float Shadow) const
{
	Text(Line, Font, At + FVector2D(Shadow, Shadow), FLinearColor(0.f, 0.f, 0.f, 0.75f * Color.A), Align);
	Text(Line, Font, At, Color, Align);
}

FSlateFontInfo USDHudPart::Font(int32 Size, bool bBold)
{
	// Bahnschrift is one variable font file: its "SemiLight Condensed" and "SemiBold Condensed" styles are
	// named styles 12 and 14, picked by the sub-face index's upper 16 bits
	static const TSharedPtr<const FCompositeFont> Condensed[2] = {
		LoadFontFile(FPlatformMisc::GetEnvironmentVariable(TEXT("WINDIR")) / TEXT("Fonts/bahnschrift.ttf"), 12 << 16),
		LoadFontFile(FPlatformMisc::GetEnvironmentVariable(TEXT("WINDIR")) / TEXT("Fonts/bahnschrift.ttf"), 14 << 16)};
	return Condensed[bBold] ? FSlateFontInfo(Condensed[bBold], Size) : FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size);
}

FSlateFontInfo USDHudPart::BigFont(int32 Size)
{
	static const TSharedPtr<const FCompositeFont> Display =
		LoadFontFile(FString(UTF8_TO_TCHAR(SD_REPO_DIR)) / TEXT("raw_assets/font/Road_Rage/Road_Rage.otf"), 0);
	return Display ? FSlateFontInfo(Display, Size) : FCoreStyle::GetDefaultFontStyle("Bold", Size);
}

int32 USDHudPart::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const int32 Layer = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	Draw(FSDHudCanvas{AllottedGeometry, OutDrawElements, Layer + 1, InWidgetStyle.GetColorAndOpacityTint().A});
	return Layer + 3;
}

float USDHudPart::FromOuter(const FSDHudCanvas& Canvas, float X, float Width) const
{
	return Side == 0 ? X : float(Canvas.Size().X) - X - Width;
}
