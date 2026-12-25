#pragma once

#include "CoreMinimal.h"
#include "SDFightMenu.h"
#include "SDPauseMenu.generated.h"

// The fight's pause menu. Start on a pad (or Esc on the keyboard) stops the whole fight world: the fighters,
// the camera, the round clock and the round's words all stand still, and the menu comes up over them.
// This actor goes on ticking while the world is paused (nothing else in the fight does). The fight GameMode spawns one (not in the scripted or preview runs).
UCLASS()
class ASDPauseMenu : public ASDFightMenu
{
	GENERATED_BODY()

public:
	virtual void Tick(float DeltaSeconds) override;

	bool IsOpen() const { return State == EState::Open; }

	// back to the fight (the other choices: ASDFightMenu)
	void Resume();

protected:
	virtual float MusicBehind() const override { return 0.45f; }

private:
	enum class EState : uint8
	{
		Closed,     // the fight runs
		Open,       // the world is paused, the menu is up
		Resuming,   // the menu is gone; the world waits for the buttons to be let go (or they would reach the fight)
	};

	void Open(int32 Player);
	// a button that opens, confirms or closes the menu is still held by anyone
	bool AnyMenuButtonHeld() const;

	EState State = EState::Closed;
	// testing: -sdpausepress=down,ok,... pauses by itself after -sdpauseat= frames (600), presses one every 40, takes a picture
	// (m%02d.png) of each and closes the game
	void PressForTest();
	int32 TestFrames = 0;
};
