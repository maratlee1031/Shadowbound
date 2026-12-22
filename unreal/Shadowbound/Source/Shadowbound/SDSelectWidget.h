#pragma once

#include "CoreMinimal.h"
#include "SDGameInstance.h"
#include "SDLevelPicker.h"
#include "SDScreenWidget.h"
#include "SDStagePicker.h"
#include "SDSelectWidget.generated.h"

class UImage;
class UTexture;
class UTextBlock;
class USDEmblemColumn;

// What the select screen shows: a column of square portraits down the middle with each side's cursor on it,
// and at the bottom the two names, "FRANK  VS  BLADE". Behind it all, the two halves of the screen: each
// side's character, as its own camera sees it. Once both are chosen, against the computer how well it plays
// (USDLevelPicker), then the place to fight in (USDStagePicker), each a strip across the bottom over it all. It only shows; ASDSelectGameMode decides.
UCLASS()
class USDSelectWidget : public USDScreenWidget
{
	GENERATED_BODY()

public:
	// before the screen is shown: the tiles, and whether the right side is the computer
	void Init(const TArray<FSDCharacterInfo>& InRoster, bool bVersusCpu);
	// what each side's camera sees (render targets the GameMode keeps filling): the left and right halves of the screen
	void SetHalves(UTexture* Left, UTexture* Right);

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
	int32 Cursor[2] = {0, 0};
	bool bLocked[2] = {false, false};
	bool bVersus = false;
	float Time = 0.f;
	float VersusTime = 0.f;

	UPROPERTY(Transient)
	TObjectPtr<UImage> Halves[2];
	// the tiles, each with its fighter's weapon emblem: as many as the roster, at least five (the rest are empty slots)
	UPROPERTY(Transient)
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
