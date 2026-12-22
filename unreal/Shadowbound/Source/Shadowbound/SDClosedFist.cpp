#include "SDClosedFist.h"

#include "Animation/AnimNodeBase.h"
#include "BonePose.h"

namespace
{
// how far each joint of a finger is bent from straight ahead, towards the palm (degrees)
constexpr double kBend[3] = {62.0, 148.0, 205.0};
constexpr double kLittleMore = 7.0;    // each finger after the first a little more: the grip gets thinner in them
const TCHAR* const kFingers[4] = {TEXT("index"), TEXT("middle"), TEXT("ring"), TEXT("pinky")};
}

void FSDClosedFist::Apply(FPoseContext& Pose) const
{
	FCompactPose& Bones = Pose.Pose;
	const FBoneContainer& All = Bones.GetBoneContainer();
	const auto Find = [&](const FString& Name)
	{
		const int32 Mesh = All.GetPoseBoneIndexForBoneName(FName(*(Name + Side)));
		return Mesh == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : All.MakeCompactPoseIndex(FMeshPoseBoneIndex(Mesh));
	};
	const FCompactPoseBoneIndex Hand = Find(TEXT("hand"));
	if (Hand.GetInt() == INDEX_NONE)
	{
		return;
	}
	// a bone in the hand's space, the model standing as it was made
	const auto Rest = [&](FCompactPoseBoneIndex Bone)
	{
		FTransform At = FTransform::Identity;
		while (Bone.GetInt() != INDEX_NONE && Bone != Hand)
		{
			At = At * Bones.GetRefPose(Bone);
			Bone = Bones.GetParentBoneIndex(Bone);
		}
		return At;
	};
	FCompactPoseBoneIndex Joint[5][3] = {{Hand, Hand, Hand}, {Hand, Hand, Hand}, {Hand, Hand, Hand}, {Hand, Hand, Hand}, {Hand, Hand, Hand}};
	for (int32 f = 0; f < 5; ++f)
	{
		for (int32 j = 0; j < 3; ++j)
		{
			Joint[f][j] = Find(FString::Printf(TEXT("%s_0%d"), f < 4 ? kFingers[f] : TEXT("thumb"), j + 1));
			if (Joint[f][j].GetInt() == INDEX_NONE)
			{
				return;
			}
		}
	}
	// the hand: across the knuckles from the little finger to the first, the way they point, and out of its back
	const FVector Across = (Rest(Joint[0][0]).GetLocation() - Rest(Joint[3][0]).GetLocation()).GetSafeNormal();
	const FVector Ahead = FVector::VectorPlaneProject(Rest(Joint[1][0]).GetLocation(), Across).GetSafeNormal();
	const FVector Palm = Side == TEXT("_r") ? (Ahead ^ Across) : (Across ^ Ahead);
	const FVector Axis = Ahead ^ Palm;   // turning about it brings the fingers into the palm

	// a bone turned so (in the hand's space), its parent having been turned already
	const auto Turn = [&](int32 f, int32 j, const FQuat& Now, FQuat& Parent)
	{
		if (j == 0)
		{
			// (what lies between the finger and the hand stays as it was made)
			const FCompactPoseBoneIndex Up = Bones.GetParentBoneIndex(Joint[f][0]);
			Parent = FQuat::Identity;
			if (Up != Hand)
			{
				Bones[Up].SetRotation(Bones.GetRefPose(Up).GetRotation());
				Parent = Rest(Up).GetRotation();
			}
		}
		Bones[Joint[f][j]].SetRotation((Parent.Inverse() * Now).GetNormalized());
		Parent = Now;
	};
	for (int32 f = 0; f < 5; ++f)
	{
		FQuat Parent = FQuat::Identity;
		for (int32 j = 0; j < 3; ++j)
		{
			const FTransform Was = Rest(Joint[f][j]);
			// the way this joint points: to the next one (the last as the one before it)
			const int32 From = FMath::Min(j, 1);
			const FVector Points = (Rest(Joint[f][From + 1]).GetLocation() - Rest(Joint[f][From]).GetLocation()).GetSafeNormal();
			FQuat By;
			if (f < 4)
			{
				const double Had = FMath::Atan2(Points | Palm, Points | Ahead);
				const double Want = FMath::DegreesToRadians(kBend[j] + kLittleMore * f);
				By = FQuat(Axis, Want - Had);
			}
			else
			{
				// the thumb: out of the palm, then forward over the fingers
				const FVector To[3] = {0.55 * Ahead + 0.65 * Palm + 0.45 * Across, 0.65 * Ahead + 0.75 * Palm, 0.95 * Ahead + 0.1 * Palm - 0.35 * Across};
				By = FQuat::FindBetweenNormals(Points, To[j].GetSafeNormal());
			}
			Turn(f, j, By * Was.GetRotation(), Parent);
		}
	}
}
