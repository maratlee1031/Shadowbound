#include "SDStab.h"

#include "Animation/AnimNodeBase.h"
#include "BonePose.h"
#include "Components/SkeletalMeshComponent.h"
#include "SDBlade.h"
#include "TwoBoneIK.h"

namespace
{
constexpr double kMostTurn = 85.0;   // degrees a wrist gives
constexpr double kMostMove = 45.0;   // cm the hand is brought nearer
}

double FSDStab::Share(double Time) const
{
	const double Came = In > 0.0 ? FMath::SmoothStep(From - In, From, Time) : double(Time >= From);
	const double Went = Out > 0.0 ? FMath::SmoothStep(To, To + Out, Time) : double(Time > To);
	return Came * (1.0 - Went);
}

const FSDStab* FSDStab::Of(const FString& Clip, TCHAR Hand, double Time)
{
	static const FSDStab All[] = {
		// AEGIS runs the other through, and kicks it off the blade
		{TEXT("Protector_Sword_Execution1"), TEXT('r'), 1.07, 1.66, 0.10, 0.06, TEXT("spine_03"), FVector::ZeroVector, 0.5},
		// STILETTO: into the neck, and round with it there
		{TEXT("C_Anim_reversal_finisher_06_1"), TEXT('r'), 0.95, 2.26, 0.08, 0.06, TEXT("neck_01"), FVector::ZeroVector, 0.55},
		// ... low in the back, then the neck from behind
		{TEXT("Frank_Stealth_Kill_Behind_02"), TEXT('r'), 0.50, 0.57, 0.10, 0.08, TEXT("spine_01"), FVector::ZeroVector, 0.6},
		{TEXT("Frank_Stealth_Kill_Behind_02"), TEXT('r'), 0.88, 2.20, 0.08, 0.10, TEXT("neck_01"), FVector::ZeroVector, 0.6},
		// ... into the belly, held close (her two executions)
		{TEXT("C_Anim_finisher_03_1"), TEXT('r'), 1.58, 2.66, 0.08, 0.05, TEXT("spine_02"), FVector::ZeroVector, 0.6},
		{TEXT("C_Frank_Damage_Critical_Assassin"), TEXT('r'), 0.94, 1.30, 0.06, 0.05, TEXT("spine_02"), FVector::ZeroVector, 0.6},
		{TEXT("C_Frank_Damage_Critical_Assassin"), TEXT('r'), 3.04, 3.36, 0.06, 0.08, TEXT("spine_02"), FVector::ZeroVector, 0.6},
		// GEMINI: both blades into the belly, and up with it
		{TEXT("AS_Exeution_01_Seq"), TEXT('r'), 0.20, 0.54, 0.08, 0.04, TEXT("spine_02"), FVector(0.0, 7.0, 0.0), 0.7},
		{TEXT("AS_Exeution_01_Seq"), TEXT('l'), 0.20, 0.54, 0.08, 0.04, TEXT("spine_02"), FVector(0.0, -7.0, 0.0), 0.7},
		// ... down through the shoulders, and over its head
		{TEXT("AS_Exeution_03_Seq"), TEXT('r'), 0.39, 1.31, 0.05, 0.05, TEXT("spine_02"), FVector(0.0, 7.0, 0.0), 0.7},
		{TEXT("AS_Exeution_03_Seq"), TEXT('l'), 0.39, 1.31, 0.05, 0.05, TEXT("spine_02"), FVector(0.0, -7.0, 0.0), 0.7},
	};
	for (const FSDStab& S : All)
	{
		if (S.Hand == Hand && Clip == S.Clip && Time > S.From - S.In && Time < S.To + S.Out) return &S;
	}
	return nullptr;
}

void FSDStabAim::Follow(const USkeletalMeshComponent& Body, const UMeshComponent& Blade, const FVector& At, double Deep, double Share)
{
	FVector Hilt, Tip;
	FSDBlade::Ends(&Blade, Hilt, Tip);
	const FTransform Own = Body.GetComponentTransform();
	auto Local = [&](const FVector& P) { return Own.InverseTransformPosition(Blade.GetComponentTransform().TransformPosition(P)); };
	// (without what was done to it for the picture before)
	const FVector Seen = Local(Hilt), Way = Turn.UnrotateVector((Local(Tip) - Seen).GetSafeNormal());
	const FVector From = Seen - Move, Want = Own.InverseTransformPosition(At) - From;
	if (Want.IsNearlyZero() || Way.IsNearlyZero())
	{
		return;
	}
	FVector Axis;
	double Angle;
	FQuat::FindBetweenNormals(Way, Want.GetSafeNormal()).ToAxisAndAngle(Axis, Angle);
	Turn = FQuat(Axis, FMath::Min(Angle, FMath::DegreesToRadians(kMostTurn)) * Share);
	const double Long = (Local(Tip) - Seen).Size();
	Move = Want.GetSafeNormal() * FMath::Clamp(Want.Size() - Deep * Long, 0.0, kMostMove) * Share;
}

void FSDStabAim::Apply(FPoseContext& Pose, TCHAR Hand) const
{
	if (Turn.IsIdentity() && Move.IsZero())
	{
		return;
	}
	const FBoneContainer& Bones = Pose.Pose.GetBoneContainer();
	auto Find = [&](const TCHAR* Name)
	{
		const int32 Mesh = Bones.GetPoseBoneIndexForBoneName(FName(FString(Name) + TEXT("_") + Hand));
		return Mesh == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Mesh));
	};
	const FCompactPoseBoneIndex Shoulder = Find(TEXT("upperarm")), Elbow = Find(TEXT("lowerarm")), Wrist = Find(TEXT("hand"));
	if (Shoulder.GetInt() < 0 || Elbow.GetInt() < 0 || Wrist.GetInt() < 0)
	{
		return;
	}
	FCSPose<FCompactPose> CS;
	CS.InitPose(Pose.Pose);
	FTransform Upper = CS.GetComponentSpaceTransform(Shoulder), Lower = CS.GetComponentSpaceTransform(Elbow), Palm = CS.GetComponentSpaceTransform(Wrist);
	const FQuat Was = Palm.GetRotation();
	const FVector Bend = Lower.GetLocation();
	AnimationCore::SolveTwoBoneIK(Upper, Lower, Palm, Bend, Palm.GetLocation() + Move, false, 1.0, 1.0);
	Palm.SetRotation(Turn * Was);
	TArray<FBoneTransform> Set = {FBoneTransform(Shoulder, Upper), FBoneTransform(Elbow, Lower), FBoneTransform(Wrist, Palm)};
	Set.Sort(FCompareBoneTransformIndex());
	CS.SafeSetCSBoneTransforms(Set);
	FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(MoveTemp(CS), Pose.Pose);
}

namespace
{
// an arm's three bones in this pose (false: it has none)
bool FindArm(const FPoseContext& Pose, TCHAR Side, FCompactPoseBoneIndex (&Out)[3])
{
	const FBoneContainer& Bones = Pose.Pose.GetBoneContainer();
	const TCHAR* const Names[3] = {TEXT("upperarm"), TEXT("lowerarm"), TEXT("hand")};
	for (int32 i = 0; i < 3; ++i)
	{
		const int32 Mesh = Bones.GetPoseBoneIndexForBoneName(FName(FString(Names[i]) + TEXT("_") + Side));
		if (Mesh == INDEX_NONE)
		{
			return false;
		}
		Out[i] = Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Mesh));
	}
	return Out[0].GetInt() >= 0 && Out[1].GetInt() >= 0 && Out[2].GetInt() >= 0;
}
}

void FSDArmDrawn::Take(const FPoseContext& Pose)
{
	FCompactPoseBoneIndex Arm[3] = {FCompactPoseBoneIndex(INDEX_NONE), FCompactPoseBoneIndex(INDEX_NONE), FCompactPoseBoneIndex(INDEX_NONE)};
	if (!Side || !bClip || !FindArm(Pose, Side, Arm))
	{
		return;
	}
	FCSPose<FCompactPose> CS;
	CS.InitPose(Pose.Pose);
	for (int32 i = 0; i < 3; ++i)
	{
		At[i] = CS.GetComponentSpaceTransform(Arm[i]);
		At[i].AddToTranslation(Shift);
	}
}

void FSDArmDrawn::Apply(FPoseContext& Pose) const
{
	FCompactPoseBoneIndex Arm[3] = {FCompactPoseBoneIndex(INDEX_NONE), FCompactPoseBoneIndex(INDEX_NONE), FCompactPoseBoneIndex(INDEX_NONE)};
	if (!Side || !FindArm(Pose, Side, Arm))
	{
		return;
	}
	FCSPose<FCompactPose> CS;
	CS.InitPose(Pose.Pose);
	TArray<FBoneTransform> Set;
	for (int32 i = 0; i < 3; ++i)
	{
		FTransform Bone = CS.GetComponentSpaceTransform(Arm[i]);
		Bone.SetRotation(At[i].GetRotation());
		Bone.SetLocation(At[i].GetLocation());
		Set.Add(FBoneTransform(Arm[i], Bone));
	}
	Set.Sort(FCompareBoneTransformIndex());
	CS.SafeSetCSBoneTransforms(Set);
	FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(MoveTemp(CS), Pose.Pose);
}
