#pragma once

#include "CoreMinimal.h"
#include "SDFightPart.h"
#include "SDFightStage.h"
#include "SDFightCamera.generated.h"

class ACameraActor;
class USDIntroShot;
class USDVictoryShot;

// The fight's camera. It films the fight from the side as MK1 does: close, a little above the fighters'
// waists, further back as they part, never past a wall, and up only for one who would leave the picture; or, on a
// stage with a view of its own (FSDFightStage::GetShot), from that view, sliding after the fighters. It shakes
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
	// films the fight from a stage's own view, with its lens, instead of the close side view: its aim kept, the
	// camera moves along the stage after the fighters and back along its aim as they part
	void FilmFrom(const FSDStageShot& Shot);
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

	// puts the camera there; a jump is marked as a cut (no motion blur across it)
	void MoveTo(const FVector& Loc, const FRotator& Rot);
	// how high (cm) the picture reaches where the fighters stand, on a 16:9 screen: from a camera that high and that
	// far from their line, its aim's pitch, the tangent of half its lens's angle across
	static double PictureTop(double CameraZ, double Away, double PitchDegrees, double TanHalf);
	// cm above the floor to aim at for this fighter: its hips, when it is off the ground
	double HipsHeight(int32 i) const;
	static constexpr double kFlatAbove = 50.0;      // cm above its hips: a body thrown through the air (its feet, turning over)
	static constexpr double kUprightAbove = 80.0;   // ... and one in a jump (its head)
	static constexpr double kAboveHead = 20.0;     // ... and one whose own move leaps (above its head bone)
	static constexpr double kHighest = 75.0;        // cm it goes up at most: the one on the floor is seen from the hips up, as in MK1
	static constexpr int32 kKillLook = 20;         // frames more on an execution once it has played
	static constexpr double kThrowRoom = 90.0;     // cm of picture beyond each of two bodies in a throw's close-up
	static constexpr double kCloseRoom = 70.0;     // ... and in the close-up of a blow
	static constexpr double kLiftFrom = 40.0;      // one is held up when its hips are this much (cm) over the other's ...
	static constexpr double kLiftRoom = 110.0;     // ... then the picture reaches this far above the one and below the other
	static constexpr float kBlur = 0.5f;      // the shutter stays open half of 1/30 s: one fight frame
	static constexpr float kBlurMax = 4.f;    // a smear is at most this much of the picture's width (%)

	FVector Focus = FVector::ZeroVector;   // where the fight's view looks, followed smoothly
	float Shake = 0.f;
	// the fatal blow's camera: frames left of the cinematic view, and who struck
	int32 CinematicFrames = 0;
	int32 CinematicTotal = 120;
	int32 CinematicAttacker = 0;
	bool bCinematicFatality = false;
	// the execution's slow motion (a long one is slowed less: each lasts about as long), and how far off it is filmed from
	static constexpr int32 kKillFrames = 270;
	static constexpr double kKillRoom = 420.0;   // cm between the two bodies kept in the picture at most
	static constexpr double kKillFarthest = 680.0;
	double KillSpeed = 0.55;
	double KillFar = 0.0;
	int32 KillShot = 0;
	// a short close-up (MK1's look on a throw or a flashy blow): the lens narrows, the camera moves in,
	// turns a little round the blow and tilts, then goes back; counted in fight frames
	int32 ZoomFrames = 0;
	int32 ZoomTotal = 1;
	static constexpr float kZoomIn = 0.15f;    // the part of a close shot it takes to go in ...
	static constexpr float kZoomOut = 0.25f;   // ... and to come back out
	FVector ZoomFocus = FVector::ZeroVector;
	float ZoomYaw = 0.f;
	float ZoomRoll = 0.f;
	float ZoomDolly = 0.f;
	float ZoomFov = 0.62f;    // the close-up's lens, times the fight's
	float ZoomHalf = 0.f;     // half the width (cm) a throw's close-up must show to have both bodies in it
	bool bZoomSlow = false;   // the fight runs at half speed meanwhile
	bool bZoomTrack = false;  // the focus follows the two fighters (a throw moves them about)
	int32 ZoomAttacker = 0;
	// how far back the fight's camera stands (cm): near enough that the fighters stand a little over half the
	// picture's height (MK1's own gameplay: 55-60%), further as they part, kRoom left beyond each of them
	static constexpr double kNearest = 680.0;
	static constexpr double kFarthest = 1400.0;
	static constexpr double kRoom = 110.0;
	// the height it looks at (cm): their feet kFeetAt of the way up the picture, however far back it is (no
	// lower than kLookZ, no higher than kLookZMax)
	static constexpr double kFeetAt = 0.07;
	static constexpr double kLookZ = 112.0;
	static constexpr double kLookZMax = 210.0;
	static constexpr double kRise = 40.0;     // how far above that the camera stands
	// the stage's own view (FilmFrom), if it has one
	bool bStageShot = false;
	static constexpr float kWidest = 116.f;   // the widest its lens gets as they part (degrees)
	FSDStageShot StageShot;
	double ShotAlong = 1.0;   // how far along its aim the stage's middle is
	double ShotShake = 1.0;   // how much more it shakes there: as much on screen as from the close side view
};
