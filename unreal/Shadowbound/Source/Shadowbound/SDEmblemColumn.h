#pragma once

#include "CoreMinimal.h"
#include "SDHudPart.h"
#include "SDEmblemColumn.generated.h"

class UTexture2D;

// The select screen's row of tiles: each fighter's face in a thin dark edge
// (data/ui/emblems/<character id>.png, made by tools/make_emblems.py from pictures taken in the game; "random" on a slot without a fighter),
// at the screen's foot. It shines: a band of light crosses the tiles every few seconds, a wave from
// the row's left to its right; a tile under a cursor glows and pulses in that side's colour (both
// sides: purple); a side choosing its tile sets off a flash, a ring of light and sparkles.
UCLASS()
class USDEmblemColumn : public USDHudPart
{
	GENERATED_BODY()

public:
	// the tiles' icons in order (an empty name: a slot without a fighter), how many tiles side by side, a tile's
	// size and the gap between tiles (pixels)
	void Init(const TArray<FString>& IconNames, int32 InColumns, float InTile, float InGap);
	// the space round the tiles, for their glow and the sparkles
	static constexpr float Margin = 90.f;
	// the widget's whole size: the tiles and the margin round them
	FVector2D GetFullSize() const;
	// the tile under each side's cursor (-1: that cursor not shown)
	void ShowCursors(int32 Left, int32 Right);
	// a side has chosen (its tile bursts) or taken its choice back
	void ShowLocked(int32 Side, bool bInLocked);
	virtual void Advance(float DeltaSeconds) override;
	// a fighter's face, for whoever else shows it (nullptr: there is none)
	static UTexture2D* PictureOf(const FString& Name);

protected:
	virtual void Draw(const FSDHudCanvas& Canvas) const override;

private:
	FVector2D CentreOf(int32 Tile) const;
	void DrawTile(const FSDHudCanvas& Canvas, int32 Index) const;
	// the band of light crossing a tile, kept inside it
	void DrawSweep(const FSDHudCanvas& Canvas, int32 Index, float Strength) const;
	void DrawBurst(const FSDHudCanvas& Canvas, int32 Side) const;
	// a picture of data/ui/emblems (none if it is not there)
	FSlateBrush LoadBrush(const FString& Name);
	static bool Has(const FSlateBrush& Brush) { return Brush.GetResourceObject() != nullptr; }

	TArray<FSlateBrush> Icons;   // one per tile
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTexture2D>> Textures;   // (kept loaded for the brushes)
	FSlateBrush Blank;   // a tile's outline, white
	FSlateBrush Glow;
	FSlateBrush Sweep;
	FSlateBrush Sparkle;
	TArray<bool> bEmpty;   // per tile: a slot without a fighter
	int32 Columns = 1;
	float Tile = 116.f;
	float Gap = 12.f;
	int32 Cursor[2] = {-1, -1};
	bool bLocked[2] = {false, false};
	int32 BurstTile[2] = {-1, -1};
	float BurstAge[2] = {-1.f, -1.f};   // seconds since the side chose (below 0: no burst)
	float Time = 0.f;
};
