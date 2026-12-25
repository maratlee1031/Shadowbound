#include "SDCutHead.h"

#include "AnimationRuntime.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "SDFateStage.h"

namespace
{
	const FName kHead(TEXT("head"));
	const TCHAR* const kFlesh = TEXT("/Game/SD/Materials/M_Blood.M_Blood");
	const TCHAR* const kRound = TEXT("/Engine/BasicShapes/Sphere.Sphere");
	const FName kNeck(TEXT("neck_01"));
	const TCHAR* const kPlain = TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial");
	const FLinearColor kBone(0.42f, 0.33f, 0.24f);
	constexpr double kSmall = 0.001;      // what the bones left out are shrunk to
	constexpr double kMiddleUp = 9.0;     // cm from the neck's joint to the head's middle ...
	constexpr double kMiddleOn = 2.0;     // ... and towards the face
	constexpr double kRadius = 10.5;
	constexpr double kNearHead = 40.0;    // cm: what the body wears whose middle is about as high as the head goes with it
	constexpr double kFall = 980.0;       // cm/s2
	constexpr double kBounce = 0.22;
	constexpr double kRub = 0.85;         // of its way along, left after touching the floor
	constexpr double kRolls = 0.9;        // 1/s: how soon it lies still
	// sliding off: it goes this far (cm) over the front of the neck, tipping over it this far (degrees), in this time
	constexpr double kSlideFor = 0.3;
	constexpr double kSlides = 7.5;
	constexpr double kDips = 1.5;
	constexpr double kTips = 38.0;
	constexpr double kTumbles = 7.0;      // rad/s: how fast one that flies off turns over
	constexpr double kClear = 0.35;       // s, till it may touch the body again
	constexpr double kChest = 13.5;       // cm: how thick the body is round its spine, for a head falling past it
	constexpr double kThigh = 9.0;
	constexpr double kOnward = 165.0;     // cm/s, as it leaves the neck
	constexpr double kAside = 60.0;
	constexpr double kShed = 45.0;        // cm/s: how fast it comes off a part of the body it touches in the air ...
	constexpr double kKnocked = 225.0;    // ... and lying on the floor
	// the neck is cut this far (cm) below the head's joint, where it is still as wide as a neck (measured on the six:
	// above that its skin already goes with the jaw), but never as low as the neck's own joint
	constexpr float kFleshDark = 0.05f;
	constexpr double kCutDown = 6.0;
	constexpr double kLeast = 1.5;
	// the cut's two ends: flesh, nearly flat, and the spine in it (of the engine's 1 m sphere)
	const FVector kFleshSize(0.112, 0.112, 0.012);
	const FVector kSpineSize(0.032, 0.032, 0.02);
}

ASDCutHead::ASDCutHead()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Tags.AddUnique(USDFateStage::KeepTag);
}

ASDCutHead* ASDCutHead::Cut(USkeletalMeshComponent& From, double Facing)
{
	USkeletalMeshComponent* Whole = &From;
	const int32 HeadBone = Whole->GetBoneIndex(kHead);
	ASDCutHead* Out = HeadBone != INDEX_NONE ? From.GetWorld()->SpawnActor<ASDCutHead>() : nullptr;
	if (!Out)
	{
		return nullptr;
	}
	Out->Body = &From;
	UPoseableMeshComponent* Copy = NewObject<UPoseableMeshComponent>(Out);
	Copy->SetSkinnedAssetAndUpdate(Whole->GetSkeletalMeshAsset());
	Copy->SetupAttachment(Out->RootComponent);
	Copy->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Copy->RegisterComponent();
	Copy->CopyPoseFromSkeletalComponent(Whole);
	for (int32 m = 0; m < Whole->GetNumMaterials(); ++m)
	{
		Copy->SetMaterial(m, Whole->GetMaterial(m));
	}
	Copy->LightingChannels = Whole->LightingChannels;
	const FTransform Placed = Whole->GetComponentTransform();
	const FTransform Joint = Whole->GetSocketTransform(kHead, RTS_Component);
	// where it is cut
	const FVector Below = Joint.GetLocation() - Whole->GetSocketTransform(kNeck, RTS_Component).GetLocation();
	const FVector Middle = Joint.GetLocation() - Below.GetSafeNormal() * FMath::Clamp(Below.Size() - kLeast, 0.0, kCutDown);
	// every bone that is not the head's or one of its own: a point in the middle of the cut
	TArray<bool> bOfHead;
	bOfHead.SetNumZeroed(Copy->BoneSpaceTransforms.Num());
	const FReferenceSkeleton& Bones = Whole->GetSkeletalMeshAsset()->GetRefSkeleton();
	for (int32 i = 0; i < Copy->BoneSpaceTransforms.Num(); ++i)
	{
		const int32 Parent = Bones.GetParentIndex(i);
		bOfHead[i] = i == HeadBone || (Parent != INDEX_NONE && bOfHead[Parent]);
		if (i == HeadBone)
		{
			Copy->BoneSpaceTransforms[i] = FTransform(Joint.GetRotation(), (Joint.GetLocation() - Middle) / kSmall, FVector(1.0 / kSmall));
		}
		else if (!bOfHead[i])
		{
			Copy->BoneSpaceTransforms[i] = Parent == INDEX_NONE ? FTransform(FQuat::Identity, Middle, FVector(kSmall)) : FTransform::Identity;
		}
	}
	Copy->RefreshBoneTransforms();
	Out->Head = Copy;
	Out->Stands = Placed.ToMatrixWithScale() * Out->Neck().Inverse();
	const FVector Cut = Placed.TransformPosition(Middle);
	Out->Joint = Out->Neck().InverseTransformPosition(Cut);
	const FVector Up = Out->Up();
	const FVector Face(Facing, 0.0, 0.0);
	Out->Way = (Face - Up * (Face | Up)).GetSafeNormal(1e-4, Face);
	Out->Front = Facing;
	Out->At = Placed.TransformPosition(Joint.GetLocation()) + Up * kMiddleUp + Out->Way * kMiddleOn;
	Out->Middle = Out->Neck().InverseTransformPosition(Out->At);
	// (as the models stand unposed: what follows the body's bones has the whole body's bounds)
	const double StandingHead = FAnimationRuntime::GetComponentSpaceTransformRefPose(Bones, HeadBone).GetLocation().Z;
	const TArray<TObjectPtr<USceneComponent>> Hung = Whole->GetAttachChildren();   // (a copy: they leave it)
	for (USceneComponent* Thing : Hung)
	{
		const FName On = Whole->GetSocketBoneName(Thing->GetAttachSocketName());
		USkinnedMeshComponent* Follower = Cast<USkinnedMeshComponent>(Thing);
		const bool bPosed = Follower && Follower->LeaderPoseComponent.Get() == Whole;   // (moved by the body's own bones)
		if (bPosed ? FMath::Abs(Follower->GetSkinnedAsset()->GetBounds().Origin.Z - StandingHead) < kNearHead : On == kHead || Whole->BoneIsChildOf(On, kHead))
		{
			if (bPosed)
			{
				Follower->SetLeaderPoseComponent(Copy, true);
			}
			Thing->AttachToComponent(Copy, FAttachmentTransformRules::KeepRelativeTransform, Thing->GetAttachSocketName());
			Out->Worn.Add(Thing);
		}
	}
	// and the body's own head, the same: a point in the middle of the cut, each time the body has its pose
	Out->Gone = MoveTemp(bOfHead);
	Out->Posed = Whole->RegisterOnBoneTransformsFinalizedDelegate(FOnBoneTransformsFinalizedMultiCast::FDelegate::CreateUObject(Out, &ASDCutHead::TakeOff));
	Out->TakeOff();
	UStaticMesh* Round = LoadObject<UStaticMesh>(nullptr, kRound);
	UMaterialInterface* Flesh = LoadObject<UMaterialInterface>(nullptr, kFlesh);
	UMaterialInterface* Plain = LoadObject<UMaterialInterface>(nullptr, kPlain);
	for (int32 i = 0; Round && Flesh && Plain && i < 4; ++i)   // the neck's flesh and spine, the head's
	{
		UStaticMeshComponent* End = NewObject<UStaticMeshComponent>(Out);
		End->SetupAttachment(Out->RootComponent);
		End->SetMobility(EComponentMobility::Movable);
		End->SetStaticMesh(Round);
		UMaterialInstanceDynamic* Look = UMaterialInstanceDynamic::Create(i % 2 == 0 ? Flesh : Plain, Out);
		Look->SetScalarParameterValue(TEXT("Dark"), kFleshDark);
		Look->SetVectorParameterValue(TEXT("Color"), kBone);
		End->SetMaterial(0, Look);
		End->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		End->SetCastShadow(false);
		End->LightingChannels = Whole->LightingChannels;
		End->RegisterComponent();
		End->SetHiddenInGame(true);   // (nothing of it is seen while the head is still on)
		Out->Ends.Add(End);
	}
	Out->Rest();
	Out->Show();
	return Out;
}

FMatrix ASDCutHead::Neck() const
{
	// (matrices: the body may be mirrored)
	const USkeletalMeshComponent* Whole = Body.Get();
	return Whole->GetSocketTransform(kNeck, RTS_Component).ToMatrixNoScale() * Whole->GetComponentTransform().ToMatrixWithScale();
}

FVector ASDCutHead::Up() const
{
	return FVector(Neck().TransformPosition(Joint) - Neck().GetOrigin()).GetSafeNormal(1e-4, FVector::UpVector);
}

void ASDCutHead::TakeOff()
{
	if (!Body.IsValid())
	{
		return;
	}
	USkeletalMeshComponent* Whole = Body.Get();
	// (the pose that is drawn: the engine hands out only the one being worked on, which may be another)
	TArray<FTransform>& Pose = const_cast<TArray<FTransform>&>(Whole->GetComponentSpaceTransforms());
	const int32 NeckBone = Whole->GetBoneIndex(kNeck);
	if (Pose.Num() != Gone.Num() || !Pose.IsValidIndex(NeckBone))
	{
		return;
	}
	const FTransform Point(FQuat::Identity, Pose[NeckBone].ToMatrixNoScale().TransformPosition(Joint), FVector(kSmall));
	for (int32 i = 0; i < Pose.Num(); ++i)
	{
		if (Gone[i])
		{
			Pose[i] = Point;
		}
	}
	Whole->MarkRenderDynamicDataDirty();
}

void ASDCutHead::Show()
{
	// the head as it stood on the neck, turned since about its middle and carried to where that is
	const FMatrix Now = Rests * FTranslationMatrix(-RestsAt) * FQuatRotationMatrix(Turned) * FTranslationMatrix(At);
	Head->SetWorldTransform(FTransform(Now));
	if (Ends.Num() == 4)
	{
		const FVector NeckUp = Up();
		const FQuat NeckTurn = FQuat::FindBetweenNormals(FVector::UpVector, NeckUp);
		const FVector Stump = Neck().TransformPosition(Joint);
		const FVector HeadUp = Turned.RotateVector(RestsUp);
		const FQuat HeadTurn = FQuat::FindBetweenNormals(FVector::UpVector, HeadUp);
		const FVector Under = At + Turned.RotateVector(RestsJoint - RestsAt);
		Ends[0]->SetWorldTransform(FTransform(NeckTurn, Stump, kFleshSize));
		Ends[1]->SetWorldTransform(FTransform(NeckTurn, Stump + NeckUp * 0.5, kSpineSize));
		Ends[2]->SetWorldTransform(FTransform(HeadTurn, Under, kFleshSize));
		Ends[3]->SetWorldTransform(FTransform(HeadTurn, Under - HeadUp * 0.5, kSpineSize));
	}
}

void ASDCutHead::Rest()
{
	const FMatrix On = Neck();
	Rests = Stands * On;
	RestsAt = On.TransformPosition(Middle);
	RestsJoint = On.TransformPosition(Joint);
	RestsUp = Up();
	const FVector Face(Front, 0.0, 0.0);
	Way = (Face - RestsUp * (Face | RestsUp)).GetSafeNormal(1e-4, Face);
}

void ASDCutHead::Fall(double Aside)
{
	if (Slid < 0.0)
	{
		Slid = 0.0;
		Beside = Aside;
		for (UStaticMeshComponent* End : Ends)
		{
			End->SetHiddenInGame(false);
		}
	}
}

void ASDCutHead::Fly(const FVector& Off)
{
	if (Slid >= 0.0)
	{
		return;
	}
	Rest();
	Fall(Off.Y < 0.0 ? -1.0 : 1.0);
	Slid = kSlideFor;   // (it does not slide first)
	Flown = 0.0;
	At = RestsAt;
	Speed = Off;
	// over and over the way it goes, and a little round
	Spin = FVector::CrossProduct(FVector::UpVector, FVector(Off.X, Off.Y, 0.0).GetSafeNormal(1e-4, FVector(Front, 0.0, 0.0))) * kTumbles + RestsUp * kTumbles * 0.45;
}

void ASDCutHead::KeepOff(const FVector& From, const FVector& To, double Thick)
{
	const FVector On = FMath::ClosestPointOnSegment(At, From, To);
	const double Need = Thick + kRadius;
	FVector Out = At - On;
	if (Out.SizeSquared() >= Need * Need)
	{
		return;
	}
	// always out over the front: never through to the back. On the floor it is knocked aside, not lain upon
	const bool bDown = At.Z < kRadius + 3.0;
	Out = bDown ? FVector(Front, Beside * 0.35, 0.0).GetSafeNormal()
		: (Out.GetSafeNormal() + FVector(Front * 0.9, Beside * 0.25, 0.0)).GetSafeNormal(1e-4, FVector(Front, 0.0, 0.0));
	At = FMath::Lerp(At, On + Out * Need, 0.5);
	const double Into = Speed | Out;
	if (Into < 0.0)
	{
		Speed -= Out * Into * (1.0 + kBounce);
		Speed *= 0.94;
	}
	Speed += Out * FMath::Max(0.0, (bDown ? kKnocked : kShed) - (Speed | Out));
}

void ASDCutHead::Advance(double Seconds)
{
	if (!Body.IsValid() || Seconds <= 0.0)
	{
		return;
	}
	const FVector Across = FVector::CrossProduct(FVector::UpVector, FVector(Front, 0.0, 0.0));   // tipping forward turns about this
	if (Slid < kSlideFor)   // on the neck, and then over its front edge
	{
		Rest();
		const FVector Was = At;
		double U = 0.0;
		if (Slid >= 0.0)
		{
			Slid += Seconds;
			U = FMath::Square(FMath::Clamp(Slid / kSlideFor, 0.0, 1.0));
		}
		Turned = FQuat(Across, FMath::DegreesToRadians(kTips * U));
		// (turned about the front of the cut, not about its middle)
		const FVector Edge = RestsJoint + Way * 5.0;
		At = Edge + Turned.RotateVector(RestsAt - Edge) + Way * kSlides * U - RestsUp * kDips * U;
		if (Slid >= 0.0)
		{
			// (and a little on and aside: it must not come to lie where the neck does)
			Speed = ((At - Was) / Seconds).GetClampedToMaxSize(120.0) + FVector(Front * kOnward, Beside * kAside, 0.0);
			Spin = Across * FMath::DegreesToRadians(2.0 * kTips / kSlideFor);
		}
		Show();
		return;
	}
	const int32 Steps = FMath::Clamp(FMath::CeilToInt(Seconds * 120.0), 1, 8);
	const double Dt = Seconds / Steps;
	Flown += Flown >= 0.0 ? Seconds : 0.0;
	for (int32 n = 0; n < Steps; ++n)
	{
		Speed.Z -= kFall * Dt;
		At += Speed * Dt;
		const bool bDownNow = At.Z < kRadius + 3.0;
		const USkeletalMeshComponent* Whole = Body.Get();
		const auto Bone = [Whole](const TCHAR* Name) { return Whole->GetBoneLocation(Name); };
		if (Flown < 0.0 || Flown > kClear)   // (one that flew off is clear of its own body: it was on it a moment ago)
		{
			KeepOff(Bone(TEXT("spine_03")), Bone(TEXT("pelvis")), kChest);
			const FVector Neck = Bone(TEXT("neck_01"));
			KeepOff(Neck + Up() * 12.0, Bone(TEXT("spine_03")), bDownNow ? kChest + 6.0 : 4.0);
			KeepOff(Bone(TEXT("thigh_l")), Bone(TEXT("calf_l")), kThigh);
			KeepOff(Bone(TEXT("thigh_r")), Bone(TEXT("calf_r")), kThigh);
		}
		if (At.Z < kRadius)
		{
			At.Z = kRadius;
			if (Speed.Z < 0.0)
			{
				const bool bHard = Speed.Z < -70.0;
				Speed = FVector(Speed.X * (bHard ? kRub : 1.0), Speed.Y * (bHard ? kRub : 1.0), bHard ? -Speed.Z * kBounce : 0.0);
			}
			const FVector Along(Speed.X, Speed.Y, 0.0);
			Speed -= Along * FMath::Min(1.0, kRolls * Dt);
			// it rolls the way it goes
			Spin = FMath::Lerp(Spin, FVector::CrossProduct(FVector::UpVector, Along) / kRadius, FMath::Min(1.0, 14.0 * Dt));
		}
		const double Turns = Spin.Size() * Dt;
		if (Turns > 1e-6)
		{
			Turned = FQuat(Spin.GetSafeNormal(), Turns) * Turned;
			Turned.Normalize();
		}
	}
	Show();
}

void ASDCutHead::PutBack()
{
	if (Body.IsValid())
	{
		Body.Get()->UnregisterOnBoneTransformsFinalizedDelegate(Posed);   // (its next pose has it again)
		for (const TWeakObjectPtr<USceneComponent>& Thing : Worn)
		{
			if (Thing.IsValid())
			{
				USkinnedMeshComponent* Follower = Cast<USkinnedMeshComponent>(Thing.Get());
				if (Follower && Follower->LeaderPoseComponent.Get() == Head)
				{
					Follower->SetLeaderPoseComponent(Body.Get(), true);
				}
				Thing->AttachToComponent(Body.Get(), FAttachmentTransformRules::KeepRelativeTransform, Thing->GetAttachSocketName());
			}
		}
	}
	for (UStaticMeshComponent* End : Ends)
	{
		End->DestroyComponent();
	}
	Destroy();
}
