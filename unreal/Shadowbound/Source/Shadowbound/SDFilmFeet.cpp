#include "SDFilmFeet.h"

#include "Animation/AnimNodeBase.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "AnimationRuntime.h"
#include "BonePose.h"
#include "TwoBoneIK.h"

namespace
{
constexpr double kStretch = 0.992;   // of its whole length a leg may be

// where the clip itself has a bone, on the body it was made on
FTransform InClip(const UAnimSequence& Clip, const FReferenceSkeleton& Bones, int32 Bone, double Time)
{
	FTransform Out = FTransform::Identity;
	for (int32 i = Bone; i != INDEX_NONE; i = Bones.GetParentIndex(i))
	{
		FTransform Own;
		Clip.GetBoneTransform(Own, FSkeletonPoseBoneIndex(i), FAnimExtractContext(Time), false);
		Out = Out * Own;
	}
	return Out;
}
}

void FSDFilmFeet::Apply(FPoseContext& Pose, const UAnimSequence& Clip, double Time)
{
	const FString Name = Clip.GetName();
	const USkeleton* Made = Clip.GetSkeleton();
	if (!Made || !(Name.StartsWith(TEXT("Walk_")) || Name.StartsWith(TEXT("Push_")) || Name.StartsWith(TEXT("Set_Off"))) || !Clip.GetPathName().Contains(TEXT("/Acting/")))
	{
		return;
	}
	const FBoneContainer& Bones = Pose.Pose.GetBoneContainer();
	const FReferenceSkeleton& Mine = Bones.GetReferenceSkeleton();
	const FReferenceSkeleton& Theirs = Made->GetReferenceSkeleton();
	FCSPose<FCompactPose> CS;
	CS.InitPose(Pose.Pose);
	const auto Find = [&Bones](const FString& Bone)
	{
		const int32 Mesh = Bones.GetPoseBoneIndexForBoneName(FName(*Bone));
		return Mesh == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Mesh));
	};
	const auto High = [](const FReferenceSkeleton& Of, const FString& Bone)
	{
		return FAnimationRuntime::GetComponentSpaceTransformRefPose(Of, Of.FindBoneIndex(FName(*Bone))).GetLocation().Z;
	};
	const FCompactPoseBoneIndex Hips = Find(TEXT("pelvis"));
	const int32 TheirHips = Theirs.FindBoneIndex(TEXT("pelvis"));
	if (Hips.GetInt() < 0 || TheirHips == INDEX_NONE)
	{
		return;
	}
	const double Scale = High(Mine, TEXT("pelvis")) / FMath::Max(High(Theirs, TEXT("pelvis")), 1.0);   // (as the hips' own way is scaled)
	struct FLeg
	{
		FCompactPoseBoneIndex Thigh, Calf, Foot;
		FTransform T, C, F;
		FVector To;
	};
	TArray<FLeg, TInlineAllocator<2>> Legs;
	double Down = 0.0;
	for (const TCHAR* Side : {TEXT("_l"), TEXT("_r")})
	{
		const FString Foot = FString(TEXT("foot")) + Side;
		FLeg L{Find(FString(TEXT("thigh")) + Side), Find(FString(TEXT("calf")) + Side), Find(Foot)};
		const int32 TheirFoot = Theirs.FindBoneIndex(FName(*Foot));
		if (L.Thigh.GetInt() < 0 || L.Calf.GetInt() < 0 || L.Foot.GetInt() < 0 || TheirFoot == INDEX_NONE)
		{
			return;
		}
		L.T = CS.GetComponentSpaceTransform(L.Thigh);
		L.C = CS.GetComponentSpaceTransform(L.Calf);
		L.F = CS.GetComponentSpaceTransform(L.Foot);
		const FVector There = InClip(Clip, Theirs, TheirFoot, Time).GetLocation();
		L.To = FVector(There.X * Scale, There.Y * Scale, (There.Z - High(Theirs, Foot)) * Scale + High(Mine, Foot));
		const double Long = kStretch * (FVector::Dist(L.T.GetLocation(), L.C.GetLocation()) + FVector::Dist(L.C.GetLocation(), L.F.GetLocation()));
		const double Reach = FMath::Sqrt(FMath::Max(Long * Long - FVector::DistSquaredXY(L.T.GetLocation(), L.To), 1.0));
		Down = FMath::Max(Down, L.T.GetLocation().Z - (L.To.Z + Reach));
		Legs.Add(L);
	}
	TArray<FBoneTransform> Set;
	for (FLeg& L : Legs)
	{
		const FVector Low(0.0, 0.0, -Down);
		L.T.AddToTranslation(Low);
		L.C.AddToTranslation(Low);
		L.F.AddToTranslation(Low);
		const FQuat Turn = L.F.GetRotation();
		// (the knee goes the way it goes in the clip, and a little ahead: a straight leg has no way of its own)
		const FVector Knee = L.C.GetLocation() + FVector(0.0, 6.0, 0.0);
		AnimationCore::SolveTwoBoneIK(L.T, L.C, L.F, Knee, L.To, false, 1.0, 1.0);
		L.F.SetRotation(Turn);
		Set.Add(FBoneTransform(L.Thigh, L.T));
		Set.Add(FBoneTransform(L.Calf, L.C));
		Set.Add(FBoneTransform(L.Foot, L.F));
	}
	if (Down > 0.0)
	{
		// (first the hips alone, with all they carry)
		FTransform Body = CS.GetComponentSpaceTransform(Hips);
		Body.AddToTranslation(FVector(0.0, 0.0, -Down));
		CS.SafeSetCSBoneTransforms({FBoneTransform(Hips, Body)});
	}
	Set.Sort(FCompareBoneTransformIndex());
	CS.SafeSetCSBoneTransforms(Set);
	FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(MoveTemp(CS), Pose.Pose);
}
