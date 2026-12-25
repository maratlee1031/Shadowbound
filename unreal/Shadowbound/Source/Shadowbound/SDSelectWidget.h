#pragma once

#include "CoreMinimal.h"
#include "SDGameInstance.h"
#include "SDLevelPicker.h"
#include "SDScreenWidget.h"
#include "SDStagePicker.h"
#include "SDSelectWidget.generated.h"

class UTextBlock;
class USDEmblemColumn;

// What the select screen shows: a row of square portraits along the foot with each side's cursor on it, over it the two
// names, "SHURA  VS  VAJRA" (the two themselves stand in the world behind). Once both are chosen, against the computer how well it plays
// (USDLevelPicker), then the place to fight in (USDStagePicker), each a strip across the bottom over it all. It only shows; ASDSelectGameMode decides.
UCLASS()
class USDSelectWidget : public USDScreenWidget
{
	GENERATED_BODY()

public:
	// before the screen is shown: the tiles, whether the right side is the computer, and whether only the left one is chosen
	void Init(const TArray<FSDCharacterInfo>& InRoster, bool bVersusCpu, bool bInAlone);

	void ShowCursor(int32 Side, int32 Tile);
	// how many tiles stand side by side (up / down moves the cursor this many tiles)
	int32 GetColumns() const;
	void ShowLocked(int32 Side, bool bLocked);
	void ShowVersus();
	// before the screen is shown: the places to fight in
	void SetStages(const TArray<FSDStageCard>& Cards) { StageCards = Cards; }
	// the place, or the computer's level, picked so far, over the screen; -1: the choice goes away
	void ShowStage(int32 Index) { ShowStrip(StagePicker, Index); }
	void ShowLevel(int32 Index) { ShowStrip(LevelPicker, Index); }

protected:
	virtual void BuildLayout(UCanvasPanel* Root) override;
	virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;

private:
	void Refresh();
	// a strip over everything, hidden until it is wanted
	void AddStrip(UCanvasPanel* Root, USDSelectStrip* Strip);
	void ShowStrip(USDSelectStrip* Strip, int32 Index);

	TArray<FSDCharacterInfo> Roster;
	bool bCpu = true;
	bool bAlone = false;   // (nobody to choose for the other side: its name and "VS" are left out)
	int32 Cursor[2] = {0, 0};
	bool bLocked[2] = {false, false};
	bool bVersus = false;
	float Time = 0.f;
	float VersusTime = 0.f;

	UPROPERTY(Transient)
	// the tiles, each with its fighter's portrait
	TObjectPtr<USDEmblemColumn> Emblems;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Names[2];
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Versus;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Holding[2];   // what each player plays with (two players only)
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Hints;   // the buttons, along the bottom
	TArray<FSDStageCard> StageCards;
	UPROPERTY(Transient)
	TObjectPtr<USDStagePicker> StagePicker;
	UPROPERTY(Transient)
	TObjectPtr<USDLevelPicker> LevelPicker;
};
