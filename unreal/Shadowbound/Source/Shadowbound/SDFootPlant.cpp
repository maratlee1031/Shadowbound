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
constexpr float kReelFrames = 10.f;   // thrown back by a blow, a step takes this long (MK11: the first foot lands 9-12 frames after the blow, the other 15-18) ...
constexpr float kReelLift = 0.38f;   // ... and lifts the foot so much of its length (up to kMostLift)
constexpr float kReelLeft = 20.f;    // a foot left this far behind a body still on its way steps after it (cm) ...
constexpr float kReelStands = 24.f;  // ... one under a body that has come to rest only when it is this far off
constexpr float kFollowGuard = 0.5f; // a guarding body's foot slides after it: so much of the way behind is left a frame
constexpr float kStillUp = 0.5f;     // a foot on its way is this much of the way left off the floor at least (up to kStepLift)
constexpr float kHoldFar = 40.f;     // in a move, or standing still, a foot on the floor stays there through the clip's own steps,
constexpr float kMoveHigh = 25.f;    // taps and slides: the clips lunge two or three times as far as the body goes (the other
                                     // body in the way), and their footwork, followed or stepped after, reads as the feet
                                     // twitching. The legs take it up instead (the weight going onto the front foot); a foot is
                                     // stepped over only when the clip has it this far off (cm) or the leg can't reach, and let
                                     // go only when the clip lifts it this high (a kick)
constexpr float kDragStep = 1.5f;    // a foot the leg can't reach any more is dragged this far at most (cm): then it steps
constexpr float kQuickest = 12.f;    // a foot near the floor goes at most this fast past the body (cm a frame) ...
constexpr float kQuickLow = 14.f;    // ... (one lower than this, cm) ...
constexpr float kLateFade = 0.45f;   // ... and what it is held back fades so much a frame
constexpr float kFloor = 2.f;        // the ball of a standing foot is never lower than this (cm)
constexpr float kJump = 60.f;        // the body put somewhere else, not moved there (cm in a frame)
constexpr double kLongest = 0.985;   // a leg is never quite straight
constexpr double kHeelMost = 50.0;   // how far the heel comes up before the foot is dragged (degrees)
constexpr double kHeelPace = 6.0;    // how fast it comes up or goes down (a frame)
constexpr double kAnkle = 10.6;      // the ankle this far above the ball: the foot flat on the floor (cm) ...
constexpr double kAnkleUp = 15.0;    // ... a stance with its heel less far up than this means it flat (SHURA's front foot: it looked off the floor)
constexpr double kDownMost = 4.0;    // a foot standing this much higher than the other at most is put down beside it (cm) ...
constexpr double kDownPace = 0.4;    // ... so much a frame
constexpr double kFlatPace = 1.5;    // how fast it is put down or let up again (degrees a frame)
constexpr float kSinkSpare = 0.3f;   // the hips of a standing body go this much lower than its longer leg needs (cm) ...
constexpr float kSinkMost = 4.f;     // ... up to this ...
constexpr float kSinkPace = 0.15f;   // ... so much a frame ...
constexpr float kSinkBack = 0.004f;  // ... and hardly come up again till it moves (each breath would show)
constexpr double kBent = 8.0;        // a knee this far off the leg's line shows by itself which way it points (cm)

FCompactPoseBoneIndex FindBone(const FBoneContainer& Bones, const TCHAR* Name)
{
	const int32 Mesh = Bones.GetPoseBoneIndexForBoneName(FName(Name));
	return Mesh == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Mesh));
}
}

void FSDFootPlant::Stagger(FLeg& Leg, const FVector2D& Clip, const FSDStance& Stance, float Dt)
{
	const FVector2D Goal = Clip + FVector2D(0.0, Stance.Facing * Stance.Thrown);
	Leg.Step = FMath::Min(1.f, Leg.Step + Dt / kReelFrames);
	const float S = Leg.Step;
	Leg.Offset = FMath::Lerp(Leg.Spot, Goal, S * S * (3.f - 2.f * S)) - Clip;
	Leg.Lift = FMath::Min(kMostLift, kReelLift * float((Goal - Leg.Spot).Size())) * FMath::Sin(UE_PI * S);
	if (S >= 1.f)
	{
		Leg.State = EFoot::Planted;
		Leg.Spot = Goal;
	}
}

// One foot, `Dt` fight frames on. `Clip`: where the clip has it on the floor, `Height`: how high.
void FSDFootPlant::Advance(FLeg& Leg, const FLeg& Other, const FVector2D& Clip, float Height, float Speed, const FSDStance& Stance, bool bStill,
	float Moved, float Dt)
{
	const bool bHeld = Leg.State == EFoot::Planted;
	// in a move, or standing still, a foot on the floor stays put whatever the clip does with it on the floor (a
	// bounce, a stance shifting, a blend from one clip to the next): the body not moving, the feet don't. A foot
	// that comes down stands at once (one the clip still moves along the floor would be dragged)
	const bool bHold = !Stance.bReeling && (!Stance.bAtEase || bStill);
	const bool bDown = !Stance.bChoreo && Stance.bOnFeet && (bHold ? Height < (bHeld ? kMoveHigh : kDown)
		: Height < (bHeld ? kUp : kDown) && (Stance.bReeling || Stance.bGuarding || Speed < (bHeld ? kMoved : kStands)));
	Leg.Lift = 0.f;
	if (Leg.State == EFoot::Staggering)
	{
		if (Stance.bReeling && Stance.bOnFeet)
		{
			Stagger(Leg, Clip, Stance, Dt);
			return;
		}
		Leg.State = EFoot::Free;   // (knocked off its feet, or its own master again: back on the clip's way)
		Leg.From = Leg.Offset;
		Leg.Step = 0.f;
	}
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
			// (and off the floor till it is there: where the clip has it may move on, the body lunging, and a foot
			// near the end of its arc would be dragged after it)
			Leg.Lift = FMath::Max(FMath::Min(kMostLift, FMath::Max(FMath::Min(kStepLift, 0.35f * Way), kLongLift * Way)) * FMath::Sin(UE_PI * S),
				FMath::Min(kStepLift, kStillUp * float(Leg.Offset.Size())));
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
			return;
		}
		else if (Stance.bReeling)
		{
			if (Stance.bGuarding)   // (a blocked blow: the feet slide with the body, and stop when it stops)
			{
				Leg.Spot.Y += Moved;
				Leg.Offset = Leg.Spot - Clip;
				return;
			}
			// thrown back by a blow: one foot after the other
			const float Far = float(Leg.Offset.Size()), Enough = FMath::Abs(Stance.Thrown) > kReelLeft ? kReelLeft : kReelStands;
			if (Far > Enough && Other.State != EFoot::Staggering)
			{
				Leg.State = EFoot::Staggering;
				Leg.Step = 0.f;
			}
			return;
		}
		else
		{
			const float Along = float(Leg.Offset.Y) * Stance.Facing;   // (behind the body: negative)
			const float Off = FMath::Max(Along < 0.f ? -Along / kBehind : Along / kAhead, float(FMath::Abs(Leg.Offset.X)) / kAhead);
			const bool bTooFar = bHold ? Leg.Offset.Size() > kHoldFar * (Other.State == EFoot::Stepping ? kBoth : 1.f)
				: Off > (Other.State == EFoot::Stepping ? kBoth : 1.f);
			if (bTooFar)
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
	}
	else if (Stance.bOnFeet && !Stance.bReeling && Height < kUp)
	{
		// a foot the clip swings along the floor (a guard's shuffle, a quick turn in a move) clears it: a low step, not a drag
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
	const float Moved = Stance.X - LastX;
	if (Dt < 0.f || Dt > 6.f)
	{
		Sunk = SinkTo = 0.f;
	}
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

	const double Lowest = FMath::Min(CS.GetComponentSpaceTransform(Bone[0][3]).GetLocation().Z, CS.GetComponentSpaceTransform(Bone[1][3]).GetLocation().Z);
	TArray<FBoneTransform> Set;
	Sunk = FMath::Clamp(SinkTo, Sunk - kSinkPace * FMath::Max(Dt, 0.f), Sunk + kSinkPace * FMath::Max(Dt, 0.f));
	const FVector Drop(0.0, 0.0, -Sunk);
	const FCompactPoseBoneIndex Pelvis = FindBone(Bones, TEXT("pelvis"));
	if (Sunk > 0.f && Pelvis.GetInt() >= 0)
	{
		FTransform Hips = CS.GetComponentSpaceTransform(Pelvis);
		Hips.AddToTranslation(Drop);
		Set.Add(FBoneTransform(Pelvis, Hips));
	}
	float Needs = 0.f;   // how far the hips should be down for the legs to reach the floor
	bool bAnyStands = false;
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
		const FVector2D Clip(BallAt.X * Stance.Scale, Stance.X + Along * BallAt.Y);
		const float Height = float(BallAt.Z) * Stance.Scale;
		Advance(Leg, Legs[1 - L], Clip, Height, Speed[L], Stance, bStill, Moved, FMath::Max(Dt, 0.f));
		// a foot near the floor never jumps (from where it was shown, past the body)
		const FVector2D Body(0.0, Stance.X);
		Leg.Late *= FMath::Pow(kLateFade, FMath::Max(Dt, 0.f));
		if (Leg.bSeen && Stance.bOnFeet && Height < kQuickLow)
		{
			const FVector2D Went = Clip + Leg.Offset + Leg.Late - Body - Leg.LastRel;
			const float Most = kQuickest * FMath::Max(Dt, 0.f);
			if (Went.Size() > Most)
			{
				Leg.Late -= Went * (1.f - Most / float(Went.Size()));
			}
		}
		Leg.LastRel = Clip + Leg.Offset + Leg.Late - Body;
		Leg.bSeen = true;
		const FVector2D Shift = Leg.Offset + Leg.Late;
		if (Leg.State != EFoot::Free && Stance.bOnFeet)
		{
			Leg.Lift = FMath::Max(Leg.Lift, kFloor - float(BallAt.Z) * Stance.Scale);
		}
		const FVector Rise = Foot.GetLocation() - BallAt;
		double Flat = 0.0, Low = 0.0;
		const bool bStands = Leg.State == EFoot::Planted && Stance.bAtEase && Stance.bOnFeet && bStill;
		if (bStands && BallAt.Z - Lowest < kDownMost)
		{
			Low = BallAt.Z - Lowest;
		}
		if (bStands && Rise.Z > kAnkle + 0.5 && Rise.Z < kAnkleUp)
		{
			Flat = FMath::RadiansToDegrees(FMath::Asin(FMath::Min(1.0, Rise.Z / Rise.Size())) - FMath::Asin(FMath::Min(1.0, kAnkle / Rise.Size())));
		}
		const double Settle = kFlatPace * FMath::Max(Dt, 0.f);
		Leg.Flat = float(FMath::Clamp(Flat, double(Leg.Flat) - Settle, double(Leg.Flat) + Settle));
		const double Sink = kDownPace * FMath::Max(Dt, 0.f);
		Leg.Down = float(FMath::Clamp(Low, double(Leg.Down) - Sink, double(Leg.Down) + Sink));
		if (Sunk <= 0.f && !bStands && Shift.Size() < 0.05 && Leg.Lift < 0.05f && Leg.Heel < 0.1f && Leg.Flat < 0.05f && Leg.Down < 0.05f)
		{
			continue;
		}
		FVector Move(Shift.X / Stance.Scale, Shift.Y / Along, Leg.Lift / Stance.Scale - Leg.Down);
		const FVector Ankle = Foot.GetLocation() - BallAt;   // from the ball of the foot
		// (the leg hangs from the lowered hips, the foot is wanted where it was)
		Thigh.AddToTranslation(Drop);
		Calf.AddToTranslation(Drop);
		Foot.AddToTranslation(Drop);
		const FVector Hip = Thigh.GetLocation();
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
			Heel = FQuat(Across, FMath::DegreesToRadians(double(Leg.Flat) - Degrees));
			Want = BallAt + Move + Heel.RotateVector(Ankle);
			return FVector::Dist(Hip, Want) <= Reach;
		};
		double Up = 0.0;
		const bool bReaches = Raise(0.0);
		if (bStands)
		{
			const double Aside = FVector2D(Want.X - Hip.X, Want.Y - Hip.Y).SizeSquared();
			Needs = FMath::Max(Needs, float(Hip.Z - Want.Z - FMath::Sqrt(FMath::Max(0.0, Reach * Reach - Aside))) + Sunk + kSinkSpare);
			bAnyStands = true;
		}
		if (!bReaches)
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
			// a foot standing where the leg can't reach any more (the body lunging on away from it) isn't dragged
			// along the floor: it steps after the body
			if (Leg.State == EFoot::Planted && !Stance.bGuarding && Dragged.Size() > kDragStep)
			{
				Leg.State = Stance.bReeling ? EFoot::Staggering : EFoot::Stepping;
				Leg.From = Leg.Offset;
				Leg.Step = 0.f;
				Leg.Frames = FMath::Min(kStepFrames + float(Leg.Offset.Size()) / kStepPace, kStepMost);
			}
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
	SinkTo = bAnyStands ? FMath::Clamp(Needs, SinkTo - kSinkBack * FMath::Max(Dt, 0.f), kSinkMost) : 0.f;
	if (Set.Num() == 0)
	{
		return;
	}
	Set.Sort(FCompareBoneTransformIndex());
	CS.SafeSetCSBoneTransforms(Set);
	FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(MoveTemp(CS), Output.Pose);
}
