#pragma once

#include "CoreMinimal.h"
#include "SDScreenWidget.h"
#include "SDTitleWidget.generated.h"

class UBorder;
class UImage;
class UTextBlock;
class UTexture;
class UWidget;

// The main menu, over the fighting scene. Top left: the game's name, a row of tabs (Versus, Practice, Learn;
// LB / RB or left / right switch them) and the chosen tab's items. Bottom left: a row of icons (Controls,
// Quit), a line about what is chosen, and the buttons' hints. Top right: the player's box. Bottom right:
// a card introducing one character at a time. What is chosen is red.
UCLASS()
class USDTitleWidget : public USDScreenWidget
{
	GENERATED_BODY()

public:
	virtual bool OnMenuInput(int32 Player, ESDMenuInput Input) override;
	// the card's picture, in pixels (a portrait render target of this size fits it exactly)
	static constexpr int32 CardPictureWidth = 360;
	static constexpr int32 CardPictureHeight = 130;
	// one more character for the card at the bottom right (the cards take turns)
	void AddCharacterCard(const FString& Name, const FString& Intro, UTexture* Portrait);

protected:
	virtual void BuildLayout(UCanvasPanel* Root) override;
	virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;

private:
	enum class EAction : uint8 { Versus, VersusCpu, Training, HowToPlay, Quit };
	struct FCard
	{
		FString Name;
		FString Intro;
		UTexture* Portrait = nullptr;
	};

	void BuildTabs(UCanvasPanel* Root);
	void BuildIcons(UCanvasPanel* Root);
	void BuildPlayerBox(UCanvasPanel* Root);
	void BuildHints(UCanvasPanel* Root);
	void BuildCard(UCanvasPanel* Root);
	void BuildHelp(UCanvasPanel* Root);
	void ShowTab(int32 Tab);
	void ShowCard(int32 Card);
	void ShowHelp(bool bShow);
	void Refresh();
	void Run(EAction Action);

	int32 Tab = 0;
	int32 Item = 0;
	int32 Icon = 0;
	bool bOnIcons = false;   // the cursor is in the icon row, not the tab's list
	bool bHelp = false;
	float Time = 0.f;
	TArray<FCard> Cards;
	int32 CardShown = -1;
	float CardTime = 0.f;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Heading;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> TabLabels;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> TabLines;     // the line under the chosen tab
	UPROPERTY(Transient)
	TObjectPtr<UWidget> TabRow;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> Items;     // the chosen tab's entries (as many as the longest tab has)
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> IconBacks;    // the rounded square behind each icon (shown on the chosen one)
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> IconGlyphs;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> IconLabels;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> About;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UWidget>> Help;         // the controls page
	UPROPERTY(Transient)
	TArray<TObjectPtr<UWidget>> CardParts;    // the card (hidden while there are no characters)
	UPROPERTY(Transient)
	TObjectPtr<UImage> CardPicture;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CardName;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CardIntro;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> CardDots;
	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> Canvas;
};
