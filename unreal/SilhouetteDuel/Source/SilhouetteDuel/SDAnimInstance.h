#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "SDAnimInstance.generated.h"

class UAnimSequence;

// Evaluates the pose on the animation thread: the clip and clip time the fight core asked for,
// cross-faded from the previous action's last pose. The root bone is kept under the actor: where
// the fighter stands is the core's call, not the clip's.
USTRUCT()
struct FSDAnimProxy : public FAnimInstanceProxy
{
	GENERATED_BODY()

	FSDAnimProxy() = default;
	explicit FSDAnimProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual bool Evaluate(FPoseContext& Output) override;

private:
	UAnimSequence* Current = nullptr;
	float CurrentTime = 0.f;
	UAnimSequence* Previous = nullptr;
	float PreviousTime = 0.f;
	float Alpha = 1.f;   // weight of Current
	float Anchor = 0.f;
	float HeightFix = 0.f;
	UAnimSequence* Upper = nullptr;
	float UpperTime = 0.f;
	UAnimSequence* PreviousUpper = nullptr;
	float PreviousUpperTime = 0.f;
	UAnimSequence* Layer = nullptr;
	float LayerTime = 0.f;
	float LayerWeight = 0.f;
	float Flail = 0.f;
};

// The animation instance of a fighter's mesh. No anim graph: the presenter sets the pose every
// fight frame with SetPose.
UCLASS(Transient, NotBlueprintable)
class USDAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	// Shows `Clip` at `Time`. A new `Serial` starts a new action: the pose blends to it from the
	// one shown last, over `BlendFrames` fight frames.
	// `Anchor`: cm the clip's hips start ahead of its root bone, shifted back so the body stands on
	// the fighter's position.
	// `Height`: the actor's height off the floor this frame. When a new action starts with the body
	// in the air, the actor jumps to where the new pose needs it while the pose itself blends: the
	// root makes up the difference, fading as the blend does, so the body doesn't jump.
	// `Upper`: when set, the upper body (spine_01 and everything under it) shows this clip at `UpperTime`
	void SetPose(UAnimSequence* Clip, float Time, uint32 Serial, int32 BlendFrames, float Anchor, float Height = 0.f,
		UAnimSequence* Upper = nullptr, float UpperTime = 0.f);

	// how far the screen is between the last fight frame and the next (0..1): the pose is drawn
	// part way from the clip time before to the one now, so it moves smoothly at any frame rate
	void SetRenderAlpha(float A) { RenderAlpha = FMath::Clamp(A, 0.f, 1.f); }
	// a clip blended over the whole pose by `Weight` (a flinch over a body flying in a juggle)
	void SetLayer(UAnimSequence* Clip, float Time, float Weight) { Layer = Clip; LayerTime = Time; LayerWeight = Weight; }
	// a body knocked about in the air (0 = none, 1 = a full blow): the back arches, the head goes
	// back, the arms and legs swing out towards where it was hit from
	void SetFlail(float S) { Flail = S; }

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override { return new FSDAnimProxy(this); }
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy) override { delete static_cast<FSDAnimProxy*>(Proxy); }

private:
	friend struct FSDAnimProxy;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> Current;
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> Previous;
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> Upper;
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> PreviousUpper;
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> Layer;
	float LayerTime = 0.f;
	float LayerWeight = 0.f;
	float Flail = 0.f;
	float UpperTime = 0.f;
	float PreviousUpperTime = 0.f;
	float CurrentTime = 0.f;
	float StepPrevTime = 0.f;   // the clip time at the fight frame before (same action), to draw between
	float RenderAlpha = 1.f;
	float PreviousTime = 0.f;
	float CurrentAnchor = 0.f;
	float PreviousAnchor = 0.f;
	float LastHeight = 0.f;
	float HeightFrom = 0.f;   // the actor's height jump at the blend's start (cm, old - new)
	uint32 LastSerial = MAX_uint32;
	int32 BlendFrames = 0;
	int32 BlendDone = 0;
};
