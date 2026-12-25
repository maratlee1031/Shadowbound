#include "SDHandGrip.h"

#include "Animation/AnimNodeBase.h"
#include "BonePose.h"
#include "TwoBoneIK.h"

namespace
{
constexpr double kNear = 14.0;          // cm from the grip: the hand is meant to be on it ...
constexpr double kFar = 26.0;           // ... and here it has let go
constexpr double kFistToFist = 9.5;     // cm between the two fists at least
constexpr double kFromPommel = 4.0;     // cm of the grip left below the fist
constexpr double kIntoPalm = 2.5;       // cm from the back of the hand to what it holds
}

double FSDHandGrip::Share(double Away, double Aligned)
{
	const double Close = 1.0 - FMath::SmoothStep(kNear, kFar, Away);
	return Close * FMath::SmoothStep(0.2, 0.6, Aligned);
}

FVector FSDHandGrip::PlaceFor(const FVector& Left, const FVector& Right, const FVector& Low, const FVector& High) const
{
	const FVector Up = (High - Low).GetSafeNormal();
	const double Most = ((Right - Low) | Up) - kFistToFist;
	return Low + Up * FMath::Clamp((Left - Low) | Up, kFromPommel, FMath::Max(kFromPommel, Most));
}

double FSDHandGrip::Apply(FPoseContext& Pose, double Most, double Reach) const
{
	if (!bHeld)
	{
		return 0.0;
	}
	const FBoneContainer& Bones = Pose.Pose.GetBoneContainer();
	FCSPose<FCompactPose> CS;
	CS.InitPose(Pose.Pose);
	bool bAll = true;
	auto Bone = [&](const TCHAR* Name)
	{
		const int32 Mesh = Bones.GetPoseBoneIndexForBoneName(FName(Name));
		const FCompactPoseBoneIndex I = Mesh == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Mesh));
		bAll &= I.GetInt() >= 0;
		return I;
	};
	const FCompactPoseBoneIndex Shoulder = Bone(TEXT("upperarm_l")), Elbow = Bone(TEXT("lowerarm_l")), Wrist = Bone(TEXT("hand_l"));
	const FCompactPoseBoneIndex First = Bone(TEXT("index_01_l")), Middle = Bone(TEXT("middle_01_l")), Little = Bone(TEXT("pinky_01_l"));
	const FCompactPoseBoneIndex Other = Bone(TEXT("hand_r")), OtherMiddle = Bone(TEXT("middle_01_r"));
	if (!bAll)
	{
		return 0.0;
	}
	const FTransform Right = CS.GetComponentSpaceTransform(Other);
	const FVector Low = Right.TransformPosition(Pommel), High = Right.TransformPosition(Guard);
	const FVector Up = (High - Low).GetSafeNormal();
	FTransform Upper = CS.GetComponentSpaceTransform(Shoulder), Lower = CS.GetComponentSpaceTransform(Elbow), Hand = CS.GetComponentSpaceTransform(Wrist);

	FFist Fist;
	Fist.Along = (CS.GetComponentSpaceTransform(First).GetLocation() - CS.GetComponentSpaceTransform(Little).GetLocation()).GetSafeNormal();
	const FVector ToKnuckles = CS.GetComponentSpaceTransform(Middle).GetLocation() - Hand.GetLocation();
	const FVector Back = FVector::VectorPlaneProject(ToKnuckles, Fist.Along).GetSafeNormal() ^ Fist.Along;
	Fist.At = Hand.GetLocation() + 0.8 * ToKnuckles - kIntoPalm * Back;

	const FVector Place = PlaceFor(Fist.At, CS.GetComponentSpaceTransform(OtherMiddle).GetLocation(), Low, High);
	const double Part = Most * Share(FVector::Dist(Fist.At, Place) / (Reach * Finds), Fist.Along | Up);
	if (Part <= 0.0)
	{
		return 0.0;
	}
	// the hand turned to hold along the grip, then brought to it
	const FQuat Turn = FQuat::Slerp(FQuat::Identity, FQuat::FindBetweenNormals(Fist.Along, Up), Part);
	const FQuat HandTurn = Turn * Hand.GetRotation();
	const FVector FromFist = Turn.RotateVector(Hand.GetLocation() - Fist.At);
	const FVector Want = FMath::Lerp(Fist.At, Place, Part) + FromFist;
	const FVector Bend = Lower.GetLocation();
	AnimationCore::SolveTwoBoneIK(Upper, Lower, Hand, Bend, Want, false, 1.0, 1.0);
	Hand.SetRotation(HandTurn);

	TArray<FBoneTransform> Set;
	Set.Add(FBoneTransform(Shoulder, Upper));
	Set.Add(FBoneTransform(Elbow, Lower));
	Set.Add(FBoneTransform(Wrist, Hand));
	Set.Sort(FCompareBoneTransformIndex());
	CS.SafeSetCSBoneTransforms(Set);
	FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(MoveTemp(CS), Pose.Pose);
	return Part;
}

void FSDHandGrip::Close(FPoseContext& Pose, const FCompactPose& Held, TCHAR Side, double Share)
{
	const FBoneContainer& Bones = Pose.Pose.GetBoneContainer();
	const FString End = FString(TEXT("_")) + Side;
	for (FCompactPoseBoneIndex I : Pose.Pose.ForEachBoneIndex())
	{
		const FString Name = Bones.GetReferenceSkeleton().GetBoneName(Bones.MakeMeshPoseIndex(I).GetInt()).ToString();
		if (!Name.EndsWith(End))
		{
			continue;
		}
		for (const TCHAR* Finger : {TEXT("thumb_"), TEXT("index_"), TEXT("middle_"), TEXT("ring_"), TEXT("pinky_")})
		{
			if (Name.StartsWith(Finger))
			{
				Pose.Pose[I].SetRotation(FQuat::Slerp(Pose.Pose[I].GetRotation(), Held[I].GetRotation(), Share));
				break;
			}
		}
	}
}
