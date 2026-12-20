#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SDGameInstance.h"
#include "SDFightMenu.generated.h"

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

protected:
	// player Player's menu buttons pressed this frame, to the widget
	void ReadPlayer(int32 Player);
	// another screen is loading (a second press meanwhile does nothing)
	bool IsLeaving() const { return bLeaving; }
	void CloseWidget();

	UPROPERTY(Transient)
	TObjectPtr<USDScreenWidget> Widget;

private:
	void Go(ESDScreen Screen);

	bool bLeaving = false;
};
