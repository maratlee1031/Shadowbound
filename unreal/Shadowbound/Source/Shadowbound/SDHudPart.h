#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SDHudPart.generated.h"

// how a big styled word is filled
enum class ESDTextFill : uint8
{
	Steel,   // polished steel: white above a sharp line across its middle, grey below brightening to its foot
	Fire,    // MK: deep orange at the top, hot yellow-white across the middle, orange-red at the foot
	Blood,   // bright red at the top darkening to near black at the foot
};

// What a HUD part draws with: boxes and text, in the part's own pixels (its top left is 0, 0).
// It wraps Slate's draw calls so the parts only say what they want drawn and where.
struct FSDHudCanvas
{
	const FGeometry& Geometry;
	FSlateWindowElementList& Out;
	int32 Layer;
	float Opacity;
	FVector2D Shift = FVector2D::ZeroVector;   // added to every position (a part shaking)

	FVector2D Size() const { return Geometry.GetLocalSize(); }
	// a filled rectangle
	void Box(const FVector2D& At, const FVector2D& BoxSize, const FLinearColor& Color, int32 LayerUp = 0) const;
	// a filled circle round `Centre`; LayerUp puts it over circles drawn with a lower one
	void Circle(const FVector2D& Centre, float Diameter, const FLinearColor& Color, int32 LayerUp = 0) const;
	// a wedge pointing right (or left): `Height` tall at its base, `Length` long to its point; At is the
	// top left of the box round it
	void Wedge(const FVector2D& At, float Height, float Length, bool bPointRight, const FLinearColor& Color, int32 LayerUp = 0) const;
	// a diamond round `Centre`, `Width` across and `Height` tall
	void Diamond(const FVector2D& Centre, float Width, float Height, const FLinearColor& Color, int32 LayerUp = 0) const;
	// a picture (a brush on a texture), tinted
	void Image(const FSlateBrush& Brush, const FVector2D& At, const FVector2D& ImageSize, const FLinearColor& Tint, int32 LayerUp = 0) const;
	// a line of text. Align: which point of the text sits on `At` (0, 0 its top left; 0.5, 0.5 its centre)
	void Text(const FString& Line, const FSlateFontInfo& Font, const FVector2D& At, const FLinearColor& Color,
		const FVector2D& Align = FVector2D::ZeroVector) const;
	// the same, with a dark copy a little down and right of it, so it reads over a bright stage
	void ShadowText(const FString& Line, const FSlateFontInfo& Font, const FVector2D& At, const FLinearColor& Color,
		const FVector2D& Align = FVector2D::ZeroVector, float Shadow = 3.f) const;
	// a big word in the HUD's own style: the font made bolder (the HUD font also leaning forward and
	// spaced out a little), with a dark edge round it and filled as `Fill` says
	// Sweep (0..1, or below 0 for none): where a slanted band of light crossing the word is
	// Glow: a soft light round the letters in its colour, as strong as its alpha (0: none); a glowing
	// word has no dark edge or shadow
	void StyledText(const FString& Line, const FSlateFontInfo& Font, const FVector2D& At, float Alpha,
		const FVector2D& Align = FVector2D::ZeroVector, float Sweep = -1.f, ESDTextFill Fill = ESDTextFill::Steel,
		const FLinearColor& Glow = FLinearColor::Transparent) const;
	// the font as StyledText draws it (for measuring a styled word)
	static FSlateFontInfo Styled(const FSlateFontInfo& Font);
	// the size the line takes on screen (squeezed like the drawn text)
	static FVector2D Measure(const FString& Line, const FSlateFontInfo& Font);

	// the font's LetterSpacing, in pixels
	static float SpacingOf(const FSlateFontInfo& Font);
	// how far from the line's left its letter Index starts (as drawn)
	static float LetterAt(const FString& Line, const FSlateFontInfo& Font, int32 Index);

private:
	// a line, its letters spaced as the font says
	void DrawLine(const FString& Line, const FSlateFontInfo& Font, const FVector2D& TopLeft, const FLinearColor& Color, int32 LayerUp) const;
	// a run of text as Slate lays it out (no spacing of its own), squeezed as the font is
	void DrawGlyphs(const FString& Line, const FSlateFontInfo& Font, const FVector2D& TopLeft, const FLinearColor& Color, int32 LayerUp) const;
};

// The base of every piece of the fight HUD (a health bar, a meter, the combo counter, the clock, the
// announcer). A part paints itself (Draw) instead of being built from widgets, and moves its own
// animations on in Advance, which the HUD calls once a frame. Side: 0 for the left fighter, 1 for the
// right; a right-hand part is the left one mirrored.
UCLASS(Abstract)
class USDHudPart : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetSide(int32 InSide) { Side = InSide; }
	virtual void Advance(float DeltaSeconds) {}

	// the HUD's font: Trajan Pro (read from raw_assets/font/trajan/, not in git), drawn squeezed to
	// 72% of its width so it stands tall and narrow. Without it: Windows' Bahnschrift Condensed,
	// not squeezed
	static FSlateFontInfo Font(int32 Size, bool bBold = true);
	// the announcer's big words: Windows' Playbill, a tall narrow slab face like MK's (squeezed a little
	// more); without it, Font
	static FSlateFontInfo BigFont(int32 Size);
	static bool IsBigFont(const FSlateFontInfo& Font);
	// the win plate's fine serif (MK1's "SCORPION WINS"): Trajan Pro at its own width (not squeezed as
	// Font's is), else Windows' Palatino
	static FSlateFontInfo PlateFont(int32 Size);
	// how much the font is drawn squeezed sideways (1: not at all)
	static float SqueezeOf(const FSlateFontInfo& Font);
	// a colour given as on screen (0-255 sRGB, like a colour picker), turned into Slate's linear colour
	static FLinearColor Srgb(uint8 R, uint8 G, uint8 B, float A = 1.f);

protected:
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

	virtual void Draw(const FSDHudCanvas& Canvas) const {}
	// how far the part is shaken off its place this frame (set in Advance)
	FVector2D Jolt = FVector2D::ZeroVector;

	// x of a point `X` pixels in from the part's outer edge (the left edge on the left side, the right edge on the right)
	float FromOuter(const FSDHudCanvas& Canvas, float X, float Width = 0.f) const;

	int32 Side = 0;
};
