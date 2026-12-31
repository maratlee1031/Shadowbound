#pragma once

#include "CoreMinimal.h"
#include "SDCoreIncludes.h"

struct FSDMatchResult;

// The contract between the fight and everything around it. The fight GameMode is the host; the HUD,
// the round manager, the announcer and the pause menu only talk to it through these two interfaces,
// so each side can be written (and changed) without touching the other's files.
//
//   ASDFightGameMode  implements  ISDFightHost       asked: the status now, start a round, pause, end the match
//   HUD, rounds, ...  implement   ISDFightObserver   told: a round started, something happened in the fight
//
// The Observer pattern: the fight doesn't know who watches it. A watcher signs up with
// ISDFightHost::AddFightObserver and is told about every event from then on.
// These are plain C++ interfaces (no UObject reflection), so any class can implement them,
// a UUserWidget or an actor alike.

// One of a fighter's powers (the gauntlet)
struct FSDPowerStatus
{
	FString Name;              // "THUNDER II"
	float Ready = 1.f;         // how near it is to its next use (0 .. 1) ...
	bool bWaits = false;       // ... if it has to wait for that at all
};

// One fighter, as the HUD needs it
struct FSDFighterStatus
{
	FString Id;                // character id in data/kombat.json ("murdock")
	FString Name;              // the name to show (may be Chinese: needs a font with Chinese glyphs)
	FString Player;            // what the one who plays it is called ("": nobody, or no name)
	int32 Health = 0;
	int32 MaxHealth = 1;
	int32 Meter = 0;           // 0 .. MeterBars * MeterPerBar
	int32 MeterBars = 2;       // 0: it has no meter (a shadow)
	int32 MeterPerBar = 100;
	bool bDazed = false;       // at no health, waiting for its EXECUTION
	int32 Combo = 0;           // hits of this fighter's current combo (0 when not comboing)
	int32 ComboDamage = 0;     // damage that combo has done, in health points
	TArray<FSDPowerStatus> Powers;

	float HealthFraction() const { return FMath::Clamp(float(Health) / float(FMath::Max(1, MaxHealth)), 0.f, 1.f); }
	float MeterFraction() const { return FMath::Clamp(float(Meter) / float(FMath::Max(1, MeterBars * MeterPerBar)), 0.f, 1.f); }
};

// A duel's rule, as it stands (sd::fight::Trial)
struct FSDTrialStatus
{
	FString Says;             // under the rival's bar ("": nothing, or no rule at all)
	FString Helps;            // what to do about it ("[RT]  HOLD BLOCK")
	int32 Mood = 0;           // 0 calm, 1 its power is on, 2 it lies open
	float Left = -1.f;        // how much of this is left (below 0: it does not end by itself)
	int32 Wrongs = 0;         // blows lost to it, or taken from it
};

// The whole fight at this moment
struct FSDFightStatus
{
	FSDFighterStatus Fighters[2];   // 0 left (player 1), 1 right (player 2 or the computer)
	FSDTrialStatus Trial;           // (a duel)
	int32 Winner = -1;              // 0 / 1 once one fighter has finished the other, else -1
	int32 Frame = 0;                // fight frames since the round started (60 a second)
	int32 RunFrames = 0;            // ... of them, the ones the round's clock counts
	bool bPaused = false;
	bool bFilmed = false;           // ... and its film has the picture (the winner's shot comes straight out of it)
	bool bExecuting = false;        // an execution is being played (up to its last picture)
	bool bStruckDown = false;       // ... and its last blow has been seen (a head: that it would fall now)
	bool bWakes = false;            // the left one is as good as beaten, and it is time that it awakens (Awaken)
};

enum class ESDFightEventType : uint8
{
	Hit, Block, Launch, Knockdown, Throw, ThrowEscape, FinishHim, Fatality, KO
};

// Something that happened between the fighters this frame
struct FSDFightEvent
{
	ESDFightEventType Type = ESDFightEventType::Hit;
	int32 Attacker = 0;                       // 0 or 1; the other one was hit
	FString Attack;                           // attack id in data/kombat.json
	int32 Damage = 0;                         // health points
	int32 Combo = 0;                          // hits of the attacker's combo so far, this one included
	bool bCounter = false;                    // it hit the other in its wind-up ("KOUNTER")
	bool bPunish = false;                     // it hit the other in its recovery or a miss ("PUNISH")
	bool bCloseUp = false;                    // a flashy blow the camera closes in on
	bool bPerfect = false;                    // a Block at the last moment ("PERFECT BLOCK")
	int32 Frames = 0;                         // Throw, Fatality: how long the two will be in it
	FVector Location = FVector::ZeroVector;   // where the blow landed, in the world
};

// Anything that wants to be told what happens in the fight.
// A UObject observer must call RemoveFightObserver before it goes away (in EndPlay / NativeDestruct):
// the host keeps a plain pointer to it.
class ISDFightObserver
{
public:
	virtual ~ISDFightObserver() = default;

	// a round begins: both fighters at full health at their starting marks
	virtual void OnRoundStarted(const FSDFightStatus& Status) {}

	// something happened this frame; Status is the fight right after it
	virtual void OnFightEvent(const FSDFightEvent& Event, const FSDFightStatus& Status) = 0;
};

// The fight, as the things around it see it (ASDFightGameMode implements it)
class ISDFightHost
{
public:
	virtual ~ISDFightHost() = default;

	// the fight right now (a HUD reads this every frame for its bars)
	virtual FSDFightStatus GetFightStatus() const = 0;

	virtual void AddFightObserver(ISDFightObserver* Observer) = 0;
	virtual void RemoveFightObserver(ISDFightObserver* Observer) = 0;

	// a new round: full health, back to the starting marks (the meter carries over, as in MK)
	virtual void StartRound() = 0;

	// freezes the fight (the pause menu, the "ROUND 1 ... FIGHT" intro, time over); the camera still moves
	virtual void SetFightPaused(bool bPaused) = 0;
	// the fight runs, but neither side's input reaches it (the two stand in their stances, the computer's too)
	virtual void HoldInputs(bool bHold) = 0;
	// the round's length in fight frames (0: no end): the fight stands still at its last one
	virtual void SetRoundLength(int32 Frames) = 0;
	virtual bool IsFightPaused() const = 0;

	// the camera's look at the two before a round: the match's first shows each in turn on the stage, then cuts to the
	// fight's view; a later one only brings that view up out of black (false stops it)
	virtual void PlayIntroShot(bool bPlay) = 0;
	// no showing of the two before the first round either: they have been seen
	virtual void SkipMeeting() = 0;
	virtual bool IsIntroShotOn() const = 0;
	// the round's winner (0 or 1) alone, head and chest on its own side of the picture, the stage dark behind
	// it; up until the next round starts, or -1. (A story fight's talk is shown so too: whoever speaks)
	virtual void PlayWinShot(int32 Winner) = 0;
	// before it: how far the picture has gone down into the dark (0 .. 1). It comes out of that dark
	virtual void SinkPicture(float Share) = 0;
	// what a fighter's face does now (it stays so until told again)
	virtual void SetFace(int32 Who, const sd::story::Speech::Face& Now) = 0;
	// whom the shot is on (0 or 1; -1: neither), and for how many seconds more
	virtual int32 GetIntroFace(float& SecondsLeft) const = 0;
	// how much stronger a lamp of ours must be on this stage to look the same as elsewhere
	virtual float StageLamps() const = 0;
	// the picture held black (true) while the stage is drawn behind it, so it can finish loading out of sight
	// (its textures, shaders and light: FSDStageWarmup); false lets go of the black
	virtual void HoldBlack(bool bHold) = 0;
	// the stage held behind the black is ready to be seen (always true when nothing is held)
	virtual bool IsStageReady() const = 0;

	// on its own the host starts a new fight a few seconds after a KO. The round manager turns this
	// off and decides itself: StartRound for the next round, or EndMatch when someone has won
	virtual void SetAutoRestart(bool bOn) = 0;

	// a film plays in the fight's place: the fighters, their lights and the fight's music go, and come back
	virtual void StandAside(bool bAway) = 0;
	// the f-number the stage's camera is exposed for
	virtual float StageAperture() const = 0;
	// the terms the story fights on have changed since the round was set up (the King's help was taken)
	virtual void TakeTerms() = 0;
	// the left one awakens (sd::fight::Fight::awaken): both stand ready again, and its next blow is the last one
	virtual void Awaken() = 0;
	// the gauntlet: this fighter's power number N comes up on its body (before the fight)
	virtual void IgnitePowers(int32 Who, int32 N) = 0;
	// the match is over: the fight stands still, and its result comes up over the last picture (ASDResultMenu)
	virtual void EndMatch(const FSDMatchResult& Result) = 0;

	// the host of the world this object is in (nullptr outside a fight map)
	static ISDFightHost* Get(const UObject* WorldContext);
};
