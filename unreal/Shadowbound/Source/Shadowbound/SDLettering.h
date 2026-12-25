#pragma once

#include "CoreMinimal.h"
#include "Styling/SlateBrush.h"
#include "UObject/StrongObjectPtr.h"

class UTexture2D;
struct FSDHudCanvas;

// The colours a word is drawn in: its bright edge (and the fine line inside it), its body, the light round it
struct FSDLetterColours
{
	FLinearColor Edge;
	FLinearColor Body;
	FLinearColor Glow;

	static FSDLetterColours Gold();    // FIGHT, the winner
	static FSDLetterColours Blood();   // EXECUTION, the fighters' names
	static FSDLetterColours Pale();    // ROUND: plain, too small for lines
};

// The announcer's own capitals (data/ui/lettering, drawn by tools/make_lettering.py): tall slabs with flared stems, a
// bright edge and a dark body one can see through. Sizes are the height of a capital, in the canvas's pixels.
class FSDLettering
{
public:
	static const FSDLettering& Get();
	// the letters of EXECUTION three times as tall for their width, to fill the screen with
	static const FSDLettering& Tall();
	bool IsThere() const { return Letters.Num() > 0; }
	// every letter of the line is in the set
	bool Has(const FString& Line) const;
	// Gap: the room between two letters, as a share of a capital's height
	float WidthOf(const FString& Line, float Height, float Gap = kGap) const;
	void Draw(const FSDHudCanvas& Canvas, const FString& Line, const FVector2D& Centre, float Height, const FSDLetterColours& Colours,
		float Alpha, float Gap = kGap) const;

	static constexpr float kGap = 0.13f;

private:
	explicit FSDLettering(const TCHAR* Folder);
	enum { Body, Glow, Edge, Sheets };
	struct FLetter { FSlateBrush Brush[Sheets]; float Width = 0.f; };   // its width, as a share of a capital's height

	TMap<TCHAR, FLetter> Letters;
	TStrongObjectPtr<UTexture2D> Pictures[Sheets];
	float Pad = 0.f;   // the empty room round a letter, the same share
	static constexpr float kSpace = 0.36f;
};
