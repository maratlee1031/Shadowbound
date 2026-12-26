#pragma once

#include "CoreMinimal.h"
#include "SDScreenWidget.h"
#include "SDTitleWidget.generated.h"

class UBorder;
class UTextBlock;
class UTexture;
class USDAskPage;
class USDControlsPage;
class USDSettingsPage;
class USDNamePage;
class USDProfilePage;
class USDPicturePage;
class UImage;
class USDPadsPage;
class USDSidesPage;
class USDStoryPage;
class USDGauntletPage;
class USDOnlinePage;
class USDTitleMenuPage;
class USDTitlePage;

// The title screen. When the game starts, first only the game's name and PRESS ANY BUTTON under it, over the
// drifting stage; any key or button brings in the menu. From then on it shows one page at a time over the
// stage, each a class of its own: the menu (USDTitleMenuPage), Controls, Settings and the questions (USDAskPage).
// The page shown gets the menu buttons and goes to the
// others through this screen. Always there: the page's heading at the top left, the player's card at the
// top right (picture and name), the buttons' hints at the bottom left. Behind every page but the menu the stage is blurred.
UCLASS()
class USDTitleWidget : public USDScreenWidget
{
	GENERATED_BODY()

public:
	virtual bool OnMenuInput(int32 Player, ESDMenuInput Input) override;
	// the pages
	void ShowMenu();
	// the Controls page, on that tab of it
	void OpenControls(int32 View);
	void OpenSettings();
	// the player's picture, name and record; where the name is written, where the picture is chosen
	void OpenProfile();
	// from it: what they have won, and where they stand among everyone who has the game
	void OpenTrophies();
	void OpenBoard();
	void OpenFriends();
	void OpenName();
	void OpenFriendCode();   // (where a friend's code is typed)
	void OpenPicture();
	// the card at the top right, which opens the profile: the menu's cursor is on it
	void ChooseCard(bool bChosen);
	// two play: who holds what, then on to the fighters
	void OpenPads();
	void OpenSides();
	// playing alone
	void OpenGauntlet();
	void OpenStory();   // (out of the menu: for -sdpage=story only)
	// against someone on another computer
	void OpenOnline();
	// before the game is left
	void AskToQuit();
	// the first start: the basics first, or straight to the menu?
	void OfferTutorial();
	// testing (-sdpage=): "controls", "controls1" .., "controlskeys", "settings", "sides", "quit", "tutorial"
	void OpenPageForTest(const FString& Page);

	// the start: only the name and PRESS ANY BUTTON, until LeavePressScreen
	void ShowPressScreen();
	// its words fade at once; the menu comes in `MenuDelay` seconds later (once the camera has come to it)
	void LeavePressScreen(float MenuDelay = 0.f);
	// black over everything, 0..1 (the cut from the press screen to the menu)
	void SetBlackout(float Alpha);
	bool IsOnPressScreen() const { return bPress; }
	// long enough on it that a key still held from before does not skip it
	bool IsPressReady() const { return bPress && PressTime > 0.6f; }

protected:
	virtual void BuildLayout(UCanvasPanel* Root) override;
	virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;

private:
	// a page of type T, over the whole of Layer
	template <class T>
	T* AddPage(UCanvasPanel* Layer);
	// shows Page alone and gives it the menu buttons from now on
	void OpenPage(USDTitlePage* Page);
	void BuildCard(UCanvasPanel* Root);
	void RefreshCard();
	void BuildHints(UCanvasPanel* Root);

	float Time = 0.f;
	bool bPress = false;     // on the press screen
	float PressTime = 0.f;
	float MenuShown = 1.f;   // 0..1: the menu fading in over the press screen as it goes
	float PressGone = 1.f;   // 0..1: the press screen's words fading out once it is left
	float MenuWait = 0.f;    // seconds until the menu starts to come in

	// everything of the menu, and the press screen over it
	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> MenuLayer;
	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> PressLayer;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PressPrompt;
	UPROPERTY(Transient)
	TObjectPtr<UBorder> Blackout;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Heading;
	UPROPERTY(Transient)
	TObjectPtr<UBorder> CardBar;
	UPROPERTY(Transient)
	TObjectPtr<UBorder> CardLineRed;
	UPROPERTY(Transient)
	TObjectPtr<UBorder> CardEdge;
	UPROPERTY(Transient)
	TObjectPtr<UImage> CardFace;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CardName;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CardLine;
	UPROPERTY(Transient)
	TObjectPtr<UWidget> TabHint;   // LB RB Tabs, on the pages that have some
	UPROPERTY(Transient)
	TArray<TObjectPtr<USDTitlePage>> Pages;
	UPROPERTY(Transient)
	TObjectPtr<USDTitlePage> Current;   // the page shown
	UPROPERTY(Transient)
	TObjectPtr<USDTitleMenuPage> MenuPage;
	UPROPERTY(Transient)
	TObjectPtr<USDControlsPage> ControlsPage;
	UPROPERTY(Transient)
	TObjectPtr<USDSettingsPage> SettingsPage;
	UPROPERTY(Transient)
	TObjectPtr<USDPadsPage> PadsPage;
	UPROPERTY(Transient)
	TObjectPtr<USDNamePage> NamePage;
	UPROPERTY(Transient)
	TObjectPtr<USDProfilePage> ProfilePage;
	UPROPERTY(Transient)
	TObjectPtr<class USDTrophyPage> TrophyPage;
	UPROPERTY(Transient)
	TObjectPtr<class USDBoardPage> BoardPage;
	UPROPERTY(Transient)
	TObjectPtr<class USDFriendsPage> FriendsPage;
	UPROPERTY(Transient)
	TObjectPtr<USDPicturePage> PicturePage;
	UPROPERTY(Transient)
	TObjectPtr<USDSidesPage> SidesPage;
	UPROPERTY(Transient)
	TObjectPtr<USDStoryPage> StoryPage;
	UPROPERTY(Transient)
	TObjectPtr<USDGauntletPage> GauntletPage;
	UPROPERTY(Transient)
	TObjectPtr<USDOnlinePage> OnlinePage;
	UPROPERTY(Transient)
	TObjectPtr<USDAskPage> AskPage;
};
