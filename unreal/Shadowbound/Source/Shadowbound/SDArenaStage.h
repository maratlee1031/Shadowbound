#pragma once

#include "CoreMinimal.h"
#include "SDFightStage.h"

// The arena the fight stands in, built from the engine's basic shapes: a dark stone floor, a back wall with
// pillars, the invisible walls at the stage's edges (where the fight core stops the fighters: corner
// pressure), a key, a rim and a fill light, and a plain exposure without motion blur. The stage when no
// other place is asked for, or its map is not there.
class FSDArenaStage : public FSDFightStage
{
public:
	virtual FString Describe() const override { return TEXT("arena"); }

protected:
	virtual bool Build(UWorld* World, double HalfWidth) override;
};
