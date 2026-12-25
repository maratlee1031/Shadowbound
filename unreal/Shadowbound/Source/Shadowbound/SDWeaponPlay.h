#pragma once

#include "CoreMinimal.h"
#include "UObject/WeakObjectPtr.h"

struct FPoseContext;
class UMeshComponent;
class USkeletalMeshComponent;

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
	double Again[4] = {};      // turned over a second time: from, to, back from, to

	// nullptr: the clip only holds it
	static const FSDWeaponPlay* Of(const FString& Clip);

	double Turned(double Time) const;    // 0: held as ever, 1: turned over
	double Meeting(double Time) const;   // 0: the scabbard hangs at the hip, 1: it is in line with the blade
	bool IsSheathed(double Time) const { return InTo > InFrom && Time >= InFrom && Time <= InTo; }
	bool IsDrawing() const { return InTo > InFrom && LeaveFrom >= InTo; }   // (it is in there to be drawn, not put away)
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

// A scabbard that is a thing of its own on the hip, made in the sword's own space: the sword is in it when both are at
// the same place
class FSDSaya
{
public:
	void Hang(UMeshComponent* InOwn, FName InBone);
	bool IsOn() const { return Own.IsValid(); }
	// the blade as the clip has it: on the hand's bone, turned over or not, or in here (bIn: it was, and now is or is not)
	void Follow(const USkeletalMeshComponent& Body, UMeshComponent& Blade, FName Hand, const FTransform& Held, const FTransform& Fist,
		bool& bIn, const FSDWeaponPlay* Play, double Time, bool bAway = false) const;   // (bAway: it is in here whatever the clip does)
	// where it hangs from these hips: neither end of it goes into the floor (it lies flat beside a body that lies)
	FTransform Hung(const FTransform& Hips) const;
	// the blade in here for good
	void Keep(UMeshComponent& Blade) const;

private:
	TWeakObjectPtr<UMeshComponent> Own;
	FTransform AtHip;
	FName Bone;
};
