#pragma once

#include "CoreMinimal.h"

class UAnimSequence;
struct FPoseContext;

// a fighter's part in a two-person move: it does it, or it is done to it
enum class ESDPair : uint8 { None, Doer, Done };

// A move of two bodies (a throw, an execution) was recorded on two people of one size. On a body of another build the
// same turns of the joints put the hands elsewhere, and a hip's way along the floor is stretched with the legs: a
// stab passes in front of the other, a grip closes on air. Here the hips go over the floor as they did in the
// recording, and the arms of the one who does the move reach for where the hands were.
class FSDPairFit
{
public:
	// `Pose` is `Clip` at `Time`, on the body that plays it; bHands: the one who does it, not the one it is done to
	static void Apply(FPoseContext& Pose, const UAnimSequence& Clip, double Time, bool bHands);
	// Two recordings show a body under a hail of blows as one short loop: its knees bend and stretch five and ten times a
	// second, which no body does. The moment of the clip to draw instead of Time: the same loop, but slower
	static double Calm(const UAnimSequence& Clip, double Time);

	// A film may ask for the hands elsewhere than they were recorded ("reach" in data/films.json): a stab at the belly
	// goes to the breast, a blade that passes over a body on the floor is turned down into it
	struct FReach
	{
		double From = 0.0, To = 0.0, Ease = 0.1;   // seconds of the clip it is wholly so, and how long it takes to come and go
		FVector Hands = FVector::ZeroVector;       // cm: on, to its right, up
		double In = 0.0;                           // cm each hand comes to the middle
		double Tips = 0.0;                         // degrees the hands are turned, tips down
	};
	// for this clip from now on (none: as recorded)
	static void Reach(const FString& Clip, const TArray<FReach>& All);
};
