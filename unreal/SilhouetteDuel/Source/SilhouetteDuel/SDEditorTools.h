#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "SDEditorTools.generated.h"

class UAnimSequence;
class USkeleton;

// Editor helpers called from the Python tools (Tools/*.py). Not used by the game itself.
UCLASS()
class USDEditorTools : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	// Moves an animation (a copy made by the caller) onto another skeleton with the same bone names,
	// so a pack recorded on another mannequin plays on our fighter's mesh. Editor only.
	UFUNCTION(BlueprintCallable, Category = "SilhouetteDuel")
	static bool ReplaceAnimSkeleton(UAnimSequence* Anim, USkeleton* Skeleton);

	// The skeleton's bone names, comma separated (to compare two skeletons)
	UFUNCTION(BlueprintCallable, Category = "SilhouetteDuel")
	static FString BoneNames(USkeleton* Skeleton);

	// Clips from another body (a mannequin pack) keep only their rotations on this skeleton: every
	// bone takes its length from the skeleton, but the root, the hips and the IK bones, which move.
	// Returns how many bones were set. Editor only (the caller saves the skeleton).
	UFUNCTION(BlueprintCallable, Category = "SilhouetteDuel")
	static int32 UseSkeletonBoneLengths(USkeleton* Skeleton);

	// Every bone back to the animation's own translations (the import default)
	UFUNCTION(BlueprintCallable, Category = "SilhouetteDuel")
	static int32 UseAnimationBoneLengths(USkeleton* Skeleton);
};
