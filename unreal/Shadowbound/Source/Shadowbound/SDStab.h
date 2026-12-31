#pragma once

#include "CoreMinimal.h"

class UMeshComponent;
class USkeletalMeshComponent;
struct FPoseContext;

// A stab in a two-person move goes through the other's body. The moves were recorded with other weapons on people of one
// size: on these bodies the blade passes beside. While a stab lasts the hand is turned (and brought nearer, the arm
// after it) until the blade's own line goes through the place it is meant for.
struct FSDStab
{
	const TCHAR* Clip;
	TCHAR Hand;           // 'r' or 'l'
	double From, To;      // seconds of the clip the blade is in
	double In, Out;       // seconds the turn takes to come, before From, and to go, after To
	const TCHAR* Bone;    // of the other's body ...
	FVector Off;          // ... and so far from it (cm: ahead of the one who stabs, to the camera, up)
	double Deep;          // the share of the blade's length that is on the near side of it

	double Share(double Time) const;
	// the clip's stab of that hand now (nullptr: none)
	static const FSDStab* Of(const FString& Clip, TCHAR Hand, double Time);
};

// what one hand does for it, over its clip's pose (in the body's own space)
class FSDStabAim
{
public:
	// from where the blade was drawn last: `At` is the place it is to go through, in the world
	void Follow(const USkeletalMeshComponent& Body, const UMeshComponent& Blade, const FVector& At, double Deep, double Share);
	void Rest() { Turn = FQuat::Identity; Move = FVector::ZeroVector; }
	void Apply(FPoseContext& Pose, TCHAR Hand) const;

private:
	FQuat Turn = FQuat::Identity;
	FVector Move = FVector::ZeroVector;
};

// An arm drawn out of a body the way it went in: all of it goes straight back along its own line, whatever the clip has it
// do. The rest of the body is the clip's. (Its shoulder comes off its place for that: only for a camera that has the other
// body before it. A shoulder that stays would have the elbow swing out through them.)
class FSDArmDrawn
{
public:
	// where its upper arm, its forearm and its hand are to be (in the body's own space); InSide: 'r' or 'l'
	void Put(const FTransform (&In)[3], TCHAR InSide) { for (int32 i = 0; i < 3; ++i) At[i] = In[i]; Side = InSide; bClip = false; }
	// ... or as the clip has them, but so far off (its body stands back from them)
	void Off(const FVector& InShift, TCHAR InSide) { Shift = InShift; Side = InSide; bClip = true; }
	void Rest() { Side = 0; Lean = 0.f; }
	// before the back is straightened: where the clip has the arm
	void Take(const FPoseContext& Pose);
	// degrees the back is straightened meanwhile, so that its head is not in the other's shoulder
	float Lean = 0.f;
	void Apply(FPoseContext& Pose) const;

private:
	FTransform At[3];
	FVector Shift = FVector::ZeroVector;
	bool bClip = false;
	TCHAR Side = 0;       // (0: nothing is asked of it)
};
