#pragma once

#include "CoreMinimal.h"

// -sdtextures=file (testing): how fine each texture was asked for while the game ran, written when it ends. The engine works
// out for each what the picture needs (its size on the screen) and streams in no more than that: what was never asked for
// is never seen. With r.Streaming.Boost=6 a run at 640x360 asks for what one at 3840x2160 would. (Tools/limit_textures.py)
class FSDTextureUse
{
public:
	// from the start of the game, whatever it shows, if the switch is there
	static void Start();

private:
	void Look();
	void Write() const;

	struct FUse
	{
		int32 Full = 0;       // its longer side, all of it
		int32 Asked = 0;      // and as much of it as was asked for at most
		bool bStreams = false;
	};
	FString File;
	TMap<FName, FUse> Uses;
	int64 MostNeeded = 0;     // bytes of textures, at once; more than the pool has: less was asked for than needed
	int64 Pool = 0;
};
