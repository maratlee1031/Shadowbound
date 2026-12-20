#pragma once

#include "CoreMinimal.h"

// Whether the stage is ready to be seen. Before a round the stage is drawn behind a black picture
// (ISDFightHost::HoldBlack) so it can finish loading out of sight: its textures and meshes streamed in to
// the sharpness the view needs, its shaders compiled (a first run in the editor's game compiles them as
// they are met) and its light settled (the bounced light builds up over its first frames). Only then does
// the fight's view come up out of the black. It never waits longer than kMaxWait: a stage that never
// quite settles still gets shown.
class FSDStageWarmup
{
public:
	// the stage is drawn (behind the black) from now on
	void Start();
	void Advance(float DeltaSeconds);
	// ready to be shown (always, when it was never started)
	bool IsReady() const;

	static constexpr float kSettle = 1.0f;    // seconds drawn at the least: the light settles
	static constexpr float kMaxWait = 8.0f;   // seconds drawn at the most

private:
	// the parts still loading now (textures and meshes streaming in, shaders and assets being built)
	static int32 StillLoading();

	float Drawn = -1.f;    // seconds the stage has been drawn (below 0: not started)
	mutable bool bSaid = false;   // (the log line once)
};
