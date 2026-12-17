#pragma once

#include "CoreMinimal.h"
#include "SDGameInstance.h"
#include "SDScreenWidget.h"
#include "SDSelectWidget.generated.h"

class UBorder;
class UImage;
class UTexture;
class UTextBlock;
class USDStagePicker;

// What the select screen shows: a column of square portraits down the middle with each side's cursor on it,
// and at the bottom the two names, "FRANK  VS  BLADE". Behind it all, the two halves of the screen: each
// side's character, as its own camera sees it. Once both are chosen, the place to fight in over it all
// (USDStagePicker). It only shows; ASDSelectGameMode decides.
UCLASS()
class USDSelectWidget : public USDScreenWidget
{
	GENERATED_BODY()

public:
	// before the screen is shown: the tiles, and whether the right side is the computer
	void Init(const TArray<FSDCharacterInfo>& InRoster, bool bVersusCpu);
	// what each side's camera sees (render targets the GameMode keeps filling): the left and right halves of the screen
	void SetHalves(UTexture* Left, UTexture* Right);
	// a live picture of the character on a tile (a render target the GameMode keeps filling)
	void SetPortrait(int32 Tile, UTexture* Picture);

	void ShowCursor(int32 Side, int32 Tile);
	// which look of the hovered character a side is on (FSDCharacterInfo::WithSkin)
	void ShowSkin(int32 Side, int32 Skin);
	// how many tiles stand side by side (up / down moves the cursor this many tiles)
	int32 GetColumns() const;
	void ShowLocked(int32 Side, bool bLocked);
	void ShowVersus();
	// before the screen is shown: the places to fight in (none: no choice to make)
	void SetStages(const TArray<FString>& Names) { StageNames = Names; }
	// the place picked so far, over the screen; -1: the choice goes away
	void ShowStage(int32 Index);

protected:
	virtual void BuildLayout(UCanvasPanel* Root) override;
	virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;

private:
	void Refresh();

	TArray<FSDCharacterInfo> Roster;
	bool bCpu = true;
	int32 Cursor[2] = {0, 0};
	int32 Skin[2] = {0, 0};
	bool bLocked[2] = {false, false};
	bool bVersus = false;
	float Time = 0.f;
	float VersusTime = 0.f;

	// the tiles: as many as the roster, at least five (the rest are empty slots)
	UPROPERTY(Transient)
	TObjectPtr<UImage> Halves[2];
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> Frames;     // the outline: the colour of the cursor(s) on the tile
	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> Portraits;   // null for a slot without a playable character
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Names[2];
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SkinNames[2];   // "< CRYPT GODDESS  2/3 >" above each name
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Versus;
	TArray<FString> StageNames;
	UPROPERTY(Transient)
	TObjectPtr<USDStagePicker> StagePicker;
};
