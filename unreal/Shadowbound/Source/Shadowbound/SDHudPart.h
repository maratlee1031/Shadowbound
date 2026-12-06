#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SDHudPart.generated.h"

// What a HUD part draws with: boxes and text, in the part's own pixels (its top left is 0, 0).
// It wraps Slate's draw calls so the parts only say what they want drawn and where.
struct FSDHudCanvas
{
	const FGeometry& Geometry;
	FSlateWindowElementList& Out;
	int32 Layer;
	float Opacity;

	FVector2D Size() const { return Geometry.GetLocalSize(); }
	// a filled rectangle
	void Box(const FVector2D& At, const FVector2D& BoxSize, const FLinearColor& Color, int32 LayerUp = 0) const;
	// a filled circle round `Centre`; LayerUp puts it over circles drawn with a lower one
	void Circle(const FVector2D& Centre, float Diameter, const FLinearColor& Color, int32 LayerUp = 0) const;
	// a line of text. Align: which point of the text sits on `At` (0, 0 its top left; 0.5, 0.5 its centre)
	void Text(const FString& Line, const FSlateFontInfo& Font, const FVector2D& At, const FLinearColor& Color,
		const FVector2D& Align = FVector2D::ZeroVector) const;
	// the same, with a dark copy a little down and right of it, so it reads over a bright stage
	void ShadowText(const FString& Line, const FSlateFontInfo& Font, const FVector2D& At, const FLinearColor& Color,
		const FVector2D& Align = FVector2D::ZeroVector, float Shadow = 3.f) const;
	// a big word in the HUD's own style: the font made bolder, leaning forward and spaced out a little,
	// with a dark edge round it and a polished-steel fill (white above a sharp line across its middle,
	// grey below it brightening again to its foot)
	void StyledText(const FString& Line, const FSlateFontInfo& Font, const FVector2D& At, float Alpha,
		const FVector2D& Align = FVector2D::ZeroVector) const;
	// the font as StyledText draws it (for measuring a styled word)
	static FSlateFontInfo Styled(const FSlateFontInfo& Font);
	// the size the line takes on screen (squeezed like the drawn text)
	static FVector2D Measure(const FString& Line, const FSlateFontInfo& Font);

private:
	void DrawLine(const FString& Line, const FSlateFontInfo& Font, const FVector2D& TopLeft, const FLinearColor& Color, int32 LayerUp) const;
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
	// TextSqueeze of its width so it stands tall and narrow. Without it: Windows' Bahnschrift Condensed,
	// not squeezed
	static FSlateFontInfo Font(int32 Size, bool bBold = true);
	static float TextSqueeze();
	// a colour given as on screen (0-255 sRGB, like a colour picker), turned into Slate's linear colour
	static FLinearColor Srgb(uint8 R, uint8 G, uint8 B, float A = 1.f);

protected:
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

	virtual void Draw(const FSDHudCanvas& Canvas) const {}

	// x of a point `X` pixels in from the part's outer edge (the left edge on the left side, the right edge on the right)
	float FromOuter(const FSDHudCanvas& Canvas, float X, float Width = 0.f) const;

	int32 Side = 0;
};
