#pragma once

#include "CoreMinimal.h"
#include "SDGameInstance.h"
#include "SDScreenWidget.h"
#include "SDSelectWidget.generated.h"

class UBorder;
class UTextBlock;

// What the select screen shows: a row of character tiles at the bottom with each side's cursor,
// each side's name plate, and "VS" once both have chosen. It only shows; ASDSelectGameMode decides.
UCLASS()
class USDSelectWidget : public USDScreenWidget
{
	GENERATED_BODY()

public:
	// before the screen is shown: the tiles, and what the right side is called ("2P" or "CPU")
	void Init(const TArray<FSDCharacterInfo>& InRoster, bool bVersusCpu);

	void ShowCursor(int32 Side, int32 Tile);
	void ShowLocked(int32 Side, bool bLocked);
	void ShowVersus();

protected:
	virtual void BuildLayout(UCanvasPanel* Root) override;
	virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;

private:
	void RefreshTiles();

	TArray<FSDCharacterInfo> Roster;
	bool bCpu = true;
	int32 Cursor[2] = {0, 0};
	bool bLocked[2] = {false, false};
	bool bVersus = false;
	float Time = 0.f;
	float VersusTime = 0.f;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> Frames;    // a tile's outline: the colour of the cursor(s) on it
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> Tiles;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Names[2];
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Tags[2];       // "1P" / "2P" / "CPU"
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Ready[2];
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Versus;
};
