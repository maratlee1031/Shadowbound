#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SDGameInstance.h"
#include "SDFightMenu.generated.h"

class USDFightSettings;
enum class ESDMenuInput : uint8;
class USDScreenWidget;

// The base of the menus that come up over the fight itself (ASDPauseMenu, ASDResultMenu): it reads the menu buttons
// of both players, hands them to the menu's widget, and opens the screen that is chosen. The widget only shows.
UCLASS(Abstract)
class ASDFightMenu : public AActor
{
	GENERATED_BODY()

public:
	ASDFightMenu();
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	// the choices both menus have: the same two again with the same looks (the select screen's setup is still in
	// the game instance), another two, or out
	void Restart() { Go(ESDScreen::Fight); }
	void CharacterSelect() { Go(ESDScreen::Select); }
	void MainMenu() { Go(ESDScreen::Title); }
	// the Settings page over the fight, in the menu's place until it is left
	void OpenSettings();

protected:
	// player Player's menu buttons pressed this frame, to the widget
	void ReadPlayer(int32 Player);
	void Press(int32 Player, ESDMenuInput Input);
	// another screen is loading (a second press meanwhile does nothing)
	bool IsLeaving() const { return bLeaving; }
	void CloseWidget();
	// how loud the music goes on under this menu (on the Settings page always as loud as it is in the fight)
	virtual float MusicBehind() const { return 1.f; }
	void HearMusic(float Share) const;

	UPROPERTY(Transient)
	TObjectPtr<USDScreenWidget> Widget;
	UPROPERTY(Transient)
	TObjectPtr<USDFightSettings> Settings;

private:
	void Go(ESDScreen Screen);
	void CloseSettings();

	bool bLeaving = false;
};
