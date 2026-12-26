#pragma once

#include "CoreMinimal.h"
#include "SDFightPart.h"
#include "SDFightStage.h"
#include "SDKillFilm.h"
#include "SDFightCamera.generated.h"

class ACameraActor;
class USDIntroShot;
class USDWinShot;

// The fight's camera. It films the fight from the side as MK1 does: close, a little above the fighters'
// waists, further back as they part, never past a wall, and up only for one who would leave the picture; or, on a
// stage with a view of its own (FSDFightStage::GetShot), from that view, sliding after the fighters. It shakes
// with the blows, closes in for a moment on a throw or a flashy blow, and films the
// fatality as cinematics. It hears of those from the fight itself (a FightListener: the Observer pattern).
// While the round's opening shot or the match's closing shot plays, that shot frames the picture instead.
UCLASS()
class USDFightCamera : public USDFightPart, public sd::fight::FightListener
{
	GENERATED_BODY()

public:
	static constexpr float kBaseFov = 40.f;   // the fight's lens

	// spawns the camera; the opening and closing shots take it over while they play
	void Begin(UWorld* World, const TArray<TObjectPtr<ASDFighterActor>>& InFighters, USDIntroShot* InIntro, USDWinShot* InWin);
	ACameraActor* GetCameraActor() const { return Camera; }

	// a new fight: no close-up, no cinematic, no shake, looking at the middle of the stage
	virtual void Watch(const sd::fight::Fight& InFight) override;
	// films the fight from a stage's own view, with its lens, instead of the close side view: its aim kept, the
	// camera moves along the stage after the fighters and back along its aim as they part
	void FilmFrom(const FSDStageShot& Shot);
	// sd::fight::FightListener: the camera's answer to a blow, a block, a throw, the fatality
	virtual void onFightEvent(const sd::fight::FightEvent& E) override;

	// one fight frame of the close-up and the cinematic gone
	void CountFrame();
	void AddShake(float Amount) { Shake = FMath::Max(Shake, Amount); }
	// no close-up, no cinematic, no shake (the closing shot)
	void Calm();
	// an execution's film is over and the winner's shot comes out of its last picture without a cut (false: there is no such picture)
	bool HandOver();
	// where it looks (the clip preview follows the body's hips)
	// testing: the camera stands here from now on
	void StandAt(const FVector& Loc, const FRotator& Rot, float InFov) { StandLoc = Loc; StandRot = Rot; StandFov = InFov; }
	void SetFocus(const FVector& At) { Focus = At; }
	// how fast the fight plays now: the fatality in slow motion, a close-up at half speed
	double TimeScale() const;
	// a fighter turned round (mirrored in one picture): its motion vectors are wrong for a moment, so no motion blur
	void NoBlur() { NoBlurFrames = 4; }
	// an execution in which a head falls is on (HasFall), and it has got that far
	// an execution's film: the two brought together where it wants them (FSDKillFilm::Hold)
	void HoldBodies();
	bool HasFall() const { return Film.HasFall(); }
	bool HasFallen() const { return Film.HasFallen(); }
	bool IsSlowZoom() const { return ZoomFrames > 0 && bZoomSlow; }
	bool IsFatalityPlaying() const { return Film.IsOn() && !bLeaving; }
	bool IsFilmDark() const { return Film.IsDark(); }
	bool IsFilmStaged() const { return Film.IsStaged() && !bLeaving; }
	TArray<FString> TakeFilmSounds() { return Film.TakeSounds(); }
	bool HasFilmOwnBlow() const { return Film.IsOn() && Film.HasOwnBlow(); }
	void SetLamps(float Strength) { Film.SetLamps(Strength); }   // (ISDFightHost::StageLamps)
	void SetFilmLift(float By) { Film.SetLift(By); }                 // (FSDPlace::FilmLift)

	// places the camera for this rendered frame; bFollow: it follows the fighters (not in the clip preview)
	void Update(float DeltaSeconds, bool bFollow);

private:
#if !UE_BUILD_SHIPPING
	void TestThrowView(FVector& Loc, FRotator& Rot, float& Fov) const;
#endif
	void StartZoom(const FVector& At, int32 Frames, bool bSlow, float Yaw, float Dolly, float Roll, float FovScale, bool bTrack);

	UPROPERTY(Transient)
	TObjectPtr<ACameraActor> Camera;
	UPROPERTY(Transient)
	TObjectPtr<USDIntroShot> Intro;
	UPROPERTY(Transient)
	TObjectPtr<USDWinShot> Win;
	// the stage dark behind whoever a shot is on (Lit: times its colour), the colours held back
	void Dim(float Lit);

	// from the film's last picture (FLast) to the winner's shot, which is at Loc, Rot and Fov
	void GoOn(float DeltaSeconds, FVector& Loc, FRotator& Rot, float& Fov);
	struct FLast
	{
		FVector Loc = FVector::ZeroVector, Drift = FVector::ZeroVector;      // ... and how fast it was still going (cm/s, degrees/s)
		FVector Head = FVector::ZeroVector, Risen = FVector::ZeroVector;     // the winner's head then, and how far it has gone since
		FRotator Rot = FRotator::ZeroRotator, Turning = FRotator::ZeroRotator;
		float Fov = 40.f, Wide = 16.f / 9.f;
		float Sharp = 300.f, Sensor = 60.f, Edges = 0.4f, Grain = 0.f, Lit = 1.f, Colours = 1.f;
	};
	FLast Last;
	bool bLeaving = false;       // the film has given its picture over to the winner's shot
	float Left = 0.f;            // ... so many seconds ago
	static constexpr float kWithHead = 30.f;   // the film's picture goes up with the head of whoever straightens up in it (1/s)
	static constexpr float kOpens = 1.0f;     // seconds until the black above and below is gone
	static constexpr double kRest = 0.35;   // its own camera comes to rest in about this many seconds

	// puts the camera there; a jump is marked as a cut (no motion blur across it)
	void MoveTo(const FVector& Loc, const FRotator& Rot);
	// how high (cm) the picture reaches where the fighters stand, on a 16:9 screen: from a camera that high and that
	// far from their line, its aim's pitch, the tangent of half its lens's angle across
	static double PictureTop(double CameraZ, double Away, double PitchDegrees, double TanHalf);
	// cm above the floor to aim at for this fighter: its hips, when it is off the ground
	double HipsHeight(int32 i) const;
	// cm the camera goes up with this fighter, off the ground
	double UpWith(int32 i) const;
	static constexpr double kFlatAbove = 50.0;      // cm above its hips: a body thrown through the air (its feet, turning over)
	static constexpr double kAboveHead = 20.0;     // ... and one whose own move leaps (above its head bone)
	static constexpr double kUpPace = 14.0;         // how quickly it does: a jump is soon over
	static constexpr double kHighest = 112.0;       // cm it goes up at most: the one on the floor is seen from the hips up
	static constexpr double kStandingHips = 115.0;  // where it aims at one on the ground, standing or lying
	static constexpr double kLowestHips = 78.0;     // ... in a move for two, which its own close shot follows
	static constexpr double kHighestThrown = 78.0;  // ... after a body knocked up: the attacker's next blow at it is in the picture too
	static constexpr double kUpWithJump = 0.5;      // it goes up this share of the way a jumper's hips do (MK11's picture: 11-26 %) ...
	static constexpr double kUpWithHeld = 0.85;     // ... of one carried up by a throw ...
	static constexpr double kUpWithThrown = 0.9;    // ... and of a body knocked into the air (MK11: 11-16 %) ...
	static constexpr double kThrownFrom = 95.0;     // ... from its hips at this height on
	static constexpr double kThrowRoom = 90.0;     // cm of picture beyond each of two bodies in a throw's close-up
	static constexpr double kCloseRoom = 110.0;     // ... and in the close-up of a blow
	static constexpr double kLiftFrom = 40.0;      // one is held up when its hips are this much (cm) over the other's ...
	static constexpr double kLiftRoom = 110.0;     // ... then the picture reaches this far above the one and below the other
	static constexpr float kBlur = 0.7f;      // the shutter stays open 0.7 of 1/30 s: a little more than one fight frame
	static constexpr float kBlurMax = 6.f;    // a smear is at most this much of the picture's width (%)
	// the blur is for what moves in the picture: while the camera itself swings fast (a close-up going in or
	// out) it is turned down, or the whole picture smears. How far the picture turned in 1/60 s (radians;
	// the camera's moves counted at kSwingAway cm, the lens's as the log of its change):
	static constexpr float kSwingFrom = 0.012f;   // from here the blur goes down ...
	static constexpr float kSwingTo = 0.05f;      // ... to kSwingBlur of itself here
	static constexpr float kSwingBlur = 0.15f;
	static constexpr float kSwingAway = 400.f;
	float BlurBase = kBlur;
	int32 NoBlurFrames = 0;
	FVector LastLoc = FVector::ZeroVector;
	FQuat LastRot = FQuat::Identity;
	float LastFov = kBaseFov;
	bool bHasLast = false;

	FVector Focus = FVector::ZeroVector;   // where the fight's view looks, followed smoothly
	float Shake = 0.f;
	static constexpr float kBlowShake = 1.2f;   // how hard a blow that lands shakes the picture
	// a heavy blow kicks the picture: the lens narrows a moment and the camera is knocked the blow's way
	float Kick = 0.f;
	float KickSide = 1.f;
	static constexpr float kKickFov = 0.07f;   // the lens narrows this share at the kick's height ...
	static constexpr float kKickPush = 6.f;    // ... the camera knocked this many cm the blow's way ...
	static constexpr float kKickFade = 14.f;   // ... and it settles this fast (1/s)
	// a flashy blow's close-up: in at once, low, looking up at the blow; the fight held still on the blow,
	// then slow motion easing back to the fight's own speed
	static constexpr float kBlowZoomIn = 0.2f;
	static constexpr double kSlowest = 0.3;
	static constexpr float kSlowUntil = 0.75f;
	static constexpr double kCloseHigh = 60.0;
	// an execution is filmed shot by shot, each with its own slow motion; its last picture stays up till the next fight
	bool bDimmed = false;   // the opening shot has the stage dark
	FSDKillFilm Film;
	int32 FilmKiller = 0;
	FVector StandLoc = FVector::ZeroVector;
	FRotator StandRot = FRotator::ZeroRotator;
	float StandFov = 0.f;   // (0: it does not)
	static constexpr int32 kReadyPart = 9;   // (its pose is none of the opening shot's: ASDFighterActor::HoldExtra)
	void StopFilm();
	// a short close-up (MK1's look on a throw or a flashy blow): the lens narrows, the camera moves in,
	// turns a little round the blow and tilts, then goes back; counted in fight frames
	int32 ZoomFrames = 0;
	int32 ZoomTotal = 1;
	// what makes it a close-up of the two and not another view: what is behind and before them goes out of focus, the
	// picture's edges go dark, and the camera never quite stands still. In: 0 .. 1; Away: cm to what stays sharp
	void Focused(float In, float Away);
	bool bFocused = false;
	static constexpr float kSensor = 220.f;      // mm: how strongly the background blurs
	static constexpr float kEdges = 0.4f;        // the vignette in the fight ...
	static constexpr float kEdgesClose = 0.95f;  // ... and in a close-up
	static constexpr float kCreep = 0.10f;       // it comes this share nearer yet while it is held
	static constexpr float kThrowIn = 16.f;      // frames a throw's close-up takes to go in
	static constexpr float kZoomIn = 0.15f;    // the part of a close shot it takes to go in ...
	static constexpr float kZoomOut = 0.25f;   // ... and to come back out
	FVector ZoomFocus = FVector::ZeroVector;
	float ZoomYaw = 0.f;
	static constexpr double kNearEnd = 220.0;   // cm from the middle: from here on a close-up swings inwards
	float ZoomRoll = 0.f;
	float ZoomDolly = 0.f;
	float ZoomFov = 0.62f;    // the close-up's lens, times the fight's
	float ZoomHalf = 0.f;     // half the width (cm) a throw's close-up must show to have both bodies in it
	bool bZoomSlow = false;   // the fight runs at half speed meanwhile
	bool bZoomTrack = false;  // the focus follows the two fighters (a throw moves them about)
	int32 ZoomAttacker = 0;
	float ZoomIn = kZoomIn;   // this close shot's part to go in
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
