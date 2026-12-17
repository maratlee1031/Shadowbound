#pragma once

#include "CoreMinimal.h"
#include "SDGameInstance.h"
#include "SDMenuGameMode.h"
#include "SDSelectGameMode.generated.h"

class ASceneCapture2D;
class ASDShowcaseFighter;
class USDSelectWidget;

// The select screen (map /Game/SD/Maps/Select). Each side moves a cursor up and down the column of
// character tiles; the character under it fills that half of the screen, its face to the camera (each side
// has its own stage and camera, so the two never overlap). Choosing (locking) it turns it to face the other
// side and plays its taunt while its camera pulls back to the waist. When both sides have chosen, the place to
// fight in (the cave's places, FSDCaveStage::FightPlaces; no choice when the cave is not there), "VS", then the fight.
// Against the computer, player 1 chooses both: first their own fighter, then the opponent, then the place.
UCLASS()
class ASDSelectGameMode : public ASDMenuGameMode
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual USDScreenWidget* CreateScreen() override;
	virtual void OnMenuInput(int32 Player, ESDMenuInput Input) override;

private:
	void BuildScene();
	// each playable character's tile shows a live portrait of it
	void BuildPortraits();
	// the side a player's buttons steer right now (-1: none)
	int32 SideOf(int32 Player) const;
	void MoveCursor(int32 Side, int32 Step);
	// the next (Step 1) or the one before (-1) of the hovered character's looks
	void ChangeSkin(int32 Side, int32 Step);
	void Lock(int32 Side);
	void Unlock(int32 Side);
	void ShowHovered(int32 Side);
	// the place to fight in: the choice comes up, moves to the next (Step 1) or the one before (-1), goes
	void OpenStages();
	void MoveStage(int32 Step);
	void CloseStages();
	// a button while the place is being chosen
	void OnStageInput(int32 Player, ESDMenuInput Input);
	// each side's camera and the way its character turns
	void UpdateViews(float DeltaSeconds);
	void StartFight();

	TArray<FSDCharacterInfo> Roster;
	bool bVersusCpu = true;
	int32 Cursor[2] = {0, 0};
	// each side's look of the hovered character (0: its own; back to 0 when the cursor moves), and the one on show
	int32 Skin[2] = {0, 0};
	int32 ShownSkin[2] = {-1, -1};
	bool bLocked[2] = {false, false};

	// a side that just chose and is taunting: which side, and how long it lasts
	int32 FocusSide = -1;
	float FocusLeft = 0.f;
	// both have chosen: the place to fight in, being chosen, and chosen
	bool bStages = false;          // there is a choice (the cave is in the project)
	bool bPickingStage = false;
	bool bStageChosen = false;
	int32 StageCursor = 0;         // in FSDCaveStage::FightPlaces
	float StageTime = 0.f;         // seconds since the choice came up
	// the place chosen: time until the fight
	bool bVersus = false;
	float VersusLeft = 0.f;

	// -sdlock=N (testing): side 0 (and with N=2 side 1, and the place) chooses by itself after a moment
	int32 AutoLock = 0;
	// each side's character's head, followed slowly by its camera (Z < 0: not known yet)
	FVector Head[2] = {FVector(0.0, 0.0, -1.0), FVector(0.0, 0.0, -1.0)};
	// how far each side's character is turned towards the camera
	float Turn[2] = {0.f, 0.f};
	float Time = 0.f;
	// the anti-aliasing settings this screen changed, with their values before, put back when it ends
	TArray<TPair<FString, FString>> SavedSettings;

	UPROPERTY(Transient)
	TObjectPtr<ASDShowcaseFighter> Showcase[2];
	// each side's camera: its picture fills that half of the screen
	UPROPERTY(Transient)
	TObjectPtr<ASceneCapture2D> Views[2];

	UPROPERTY(Transient)
	TObjectPtr<USDSelectWidget> SelectScreen;
};
