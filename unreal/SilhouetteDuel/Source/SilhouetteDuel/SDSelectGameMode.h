#pragma once

#include "CoreMinimal.h"
#include "SDGameInstance.h"
#include "SDMenuGameMode.h"
#include "SDSelectGameMode.generated.h"

class ASDShowcaseFighter;
class USDSelectWidget;

// The select screen (map /Game/SD/Maps/Select). Each side moves a cursor over the character tiles; the
// character under it stands at the back of the stage. Choosing (locking) it brings it forward, the
// camera closes in and it plays its taunt. When both sides have chosen, "VS", then the fight.
// Against the computer, player 1 chooses both: first their own fighter, then the opponent.
UCLASS()
class ASDSelectGameMode : public ASDMenuGameMode
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual USDScreenWidget* CreateScreen() override;
	virtual void OnMenuInput(int32 Player, ESDMenuInput Input) override;

private:
	void BuildScene();
	// the side a player's buttons steer right now (-1: none)
	int32 SideOf(int32 Player) const;
	void MoveCursor(int32 Side, int32 Step);
	void Lock(int32 Side);
	void Unlock(int32 Side);
	void ShowHovered(int32 Side);
	void UpdateCamera(float DeltaSeconds);
	void StartFight();

	TArray<FSDCharacterInfo> Roster;
	bool bVersusCpu = true;
	int32 Cursor[2] = {0, 0};
	bool bLocked[2] = {false, false};

	// the close-up on a side that just chose: which side, and how long it lasts
	int32 FocusSide = -1;
	float FocusLeft = 0.f;
	// both have chosen: time until the fight
	bool bVersus = false;
	float VersusLeft = 0.f;

	UPROPERTY(Transient)
	TObjectPtr<ASDShowcaseFighter> Showcase[2];
	UPROPERTY(Transient)
	TObjectPtr<USDSelectWidget> SelectScreen;
};
