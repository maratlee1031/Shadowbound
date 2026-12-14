#pragma once

#include "CoreMinimal.h"
#include "SDTitlePage.h"
#include "SDControlsPage.generated.h"

class UBorder;
class UTextBlock;
class UTexture2D;
class UWidget;

// The title screen's Controls page, in two views shown as tabs under the heading: Controller (the pad's
// picture, what each button does round it) and Keyboard (the keys). Left / right (or LB / RB) switch the
// views; back or confirm goes back to the menu.
UCLASS()
class USDControlsPage : public USDTitlePage
{
	GENERATED_BODY()

public:
	virtual FString Heading() const override { return TEXT("Controls"); }
	virtual bool OnMenuInput(int32 Player, ESDMenuInput Input) override;
	// 0 the controller, 1 the keyboard (other numbers wrap round)
	void ShowView(int32 View);

protected:
	virtual void BuildLayout(UCanvasPanel* Root) override;

private:
	void BuildController(UCanvasPanel* Root);
	void BuildKeyboard(UCanvasPanel* Root);
	// a pad button's picture ("A", "LB", "Up", "View", "LS", "LT+RT"...), its left edge at At; returns its width
	double AddButton(UCanvasPanel* Root, TArray<TObjectPtr<UWidget>>& Into, const FString& Button, const FVector2D& At);

	int32 View = 0;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> ViewLabels;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> ViewLines;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UWidget>> PadParts;     // the controller view
	UPROPERTY(Transient)
	TArray<TObjectPtr<UWidget>> KeyParts;     // the keyboard view
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> PadPicture;
};
