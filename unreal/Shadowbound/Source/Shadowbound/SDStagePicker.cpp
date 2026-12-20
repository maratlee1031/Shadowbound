#include "SDStagePicker.h"

#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "Misc/Paths.h"
#include "SDFiles.h"
#include "SDScreenWidget.h"

namespace
{
	const FLinearColor kEmpty(0.07f, 0.07f, 0.075f);
	constexpr float kCardWidth = 330.f;    // a card (16:9), the chosen one kChosenScale times as large
	constexpr float kChosenScale = 1.25f;
	constexpr float kFrame = 4.f;          // the chosen card's red frame
	constexpr float kDim = 0.45f;          // how lit a card away from the middle is
}

void USDStagePicker::Init(const TArray<FSDStageCard>& InCards)
{
	Cards = InCards;
	Pictures.Reset();
	Brushes.Reset();
	for (const FSDStageCard& Card : Cards)
	{
		const FString File = FSDFiles::At(TEXT("ui/stages") / (Card.Id + TEXT(".jpg")));
		UTexture2D* Picture = FPaths::FileExists(File) ? FImageUtils::ImportFileAsTexture2D(File) : nullptr;
		Pictures.Add(Picture);
		FSlateBrush& Brush = Brushes.AddDefaulted_GetRef();
		if (Picture)
		{
			Brush.SetResourceObject(Picture);
			Brush.ImageSize = FVector2D(Picture->GetSizeX(), Picture->GetSizeY());
			Brush.DrawAs = ESlateBrushDrawType::Image;
		}
	}
}

void USDStagePicker::DrawItem(const FSDHudCanvas& Canvas, int32 Index, const FVector2D& Centre, float Near, float Alpha) const
{
	const float CardW = kCardWidth * FMath::Lerp(1.f, kChosenScale, Near);
	const FVector2D Card(CardW, CardW * 9.f / 16.f);
	const FVector2D Corner = Centre - Card / 2.f;
	if (Near > 0.01f)
	{
		Canvas.Box(Corner - FVector2D(kFrame), Card + FVector2D(2.f * kFrame), Red.CopyWithNewOpacity(Near * Alpha * Pulse()));
	}
	const float Lit = FMath::Lerp(kDim, 1.f, Near);
	if (Pictures[Index])
	{
		Canvas.Image(Brushes[Index], Corner, Card, FLinearColor(Lit, Lit, Lit, Alpha), 1);
	}
	else
	{
		Canvas.Box(Corner, Card, kEmpty.CopyWithNewOpacity(Alpha), 1);
	}
	const FLinearColor NameColour = FMath::Lerp(Grey * kDim * 1.5f, White, Near).CopyWithNewOpacity(Alpha);
	Canvas.Text(Cards[Index].Name, USDScreenWidget::MenuFont(FMath::RoundToInt(FMath::Lerp(20.f, 26.f, Near)), true, 120),
		FVector2D(Centre.X, Centre.Y + Card.Y / 2.f + 10.f), NameColour, FVector2D(0.5, 0.0));
}
