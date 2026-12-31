#pragma once

#include "CoreMinimal.h"
#include "SDTitlePage.h"
#include "SDTitleMenuPage.generated.h"

class UBorder;
class UImage;
class UTextBlock;
class UWidget;

// The title screen's main menu. Top left: a row of tabs (Duels, Versus, Learn; LB / RB or left / right
// switch them) and the chosen tab's items. Bottom left: a row of icons (Controllers, Controls, Settings, Quit).
// Bottom right: the nearest trophy and the place on the leaderboard (USDNextTrophyCard).
// Top right: the player's card, the way to the profile (USDTitleWidget draws it). What is chosen is red.
UCLASS()
class USDTitleMenuPage : public USDTitlePage
{
	GENERATED_BODY()

public:
	virtual FString Heading() const override { return SDTitleLook::kGameName; }
	virtual bool OnMenuInput(int32 Player, ESDMenuInput Input) override;
	virtual void OnOpened() override;
	virtual void Update(float DeltaTime, bool bOpen) override;

protected:
	virtual void BuildLayout(UCanvasPanel* Root) override;

private:
	enum class EAction : uint8 { Versus, VersusCpu, HowToPlay, ComboTrainer, Quit, Controls, Settings, Gauntlet, Online, Pads, Profile, Story };

	void BuildIcons(UCanvasPanel* Root);
	void ShowTab(int32 Tab);
	void Refresh();
	void Run(EAction Action);

	int32 Tab = 0;
	int32 Item = 0;
	int32 Icon = 0;
	bool bOnIcons = false;   // the cursor is in the icon row, not the tab's list
	bool bOnCard = false;    // ... or on the player's card at the top right (up from the list's first entry)

	UPROPERTY(Transient)
	TObjectPtr<class USDNextTrophyCard> Corner;   // bottom right
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> TabLabels;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> TabLines;     // the line under the chosen tab
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> Items;     // the chosen tab's entries (as many as the longest tab has)
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> IconBacks;    // the rounded square behind each icon (shown on the chosen one)
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> IconGlyphs;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> IconLabels;
};
