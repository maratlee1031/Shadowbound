#pragma once

#include "CoreMinimal.h"
#include "SDCoreIncludes.h"

struct FPoseContext;
class USceneComponent;

// Moves a face (sd::story::Speech::Face): the jaw, the lips, the brows and the eyelids. Our clips were recorded without
// faces, but the Paragon heroes all have the same small bones for one; a model without them (a helmet) stays as it is.
struct FSDFace
{
	static void Apply(FPoseContext& Pose, const sd::story::Speech::Face& Now);
	// what is left of it behind a mask that hangs on the head (Mesh: the body): the mouth stays shut, the head says more
	static sd::story::Speech::Face Of(const USceneComponent* Mesh, sd::story::Speech::Face Now);
};
