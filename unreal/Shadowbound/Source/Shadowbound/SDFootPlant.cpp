#include "SDFootPlant.h"

#include "Animation/AnimNodeBase.h"
#include "BonePose.h"
#include "TwoBoneIK.h"

namespace
{
constexpr float kDown = 8.f;         // the ball of a foot this low is on the floor (cm) ...
constexpr float kUp = 10.5f;         // ... and it stays there until the clip lifts it this high
constexpr float kBehind = 34.f;      // how far the body may leave a foot behind it before it steps (cm)
constexpr float kAhead = 22.f;       // the same for a foot left in front, or to the side
constexpr float kBoth = 1.6f;        // while the other foot is in a step: so many times further
constexpr float kMoved = 5.f;        // a foot the clip moves this fast isn't standing (cm a frame) ...
constexpr float kStands = 3.f;       // ... and one it moves slower than this is
constexpr float kStepFrames = 5.f;   // a step takes this long (fight frames) ...
constexpr float kStepPace = 8.f;     // ... and one more for every so many cm ...
constexpr float kStepMost = 12.f;    // ... up to this
constexpr float kStepLift = 7.f;     // and lifts the foot this high (cm) ...
constexpr float kLongLift = 0.18f;   // ... or, a long step, so much of its length ...
constexpr float kMostLift = 16.f;    // ... up to this
constexpr float kSwingLift = 6.f;    // a foot swung along the floor out of a move is lifted this high at most (cm) ...
constexpr float kSwingPace = 0.6f;   // ... so much for every cm a frame it goes faster than a standing one
constexpr float kLetGo = 8.f;        // a lifted foot is back on the clip's way after so many frames
constexpr float kFollowGuard = 0.5f; // a guarding body's foot slides after it: so much of the way behind is left a frame
constexpr float kFollow = 0.95f;     // a reeling body's foot follows along the floor: the same (1 to 2 cm a frame, as MK1's)
constexpr float kFloor = 2.f;        // the ball of a standing foot is never lower than this (cm)
constexpr float kSettleAfter = 18.f; // standing still this long with a foot off the clip's spot: it is set right
constexpr float kSettleFrom = 10.f;  // (when it is off its stance by more than this, cm: less is never seen, a step for it is)
constexpr float kShiftMost = 14.f;   // (or when both feet are off the same way by more than this, cm)
constexpr float kJump = 60.f;        // the body put somewhere else, not moved there (cm in a frame)
constexpr double kLongest = 0.985;   // a leg is never quite straight
constexpr double kHeelMost = 50.0;   // how far the heel comes up before the foot is dragged (degrees)
constexpr double kHeelPace = 6.0;    // how fast it comes up or goes down (a frame)
constexpr double kBent = 8.0;        // a knee this far off the leg's line shows by itself which way it points (cm)

FCompactPoseBoneIndex FindBone(const FBoneContainer& Bones, const TCHAR* Name)
{
	const int32 Mesh = Bones.GetPoseBoneIndexForBoneName(FName(Name));
	return Mesh == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Mesh));
}
}

// One foot, `Dt` fight frames on. `Clip`: where the clip has it on the floor, `Height`: how high.
void FSDFootPlant::Advance(FLeg& Leg, const FLeg& Other, const FVector2D& Clip, float Height, float Speed, const FSDStance& Stance, bool bStill, float Dt)
{
	const bool bHeld = Leg.State == EFoot::Planted;
	// standing still out of a move, a foot on the floor the clip slides along it (into another stance) is set
	// down where it is and stays put till it is stepped over: it isn't dragged
	const bool bSlid = bStill && Stance.bAtEase && !Stance.bReeling;
	const bool bDown = Stance.bOnFeet && Height < (bHeld ? kUp : kDown) && (Stance.bReeling || Stance.bGuarding || bSlid || Speed < (bHeld ? kMoved : kStands));
	Leg.Lift = 0.f;
	if (Leg.State == EFoot::Stepping)
	{
		// (where the clip has the foot may still be going on, out of a blend: the step grows with it)
		const float Gap = float((Leg.Spot - Clip).Size());
		Leg.Frames = FMath::Max(Leg.Frames, FMath::Min(kStepFrames + Gap / kStepPace, kStepMost));
		Leg.Step += Dt / Leg.Frames;
		if (Leg.Step < 1.f && Stance.bOnFeet)
		{
			// from its spot on the floor to where the clip has it now (not from where the clip had it: a body on the
			// move would drag the foot along from the first frame)
			const float S = Leg.Step;
			Leg.Offset = (Leg.Spot - Clip) * (1.f - S * S * (3.f - 2.f * S));
			const float Way = FMath::Max(float(Leg.From.Size()), Gap);
			Leg.Lift = FMath::Min(kMostLift, FMath::Max(FMath::Min(kStepLift, 0.35f * Way), kLongLift * Way)) * FMath::Sin(UE_PI * S);
			return;
		}
		Leg.State = EFoot::Free;
		Leg.Offset *= Leg.Step >= 1.f ? 0.f : 1.f;
		Leg.From = Leg.Offset;
		Leg.Step = 0.f;
	}
	if (Leg.State == EFoot::Planted)
	{
		Leg.Offset = Leg.Spot - Clip;
		if (!bDown)
		{
			Leg.State = EFoot::Free;
			Leg.From = Leg.Offset;
			Leg.Step = 0.f;
		}
		else if (Stance.bGuarding && !bStill)
		{
			// pushed back in its guard, or shoved along by one coming on: both feet slide with the body, a little
			// behind it (MK's block pushback), not a shuffle of steps
			Leg.Offset *= FMath::Pow(kFollowGuard, Dt);
			Leg.Spot = Clip + Leg.Offset;
			Leg.Settled = 0.f;
			return;
		}
		else if (Stance.bReeling)
		{
			Leg.Offset *= FMath::Pow(kFollow, Dt);
			Leg.Spot = Clip + Leg.Offset;
			Leg.Settled = 0.f;
			return;
		}
		else
		{
			Leg.Settled = bStill ? Leg.Settled + Dt : 0.f;
			const float Along = float(Leg.Offset.Y) * Stance.Facing;   // (behind the body: negative)
			const float Off = FMath::Max(Along < 0.f ? -Along / kBehind : Along / kAhead, float(FMath::Abs(Leg.Offset.X)) / kAhead);
			const bool bTooFar = Off > (Other.State == EFoot::Stepping ? kBoth : 1.f);
			// both feet off the clip's spots the same way is the clip's stance only moved under the body: stepping that
			// right shows as a shuffle, so it stays (a foot off the stance is set right, and so is a stance moved far)
			const FVector2D Shared = Other.State == EFoot::Planted ? (Leg.Offset + Other.Offset) * 0.5f : FVector2D::ZeroVector;
			const bool bSettle = Leg.Settled > kSettleAfter && Other.State != EFoot::Stepping
				&& ((Leg.Offset - Shared).Size() > kSettleFrom || Shared.Size() > kShiftMost);
			if (bTooFar || bSettle)
			{
				Leg.State = EFoot::Stepping;
				Leg.From = Leg.Offset;
				Leg.Step = 0.f;
				Leg.Frames = FMath::Min(kStepFrames + float(Leg.Offset.Size()) / kStepPace, kStepMost);
			}
			return;
		}
	}
	Leg.Step = FMath::Min(1.f, Leg.Step + Dt / kLetGo);
	Leg.Offset = Leg.From * (1.f - Leg.Step * Leg.Step * (3.f - 2.f * Leg.Step));
	if (bDown)
	{
		Leg.State = EFoot::Planted;
		Leg.Spot = Clip + Leg.Offset;
		Leg.Settled = 0.f;
	}
	else if (Stance.bOnFeet && Stance.bAtEase && !Stance.bReeling && Height < kUp)
	{
		// walking, a foot the clip swings along the floor (a guard's shuffle) clears it: a low step, not a drag
		Leg.Lift = FMath::Min(kSwingLift, FMath::Max(0.f, Speed - kStands) * kSwingPace);
	}
}

void FSDFootPlant::Apply(FPoseContext& Output, const FSDStance& Stance, float Now, const float (&Speed)[2])
{
	const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
	static const TCHAR* Names[2][4] = {{TEXT("thigh_l"), TEXT("calf_l"), TEXT("foot_l"), TEXT("ball_l")},
									   {TEXT("thigh_r"), TEXT("calf_r"), TEXT("foot_r"), TEXT("ball_r")}};
	const float Dt = Now - At;
	const bool bStill = FMath::Abs(Stance.X - LastX) < 0.3f * FMath::Max(Dt, 0.01f);
	if (At < 0.f || Dt < 0.f || Dt > 6.f || Stance.Facing != LastFacing || FMath::Abs(Stance.X - LastX) > kJump)
	{
		Legs[0] = Legs[1] = FLeg();   // it starts anew from wherever the clip has the feet
	}
	At = Now;
	LastX = Stance.X;
	LastFacing = Stance.Facing;

	FCSPose<FCompactPose> CS;
	CS.InitPose(Output.Pose);
	FCompactPoseBoneIndex Bone[2][4] = {
		{FCompactPoseBoneIndex(INDEX_NONE), FCompactPoseBoneIndex(INDEX_NONE), FCompactPoseBoneIndex(INDEX_NONE), FCompactPoseBoneIndex(INDEX_NONE)},
		{FCompactPoseBoneIndex(INDEX_NONE), FCompactPoseBoneIndex(INDEX_NONE), FCompactPoseBoneIndex(INDEX_NONE), FCompactPoseBoneIndex(INDEX_NONE)}};
	for (int32 L = 0; L < 2; ++L)
	{
		for (int32 B = 0; B < 4; ++B)
		{
			Bone[L][B] = FindBone(Bones, Names[L][B]);
			if (Bone[L][B].GetInt() < 0)
			{
				return;
			}
		}
	}

	TArray<FBoneTransform> Set;
	for (int32 L = 0; L < 2; ++L)
	{
		FTransform Thigh = CS.GetComponentSpaceTransform(Bone[L][0]);
		FTransform Calf = CS.GetComponentSpaceTransform(Bone[L][1]);
		FTransform Foot = CS.GetComponentSpaceTransform(Bone[L][2]);
		FTransform Ball = CS.GetComponentSpaceTransform(Bone[L][3]);
		// the mannequin faces its own +Y, the way the fighter looks along the fight line
		const double Along = Stance.Facing * Stance.Scale;
		const FVector BallAt = Ball.GetLocation();
		FLeg& Leg = Legs[L];
		Advance(Leg, Legs[1 - L], FVector2D(BallAt.X * Stance.Scale, Stance.X + Along * BallAt.Y), float(BallAt.Z) * Stance.Scale,
			Speed[L], Stance, bStill, FMath::Max(Dt, 0.f));
		if (Leg.State != EFoot::Free && Stance.bOnFeet)
		{
			Leg.Lift = FMath::Max(Leg.Lift, kFloor - float(BallAt.Z) * Stance.Scale);
		}
		if (Leg.Offset.Size() < 0.05 && Leg.Lift < 0.05f && Leg.Heel < 0.1f)
		{
			continue;
		}
		FVector Move(Leg.Offset.X / Stance.Scale, Leg.Offset.Y / Along, Leg.Lift / Stance.Scale);
		const FVector Hip = Thigh.GetLocation();
		const FVector Ankle = Foot.GetLocation() - BallAt;   // from the ball of the foot
		const FVector FootAt = Foot.GetLocation();
		// (as long as the clip has it, if that is longer)
		const double Reach = FMath::Max(FVector::Dist(Hip, FootAt),
			kLongest * (FVector::Dist(Hip, Calf.GetLocation()) + FVector::Dist(Calf.GetLocation(), FootAt)));
		// the way the toes point, along the floor
		const FVector Toes = FVector(BallAt.X - FootAt.X, BallAt.Y - FootAt.Y, 0.0).GetSafeNormal(UE_SMALL_NUMBER, FVector(0.0, 1.0, 0.0));
		// too long a way for the leg: the heel comes up, the foot turning over its ball
		const FVector Across = Toes ^ FVector(0.0, 0.0, 1.0);
		FQuat Heel = FQuat::Identity;
		FVector Want = BallAt + Move + Ankle;
		auto Raise = [&](double Degrees)
		{
			Heel = FQuat(Across, FMath::DegreesToRadians(-Degrees));
			Want = BallAt + Move + Heel.RotateVector(Ankle);
			return FVector::Dist(Hip, Want) <= Reach;
		};
		double Up = 0.0;
		if (!Raise(0.0))
		{
			double Low = 0.0;
			Up = kHeelMost;
			for (int32 Try = 0; Try < 12; ++Try)   // just as much as it takes ...
			{
				const double Middle = 0.5 * (Low + Up);
				(Raise(Middle) ? Up : Low) = Middle;
			}
		}
		const double Pace = kHeelPace * FMath::Max(Dt, 0.f);   // ... but never at once: a heel that flicks up and down flickers
		Leg.Heel = float(FMath::Clamp(Up, double(Leg.Heel) - Pace, double(Leg.Heel) + Pace));
		Raise(Leg.Heel);
		// still too long: the foot is dragged along, as far as it must be
		const double Down = Hip.Z - Want.Z;
		const FVector2D Away(Want.X - Hip.X, Want.Y - Hip.Y);
		const double Most = FMath::Sqrt(FMath::Max(0.0, Reach * Reach - Down * Down));
		if (Away.Size() > Most)
		{
			const FVector2D Back = Away * (Most / Away.Size()) - Away;
			Move += FVector(Back.X, Back.Y, 0.0);
			Want += FVector(Back.X, Back.Y, 0.0);
			const FVector2D Dragged(Back.X * Stance.Scale, Back.Y * Along);
			Leg.Offset += Dragged;
			Leg.Spot += Dragged;
		}
		// the knee keeps pointing the way it does, turned as the leg's own line is; one that hardly bends could
		// go either way: over the toes
		const FVector Was = (FootAt - Hip).GetSafeNormal();
		const FVector Is = (Want - Hip).GetSafeNormal();
		const FVector Bend = FVector::VectorPlaneProject(Calf.GetLocation() - Hip, Was);
		const double Unsure = FMath::Clamp(1.0 - Bend.Size() / kBent, 0.0, 1.0) * FMath::Clamp(Move.Size() / kBent, 0.0, 1.0);
		const FVector Points = FQuat::FindBetweenNormals(Was, Is).RotateVector(Bend) + FVector::VectorPlaneProject(Toes, Is) * (kBent * Unsure);
		const FVector Knee = Hip + 0.5 * (Want - Hip) + Points.GetSafeNormal() * 100.0;
		const FQuat FootTurn = Heel * Foot.GetRotation();
		AnimationCore::SolveTwoBoneIK(Thigh, Calf, Foot, Knee, Want, false, 1.0, 1.0);
		Foot.SetRotation(FootTurn);
		Ball.SetLocation(BallAt + Move);
		Set.Add(FBoneTransform(Bone[L][0], Thigh));
		Set.Add(FBoneTransform(Bone[L][1], Calf));
		Set.Add(FBoneTransform(Bone[L][2], Foot));
		Set.Add(FBoneTransform(Bone[L][3], Ball));
	}
	if (Set.Num() == 0)
	{
		return;
	}
	Set.Sort(FCompareBoneTransformIndex());
	CS.SafeSetCSBoneTransforms(Set);
	FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(MoveTemp(CS), Output.Pose);
}
