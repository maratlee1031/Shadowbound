#include "SDShoulderPlate.h"

#include "Animation/AnimNodeBase.h"
#include "BonePose.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
constexpr double kGoesAlong = 0.4;   // of the arm's swing (measured over all of Shura's clips: film_src/plate_try.py)

struct FPlate
{
	const TCHAR* Bone;
	const TCHAR* Collar;
	const TCHAR* Arm;
	const TCHAR* Forearm;
};
constexpr FPlate kPlates[] = {{TEXT("shoulder_plate_bott_l"), TEXT("clavicle_l"), TEXT("upperarm_l"), TEXT("lowerarm_l")}};
}

void FSDShoulderPlate::Apply(FPoseContext& Pose)
{
	static const bool bNone = FParse::Param(FCommandLine::Get(), TEXT("sdnoplate"));
	if (bNone || Pose.Pose.GetNumBones() == 0)
	{
		return;
	}
	const FBoneContainer& Bones = Pose.Pose.GetBoneContainer();
	const auto Find = [&Bones](const TCHAR* Name)
	{
		const int32 Index = Bones.GetPoseBoneIndexForBoneName(FName(Name));
		return Index == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Index));
	};
	for (const FPlate& P : kPlates)
	{
		const FCompactPoseBoneIndex Plate = Find(P.Bone), Collar = Find(P.Collar), Arm = Find(P.Arm), Forearm = Find(P.Forearm);
		if (Plate.GetInt() <= 0 || Collar.GetInt() <= 0 || Arm.GetInt() <= 0 || Forearm.GetInt() <= 0)
		{
			continue;
		}
		// how far the arm is turned from the way the model was made, as the collar bone sees it: a swing, and a roll about the arm
		const FQuat Rest = Bones.GetRefPoseTransform(Arm).GetRotation();
		FQuat Turn = Pose.Pose[Arm].GetRotation() * Rest.Inverse();
		Turn.EnforceShortestArcWith(FQuat::Identity);
		const FVector Along = Rest.RotateVector(Bones.GetRefPoseTransform(Forearm).GetTranslation()).GetSafeNormal();
		FQuat Swing, Roll;
		Turn.ToSwingTwist(Along, Swing, Roll);
		Swing.EnforceShortestArcWith(FQuat::Identity);
		const FQuat Want = FQuat::Slerp(FQuat::Identity, Swing, kGoesAlong);

		FCSPose<FCompactPose> CS;
		CS.InitPose(Pose.Pose);
		const FQuat Body = CS.GetComponentSpaceTransform(Collar).GetRotation();
		const FQuat Back = Body * (Want * Turn.Inverse()) * Body.Inverse();
		const FVector Shoulder = CS.GetComponentSpaceTransform(Arm).GetLocation();
		FTransform At = CS.GetComponentSpaceTransform(Plate);
		At.SetLocation(Shoulder + Back.RotateVector(At.GetLocation() - Shoulder));
		At.SetRotation((Back * At.GetRotation()).GetNormalized());
		// (what hangs from the plate goes along: only its own place under the arm is changed)
		const FTransform Parent = CS.GetComponentSpaceTransform(Bones.GetParentBoneIndex(Plate));
		Pose.Pose[Plate] = At.GetRelativeTransform(Parent);
	}
}
