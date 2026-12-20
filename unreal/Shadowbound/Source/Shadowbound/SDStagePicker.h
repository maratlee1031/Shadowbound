#pragma once

#include "CoreMinimal.h"
#include "SDSelectStrip.h"
#include "SDStagePicker.generated.h"

class UTexture2D;

// One place to fight in, as the stage strip shows it: its id (its picture is data/ui/stages/<id>.jpg) and name
struct FSDStageCard
{
	FString Id;
	FString Name;
};

// The place to fight in: a picture of each with its name under it, the chosen one larger, lit and framed in red.
UCLASS()
class USDStagePicker : public USDSelectStrip
{
	GENERATED_BODY()

public:
	// before it is shown: the places, in order (their pictures are read now; one without stays a dark card)
	void Init(const TArray<FSDStageCard>& InCards);

protected:
	virtual int32 Count() const override { return Cards.Num(); }
	virtual FString Title() const override { return TEXT("SELECT STAGE"); }
	virtual void DrawItem(const FSDHudCanvas& Canvas, int32 Index, const FVector2D& Centre, float Near, float Alpha) const override;

private:
	TArray<FSDStageCard> Cards;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTexture2D>> Pictures;   // null for a place without a picture
	TArray<FSlateBrush> Brushes;
};
