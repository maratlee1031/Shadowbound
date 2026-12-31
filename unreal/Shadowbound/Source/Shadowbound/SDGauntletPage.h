#pragma once

#include "CoreMinimal.h"
#include "SDTitlePage.h"
#include "SDGauntletPage.generated.h"

class UBorder;
class UImage;
class UTextBlock;
class UWidget;

// The title screen's Duels page: how they go, the rivals' powers, and the six fighters to choose from
UCLASS()
class USDGauntletPage : public USDTitlePage
{
	GENERATED_BODY()

public:
	virtual FString Heading() const override { return TEXT("Duels"); }
	virtual void OnOpened() override { Refresh(); }
	virtual bool OnMenuInput(int32 Player, ESDMenuInput Input) override;

protected:
	virtual void BuildLayout(UCanvasPanel* Root) override;

private:
	void Refresh();

	TArray<FString> Ids, Rivals;
	int32 At = 0;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UWidget>> Powers;   // (three of them a rival: a bar, his name and power, what it does)
	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> Faces;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> Edges;   // (red round the chosen one)
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> Names;
};
