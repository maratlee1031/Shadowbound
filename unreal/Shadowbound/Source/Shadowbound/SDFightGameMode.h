#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "SDCoreIncludes.h"
#include "SDFightInterfaces.h"
#include "SDFightStage.h"
#include "SDScriptedRun.h"
#include "SDPreload.h"
#include "SDStageWarmup.h"
#include "SDFightGameMode.generated.h"

class ASDFighterActor;
class FSDDummyInput;
class FSDPadInput;
class FSDScriptInput;
class USDFightCamera;
class USDFightFx;
class USDPowerFx;
class USDFightSounds;
class USDIntroShot;
class USDWinShot;
class ASDOnlineDesk;
class ASDPauseMenu;
class USDOnline;
class ASDResultMenu;

// Runs a fight: owns the combat core's Fight and steps it 60 times a second with each side's controls.
// The GameMode itself only puts the pieces together and calls them in order; each job is an object of its own:
//   the controls     one sd::fight::InputSource for each side (Strategy): a player's pad (FSDPadInput), the
//                    computer (sd::fight::CpuController), the training dummy (FSDDummyInput) or a script
//                    (FSDScriptInput)
//   the picture      its components, each a USDFightPart: the camera (USDFightCamera), the blood and smoke
//                    (USDFightFx), the round's opening shot (USDIntroShot); the fighters' bodies are ASDFighterActor
//   the place        an FSDFightStage: the plain arena (FSDArenaStage) or a place in a pack's
//                    map (FSDPlaceFightStage: the DOJO)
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
	virtual void HoldInputs(bool bHold) override { bRoundOpen |= bInputsHeld && !bHold; bInputsHeld = bHold; }
	virtual void SetRoundLength(int32 Frames) override { RoundLength = Frames; }
	virtual bool IsFightPaused() const override { return bPaused; }
	virtual void PlayIntroShot(bool bPlay) override;
	virtual void SkipMeeting() override;
	virtual void PlayWinShot(int32 Winner) override;
	virtual void SinkPicture(float Share) override;
	virtual void SetFace(int32 Who, const sd::story::Speech::Face& Now) override;
	virtual float StageLamps() const override;
	virtual bool IsIntroShotOn() const override;
	virtual void HoldBlack(bool bHold) override;
	virtual bool IsStageReady() const override;
	virtual int32 GetIntroFace(float& SecondsLeft) const override;
	virtual void SetAutoRestart(bool bOn) override { bAutoRestart = bOn; }
	virtual void StandAside(bool bAway) override;
	virtual float StageAperture() const override;
	virtual void TakeTerms() override;
	virtual void Awaken() override;
	virtual void IgnitePowers(int32 Who, int32 N) override;
	virtual void EndMatch(const FSDMatchResult& Result) override;

	// for the HUD
	const sd::fight::Fight* GetFight() const { return Fight.Get(); }
	FString DummyMode = TEXT("stand");
	// training: the dummy never runs out of health (T toggles; -sdtraining starts with it on)
	bool bTraining = false;
	// training with the move lessons (USDMoveCoach; chosen on the title screen, or -sdlessons)
	bool bLessons = false;
	bool bTutorial = false;   // ... the beginners' course (or -sdtutorial)
	const sd::fight::KombatLibrary* GetLibrary() const { return Library.Get(); }
	// the move being taught (nullptr: none): the fight is kept ready for it (its lesson must outlive this, or be taken back)
	void SetLesson(const sd::fight::MoveLesson* Lesson) { Drill.choose(Lesson); }
	// a defence being taught that has its moment: it is now
	bool IsLessonMoment() const { return Fight && Drill.isNow(*Fight); }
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

	void WantAll();
	void StartFight();
	bool StepFight();   // false: it has to wait for the other computer
	bool StepOnline();
	void CountRunning();
	void ShowFight();
	void OnFightEvent(const sd::fight::FightEvent& E);
	// the pads shake with a blow
	void ShakePads(const sd::fight::FightEvent& E);
	// the match counts in the players' own records (USDProfile)
	static FString PowersForTest();
	void GivePowersForTest();
	void CountMatch(int32 Winner);
	FString CharacterId(int32 i) const { return UTF8_TO_TCHAR(CharacterIds[i].c_str()); }

	TUniquePtr<sd::fight::KombatLibrary> Library;
	std::string CharacterIds[2] = {"murdock", "murdock"};
	TUniquePtr<sd::fight::Fight> Fight;
	FEvents Events;

	// ISDFightHost: who is told about the fight, and how it runs
	TArray<ISDFightObserver*> Observers;
	bool bPaused = false;
	bool bAutoRestart = true;
	bool bSecondPlayer = false;   // 1P vs 2P: the right side is the second pad, not the dummy
	bool bAside = false;          // (StandAside)
	bool bInputsHeld = false;     // (HoldInputs)
	int32 RoundFrame = 0;
	int32 RunFrames = 0;          // ... of them, the ones the round's clock counts
	int32 RoundLength = 0;        // (SetRoundLength)
	bool bFinishing = false;      // EXECUTION has been called this round
	bool bRoundOpen = false;      // the round's words are over (the inputs were held and let go)
	bool bRoundJoined = false;    // online: this round's buttons count
	int32 EndFrames = 0;          // frames since the fight was decided: a new one starts after a while
	double Accumulator = 0.0;
	double FightSpeed = 1.0;   // how fast the fight went in this picture
	double DuelPace(float DeltaSeconds);   // slow motion while a duel's rule is being explained
	// a filmed run's clock, in fight frames: one picture each rendered frame, the fight stepped as the
	// camera's time scale says (a close-up's slow motion falls between two fight frames)
	double FilmTime = 0.0;
	int64 FilmSteps = 0;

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
	UPROPERTY(Transient)
	TObjectPtr<USDPowerFx> PowerEffects;
	UPROPERTY(VisibleAnywhere, Category="SD")
	TObjectPtr<USDFightSounds> Sounds;
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USDIntroShot> IntroShot;
	UPROPERTY(VisibleAnywhere, Category = "Fight")
	TObjectPtr<USDWinShot> WinShot;
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<ASDPauseMenu> PauseMenu;
	UPROPERTY(Transient)
	TObjectPtr<USDOnline> Online;           // the match is against someone on another computer (nullptr: it is not)
	UPROPERTY(Transient)
	TObjectPtr<ASDOnlineDesk> Desk;
	UPROPERTY(Transient)
	TObjectPtr<ASDResultMenu> ResultMenu;   // the match is over
	TUniquePtr<FSDFightStage> Stage;
	FString StageId;
	FSDPreload Preload;      // everything the fight will show, ready before it starts
	sd::fight::LessonDrill Drill;   // the fight kept ready for the move being taught
	FSDStageWarmup Warmup;   // the stage getting ready behind the black before a round

	// the runs that play by themselves
	bool bScripted = false;
	FSDScriptedRun Run;
	// a demo reel's segment: the settings of the fight now (the same names as on the command line; empty: the command line's)
	FString Segment;
};
