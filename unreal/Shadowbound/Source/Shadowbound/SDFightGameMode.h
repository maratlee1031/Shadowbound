#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "SDCoreIncludes.h"
#include "SDFightInterfaces.h"
#include "SDFightGameMode.generated.h"

class ASDFighterActor;
class ACameraActor;
class UInstancedStaticMeshComponent;
class USpotLightComponent;

// Runs a fight: owns the combat core's Fight, steps it 60 times a second with the players'
// controls, and has the fighter actors, the camera and the effects show what happened.
// With -sdscript=B1,1,1,2,air,1,1,2 the left fighter plays those inputs by itself (and with
// -sdshots=N a screenshot is saved every N frames, then the game quits): a check that needs no player.
// It is the fight's host (ISDFightHost): the HUD, the rounds and the menus reach the fight only through that.
class UNiagaraComponent;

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
	virtual void SetExecutable(int32 Fighter, bool bExecutable) override;
	virtual bool IsFightPaused() const override { return bPaused; }
	virtual void PlayIntroShot(bool bPlay) override;
	virtual bool IsIntroShotOn() const override { return bIntro; }
	virtual bool IsIntroOnFaces() const override { return bIntro && !bIntroShort && IntroTime < IntroFeatureEnd(); }
	virtual int32 GetIntroFace(float& SecondsLeft) const override;
	virtual void PlayVictoryShot(int32 Winner) override;
	virtual bool IsVictoryShotOn() const override { return bVictory; }
	virtual bool IsVictoryPosed() const override;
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
	// 1P vs CPU: the computer plays the right side (FSDMatchSetup::CpuLevel, or -sdcpu=0..2); null: the dummy
	TUniquePtr<sd::fight::InputSource> Cpu;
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
	// the RealisticBlood pack's blood at At, sprayed Facing's way: Level 0 a blow, 1 a heavy one, 2 a
	// close-up, 3 a fatality. False when the pack isn't in Content (it is not in git): the drops then stand in
	// The blood goes along with the body that was hit (Victim): each frame it is moved with the bone it came out of
	bool SpawnPackBlood(const FVector& At, double Facing, int32 Level, int32 Victim);
	struct FFollow
	{
		TWeakObjectPtr<UNiagaraComponent> Fx;
		int32 Who = 0;
		FName Bone;                             // the bone of that fighter's nearest the wound
		FVector Offset = FVector::ZeroVector;   // from that bone (in the world's axes: it doesn't turn)
	};
	TArray<FFollow> Following;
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
	int32 ShotFrom = 0;      // -sdshotsfrom=N: no screenshots before rendered frame N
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
	static constexpr float kBaseFov = 40.f;   // the fight's lens
	static constexpr double kLookZ = 112.0;   // the height the fight's camera looks at (cm): the fighters' feet near the picture's foot
	static constexpr double kRise = 40.0;     // how far above that the camera stands

	// the round's opening shot (PlayIntroShot). Three ways to show the two fighters (-sdintro=faces|silhouette|versus):
	// - Faces: each face filling the picture in turn (the times below)
	// - Silhouette (the default): each fighter in turn, full length, a black figure against its name with
	//   only a red and a cold edge light behind it (as the press screen's host), its back to us all through;
	//   standing at ease; each shot comes up out of black and goes down to black, and it ends on black
	// - Versus: the two together, front on, both names behind them, coming out of the dark together
	// Only the match's first round has the shot, before its ROUND (USDRoundManager). After each ROUND
	// a short shot brings the fight's view up out of black (bIntroShort).
	enum class EIntroStyle : uint8 { Faces, Silhouette, Versus };
	EIntroStyle IntroStyle = EIntroStyle::Silhouette;
	float IntroFeatureEnd() const;   // when the shot leaves the fighters (IsIntroOnFaces)
	float IntroLength() const;       // when it is back on the fight's view
	float IntroDark() const;         // how far the picture is faded to black now (0 .. 1)
	bool bIntroShort = false;        // this round's shot is only the fight's view coming up out of black
	int32 IntroShots = 0;            // shots played this match
	bool bIntroHid = false;          // (Silhouette) the one not on screen is hidden
	bool bIntroFaded = false;        // the picture was faded this frame (the fade is let go once)
	static constexpr float kSilOne = 3.8f;     // Silhouette: seconds on each fighter ...
	static constexpr float kSilFadeIn = 0.9f;  // ... coming up out of black over the first of them ...
	static constexpr float kSilFadeOut = 1.2f; // ... and slowly down to black over the last
	static constexpr double kSilBackYaw = 230.0;   // degrees it is turned from its fighting side: its back to the camera
	static constexpr float kSilRed = 340.f;    // cd: its edge lights, red on one side ...
	static constexpr float kSilCold = 190.f;   // ... cold on the other
	static constexpr float kSilBlack = 0.2f;   // then black a moment longer (the ROUND's dark comes on under it)
	static constexpr float kSilOut = 1.1f;     // the fight's view coming up out of black (bIntroShort)
	static constexpr float kVsHold = 3.6f;     // Versus: seconds on the two ...
	static constexpr float kVsLit = 1.0f;      // ... black until this far in, lit by kVsLitBy
	static constexpr float kVsLitBy = 2.0f;
	static constexpr float kVsOut = 1.2f;      // then out to the fight's view
	// a cold light behind each fighter, for the edge of its silhouette (Silhouette, Versus)
	UPROPERTY(Transient)
	TArray<TObjectPtr<USpotLightComponent>> RimLights;
	// fighter Index full length, from in front and a little round to our side, low; Push 0..1 brings the camera in
	void BodyView(int32 Index, float Push, FVector& Loc, FVector& Look) const;
	// the Faces shot, in seconds from its start: on the left face until
	// kIntroFaceA, across to the right face by kIntroMoveEnd, on it until kIntroFaceOut, out by kIntroEnd
	bool bIntro = false;
	float IntroTime = 0.f;
	static constexpr float kIntroFaceA = 5.f;      // (on a face long enough for its light's slow sweep)
	static constexpr float kIntroMoveEnd = 6.7f;   // (the switch to the other face: slow away, a rush across, slow onto it)
	static constexpr float kIntroFaceOut = 11.7f;
	static constexpr float kIntroEnd = 13.1f;
	static constexpr double kFaceDistance = 112.0;   // cm from the camera to a face: it fills the picture
	// each one's pose for its face: a moment of its taunt (data/showcase.json) with the face clear, held still
	static constexpr float kIntroPoseAt = 2.3f;
	FString IntroPose[2];
	FString IntroIdle[2];   // (Silhouette) each one's calm idle, played with its back to us
	// each one breathing meanwhile: cm its body is raised this frame (the shot keeps still all the same)
	float IntroBreath[2] = {0.f, 0.f};
	// each face's one light, from the right of the picture as its shot sees it
	UPROPERTY(Transient)
	TArray<TObjectPtr<USpotLightComponent>> FaceLights;
	void TickIntro(float DeltaSeconds);
	// on fighter Index's face, from a little to our side of straight in front: where the camera stands, where it looks
	void FaceView(int32 Index, FVector& Loc, FVector& Look) const;

	// the match's end (PlayVictoryShot), MK1's: the winner alone, in its stance a moment (kVictoryLead), then
	// playing its victory clip (data/kombat.json "victory") until, near its last pose (VictoryHold), the clip
	// slows almost to a stop. The camera cuts in close on its waist and pulls out to the whole body, low, looking
	// a little up, swinging slowly round in front of it; its own lights: a warm key from our side and two edges
	// from behind, one red, one cold
	bool bVictory = false;
	int32 VictoryWho = 0;
	float VictoryTime = 0.f;          // seconds since the cut to it
	FString VictoryClip;
	FString VictoryStance;            // its stance's clip, for the lead in (none: straight into the clip)
	double VictoryClipTime = 0.0;     // where in its clip the winner is
	double VictoryHold = 0.0;         // the clip's time of the last pose
	FVector VictoryLook = FVector::ZeroVector;   // the body's middle, followed smoothly by the camera
	UPROPERTY(Transient)
	TArray<TObjectPtr<USpotLightComponent>> VictoryLights;
	void TickVictory(float DeltaSeconds);
	void UpdateVictoryCamera(float DeltaSeconds);
	bool IsVictoryLeadIn() const { return bVictory && !VictoryStance.IsEmpty() && VictoryTime < kVictoryLead; }
	static constexpr float kVictoryLead = 1.5f;       // seconds in its stance first, while the camera pulls out
	static constexpr int32 kVictoryBlend = 8;         // rendered frames from the stance into the clip
	static constexpr double kVictorySlowFrom = 0.35;  // clip seconds before the last pose that it starts slowing ...
	static constexpr double kVictoryCrawl = 0.04;     // ... down to this speed
	static constexpr double kVictoryPlateBefore = 0.15;   // clip seconds before it that it counts as posed (the plate comes on)
	static constexpr float kVictoryPullOut = 1.8f;    // seconds the camera takes from the waist to the whole body
	static constexpr double kVictoryNear = 150.0;     // cm from the body: the cut in
	static constexpr double kVictoryFar = 430.0;      // ... once out
	static constexpr float kVictoryFov = 42.f;
	static constexpr float kVictoryKey = 70.f;        // cd: its lights
	static constexpr float kVictoryRed = 380.f;
	static constexpr float kVictoryCold = 220.f;

	int32 EndFrames = 0;           // frames since the fight was decided: a new one starts after a while
	int32 PreviewFrame = 0;
	void StepPreview();
};
