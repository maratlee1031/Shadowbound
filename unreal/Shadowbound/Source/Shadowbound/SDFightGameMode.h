#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "SDCoreIncludes.h"
#include "SDFightInterfaces.h"
#include "SDFightStage.h"
#include "SDScriptedRun.h"
#include "SDFightGameMode.generated.h"

class ASDFighterActor;
class FSDDummyInput;
class FSDPadInput;
class FSDScriptInput;
class USDFightCamera;
class USDFightFx;
class USDIntroShot;
class USDVictoryShot;

// Runs a fight: owns the combat core's Fight and steps it 60 times a second with each side's controls.
// The GameMode itself only puts the pieces together and calls them in order; each job is an object of its own:
//   the controls     one sd::fight::InputSource for each side (Strategy): a player's pad (FSDPadInput), the
//                    computer (sd::fight::CpuController), the training dummy (FSDDummyInput) or a script
//                    (FSDScriptInput)
//   the picture      its components, each a USDFightPart: the camera (USDFightCamera), the blood and smoke
//                    (USDFightFx), the round's opening shot (USDIntroShot) and the match's closing shot
//                    (USDVictoryShot); the fighters' bodies are ASDFighterActor
//   the place        an FSDFightStage: the plain arena (FSDArenaStage) or a place in the cave
//                    (FSDCaveFightStage), as picked on the select screen
//   the checks       FSDScriptedRun: -sdscript=B1,1,1,2,air,1,1,2 plays the left fighter by itself, -sdshots=N
//                    saves a screenshot every N frames, then the game quits; a check that needs no player
// It is the fight's host (ISDFightHost): the HUD, the rounds and the menus reach the fight only through that.
UCLASS()
class ASDFightGameMode : public AGameModeBase, public ISDFightHost
{
	GENERATED_BODY()

public:
	ASDFightGameMode();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	// ISDFightHost
	virtual FSDFightStatus GetFightStatus() const override;
	virtual void AddFightObserver(ISDFightObserver* Observer) override;
	virtual void RemoveFightObserver(ISDFightObserver* Observer) override;
	virtual void StartRound() override;
	virtual void SetFightPaused(bool bInPaused) override { bPaused = bInPaused; }
	virtual bool IsFightPaused() const override { return bPaused; }
	virtual void PlayIntroShot(bool bPlay) override;
	virtual bool IsIntroShotOn() const override;
	virtual bool IsIntroOnFaces() const override;
	virtual int32 GetIntroFace(float& SecondsLeft) const override;
	virtual void PlayVictoryShot(int32 Winner) override;
	virtual bool IsVictoryShotOn() const override;
	virtual bool IsVictoryPosed() const override;
	virtual void SetAutoRestart(bool bOn) override { bAutoRestart = bOn; }
	virtual void EndMatch(const FSDMatchResult& Result) override;

	// for the HUD
	const sd::fight::Fight* GetFight() const { return Fight.Get(); }
	FString DummyMode = TEXT("stand");
	// training: the dummy never runs out of health (T toggles; -sdtraining starts with it on)
	bool bTraining = false;
	bool IsScripted() const { return bScripted; }
	// what the player's controls read last frame, shown on screen (to check a pad works)
	sd::fight::FrameInput LastInput;
	bool bPadSeen = false;
	FString PreviewLabel;   // the clip shown in the clip preview mode

private:
	// the fight's events, passed on to the observers (ISDFightObserver: the HUD, the rounds, the announcer)
	struct FEvents : sd::fight::FightListener
	{
		ASDFightGameMode* Owner = nullptr;
		void onFightEvent(const sd::fight::FightEvent& E) override { Owner->OnFightEvent(E); }
	};

	void StartFight();
	void StepFight();
	void ShowFight();
	void OnFightEvent(const sd::fight::FightEvent& E);
	FString CharacterId(int32 i) const { return UTF8_TO_TCHAR(CharacterIds[i].c_str()); }

	TUniquePtr<sd::fight::KombatLibrary> Library;
	std::string CharacterIds[2] = {"murdock", "murdock"};
	int32 Skins[2] = {0, 0};   // each one's look (FSDMatchSetup::Skins)
	TUniquePtr<sd::fight::Fight> Fight;
	FEvents Events;

	// ISDFightHost: who is told about the fight, and how it runs
	TArray<ISDFightObserver*> Observers;
	bool bPaused = false;
	bool bAutoRestart = true;
	bool bSecondPlayer = false;   // 1P vs 2P: the right side is the second pad, not the dummy
	int32 RoundFrame = 0;
	int32 EndFrames = 0;          // frames since the fight was decided: a new one starts after a while
	double Accumulator = 0.0;

	// each side's controls (0 left, 1 right), and the ones among them the GameMode talks to itself
	TUniquePtr<sd::fight::InputSource> Inputs[2];
	FSDPadInput* Pads[2] = {nullptr, nullptr};
	FSDDummyInput* Dummy = nullptr;
	FSDScriptInput* ScriptPlayer = nullptr;

	UPROPERTY(Transient)
	TArray<TObjectPtr<ASDFighterActor>> Fighters;
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USDFightCamera> FightCamera;
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USDFightFx> Effects;
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USDIntroShot> IntroShot;
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USDVictoryShot> VictoryShot;
	TUniquePtr<FSDFightStage> Stage;

	// the runs that play by themselves
	bool bScripted = false;
	FSDScriptedRun Run;
	// a demo reel's segment: the settings of the fight now (the same names as on the command line; empty: the command line's)
	FString Segment;
};
