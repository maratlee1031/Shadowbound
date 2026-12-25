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
