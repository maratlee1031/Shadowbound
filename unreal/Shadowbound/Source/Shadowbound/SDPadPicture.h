#pragma once

#include "CoreMinimal.h"
#include "SDPadDevices.h"

// The drawing of a pad (data/ui) and where its buttons are on it, in the picture's own pixels
struct FSDPadPicture
{
	const TCHAR* File;
	FVector2D LeftStick;
	FVector2D Face;        // the middle of the four face buttons
	float FaceApart;       // ... and how far each is from there
	FVector2D RightStick;
	FVector2D View;
	FVector2D Menu;
	FVector2D Shoulder = FVector2D(430, 90);   // the left one's name, and the trigger's over it; the right ones are across
	FVector2D Trigger = FVector2D(330, -30);

	static constexpr double kWidth = 1570.0;
	static constexpr double kHeight = 1180.0;

	static const FSDPadPicture& Of(ESDPadKind Kind);
	FVector2D At(ESDPadButton Button) const;
};
