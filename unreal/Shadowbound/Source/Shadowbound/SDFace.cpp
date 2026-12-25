#include "SDFace.h"

#include "Animation/AnimNodeBase.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"

namespace
{
	constexpr double kJawTurn = 13.0;   // degrees it opens at most
	constexpr double kNod = 1.8;        // degrees the head goes down with a word that counts ...
	constexpr double kMaskNod = 3.4;    // ... and that of a mask without a face, which has nothing else to speak with

	// where a bone goes (cm; X: to the model's left, Y: ahead, Z: up) for each of what a face does
	struct FMove
	{
		const TCHAR* Bone;
		FVector Open, Wide, Round, Brow, Blink;
	};
	const FVector kNone = FVector::ZeroVector;
	const FMove kMoves[] = {
		{TEXT("L_lip_corner"), {-0.1, 0.0, -0.55}, {0.4, -0.15, 0.1}, {-0.6, 0.3, 0.0}, kNone, kNone},
		{TEXT("R_lip_corner"), {0.1, 0.0, -0.55}, {-0.4, -0.15, 0.1}, {0.6, 0.3, 0.0}, kNone, kNone},
		{TEXT("C_lip_upper_mid"), {0.0, 0.0, 0.12}, {0.0, -0.05, 0.05}, {0.0, 0.35, 0.0}, kNone, kNone},
		{TEXT("L_lip_upper_outer"), {0.0, 0.0, 0.05}, {0.2, -0.05, 0.08}, {-0.3, 0.3, 0.0}, kNone, kNone},
		{TEXT("R_lip_upper_outer"), {0.0, 0.0, 0.05}, {-0.2, -0.05, 0.08}, {0.3, 0.3, 0.0}, kNone, kNone},
		{TEXT("C_lip_lower_mid"), kNone, {0.0, -0.05, 0.0}, {0.0, 0.35, 0.1}, kNone, kNone},
		{TEXT("L_lip_lower_outer"), kNone, {0.2, -0.05, 0.0}, {-0.3, 0.3, 0.1}, kNone, kNone},
		{TEXT("R_lip_lower_outer"), kNone, {-0.2, -0.05, 0.0}, {0.3, 0.3, 0.1}, kNone, kNone},
		{TEXT("C_brow_mid"), kNone, kNone, kNone, {0.0, 0.0, 0.3}, {0.0, 0.0, -0.08}},
		{TEXT("L_brow_mid"), kNone, kNone, kNone, {0.0, 0.0, 0.45}, {0.0, 0.0, -0.1}},
		{TEXT("R_brow_mid"), kNone, kNone, kNone, {0.0, 0.0, 0.45}, {0.0, 0.0, -0.1}},
		{TEXT("L_brow_outer"), kNone, kNone, kNone, {0.0, 0.0, 0.4}, kNone},
		{TEXT("R_brow_outer"), kNone, kNone, kNone, {0.0, 0.0, 0.4}, kNone},
		{TEXT("L_eye_lid_upper_mid"), kNone, kNone, kNone, {0.0, 0.0, 0.08}, {0.0, 0.05, -0.95}},
		{TEXT("R_eye_lid_upper_mid"), kNone, kNone, kNone, {0.0, 0.0, 0.08}, {0.0, 0.05, -0.95}},
		{TEXT("L_eye_lid_lower_mid"), {0.0, 0.0, 0.0}, {0.0, 0.0, 0.06}, kNone, kNone, {0.0, 0.05, 0.12}},
		{TEXT("R_eye_lid_lower_mid"), {0.0, 0.0, 0.0}, {0.0, 0.0, 0.06}, kNone, kNone, {0.0, 0.05, 0.12}},
	};

	FCompactPoseBoneIndex Find(const FBoneContainer& Bones, const TCHAR* Name)
	{
		const int32 Index = Bones.GetPoseBoneIndexForBoneName(Name);
		return Index == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Index));
	}

	// how the bone it hangs from is turned in the model's own space, as the model was made: the face keeps to the head, so
	// that is all it takes to turn "up" into the bone's own numbers
	FQuat ParentTurn(const FBoneContainer& Bones, FCompactPoseBoneIndex Bone)
	{
		FQuat Turn = FQuat::Identity;
		for (FCompactPoseBoneIndex P = Bones.GetParentBoneIndex(Bone); P.IsValid(); P = Bones.GetParentBoneIndex(P))
		{
			Turn = Bones.GetRefPoseTransform(P).GetRotation() * Turn;
		}
		return Turn;
	}
}

sd::story::Speech::Face FSDFace::Of(const USceneComponent* Mesh, sd::story::Speech::Face Now)
{
	TArray<USceneComponent*> Parts;
	if (Mesh)
	{
		Mesh->GetChildrenComponents(true, Parts);
	}
	for (const USceneComponent* Part : Parts)
	{
		const UStaticMeshComponent* Worn = Cast<UStaticMeshComponent>(Part);
		if (Worn && Worn->GetStaticMesh() && Worn->GetStaticMesh()->GetName().Contains(TEXT("Mask")))
		{
			Now.open = Now.wide = 0.0;
			Now.nod *= kMaskNod / kNod;
		}
	}
	return Now;
}

void FSDFace::Apply(FPoseContext& Pose, const sd::story::Speech::Face& Now)
{
	const FBoneContainer& Bones = Pose.Pose.GetBoneContainer();
	const FCompactPoseBoneIndex Jaw = Pose.Pose.GetNumBones() > 0 ? Find(Bones, TEXT("C_jaw")) : FCompactPoseBoneIndex(INDEX_NONE);
	if (const FCompactPoseBoneIndex Head = Now.nod != 0.0 ? Find(Bones, TEXT("head")) : FCompactPoseBoneIndex(INDEX_NONE); Head.IsValid())
	{
		// (the neck takes a third of it)
		const double Turn = FMath::DegreesToRadians(-(Jaw.IsValid() ? kNod : kMaskNod) * Now.nod);
		const FCompactPoseBoneIndex Neck = Find(Bones, TEXT("neck_01"));
		for (const TPair<FCompactPoseBoneIndex, double>& Part : {MakeTuple(Head, Neck.IsValid() ? 0.67 : 1.0), MakeTuple(Neck, 0.33)})
		{
			if (Part.Key.IsValid())
			{
				FTransform& Bone = Pose.Pose[Part.Key];
				Bone.SetRotation((FQuat(ParentTurn(Bones, Part.Key).UnrotateVector(FVector::XAxisVector), Turn * Part.Value) * Bone.GetRotation()).GetNormalized());
			}
		}
	}
	if (!Jaw.IsValid() || (Now.open <= 0.0 && Now.brow <= 0.0 && Now.blink <= 0.0 && Now.wide == 0.0))
	{
		return;
	}
	// the chin down, about the hinge below the ears: about the body's side (X)
	const FVector Side = ParentTurn(Bones, Jaw).UnrotateVector(FVector::XAxisVector);
	FTransform& Chin = Pose.Pose[Jaw];
	Chin.SetRotation((FQuat(Side, FMath::DegreesToRadians(-kJawTurn * Now.open)) * Chin.GetRotation()).GetNormalized());
	for (const FMove& M : kMoves)
	{
		const FCompactPoseBoneIndex Bone = Find(Bones, M.Bone);
		if (Bone.IsValid())
		{
			const FVector Way = M.Open * Now.open + M.Wide * FMath::Max(Now.wide, 0.0) + M.Round * FMath::Max(-Now.wide, 0.0) + M.Brow * Now.brow + M.Blink * Now.blink;
			Pose.Pose[Bone].AddToTranslation(ParentTurn(Bones, Bone).UnrotateVector(Way));
		}
	}
}
