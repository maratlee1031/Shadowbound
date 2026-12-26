#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR
// How large the stages' textures are packed. A pack brings them at up to 8192 pixels; most of that is finer than any screen
// can show from where the cameras stand, and it made up a third of the download. data/texture_limits.json says for each how
// many of its finest layers (mips) are left out. It is made from what the game asked for (FSDTextureUse), so that nothing
// that is ever shown is missing; the layers that stay are the same as before, and the packs' own files are not touched.
class FSDTextureLimits
{
public:
	// from now on, each texture that is loaded is given its limit (when a package is made; -sdlimits to see it in the editor's game)
	static void Register();

private:
	FSDTextureLimits();
	void Limit(UObject* Loaded) const;

	TMap<FName, int32> Dropped;   // package, layers left out
};
#endif
