#include "SDCutBody.h"

#include "AnimationRuntime.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "SDFateStage.h"
#include "SDGoreBits.h"

namespace
{
	const FName kOver(TEXT("spine_02"));    // the lowest bone over the cut: it goes through this one's joint
	constexpr double kSmall = 0.001;        // what the bones left out are shrunk to
	// the cut's two faces (of the engine's 1 m sphere), and how far (cm) from the joint the skin is still as wide as a waist
	const FVector kFace(0.225, 0.29, 0.045);
	constexpr double kUp = 5.0;
	constexpr double kDown = 5.5;
	constexpr float kLumps = 1.6f;
}

ASDCutBody::ASDCutBody()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Tags.AddUnique(USDFateStage::KeepTag);
}

ASDCutBody* ASDCutBody::Cut(USkeletalMeshComponent& From)
{
	const int32 Over = From.GetBoneIndex(kOver);
	ASDCutBody* Out = Over > 0 && From.GetSkeletalMeshAsset() ? From.GetWorld()->SpawnActor<ASDCutBody>() : nullptr;
	if (!Out)
	{
		return nullptr;
	}
	Out->Body = &From;
	const FReferenceSkeleton& Bones = From.GetSkeletalMeshAsset()->GetRefSkeleton();
	Out->Above.SetNumZeroed(Bones.GetNum());
	for (int32 i = 0; i < Bones.GetNum(); ++i)
	{
		const int32 Parent = Bones.GetParentIndex(i);
		Out->Above[i] = i == Over || (Parent != INDEX_NONE && Out->Above[Parent]);
	}
	UPoseableMeshComponent* Copy = NewObject<UPoseableMeshComponent>(Out);
	Copy->SetSkinnedAssetAndUpdate(From.GetSkeletalMeshAsset());
	Copy->SetupAttachment(Out->RootComponent);
	Copy->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Copy->RegisterComponent();
	for (int32 m = 0; m < From.GetNumMaterials(); ++m)
	{
		Copy->SetMaterial(m, From.GetMaterial(m));
	}
	Copy->LightingChannels = From.LightingChannels;
	Out->Legs = Copy;
	Out->Whole = From.GetComponentSpaceTransforms();
	// what hangs on the legs goes with them. (What is moved by the body's own bones: by how high it is as the models stand)
	const double Waist = FAnimationRuntime::GetComponentSpaceTransformRefPose(Bones, Over).GetLocation().Z;
	const TArray<TObjectPtr<USceneComponent>> Hung = From.GetAttachChildren();   // (a copy: they leave it)
	for (USceneComponent* Thing : Hung)
	{
		const int32 On = From.GetBoneIndex(From.GetSocketBoneName(Thing->GetAttachSocketName()));
		USkinnedMeshComponent* Follower = Cast<USkinnedMeshComponent>(Thing);
		const bool bPosed = Follower && Follower->LeaderPoseComponent.Get() == &From && Follower->GetSkinnedAsset();
		if (bPosed ? Follower->GetSkinnedAsset()->GetBounds().Origin.Z < Waist - 10.0 : On > 0 && !Out->Above[On])
		{
			if (bPosed)
			{
				Follower->SetLeaderPoseComponent(Copy, true);
			}
			Thing->AttachToComponent(Copy, FAttachmentTransformRules::KeepRelativeTransform, Thing->GetAttachSocketName());
			Out->Worn.Add(Thing);
		}
	}
	for (int32 i = 0; i < 2; ++i)
	{
		Out->Ends.Add(ASDGoreBits::Face(*Out, ASDGoreBits::ELook::Waist, kLumps));
	}
	Out->Posed = From.RegisterOnBoneTransformsFinalizedDelegate(FOnBoneTransformsFinalizedMultiCast::FDelegate::CreateUObject(Out, &ASDCutBody::TakeOff));
	Out->TakeOff();
	Out->Show();
	return Out;
}

void ASDCutBody::Part(const FVector& By, double Degrees, double Seconds)
{
	Apart = By;
	Turns = Degrees;
	Lasts = FMath::Max(0.05, Seconds);
	Since = 0.0;
}

USceneComponent* ASDCutBody::LegsCut() const
{
	return Ends.IsValidIndex(1) ? Ends[1].Get() : nullptr;
}

void ASDCutBody::TakeOff()
{
	USkeletalMeshComponent* From = Body.Get();
	const int32 Over = From ? From->GetBoneIndex(kOver) : INDEX_NONE;
	if (Over == INDEX_NONE)
	{
		return;
	}
	// (the pose that is drawn: the engine hands out only the one being worked on, which may be another)
	TArray<FTransform>& Pose = const_cast<TArray<FTransform>&>(From->GetComponentSpaceTransforms());
	if (Pose.Num() != Above.Num())
	{
		return;
	}
	// (a pose that has had its legs taken already is not looked at again)
	const FTransform Point(FQuat::Identity, Pose[Over].GetLocation(), FVector(kSmall));
	const int32 Hips = From->GetBoneIndex(TEXT("pelvis"));
	if (Hips == INDEX_NONE || Pose[Hips].GetScale3D().X < 0.5)
	{
		return;
	}
	Whole = Pose;
	for (int32 i = 0; i < Pose.Num(); ++i)
	{
		if (!Above[i])
		{
			Pose[i] = Point;
		}
	}
	From->MarkRenderDynamicDataDirty();
}

void ASDCutBody::Show()
{
	USkeletalMeshComponent* From = Body.Get();
	if (!From || Whole.Num() != Above.Num() || Legs->BoneSpaceTransforms.Num() != Whole.Num())
	{
		return;
	}
	const FReferenceSkeleton& Bones = From->GetSkeletalMeshAsset()->GetRefSkeleton();
	const int32 Over = From->GetBoneIndex(kOver);
	const FTransform Point(FQuat::Identity, Whole[Over].GetLocation(), FVector(kSmall));
	for (int32 i = 0; i < Whole.Num(); ++i)
	{
		const int32 Parent = Bones.GetParentIndex(i);
		if (!Above[i])
		{
			Legs->BoneSpaceTransforms[i] = Parent == INDEX_NONE ? Whole[i] : Whole[i].GetRelativeTransform(Whole[Parent]);
		}
		else
		{
			Legs->BoneSpaceTransforms[i] = i == Over ? Point.GetRelativeTransform(Whole[Parent]) : FTransform::Identity;
		}
	}
	const FTransform Placed = From->GetComponentTransform();
	const FVector Joint = Placed.TransformPosition(Whole[Over].GetLocation());
	const auto At = [&](const TCHAR* Bone) { return Placed.TransformPosition(Whole[FMath::Max(0, From->GetBoneIndex(Bone))].GetLocation()); };
	// (the way of the spine there, and the front of each part: from its two shoulders, its two hips)
	const FVector UpTo = (At(TEXT("spine_03")) - Joint).GetSafeNormal(1e-4, FVector::UpVector);
	const FVector DownTo = (At(TEXT("pelvis")) - Joint).GetSafeNormal(1e-4, FVector::DownVector);
	const FVector Shoulders = At(TEXT("upperarm_r")) - At(TEXT("upperarm_l")), Hips = At(TEXT("thigh_r")) - At(TEXT("thigh_l"));
	const double U = FMath::Clamp(Since / Lasts, 0.0, 1.0);
	const double Gone = 1.0 - FMath::Square(1.0 - U);
	const FQuat Turn(FVector::UpVector, FMath::DegreesToRadians(Turns * Gone));
	const FVector Off = Apart * Gone;
	const FMatrix Now = Placed.ToMatrixWithScale() * FTranslationMatrix(-Joint) * FQuatRotationMatrix(Turn) * FTranslationMatrix(Joint + Off);
	Legs->SetWorldTransform(FTransform(Now));
	Legs->RefreshBoneTransforms();
	AtUpper = Joint + UpTo * kUp;
	AtLower = Joint + Off + Turn.RotateVector(DownTo * kDown);
	if (Ends.Num() == 2 && Ends[0] && Ends[1])
	{
		// (its X to the front: the spine is seen at the back of it)
		Ends[0]->SetWorldTransform(FTransform(FRotationMatrix::MakeFromZY(-UpTo, Shoulders).ToQuat(), AtUpper, kFace));
		Ends[1]->SetWorldTransform(FTransform(Turn * FRotationMatrix::MakeFromZY(-DownTo, -Hips).ToQuat(), AtLower, kFace));
	}
}

void ASDCutBody::Advance(double Seconds)
{
	Since += FMath::Max(0.0, Seconds);
	Show();
}

void ASDCutBody::PutBack()
{
	if (USkeletalMeshComponent* From = Body.Get())
	{
		From->UnregisterOnBoneTransformsFinalizedDelegate(Posed);   // (its next pose has them again)
		for (const TWeakObjectPtr<USceneComponent>& Thing : Worn)
		{
			if (Thing.IsValid())
			{
				USkinnedMeshComponent* Follower = Cast<USkinnedMeshComponent>(Thing.Get());
				if (Follower && Follower->LeaderPoseComponent.Get() == Legs)
				{
					Follower->SetLeaderPoseComponent(From, true);
				}
				Thing->AttachToComponent(From, FAttachmentTransformRules::KeepRelativeTransform, Thing->GetAttachSocketName());
			}
		}
	}
	Destroy();
}
