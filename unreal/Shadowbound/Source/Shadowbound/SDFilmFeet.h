#pragma once

#include "CoreMinimal.h"

class UAnimSequence;
struct FPoseContext;

// Walks in the story's films: the clips are made on one body, and on another, with other legs, the feet would hang over the
// floor, sink into it or slide. Here each foot is put where the clip has it (as many times as far as this body's hips go,
// as high over the floor), the knee bends as it must, and the hips come down when a leg does not reach.
class FSDFilmFeet
{
public:
	// (nothing, for a clip that does not walk)
	static void Apply(FPoseContext& Pose, const UAnimSequence& Clip, double Time);
};
