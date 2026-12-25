#pragma once

#include "CoreMinimal.h"
#include "SDPadDevices.h"
#include "SDTitlePage.h"
#include "SDSidesPage.generated.h"

class UBorder;
class UImage;
class UTextBlock;
class UTexture2D;

// Choose Sides, before two play each other: every pad and the keyboard as a picture in the middle; whoever holds one pushes
// left or right with it and it slides over to that side; the first pad is the player whose computer it is, the other one a guest (FSDControls keeps who has what). Then on to the fighters
UCLASS()
class USDSidesPage : public USDTitlePage
{
	GENERATED_BODY()

public:
	virtual FString Heading() const override { return TEXT("Choose Sides"); }
	virtual void OnOpened() override;
	virtual bool OnMenuInput(int32 Player, ESDMenuInput Input) override;
	virtual void Update(float DeltaTime, bool bOpen) override;

protected:
	virtual void BuildLayout(UCanvasPanel* Root) override;

private:
	static constexpr int32 kRows = 6;   // the most devices shown

	void Refresh();
	void PlaceRow(int32 Row, double X, double Y);

	int32 Shown = -1;                // how many devices there were
	float At[kRows] = {};            // where each picture is now: -1 left .. 1 right
	float Lit[kRows] = {};           // just pushed: 1 .. 0
	float Refused = 0.f;             // going on without two players: 1 .. 0

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTexture2D>> PadPictures;   // one for each ESDPadKind
	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> Pictures;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> KeyGlyphs;     // the keyboard's
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> Names;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> ArrowsLeft;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> ArrowsRight;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> SideNames;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> SideLines;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Line;
};
