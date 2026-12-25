#pragma once

#include "CoreMinimal.h"

struct FCompactPose;
struct FPoseContext;

// Keeps the left hand on the grip of a weapon held in both hands. The weapon hangs from the right hand, and a clip
// recorded on a body with other arms leaves the left hand a little beside it. Where the clip has the left fist near
// the grip, the arm reaches the rest of the way and the fist closes round it; where the clip lets go (a cut with one
// hand), the arm is the clip's own. In between it is part of the way, so nothing jumps.
class FSDHandGrip
{
public:
	FSDHandGrip() = default;
	// the grip's two ends as the right hand's bone has them: the pommel's, and the guard's
	// (Reach: the left hand finds it from so many times further away)
	FSDHandGrip(const FVector& InPommel, const FVector& InGuard, double InReach = 1.0) : Pommel(InPommel), Guard(InGuard), Finds(InReach), bHeld(true) {}

	// changes the left arm of `Pose`; Most: no more than this share of the way (0: the clip's own); Reach:
	// it finds the grip from so many times further away
	double Apply(FPoseContext& Pose, double Most = 1.0, double Reach = 1.0) const;   // (how far it went: 0..1)
	// a hand's fingers (Side: 'l' or 'r') as another clip has them; Share: how far, 0..1
	static void Close(FPoseContext& Pose, const FCompactPose& Held, TCHAR Side, double Share);

private:
	// where a fist is and which way it holds a thing (from the little finger to the first)
	struct FFist
	{
		FVector At = FVector::ZeroVector;
		FVector Along = FVector::UpVector;
	};
	// how much of the way the hand goes: all of it near the grip, none far from it or held across it
	static double Share(double Away, double Aligned);
	// the place on the grip for the left fist: below the right one
	FVector PlaceFor(const FVector& Left, const FVector& Right, const FVector& Low, const FVector& High) const;

	FVector Pommel = FVector::ZeroVector;
	FVector Guard = FVector::ZeroVector;
	double Finds = 1.0;
	bool bHeld = false;
};
