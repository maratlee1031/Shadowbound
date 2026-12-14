#pragma once

#include "CoreMinimal.h"
#include "SDTitlePage.h"
#include "SDTitleMenuPage.generated.h"

class UBorder;
class UImage;
class UTextBlock;
class UWidget;

// The title screen's main menu. Top left: a row of tabs (Versus, Practice, Learn; LB / RB or left / right
// switch them) and the chosen tab's items. Bottom left: a row of icons (Controls, Quit). Bottom right: a
// card introducing one character at a time (the cards take turns); choosing it opens that character's
// page. What is chosen is red.
UCLASS()
class USDTitleMenuPage : public USDTitlePage
{
	GENERATED_BODY()

public:
	virtual FString Heading() const override { return SDTitleLook::kGameName; }
	virtual bool OnMenuInput(int32 Player, ESDMenuInput Input) override;
	virtual void OnOpened() override { Refresh(); }
	virtual void Update(float DeltaTime, bool bOpen) override;

	// one more character for the card
	void AddCard(const FSDCharacterCard& Card);
	// shows card `Card` on the card (nothing if there is no such card)
	void ShowCard(int32 Card);
	const FSDCharacterCard* GetCard(int32 Card) const { return Cards.IsValidIndex(Card) ? &Cards[Card] : nullptr; }
	int32 NumCards() const { return Cards.Num(); }
	int32 GetCardShown() const { return CardShown; }

protected:
	virtual void BuildLayout(UCanvasPanel* Root) override;

private:
	enum class EAction : uint8 { Versus, VersusCpu, Training, HowToPlay, Quit, Controls };

	void BuildIcons(UCanvasPanel* Root);
	void BuildCard(UCanvasPanel* Root);
	void ShowTab(int32 Tab);
	void Refresh();
	void Run(EAction Action);

	int32 Tab = 0;
	int32 Item = 0;
	int32 Icon = 0;
	bool bOnIcons = false;   // the cursor is in the icon row, not the tab's list
	bool bOnCard = false;    // the cursor is on the character card
	TArray<FSDCharacterCard> Cards;
	int32 CardShown = -1;
	float CardTime = 0.f;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> TabLabels;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> TabLines;     // the line under the chosen tab
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> Items;     // the chosen tab's entries (as many as the longest tab has)
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> IconBacks;    // the rounded square behind each icon (shown on the chosen one)
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> IconGlyphs;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> IconLabels;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UWidget>> CardParts;    // the card (hidden while there are no characters)
	UPROPERTY(Transient)
	TObjectPtr<UBorder> CardFrame;            // red round the card while the cursor is on it
	UPROPERTY(Transient)
	TObjectPtr<UImage> CardPicture;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CardName;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CardIntro;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> CardDots;
};
