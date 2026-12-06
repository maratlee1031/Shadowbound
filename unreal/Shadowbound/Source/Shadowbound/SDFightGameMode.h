#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "SDCoreIncludes.h"
#include "SDFightInterfaces.h"
#include "SDFightGameMode.generated.h"

class ASDFighterActor;
class ACameraActor;
class UInstancedStaticMeshComponent;

// Runs a fight: owns the combat core's Fight, steps it 60 times a second with the players'
// controls, and has the fighter actors, the camera and the effects show what happened.
// With -sdscript=B1,1,1,2,air,1,1,2 the left fighter plays those inputs by itself (and with
// -sdshots=N a screenshot is saved every N frames, then the game quits): a check that needs no player.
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
	virtual void SetAutoRestart(bool bOn) override { bAutoRestart = bOn; }
	virtual void EndMatch(const FSDMatchResult& Result) override;

	// for the HUD
	const sd::fight::Fight* GetFight() const { return Fight.Get(); }
	int32 ShownCombo[2] = {0, 0};
	int32 ShownDamage[2] = {0, 0};
	float ComboTime[2] = {0.f, 0.f};
	FString DummyMode = TEXT("stand");
	// the big words across the screen ("FINISH HIM", "FATALITY", "K.O.") and how long they stay
	FString Banner;
	FLinearColor BannerColor = FLinearColor::White;
	float BannerTime = 0.f;
	// training: the dummy never runs out of health (T toggles; -sdtraining starts with it on)
	bool bTraining = false;
	// KOUNTER / PUNISH under the attacker's health bar, for a moment
	FString Call[2];
	float CallTime[2] = {0.f, 0.f};
	bool IsScripted() const { return bScripted; }
	// what the player's controls read last frame, shown on screen (to check a pad works)
	sd::fight::FrameInput LastInput;
	bool bPadSeen = false;
	FString PreviewLabel;   // the clip shown in the clip preview mode

private:
	struct FEvents : sd::fight::FightListener
	{
		ASDFightGameMode* Owner = nullptr;
		void onFightEvent(const sd::fight::FightEvent& E) override { Owner->OnFightEvent(E); }
	};

	void StartFight();
	void StepFight();
	void ShowFight();
	void OnFightEvent(const sd::fight::FightEvent& E);
	sd::fight::FrameInput ReadPlayer(int32 Index = 0);   // player 0 (pad + keyboard) or 1 (the second pad)
	sd::fight::FrameInput DummyInput() const;
	sd::fight::FrameInput ScriptInput();
	void UpdateCamera(float DeltaSeconds);
	void BuildStage();

	TUniquePtr<sd::fight::KombatLibrary> Library;
	std::string CharacterIds[2] = {"frank", "frank"};
	int32 Skins[2] = {0, 0};   // each one's look (FSDMatchSetup::Skins)
	TUniquePtr<sd::fight::Fight> Fight;
	FEvents Events;

	// ISDFightHost: who is told about the fight, and how it runs
	TArray<ISDFightObserver*> Observers;
	bool bPaused = false;
	bool bAutoRestart = true;
	bool bSecondPlayer = false;   // 1P vs 2P: the right side is the second pad, not the dummy
	int32 RoundFrame = 0;

	UPROPERTY(Transient)
	TArray<TObjectPtr<ASDFighterActor>> Fighters;
	UPROPERTY(Transient)
	TObjectPtr<ACameraActor> Camera;
	// blood: droplets flying off a blow, then lying on the floor a while (stand-ins until real effects come)
	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> Blood;
	struct FDrop
	{
		FVector P, V;
		float Size = 3.f;
		float Life = 5.f;
		bool bLanded = false;
	};
	TArray<FDrop> Drops;
	// smoke where a fighter vanishes or comes back (a stand-in for a real effect)
	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> Smoke;
	TArray<FDrop> Puffs;
	bool bShownHidden[2] = {false, false};
	void SpawnPuff(const FVector& At);
	void SpawnBlood(const FVector& At, double Facing, int32 Count, float Power);
	void TickBlood(float DeltaSeconds);

	double Accumulator = 0.0;
	float Shake = 0.f;
	FVector CameraFocus = FVector::ZeroVector;

	// scripted run
	bool bScripted = false;
	TArray<FString> Script;
	int32 ScriptPos = 0;
	int32 ScriptWait = 0;
	bool bScriptWaitSerial = false;
	bool bScriptWaitAir = false;
	uint32 ScriptSerial = 0;
	int32 ShotEvery = 0;
	int32 MaxFrames = 300;
	int32 FramesRun = 0;
	FString ShotDir;

	// clip preview mode (-sdpreview=clip,clip,...): plays clips on the left fighter, one after another
	TArray<FString> Preview;
	int32 PreviewIndex = 0;
	// the scripted inputs still to send, one per frame (a motion, a jump, a throw)
	TArray<sd::fight::FrameInput> Pending;
	bool bPendingPress = false;
	// a demo reel: the script token "R:sddistance=110;sdhp2=1" starts a new fight with those settings
	// (the same names as on the command line); where each one began is written to Shots/segments.txt
	FString Segment;
	TArray<int32> SegmentStarts;
	// the dummy's own presses this fight ("sddh=60:2/120:D4/150:F~30": fight frame, then the input;
	// "F~30" walks forward 30 frames)
	struct FDummyPress
	{
		int32 At = 0;
		int32 Hold = 0;
		sd::fight::FrameInput In;
	};
	TArray<FDummyPress> DummyPresses;
	// the fatal blow's camera: frames left of the cinematic view, and who struck
	int32 CinematicFrames = 0;
	int32 CinematicTotal = 120;
	int32 CinematicAttacker = 0;
	bool bFatalityShown = false;
	bool bCinematicFatality = false;
	// a short close-up (MK1's look on a throw or a flashy blow): the lens narrows, the camera moves in,
	// turns a little round the blow and tilts, then goes back; counted in fight frames
	int32 ZoomFrames = 0;
	int32 ZoomTotal = 1;
	FVector ZoomFocus = FVector::ZeroVector;
	float ZoomYaw = 0.f;
	float ZoomRoll = 0.f;
	float ZoomDolly = 0.f;
	float ZoomFov = 0.62f;    // the close-up's lens, times the fight's
	bool bZoomSlow = false;   // the fight runs at half speed meanwhile
	bool bZoomTrack = false;  // the focus follows the two fighters (a throw moves them about)
	int32 ZoomAttacker = 0;
	void StartZoom(const FVector& Focus, int32 Frames, bool bSlow, float Yaw, float Dolly, float Roll, float FovScale, bool bTrack);
	static constexpr float kBaseFov = 40.f;   // the fight's lens: the fighters about half the picture's height

	int32 EndFrames = 0;           // frames since the fight was decided: a new one starts after a while
	int32 PreviewFrame = 0;
	void StepPreview();
};
