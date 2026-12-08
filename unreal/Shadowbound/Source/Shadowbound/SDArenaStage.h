#pragma once

#include "CoreMinimal.h"

// The arena the fight stands in, built from the engine's basic shapes: a dark stone floor, a back wall with
// pillars, the invisible walls at the stage's edges (where the fight core stops the fighters: corner
// pressure), a key, a rim and a fill light, and a plain exposure without motion blur
class FSDArenaStage
{
public:
	// HalfWidth: cm from the stage's middle to each edge wall, as the fight core has it
	static void Build(UWorld* World, double HalfWidth);
};
