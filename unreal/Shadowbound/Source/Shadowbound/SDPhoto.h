#pragma once

#include "CoreMinimal.h"

class UTexture2D;

// A photograph of the player's own, for the profile: asked for with Windows' own window, read by Windows' own decoders
// (whatever it can open: JPEG, PNG, a phone's HEIC when its codec is there), cut square and kept small.
class FSDPhoto
{
public:
	// asks for a file; empty: none was chosen. The game stands still while the window is open. (Testing: -sdphoto=file)
	static FString Ask();

	// reads it, the right way up and no side longer than kLongest. False: it is no picture
	bool Read(const FString& File);
	FIntPoint Size() const { return Extent; }
	UTexture2D* MakeTexture() const { return Texture(Pixels, Extent); }
	// a square of it, `Side` wide (its own pixels) round Middle, as kSquare x kSquare pixels
	TArray<FColor> Cut(const FVector2D& Middle, double Side) const;

	static UTexture2D* Texture(const TArray<FColor>& From, const FIntPoint& Size);

	static constexpr int32 kLongest = 1600;
	static constexpr int32 kSquare = 320;

private:
	TArray<FColor> Pixels;
	FIntPoint Extent = FIntPoint::ZeroValue;
};
