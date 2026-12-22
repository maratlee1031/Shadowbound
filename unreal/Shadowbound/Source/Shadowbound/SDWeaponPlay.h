#pragma once

#include "CoreMinimal.h"

struct FPoseContext;

// What a clip does with the weapon in the hand, beyond holding it: it is turned over to an ice-pick grip and back, or
// drawn from its scabbard and put back into it. The clips were recorded with a weapon that moves in the hand; the game's
// hangs from the hand's bone, so this says when (seconds of the clip).
struct FSDWeaponPlay
{
	const TCHAR* Clip;
	double TurnFrom, TurnTo;   // it is turned over ...
	double BackFrom, BackTo;   // ... and back again (0: it stays so)
	double InFrom, InTo;       // it is in the scabbard
	double MeetFrom, MeetTo;   // the scabbard is brought to the blade ...
	double LeaveFrom, LeaveTo; // ... and back to the hip

	// nullptr: the clip only holds it
	static const FSDWeaponPlay* Of(const FString& Clip);

	double Turned(double Time) const;    // 0: held as ever, 1: turned over
	double Meeting(double Time) const;   // 0: the scabbard hangs at the hip, 1: it is in line with the blade
	bool IsSheathed(double Time) const { return InTo > InFrom && Time >= InFrom && Time <= InTo; }
	double SinceSheathed(double Time) const { return Time - InFrom; }
};

// A sword's scabbard that is a bone of the model ("Scabbard_Bone"), and the blade in it
class FSDScabbard
{
public:
	static const FName Bone;
	// InHeld: the blade on the right hand's bone, held as ever; InFist: the middle of that fist, X along what it holds
	void SetBlade(const FTransform& InHeld, const FTransform& InFist) { Held = InHeld; Fist = InFist; bOn = true; }
	bool IsOn() const { return bOn; }
	// the blade on the hand's bone, turned over by that share
	static FTransform Turn(const FTransform& Held, const FTransform& Fist, double Share);
	// the blade in the scabbard, on its bone
	static FTransform Rest();
	// moves the scabbard in `Pose` for the clip's moment
	void Apply(FPoseContext& Pose, const FSDWeaponPlay* Play, double Time) const;

private:
	FTransform Held, Fist;
	bool bOn = false;
};
