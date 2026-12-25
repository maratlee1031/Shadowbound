#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SDScreenWidget.generated.h"

struct FCompositeFont;
class UBorder;
class UCanvasPanel;
class UImage;
class UTextBlock;
class UWidget;

// The buttons a menu understands, the same on a pad and on the keyboard
enum class ESDMenuInput : uint8 { Up, Down, Left, Right, Confirm, Back, PrevTab, NextTab, Count };

// The base of every menu screen (title, select, result, pause). A screen builds its layout in C++
// (BuildLayout) and reacts to the menu buttons of player 0 or 1 (OnMenuInput); the screen's GameMode
// reads the pads and the keyboard and hands the buttons on, so a screen never reads input itself.
// Layout positions are in a 1920 x 1080 frame; UMG scales them to the window.
UCLASS(Abstract)
class USDScreenWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	// a menu button from player 0 or 1; true when the screen used it
	virtual bool OnMenuInput(int32 Player, ESDMenuInput Input) { return false; }
	// builds the layout now, if it is not built yet. A screen is built the first time it is shown; a screen
	// inside another (a title page) is built at once, so the one holding it can use its widgets straight away.
	void BuildNow();

	// {A} confirm, {B} back, {LB} and {RB} the tabs, by their names on what player 0 holds
	static FString WithButtons(const FString& Text);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;
	// a line with such buttons in it: written again whenever the player takes up another device
	UTextBlock* AddHint(UTextBlock* Block, const FString& Text);

	// fills the screen's root panel; called once, before the screen is shown
	virtual void BuildLayout(UCanvasPanel* Root) {}

	// a line of text in the body font. Anchor: the point of the screen it hangs from (0..1 each way); Offset: pixels
	// from there; Align: which point of the text sits on that spot (0.5, 0.5 = its centre)
	UTextBlock* AddText(UCanvasPanel* Parent, const FString& Text, int32 Size, const FLinearColor& Color,
		const FVector2D& Anchor, const FVector2D& Offset, const FVector2D& Align = FVector2D(0.5, 0.5));

	UTextBlock* AddText(UCanvasPanel* Parent, const FString& Text, const FSlateFontInfo& Font, const FLinearColor& Color,
		const FVector2D& Anchor, const FVector2D& Offset, const FVector2D& Align = FVector2D(0.5, 0.5));

	// a picture (a texture or a render target) of `Size` pixels
	UImage* AddImage(UCanvasPanel* Parent, UObject* Picture, const FVector2D& Anchor, const FVector2D& Offset,
		const FVector2D& Size, const FVector2D& Align = FVector2D(0.5, 0.5));

	// a soft dark shade over the right of the screen, from From (pixels from the left: clear) to the right
	// edge, darkening over Fade pixels to MaxAlpha: words on the right stay readable over a busy stage
	// (returns its widgets, to show and hide with a page)
	TArray<UWidget*> AddRightShade(UCanvasPanel* Parent, double From, double Fade, float MaxAlpha);

	// a filled box, optionally with centred text inside it
	UBorder* AddBox(UCanvasPanel* Parent, const FLinearColor& Color, const FVector2D& Anchor, const FVector2D& Offset,
		const FVector2D& Size, const FVector2D& Align = FVector2D(0.5, 0.5));

public:
	// the engine's bold font
	static FSlateFontInfo BodyFont(int32 Size);
	// the menus' font: a thin, narrow sans (Windows' Bahnschrift, condensed), light or semibold, with
	// Spacing between letters (1/1000 of the size); the engine's sans if it is missing
	static FSlateFontInfo MenuFont(int32 Size, bool bBold = false, int32 Spacing = 0);
	// pictograms (a pad, a power button, a person) from Windows' Segoe Fluent Icons; the menu font without it
	static FSlateFontInfo IconFont(int32 Size);
	// a font from %WINDIR%/Fonts (null if it is missing); SubFace picks a face or a variable font's named style
	static TSharedPtr<const FCompositeFont> LoadWindowsFont(const TCHAR* File, int32 SubFace = 0);
	static void OpenQuietly(const TSharedPtr<const FCompositeFont> (&Fonts)[2]);

protected:
	static void SetText(UTextBlock* Block, const FString& Text);
	static void SetTextColor(UTextBlock* Block, const FLinearColor& Color);

	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> RootPanel;

private:
	UPROPERTY(Transient)
	TMap<TObjectPtr<UTextBlock>, FString> HintLines;
	FString HintsFor;   // the buttons they are written with now
};
