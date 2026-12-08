#pragma once

#include "CoreMinimal.h"
#include "SDFightPart.h"
#include "SDFightCamera.generated.h"

class ACameraActor;
class USDIntroShot;
class USDVictoryShot;

// The fight's camera. It films the fight from the side as MK1 does: close, a little above the fighters'
// waists, further back as they part, never past a wall, and up with a body juggled in the air. It shakes
// with the blows, closes in for a moment on a throw or a flashy blow, and films the fatal blow and the
// fatality as cinematics. It hears of those from the fight itself (a FightListener: the Observer pattern).
// While the round's opening shot or the match's closing shot plays, that shot frames the picture instead.
UCLASS()
class USDFightCamera : public USDFightPart, public sd::fight::FightListener
{
	GENERATED_BODY()

public:
	static constexpr float kBaseFov = 40.f;   // the fight's lens

	// spawns the camera; the opening and closing shots take it over while they play
	void Begin(UWorld* World, const TArray<TObjectPtr<ASDFighterActor>>& InFighters, USDIntroShot* InIntro, USDVictoryShot* InVictory);
	ACameraActor* GetCameraActor() const { return Camera; }

	// a new fight: no close-up, no cinematic, no shake, looking at the middle of the stage
	virtual void Watch(const sd::fight::Fight& InFight) override;
	// sd::fight::FightListener: the camera's answer to a blow, a block, a throw, the fatal blow, the fatality
	virtual void onFightEvent(const sd::fight::FightEvent& E) override;

	// one fight frame of the close-up and the cinematic gone
	void CountFrame();
	void AddShake(float Amount) { Shake = FMath::Max(Shake, Amount); }
	// no close-up, no cinematic, no shake (the closing shot)
	void Calm();
	// where it looks (the clip preview follows the body's hips)
	void SetFocus(const FVector& At) { Focus = At; }
	// how fast the fight plays now: the fatality in slow motion, a close-up at half speed
	double TimeScale() const;
	bool IsSlowZoom() const { return ZoomFrames > 0 && bZoomSlow; }
	bool IsFatalityPlaying() const { return CinematicFrames > 0 && bCinematicFatality; }

	// places the camera for this rendered frame; bFollow: it follows the fighters (not in the clip preview)
	void Update(float DeltaSeconds, bool bFollow);

private:
	void StartZoom(const FVector& At, int32 Frames, bool bSlow, float Yaw, float Dolly, float Roll, float FovScale, bool bTrack);

	UPROPERTY(Transient)
	TObjectPtr<ACameraActor> Camera;
	UPROPERTY(Transient)
	TObjectPtr<USDIntroShot> Intro;
	UPROPERTY(Transient)
	TObjectPtr<USDVictoryShot> Victory;

	FVector Focus = FVector::ZeroVector;   // where the fight's view looks, followed smoothly
	float Shake = 0.f;
	// the fatal blow's camera: frames left of the cinematic view, and who struck
	int32 CinematicFrames = 0;
	int32 CinematicTotal = 120;
	int32 CinematicAttacker = 0;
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
	static constexpr double kLookZ = 112.0;   // the height the fight's camera looks at (cm): the fighters' feet near the picture's foot
	static constexpr double kRise = 40.0;     // how far above that the camera stands
};
