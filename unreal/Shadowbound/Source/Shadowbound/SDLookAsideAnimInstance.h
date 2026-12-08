#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "SDLookAsideAnimInstance.generated.h"

class UAnimSequence;

// Evaluates a showcase fighter's still stance with its head turned aside: the clip, then the top of the spine, the neck
// and the head share the turn, about the body's up axis.
USTRUCT()
struct FSDLookAsideProxy : public FAnimInstanceProxy
{
	GENERATED_BODY()

	FSDLookAsideProxy() = default;
	explicit FSDLookAsideProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual bool Evaluate(FPoseContext& Output) override;

private:
	UAnimSequence* Clip = nullptr;
	float Time = 0.f;
	float Degrees = 0.f;
};

// The animation instance of a showcase fighter standing for a still shot (the press screen's host), its head
// turned aside. No anim graph. Any clip the fighter plays afterwards goes back to the engine's own single-clip
// instance.
UCLASS(Transient, NotBlueprintable)
class USDLookAsideAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	// `InClip` at `Rate`, the head turned `InDegrees` about the up axis (as a yaw: positive turns it clockwise seen
	// from above). bBreathe: a calm idle,
	// breathing slowly back and forth over only its start (as ASDShowcaseFighter does); else looped
	void Set(UAnimSequence* InClip, float InRate, float InDegrees, bool bInBreathe);

protected:
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override { return new FSDLookAsideProxy(this); }
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy) override { delete static_cast<FSDLookAsideProxy*>(Proxy); }

private:
	friend struct FSDLookAsideProxy;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> Clip;
	float Rate = 1.f;
	float Degrees = 0.f;
	bool bBreathe = false;
	float Clock = 0.f;   // seconds played (times Rate)
	float Time = 0.f;    // the clip time shown
};
