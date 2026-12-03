#pragma once

#include "CoreMinimal.h"
#include "SDScreenWidget.h"
#include "SDTitleWidget.generated.h"

class UTextBlock;

// The title screen: the game's name fades in, "PRESS ANY BUTTON" blinks; any button opens the menu
// (versus the computer, versus a second player, quit).
UCLASS()
class USDTitleWidget : public USDScreenWidget
{
	GENERATED_BODY()

public:
	virtual bool OnMenuInput(int32 Player, ESDMenuInput Input) override;

protected:
	virtual void BuildLayout(UCanvasPanel* Root) override;
	virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;

private:
	enum class EItem : uint8 { VersusCpu, VersusPlayer, Quit, Count };
	static const TCHAR* LabelOf(EItem Item);
	void ShowMenu(bool bShow);
	void Choose(EItem Item);

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Title;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Prompt;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> Items;

	float Time = 0.f;
	bool bMenuOpen = false;
	int32 Selected = 0;
};
