#pragma once

#include "CoreMinimal.h"
#include "SDScreenWidget.h"
#include "SDStagePicker.generated.h"

class UTextBlock;

// The place to fight in, picked on the select screen once both fighters are chosen: a dark band across the
// middle of the screen with "SELECT STAGE", the place's name between arrows and which one of how many it is
// ("<  TEMPLE  >", "1 / 2"). Part of USDSelectWidget; it only shows, ASDSelectGameMode decides.
UCLASS()
class USDStagePicker : public USDScreenWidget
{
	GENERATED_BODY()

public:
	// before it is built: the places' names, in order
	void Init(const TArray<FString>& InNames) { Names = InNames; }
	void ShowChoice(int32 Index);

protected:
	virtual void BuildLayout(UCanvasPanel* Root) override;

private:
	TArray<FString> Names;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Name;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Count;
};
