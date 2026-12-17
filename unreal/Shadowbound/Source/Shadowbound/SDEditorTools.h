#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "SDEditorTools.generated.h"

class UAnimSequence;
class UNiagaraSystem;
class USkeleton;

// Editor helpers called from the Python tools (Tools/*.py). Not used by the game itself.
UCLASS()
class USDEditorTools : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	// Moves an animation (a copy made by the caller) onto another skeleton with the same bone names,
	// so a pack recorded on another mannequin plays on our fighter's mesh. Editor only.
	UFUNCTION(BlueprintCallable, Category = "Shadowbound")
	static bool ReplaceAnimSkeleton(UAnimSequence* Anim, USkeleton* Skeleton);

	// The skeleton's bone names, comma separated (to compare two skeletons)
	UFUNCTION(BlueprintCallable, Category = "Shadowbound")
	static FString BoneNames(USkeleton* Skeleton);

	// Clips from another body (a mannequin pack) keep only their rotations on this skeleton: every
	// bone takes its length from the skeleton, but the root, the hips and the IK bones, which move.
	// Returns how many bones were set. Editor only (the caller saves the skeleton).
	UFUNCTION(BlueprintCallable, Category = "Shadowbound")
	static int32 UseSkeletonBoneLengths(USkeleton* Skeleton);

	// Lets a hero's body play the clips made for another skeleton (ClipSkeleton, same bone names): its bones
	// keep their own lengths, its hips move in proportion to its own height. Returns how many bones it has.
	// Editor only (the caller saves Body).
	UFUNCTION(BlueprintCallable, Category = "Shadowbound")
	static int32 FitBodyToClips(USkeleton* Body, USkeleton* ClipSkeleton);

	// Every bone back to the animation's own translations (the import default)
	UFUNCTION(BlueprintCallable, Category = "Shadowbound")
	static int32 UseAnimationBoneLengths(USkeleton* Skeleton);

	// Sets the emitters of System to keep their particles in the effect's own space (bLocal) or in the
	// world's, and recompiles it (the caller saves it). Only the emitters named in OnlyNames, when it isn't
	// empty. Returns the names of the emitters it changed. Editor only.
	UFUNCTION(BlueprintCallable, Category = "Shadowbound")
	static TArray<FString> SetEmitterLocalSpace(UNiagaraSystem* System, bool bLocal, const TArray<FString>& OnlyNames);
};
