#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SDGameInstance.h"
#include "SDPauseMenu.generated.h"

class APlayerController;
class USDPauseWidget;

// The fight's pause menu. Start on a pad (or Esc on the keyboard) stops the whole fight world: the fighters,
// the camera, the round clock and the round's words all stand still, and the menu comes up over them.
// This actor goes on ticking while the world is paused (nothing else in the fight does), reads the menu
// buttons of both players and hands them to the menu widget; the widget only shows, this actor does what
// is chosen. The fight GameMode spawns one (not in the scripted or preview runs).
UCLASS()
class ASDPauseMenu : public AActor
{
	GENERATED_BODY()

public:
	ASDPauseMenu();
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	bool IsOpen() const { return State == EState::Open; }

	// what the menu's choices do
	void Resume();
	void Restart();
	void CharacterSelect();
	void MainMenu();

private:
	enum class EState : uint8
	{
		Closed,     // the fight runs
		Open,       // the world is paused, the menu is up
		Resuming,   // the menu is gone; the world waits for the buttons to be let go (or they would reach the fight)
		Leaving,    // another screen is loading
	};

	void Open(int32 Player);
	// player Player's menu buttons pressed this frame, to the widget
	void ReadPlayer(int32 Player);
	// a button that opens, confirms or closes the menu is still held by anyone
	bool AnyMenuButtonHeld() const;
	void Go(ESDScreen Screen);

	EState State = EState::Closed;

	UPROPERTY(Transient)
	TObjectPtr<USDPauseWidget> Widget;
};
