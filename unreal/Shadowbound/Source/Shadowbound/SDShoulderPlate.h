#pragma once

#include "CoreMinimal.h"

struct FPoseContext;

// Some models carry a big shoulder plate on a bone of its own that hangs from the upper arm: with every raised or
// crossed arm the whole plate turns into the chest and the neck. Here it goes along with only a part of the arm's
// swing and none of its roll, so that it stays on the shoulder. The arm itself is left as the clip has it.
class FSDShoulderPlate
{
public:
	// (nothing, on a model without such a plate)
	static void Apply(FPoseContext& Pose);
};
