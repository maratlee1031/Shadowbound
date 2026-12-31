#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "SDFace.h"
#include "SDFootPlant.h"
#include "SDHandGrip.h"
#include "SDPairFit.h"
#include "SDStab.h"
#include "SDWeaponPlay.h"
#include "SDAnimInstance.generated.h"

class UAnimSequence;

// Evaluates the pose on the animation thread: the clip and clip time the fight core asked for. A new
// action takes over from whatever was on the screen, moving as it was: how far each bone is from the
// new clip, and how fast it was going, is remembered at the change and dies away over the blend
// (inertialization). The old pose is never frozen and faded out, so a change of action doesn't look
// like a stop, and one that comes in the middle of another doesn't jump. The root bone is kept under
// the actor: where the fighter stands is the core's call, not the clip's.
USTRUCT()
struct FSDAnimProxy : public FAnimInstanceProxy
{
	GENERATED_BODY()

	FSDAnimProxy() = default;
	explicit FSDAnimProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual bool Evaluate(FPoseContext& Output) override;

	// fight frames the change to this action was found to need when it was first drawn (0: no more than it was given)
	int32 FramesNeeded(uint32 InSerial) const { return InSerial == BlendSerial ? Needed : 0; }

private:
	// a bone's distance from the new clip at the change, and its speed relative to it (a fight frame)
	struct FOffset
	{
		FVector Turn = FVector::ZeroVector;        // rotation vector (axis * radians)
		FVector TurnSpeed = FVector::ZeroVector;
		FVector Move = FVector::ZeroVector;        // cm
		FVector MoveSpeed = FVector::ZeroVector;
		FVector NewTurnSpeed = FVector::ZeroVector;   // the new clip's own, played at its full speed
		FVector NewMoveSpeed = FVector::ZeroVector;
	};
	void StartBlend(const FPoseContext& To);
	int32 FramesToComeRound(const FPoseContext& To, int32 Most) const;
	void KeepPace();
	void AddOffsets(FPoseContext& Pose) const;
	void Remember(const FPoseContext& Pose);
	void WatchFeet(const FPoseContext& Clip);
	// turns the upper body up `Degrees` about the waist, a share at each joint of the back
	static void TurnUp(FPoseContext& Pose, float Degrees);

	UAnimSequence* Current = nullptr;
	float CurrentTime = 0.f;
	float Anchor = 0.f;
	float HeightFix = 0.f;
	UAnimSequence* Upper = nullptr;
	float UpperTime = 0.f;
	uint32 Serial = 0;         // the action shown ...
	uint32 BlendSerial = 0;    // ... and the one the offsets were taken for
	float Elapsed = 0.f;       // fight frames since it began
	float Length = 0.f;        // fight frames the change takes (0 = at once)
	int32 Most = 0;            // ... it may take at most, and needs (StartBlend)
	int32 Needed = 0;
	float From = 0.f;          // the fight frame of it the offsets are counted from: 0, then 1 (KeepPace)
	float Pace = 0.f;          // how fast the clip runs this fight frame (1 = its full speed)
	float Now = 0.f;           // fight frames shown so far
	TArray<FOffset> Offsets;
	// the last two poses drawn, and when: where the bones are and how fast they go
	TArray<FTransform> Last, Before;
	float LastAt = 0.f, BeforeAt = 0.f;
	UAnimSequence* HeldAs = nullptr;
	FString HeldIn;
	FSDStance Stance;
	FSDFootPlant Feet;
	FSDHandGrip Grip;
	FSDScabbard Scabbard;
	const FSDWeaponPlay* Play = nullptr;
	ESDPair Pair = ESDPair::None;
	FSDStabAim Stabs[2];
	FSDArmDrawn Drawn;
	sd::story::Speech::Face Face;
	// the clip's own feet, before any blend: where they were, along its own steps and over the fight's floor
	FVector2D FeetOwn[2], FeetOver[2];
	uint32 FeetSerial = MAX_uint32;
	float FeetAt = 0.f;
	float FeetSpeed[2] = {0.f, 0.f};   // cm a fight frame a foot is being moved (0: it stands)
};

// The animation instance of a fighter's mesh. No anim graph: the presenter sets the pose every
// fight frame with SetPose.
UCLASS(Transient, NotBlueprintable)
class USDAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	// Shows `Clip` at `Time`. A new `Serial` starts a new action: the body moves over to it from the
	// way it was going, within `BlendFrames` fight frames.
	// `BlendMost`: when the body stands turned far away from the new pose, or on the other feet, the change takes
	// longer, up to this many frames: as long as a person takes to come round.
	// `Anchor`: cm the clip's hips start ahead of its root bone, shifted back so the body stands on
	// the fighter's position.
	// `Height`: the actor's height off the floor this frame. When a new action starts with the body
	// in the air, the actor jumps to where the new pose needs it while the pose itself blends: the
	// root makes up the difference, fading as the blend does, so the body doesn't jump.
	// `Upper`: when set, the upper body (spine_01 and everything under it) shows this clip at `UpperTime`
	void SetPose(UAnimSequence* Clip, float Time, uint32 Serial, int32 BlendFrames, float Anchor, float Height = 0.f,
		UAnimSequence* Upper = nullptr, float UpperTime = 0.f, int32 BlendMost = 0);

	// how far the screen is between the last fight frame and the next (0..1): the pose is drawn
	// part way from the clip time before to the one now, so it moves smoothly at any frame rate
	void SetRenderAlpha(float A) { RenderAlpha = FMath::Clamp(A, 0.f, 1.f); }
	// where the body is this rendered frame, so that a foot on the floor stays where it stands
	void SetStance(const FSDStance& S) { Stance = S; }
	// the hands (their names' last letters: "r", "lr") that hold a weapon: in every clip their fingers stay closed
	// round it as they are in this one (being hit, falling and jumping were recorded with empty hands)
	void SetHolding(UAnimSequence* Clip, const FString& Sides) { HeldAs = Clip; HeldIn = Sides; }
	const FString& Holding() const { return HeldIn; }
	// the weapon it holds in both hands
	void SetGrip(const FSDHandGrip& G) { Grip = G; }
	// ... and its scabbard, where the model has one
	void SetScabbard(const FSDScabbard& S) { Scabbard = S; }
	// whether the clip is a two-person move's, and whose part (FSDPairFit)
	void SetPair(ESDPair P) { Pair = P; }
	// what the right (0) and the left hand do so that a stab goes through the other
	FSDStabAim& Stab(int32 Hand) { return Stabs[Hand]; }
	// an arm that comes out of the other again
	FSDArmDrawn& ArmDrawn() { return Drawn; }
	FString ClipShown() const;
	// what its face does (nothing, until it is told)
	void SetFace(const sd::story::Speech::Face& F) { Face = F; }
	// what the clip shown does with the weapon (nullptr: it only holds it), and the moment of the clip that is drawn
	const FSDWeaponPlay* Play() const { return CurrentPlay; }
	double DrawnTime() const;

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override { return new FSDAnimProxy(this); }
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy) override { delete static_cast<FSDAnimProxy*>(Proxy); }

private:
	friend struct FSDAnimProxy;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> Current;
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> Upper;
	FSDStance Stance;
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> HeldAs;
	FString HeldIn;
	FSDHandGrip Grip;
	FSDScabbard Scabbard;
	const FSDWeaponPlay* CurrentPlay = nullptr;
	ESDPair Pair = ESDPair::None;
	FSDStabAim Stabs[2];
	FSDArmDrawn Drawn;
	sd::story::Speech::Face Face;
	float UpperTime = 0.f;
	float CurrentTime = 0.f;
	float StepPrevTime = 0.f;   // the clip time at the fight frame before (same action), to draw between
	float RenderAlpha = 1.f;
	uint32 Shown = 0;           // fight frames shown
	float CurrentAnchor = 0.f;
	float PreviousAnchor = 0.f;
	float LastHeight = 0.f;
	float HeightSpeed = 0.f;  // how far the actor rose in the last fight frame (cm)
	float HeightFrom = 0.f;   // the actor's height jump at the blend's start (cm, old - new) ...
	float HeightPace = 0.f;   // ... and how fast it rose then, against how fast it rises now
	float HeightSince = 0.f;  // the fight frame of the blend these two are counted from
	uint32 LastSerial = MAX_uint32;
	int32 BlendFrames = 0;
	int32 BlendMost = 0;
	int32 BlendDone = 0;
};
