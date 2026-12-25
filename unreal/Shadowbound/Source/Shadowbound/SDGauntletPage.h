#pragma once

#include "CoreMinimal.h"
#include "SDTitlePage.h"
#include "SDGauntletPage.generated.h"

class UBorder;
class UImage;
class UTextBlock;

// The title screen's Gauntlet page: how a run goes, the powers there are to win, and the six fighters to choose from,
// each with its best run
UCLASS()
class USDGauntletPage : public USDTitlePage
{
	GENERATED_BODY()

public:
	virtual FString Heading() const override { return TEXT("Conquest"); }   // (one of the fighters is called Gauntlet)
	virtual void OnOpened() override { Refresh(); }
	virtual bool OnMenuInput(int32 Player, ESDMenuInput Input) override;

protected:
	virtual void BuildLayout(UCanvasPanel* Root) override;

private:
	void Refresh();

	TArray<FString> Ids;
	int32 At = 0;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> Faces;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> Edges;   // (red round the chosen one)
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> Names;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> Notes;
};
