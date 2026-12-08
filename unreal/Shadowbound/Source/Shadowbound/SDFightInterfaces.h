#pragma once

#include "CoreMinimal.h"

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

// One fighter, as the HUD needs it
struct FSDFighterStatus
{
	FString Id;                // character id in data/kombat.json ("frank")
	int32 Skin = 0;            // its look (FSDCharacterInfo::WithSkin)
	FString Name;              // the name to show (may be Chinese: needs a font with Chinese glyphs)
	int32 Health = 0;
	int32 MaxHealth = 1;
	int32 Meter = 0;           // 0 .. MeterBars * MeterPerBar
	int32 MeterBars = 2;
	int32 MeterPerBar = 100;
	bool bFatalBlowReady = false;
	bool bDazed = false;       // at no health, waiting for the finishing blow ("FINISH HIM")
	int32 Combo = 0;           // hits of this fighter's current combo (0 when not comboing)
	int32 ComboDamage = 0;     // damage that combo has done, in health points

	float HealthFraction() const { return FMath::Clamp(float(Health) / float(FMath::Max(1, MaxHealth)), 0.f, 1.f); }
	float MeterFraction() const { return FMath::Clamp(float(Meter) / float(FMath::Max(1, MeterBars * MeterPerBar)), 0.f, 1.f); }
};

// The whole fight at this moment
struct FSDFightStatus
{
	FSDFighterStatus Fighters[2];   // 0 left (player 1), 1 right (player 2 or the computer)
	int32 Winner = -1;              // 0 / 1 once one fighter has finished the other, else -1
	int32 Frame = 0;                // fight frames since the round started (60 a second)
	bool bPaused = false;
};

enum class ESDFightEventType : uint8
{
	Hit, Block, Launch, Knockdown, Throw, FatalBlow, Armor, FinishHim, Fatality, KO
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
	// whether fighter Fighter, out of health, waits for its EXECUTION (the round decides the match for
	// the other) rather than the round just ending; reset to true by every new fight
	virtual void SetExecutable(int32 Fighter, bool bExecutable) = 0;
	virtual bool IsFightPaused() const = 0;

	// the camera's look at the two before a round: the left fighter's face filling the picture, held still
	// and lit by one light from the right, then the right one's, then back out to the fight's view (false stops it)
	virtual void PlayIntroShot(bool bPlay) = 0;
	virtual bool IsIntroShotOn() const = 0;
	// the shot is still on the faces (not yet pulling out to the fight)
	virtual bool IsIntroOnFaces() const = 0;
	// whose face (or body) the shot is holding on (0 or 1; 2: both at once; -1: neither, between them or
	// after), and for how many seconds more
	virtual int32 GetIntroFace(float& SecondsLeft) const = 0;

	// the match's end, as MK1 shows it: the loser gone, the camera close on the winner while it plays its
	// victory clip (data/kombat.json "victory"), slowing almost to a stop on its last pose; the fight stands
	// still meanwhile (-1 stops it)
	virtual void PlayVictoryShot(int32 Winner) = 0;
	virtual bool IsVictoryShotOn() const = 0;
	// the winner has come to its last pose: the moment for "<NAME> WINS"
	virtual bool IsVictoryPosed() const = 0;

	// on its own the host starts a new fight a few seconds after a KO. The round manager turns this
	// off and decides itself: StartRound for the next round, or EndMatch when someone has won
	virtual void SetAutoRestart(bool bOn) = 0;

	// the match is over: the result goes to the game instance and the result screen opens
	virtual void EndMatch(const FSDMatchResult& Result) = 0;

	// the host of the world this object is in (nullptr outside a fight map)
	static ISDFightHost* Get(const UObject* WorldContext);
};
