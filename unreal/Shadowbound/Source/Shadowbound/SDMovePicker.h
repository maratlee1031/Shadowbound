#pragma once

#include "CoreMinimal.h"
#include "SDHudPart.h"
#include "SDMovePicker.generated.h"

// One row of the move picker: the move's name and the heading it comes under ("Specials", "Kombos")
struct FSDPickerItem
{
	FString Title;
	FString Heading;
};

// The move lessons' drop-down list, on the left of the screen. Shut, it shows the chosen move; moving
// through it (Step: the right stick, Page Up / Down, the mouse wheel) opens it, the moves under their
// headings with the chosen one lit, and it shuts itself a moment after the last move. The part paints
// itself over the whole screen and keeps to its own box.
UCLASS()
class USDMovePicker : public USDHudPart
{
	GENERATED_BODY()

public:
	void SetItems(const TArray<FSDPickerItem>& InItems);
	// to the next (+1) or an earlier (-1) move, no further than the last and the first; opens the list
	void Step(int32 Delta);
	// open it, or shut it at once
	void Toggle();
	int32 Chosen() const { return Choice; }
	virtual void Advance(float DeltaSeconds) override;

protected:
	virtual void Draw(const FSDHudCanvas& Canvas) const override;

private:
	// the list as drawn: a heading row before the first move under it, then the moves (-1: a heading)
	struct FRow { int32 Item; FString Text; };
	TArray<FRow> Rows() const;

	TArray<FSDPickerItem> Items;
	int32 Choice = 0;
	bool bOpen = false;
	float Idle = 0.f;     // seconds since the list was last moved
	float Open = 0.f;     // 0..1 how far the list has unfolded
	int32 Top = 0;        // the first row shown (the list scrolls to keep the chosen one in sight)
};
