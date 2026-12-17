#include "SDStagePicker.h"

#include "Components/TextBlock.h"

namespace
{
	const FLinearColor kWhite(0.95f, 0.95f, 0.95f);
	const FLinearColor kGrey(0.6f, 0.6f, 0.62f);
	const FLinearColor kBand(0.f, 0.f, 0.f, 0.86f);
	constexpr double kBandHeight = 270.0;
}

void USDStagePicker::BuildLayout(UCanvasPanel* Root)
{
	// across the whole screen, over the tiles and the fighters' pictures
	AddBox(Root, kBand, FVector2D(0.5, 0.5), FVector2D::ZeroVector, FVector2D(1920.0, kBandHeight));
	AddText(Root, TEXT("SELECT STAGE"), MenuFont(20, true, 200), kGrey, FVector2D(0.5, 0.5), FVector2D(0.0, -82.0));
	Name = AddText(Root, TEXT(""), MenuFont(56, true, 120), kWhite, FVector2D(0.5, 0.5), FVector2D(0.0, 0.0));
	Count = AddText(Root, TEXT(""), MenuFont(17, true, 120), kGrey, FVector2D(0.5, 0.5), FVector2D(0.0, 74.0));
	ShowChoice(0);
}

void USDStagePicker::ShowChoice(int32 Index)
{
	if (!Names.IsValidIndex(Index))
	{
		return;
	}
	// arrows only when there is another place to go to
	SetText(Name, Names.Num() > 1 ? FString::Printf(TEXT("<   %s   >"), *Names[Index]) : Names[Index]);
	SetText(Count, FString::Printf(TEXT("%d / %d"), Index + 1, Names.Num()));
}
