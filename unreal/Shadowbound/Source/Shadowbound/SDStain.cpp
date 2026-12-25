#include "SDStain.h"

#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	// from one bone to the next, so many cm thick at each
	struct FStretch
	{
		const TCHAR* From;
		const TCHAR* To;
		float Thick, ThickTo;
	};
	const FStretch kStretches[] = {
		{TEXT("hand_r"), TEXT("middle_02_r"), 9.f, 10.f},
		{TEXT("lowerarm_r"), TEXT("hand_r"), 13.f, 10.f},
		{TEXT("upperarm_r"), TEXT("lowerarm_r"), 17.f, 14.f},
		{TEXT("spine_03"), TEXT("neck_01"), 17.f, 13.f},
	};
}

void FSDStain::Put(USkeletalMeshComponent* Body, int32 Parts)
{
	UMaterialInterface* Look = Body && Body->GetSkeletalMeshAsset() && Parts > 0 ? LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/SD/Materials/M_Stain.M_Stain")) : nullptr;
	if (!Look)
	{
		return;
	}
	UMaterialInstanceDynamic* Ink = UMaterialInstanceDynamic::Create(Look, Body);
	const FReferenceSkeleton& Bones = Body->GetSkeletalMeshAsset()->GetRefSkeleton();
	const auto Spot = [&Bones](const TCHAR* Bone, float Thick)
	{
		FTransform T;
		int32 i = Bones.FindBoneIndex(Bone);
		const bool bThere = i != INDEX_NONE;
		for (; i != INDEX_NONE; i = Bones.GetParentIndex(i))
		{
			T = T * Bones.GetRefBonePose()[i];
		}
		const FVector P = T.GetLocation();
		return FLinearColor(P.X, P.Y, P.Z, bThere ? Thick : 0.f);
	};
	for (int32 i = 0; i < FMath::Min(Parts, int32(UE_ARRAY_COUNT(kStretches))); ++i)
	{
		const FStretch& S = kStretches[i];
		Ink->SetVectorParameterValue(*FString::Printf(TEXT("P%d"), i), Spot(S.From, S.Thick));
		Ink->SetVectorParameterValue(*FString::Printf(TEXT("Q%d"), i), Spot(S.To, S.ThickTo));
	}
	Ink->SetScalarParameterValue(TEXT("All"), Parts >= kAll ? 0.93f : 0.f);
	Body->SetOverlayMaterial(Ink);
	if (Parts >= kAll)   // (black all over: the mask and what else it wears as well)
	{
		TInlineComponentArray<UMeshComponent*> Worn(Body->GetOwner());
		for (UMeshComponent* Piece : Worn)
		{
			Piece->SetOverlayMaterial(Ink);
		}
	}
}
