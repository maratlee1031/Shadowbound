#include "SDPortrait.h"

#include "Engine/Texture.h"

void USDPortrait::SetPicture(UTexture* Picture)
{
	Texture = Picture;
	Brush = FSlateBrush();
	Brush.SetResourceObject(Picture);
	Brush.ImageSize = FVector2D(160.f, 160.f);
	// drawn as a rounded box rounded by half its height: the picture cut to a circle
	Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
	Brush.OutlineSettings.RoundingType = ESlateBrushRoundingType::HalfHeightRadius;
	Brush.OutlineSettings.Width = 0.f;
}

void USDPortrait::Advance(float DeltaSeconds)
{
	Daze = FMath::FInterpTo(Daze, bDazed ? 1.f : 0.f, DeltaSeconds, 6.f);
}

void USDPortrait::Draw(const FSDHudCanvas& C) const
{
	const float D = FMath::Min(C.Size().X, C.Size().Y);
	const FVector2D Centre(D / 2.f, D / 2.f);
	// the frame like the clock's: a light rim, a dark ring
	C.Circle(Centre, D, Srgb(156, 122, 85, 0.95f), 0);
	C.Circle(Centre, D - 4.f, Srgb(26, 15, 8, 0.95f), 1);
	if (Texture)
	{
		const float In = D - 10.f;
		const FLinearColor Tint = FMath::Lerp(FLinearColor::White, FLinearColor(0.8f, 0.15f, 0.1f), Daze);
		C.Image(Brush, Centre - FVector2D(In / 2.f), FVector2D(In, In), Tint, 2);
	}
}
