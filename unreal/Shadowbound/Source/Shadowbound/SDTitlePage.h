#pragma once

#include "CoreMinimal.h"
#include "SDScreenWidget.h"
#include "SDTitlePage.generated.h"

class ASDTitleGameMode;
class UBorder;
class UTextBlock;
class UTexture;
class USDTitleWidget;
class UWidget;

// The look the title screen and its pages share
namespace SDTitleLook
{
	inline const TCHAR* const kGameName = TEXT("Shadowbound");   // the game's name as it shows
	inline const FLinearColor kWhite(0.95f, 0.95f, 0.95f);
	inline const FLinearColor kGrey(0.58f, 0.58f, 0.6f);
	inline const FLinearColor kRed(0.9f, 0.1f, 0.08f);
	inline const FVector2D kTopLeft(0.0, 0.0);
	inline const FVector2D kLeft(0.0, 0.5);   // text aligned by its left edge
	inline constexpr double kMargin = 90.0;
	inline constexpr double kIndent = 56.0;   // the tabs and the list start a little right of the heading
}

// A playable character as the title screen shows it: on the card at the bottom right of the menu, and on
// its own page
struct FSDCharacterCard
{
	FString Name;
	FString Intro;
	FString Style;     // a few words: how it fights
	FString Story;
	UTexture* Portrait = nullptr;
};

// One page of the title screen: the menu, Controls, How to Play or a character's page. The title screen
// (USDTitleWidget) shows one page at a time over the stage and hands the menu buttons to it; each page
// builds its own widgets, reacts to the buttons in its own way, and goes to another page through the
// title screen.
UCLASS(Abstract)
class USDTitlePage : public USDScreenWidget
{
	GENERATED_BODY()

public:
	// the title screen that shows this page (set once, as the page is made)
	void SetTitleScreen(USDTitleWidget* InTitleScreen) { TitleScreen = InTitleScreen; }
	// the words at the top left while this page is open
	virtual FString Heading() const { return FString(); }
	// true: a fighter stands on the stage behind this page (How to Play, a character's page); opening
	// any other page takes it away
	virtual bool UsesStage() const { return false; }
	// it has just been opened
	virtual void OnOpened() {}
	// every frame, open or not (bOpen: it is the page shown)
	virtual void Update(float DeltaTime, bool bOpen) {}

protected:
	ASDTitleGameMode* Mode() const;
	// a row of tabs under the heading (LB, the names, RB); fills Labels and Lines (the red line under each)
	UWidget* AddTabRow(UCanvasPanel* Root, const TArray<const TCHAR*>& Names, TArray<TObjectPtr<UTextBlock>>& Labels,
		TArray<TObjectPtr<UBorder>>& Lines);
	// tab `Chosen` of a row white with its red line, the others grey
	static void ShowChosenTab(const TArray<TObjectPtr<UTextBlock>>& Labels, const TArray<TObjectPtr<UBorder>>& Lines, int32 Chosen);

	UPROPERTY(Transient)
	TObjectPtr<USDTitleWidget> TitleScreen;
};
