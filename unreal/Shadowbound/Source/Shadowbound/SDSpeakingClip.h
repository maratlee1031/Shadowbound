#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "SDCoreIncludes.h"
#include "SDHandGrip.h"
#include "SDSpeakingClip.generated.h"

// The engine's own single-clip animation, and on top of the clip what makes it this body's own: feet that stand on the floor
// (FSDFilmFeet), hands closed round the weapon (FSDHandGrip), a face that speaks (FSDFace). For somebody in a film.
// Set as a mesh's animation class; the clip is then changed on it, not with PlayAnimation, which would put the engine's back.
UCLASS(Transient, NotBlueprintable)
class USDSpeakingClip : public UAnimSingleNodeInstance
{
	GENERATED_BODY()

public:
	sd::story::Speech::Face Face;
	// a weapon in the hands: in which ("r", "lr"), the clip whose fingers hold it, and its grip when it is for both
	FString HeldIn;
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> HeldAs;
	FSDHandGrip Grip;

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy) override;
};
