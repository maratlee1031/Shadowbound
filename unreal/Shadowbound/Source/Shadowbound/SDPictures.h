#pragma once

#include "CoreMinimal.h"

// Testing: pictures of a run. The game only copies the picture and goes on; packing it into a file, the slow part, is done by
// the other processors. The game waits for the last of them before it closes.
class FSDPictures
{
public:
	static void Take(const FString& File, bool bWithUi);

private:
	static void Keep(int32 Width, int32 Height, const TArray<FColor>& Colours);
	static void WaitFor(int32 Most);   // till no more than `Most` are still being packed
};
