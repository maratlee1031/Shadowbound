#pragma once

#include "CoreMinimal.h"
#include "SDTitlePage.h"
#include "SDSettingsPage.generated.h"

class UTextBlock;

// The title screen's Settings page: the rows of FSDSettings, each with its value between two arrows. Up / down choose
// a row, left / right change it, at once
UCLASS()
class USDSettingsPage : public USDTitlePage
{
	GENERATED_BODY()

public:
	virtual FString Heading() const override { return TEXT("Settings"); }
	virtual bool OnMenuInput(int32 Player, ESDMenuInput Input) override;
	virtual void OnOpened() override { Row = 0; Refresh(); }

protected:
	virtual void BuildLayout(UCanvasPanel* Root) override;

private:
	void Refresh();

	int32 Row = 0;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> Names;    // (the last row: back to the defaults)
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> Values;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Help;
};
