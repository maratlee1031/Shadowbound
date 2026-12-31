#pragma once

#include "CoreMinimal.h"
#include "SDGameInstance.h"
#include "SDMenuGameMode.h"
#include "SDPreload.h"
#include "SDFaceLight.h"
#include "SDSelectGameMode.generated.h"

class ASDShowcaseFighter;
class USDSelectWidget;
class USDOnline;

// The select screen (map /Game/SD/Maps/Select). Each side moves a cursor along the row of
// fighters' portraits; the fighter under it fills its half of a black screen, close up, half of its face in the
// dark. Choosing (locking) it turns it to the other one and its lights flare up in its own colour. When both sides have chosen: how well the computer
// plays (against it only), the place to fight in (FSDPlace::All, when there is more than one), "VS", then the fight.
// Against the computer, player 1 chooses it all: their own fighter, the opponent, its level, the place.
// Online (USDOnline: a room with somebody in it) both choose at once, each seeing what the other one is on: the fighters, then
// both vote for the stage and for the rounds (USDVoteBoard), and when all stands the fight starts on both computers.
// Everybody is loaded and drawn once behind the loading screen (FSDPreload), so whoever the cursor comes to is there at once.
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
	// everything the screen can show, every fighter's
	void WantAll();
	// what is left to choose once both fighters are, in this order, each a strip across the bottom of the screen
	enum class EStep : uint8 { Fighters, Level, Stage, Rounds, Done };   // (Rounds: online only)
	void GoTo(EStep Next);
	// the step after (Way 1) or before (-1) this one that there is something to choose in
	EStep Beside(EStep From, int32 Way) const;
	// this step's choice: how many there are, and the one picked (nullptr: no strip in this step)
	int32 Choices(EStep Of) const;
	int32* Choice(EStep Of);
	void ShowChoice(EStep Of, bool bShow);
	// a button while a strip is up
	void OnStripInput(int32 Player, ESDMenuInput Input);
	// draws every fighter once (behind the loading screen)
	void Rehearse();
	// the camera, and the way each side's character turns
	void UpdateView(float DeltaSeconds);
	void StartFight();

	// ---- online
	void TickOnline(float DeltaSeconds);
	void OnOnlineInput(ESDMenuInput Input);
	void OpenVote(EStep Of);
	FString WhoIs(int32 Side) const;
	UPROPERTY(Transient)
	TObjectPtr<USDOnline> Online;   // nullptr: both sides are chosen on this computer
	int32 VoteAt = 0;               // this player's card
	float LeaveAsked = 0.f;         // s left to press Back again
	bool bGone = false;             // on the way to another screen

	TArray<FSDCharacterInfo> Roster;
	bool bVersusCpu = true;
	bool bCpuFights = true;        // (... and it is a match: in practice the other one is a dummy)
	// that dummy is anybody: only the player's own fighter is chosen
	bool Alone() const { return bVersusCpu && !bCpuFights; }
	void PickDummy();
	int32 Cursor[2] = {0, 0};
	bool bLocked[2] = {false, false};

	// a side that just chose: which side, and how long it lasts
	int32 FocusSide = -1;
	float FocusLeft = 0.f;
	TArray<const FSDPlace*> Places;
	EStep Step = EStep::Fighters;
	int32 StageCursor = 0;         // in Places
	int32 LevelCursor = 1;         // how well the computer plays (FSDMatchSetup::CpuLevel)
	float StepTime = 0.f;          // seconds since this step's strip came up
	// all chosen: time until the fight
	bool bVersus = false;
	float VersusLeft = 0.f;

	// -sdlock=N (testing): side 0 (and with N=2 side 1, the level and the place) chooses by itself after a
	// moment; N=3: both sides, then it stays on the level's choice; N=4: ... on the place's
	int32 AutoLock = 0;
	// -sdhover=a,b (testing): the left cursor on a, then on b two seconds after the screen is up
	int32 HoverNext = -1;
	FSDFaceLight Lights[2];
	float Lit[2] = {0.f, 0.f};      // how far a new fighter has come up out of the dark (0 .. 1)
	float Flare[2] = {0.f, 0.f};    // its lights flaring up as it is chosen, dying away
	FVector Hang[2] = {FVector::ZeroVector, FVector::ZeroVector};   // each head from its actor, followed softly
	bool bPlaced[2] = {false, false};                               // ... and known
	// how far each side's character is turned towards the camera
	float Turn[2] = {0.f, 0.f};
	float Time = 0.f;
	FSDPreload Preload;

	UPROPERTY(Transient)
	TObjectPtr<ASDShowcaseFighter> Showcase[2];
	UPROPERTY(Transient)
	TArray<TObjectPtr<ASDShowcaseFighter>> Rehearsing;
	UPROPERTY(Transient)
	TObjectPtr<USDSelectWidget> SelectScreen;
};
