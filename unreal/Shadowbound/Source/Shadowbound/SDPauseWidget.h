#pragma once

#include "CoreMinimal.h"
#include "SDScreenWidget.h"
#include "SDPauseWidget.generated.h"

class ASDPauseMenu;
class UBorder;
class UTextBlock;

// What the pause menu shows over the stopped fight: a dark veil, PAUSED, who paused, and the choices
// (resume, settings, restart the match, character select, main menu). A choice that leaves the fight asks once more
// ("PRESS A AGAIN") so a slip of the thumb doesn't throw the match away. It only shows; ASDPauseMenu does
// what is chosen.
UCLASS()
class USDPauseWidget : public USDScreenWidget
{
	GENERATED_BODY()

public:
	// before the menu is shown: who opened it ("GUEST") and the actor that does what is chosen
	void Init(ASDPauseMenu* InMenu, const FString& InWho);
	virtual bool OnMenuInput(int32 Player, ESDMenuInput Input) override;

protected:
	virtual void BuildLayout(UCanvasPanel* Root) override;
	virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;

private:
	void Refresh();
	void Choose();

	TWeakObjectPtr<ASDPauseMenu> Menu;
	FString Who;
	TArray<int32> There;   // which of the choices there are in this fight
	int32 Choice = 0;
	int32 Armed = -1;   // a leaving choice waiting for its second press (-1: none)
	float Time = 0.f;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> Choices;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> ChoiceBars;   // a short red bar left of the chosen one
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Ask;               // "PRESS A AGAIN TO LEAVE THE MATCH"
};
