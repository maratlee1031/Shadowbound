#pragma once

#include "CoreMinimal.h"
#include "SDBindings.h"
#include "SDTitlePage.h"
#include "SDControlsPage.generated.h"

class UBorder;
class UImage;
class UTextBlock;
class UTexture2D;

// The title screen's Controls page: what every button does, and changing it. A tab for each kind of pad (the same
// buttons, called and drawn as they are on it) and one for the player's keys and one for a guest's. Up / down choose an action, confirm
// waits for the new button or key, left / right (or the shoulder buttons) change the tab.
UCLASS()
class USDControlsPage : public USDTitlePage
{
	GENERATED_BODY()

public:
	virtual FString Heading() const override { return TEXT("Controls"); }
	virtual bool OnMenuInput(int32 Player, ESDMenuInput Input) override;
	virtual void OnOpened() override;
	virtual void Update(float DeltaTime, bool bOpen) override;
	// the tab (other numbers wrap round): Xbox, PlayStation, Switch, the player's keys, a guest's
	void ShowView(int32 View);
	static constexpr int32 kFirstKeys = 3;
	// the tab of what the player holds now
	static int32 Held();

protected:
	virtual void BuildLayout(UCanvasPanel* Root) override;

private:
	bool IsPad() const { return View < kFirstKeys; }
	ESDPadKind Kind() const { return ESDPadKind(View); }
	int32 ActionCount() const { return IsPad() ? kSDPadActions : int32(ESDAction::Count); }
	int32 FaceSize() const;
	void Refresh();
	void StopListening();

	int32 View = 0;
	int32 Row = 0;              // an action, or after the last one "Reset to default"
	bool bListening = false;    // the next button or key is the chosen action's
	uint64 ListenFrom = 0;
	float ListenLeft = 0.f;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> ViewLabels;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> ViewLines;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> Names;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> Caps;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> CapTexts;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Hint;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Fixed;                 // what can't be changed: walking and pausing on a pad
	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> PadImages;         // one for each kind of pad
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTexture2D>> PadTextures;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> MarkBacks;        // the names on the pad's picture, a mark for each button
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> MarkTexts;
};
