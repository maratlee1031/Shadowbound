#include "SDWeaponPlay.h"

#include "Animation/AnimNodeBase.h"
#include "BonePose.h"
#include "Components/MeshComponent.h"
#include "Components/SkeletalMeshComponent.h"

const FName FSDScabbard::Bone(TEXT("Scabbard_Bone"));

namespace
{
	// ONI's sword is drawn this much bigger than it was made (data/kombat.json), and so is its scabbard
	constexpr double kBigger = 1.2;
	// along the sword as it was made: where its guard meets the scabbard's mouth
	constexpr double kGuard = 20.0;

	double Rise(double Time, double From, double To) { return To > From ? FMath::SmoothStep(From, To, Time) : 0.0; }
}

const FSDWeaponPlay* FSDWeaponPlay::Of(const FString& Clip)
{
	static const FSDWeaponPlay All[] = {
		// ONI wipes the blade, turns it over and puts it away
		{TEXT("C_Frank_Damage_Critical_Katana"), 3.62, 3.90, 0.0, 0.0, 4.86, 99.0, 4.25, 4.50, 4.98, 5.30},
		// ONI draws
		{TEXT("Frank_RPG_Katana_Stance1_Equip"), 0.0, 0.0, 0.0, 0.0, 0.0, 0.50, 0.25, 0.46, 0.52, 0.64},
		// GEMINI comes down on both blades, and pulls them out
		{TEXT("C_Frank_Damage_Critical_Dual"), 4.22, 4.46, 6.10, 6.36, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0},
		// STILETTO carries her knife with the blade down, out of the little finger's side; when she stabs with it
		// it is turned over for that, and back
		{TEXT("C_Anim_reversal_finisher_06_1"), 0.50, 0.74, 2.42, 2.66, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0},
		{TEXT("Frank_Stealth_Kill_Behind_02"), 0.0, 0.10, 2.44, 2.66, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0},
		{TEXT("C_Anim_finisher_03_1"), 1.28, 1.46, 2.74, 2.96, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0},
		{TEXT("C_Frank_Damage_Critical_Assassin"), 0.70, 0.86, 1.36, 1.52, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, {2.86, 3.02, 4.62, 4.84}},
	};
	for (const FSDWeaponPlay& P : All)
	{
		if (Clip == P.Clip) return &P;
	}
	return nullptr;
}

double FSDWeaponPlay::Turned(double Time) const
{
	return Rise(Time, TurnFrom, TurnTo) * (1.0 - Rise(Time, BackFrom, BackTo))
		+ Rise(Time, Again[0], Again[1]) * (1.0 - Rise(Time, Again[2], Again[3]));
}

double FSDWeaponPlay::Meeting(double Time) const
{
	return Rise(Time, MeetFrom, MeetTo) * (1.0 - Rise(Time, LeaveFrom, LeaveTo));
}

FTransform FSDScabbard::Turn(const FTransform& Held, const FTransform& Fist, double Share)
{
	// about the way the knuckles point: the blade swings past the hand's side, never through the arm, and its edge
	// still looks away from the body
	return Held.GetRelativeTransform(Fist) * FTransform(FQuat(FVector::ZAxisVector, Share * UE_DOUBLE_PI)) * Fist;
}

FTransform FSDScabbard::Rest()
{
	// (measured on the two models: the middle of the blade follows the middle of the scabbard to about a centimetre)
	const FVector Along = FVector(1.0, 0.052, -0.0176).GetSafeNormal();
	return FTransform(FRotationMatrix::MakeFromXZ(Along, -FVector::YAxisVector).ToQuat(), FVector(0.0, 0.72, 1.85) - 41.6 * Along);
}

void FSDScabbard::Apply(FPoseContext& Pose, const FSDWeaponPlay* Play, double Time) const
{
	const FBoneContainer& Bones = Pose.Pose.GetBoneContainer();
	auto Compact = [&Bones](FName Name)
	{
		const int32 Mesh = Bones.GetPoseBoneIndexForBoneName(Name);
		return Mesh == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Mesh));
	};
	const FCompactPoseBoneIndex Saya = Compact(Bone);
	const FCompactPoseBoneIndex Hand = Compact(TEXT("hand_r"));
	if (!bOn || !Saya.IsValid() || !Hand.IsValid())
	{
		return;
	}
	Pose.Pose[Saya].SetScale3D(FVector(kBigger));
	const double Share = Play ? Play->Meeting(Time) : 0.0;
	if (Share <= 0.0)
	{
		return;
	}
	FCSPose<FCompactPose> CS;
	CS.InitPose(Pose.Pose);
	const FTransform AtHip = CS.GetComponentSpaceTransform(Saya);
	const FTransform Blade = Turn(Held, Fist, Play->Turned(Time)) * CS.GetComponentSpaceTransform(Hand);
	// the blade as far out of the scabbard as its guard is ahead of the mouth
	const FVector Mouth = (Rest() * AtHip).TransformPosition(FVector(kGuard, 0.0, 0.0));
	const FVector Along = Blade.GetUnitAxis(EAxis::X);
	const double Out = FMath::Max(0.0, (Mouth - Blade.TransformPosition(FVector(kGuard, 0.0, 0.0))) | Along) / kBigger;
	FTransform InLine = (FTransform(FVector(-Out, 0.0, 0.0)) * Rest()).Inverse() * FTransform(Blade.GetRotation(), Blade.GetLocation(), FVector(kBigger));
	InLine.SetScale3D(FVector(kBigger));
	FTransform Now;
	Now.Blend(AtHip, InLine, float(Share));
	TArray<FBoneTransform> One;
	One.Emplace(Saya, Now);
	CS.SafeSetCSBoneTransforms(One);
	FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(MoveTemp(CS), Pose.Pose);
}

void FSDSaya::Hang(UMeshComponent* InOwn, FName InBone)
{
	Own = InOwn;
	AtHip = InOwn->GetRelativeTransform();
	Bone = InBone;
}

void FSDSaya::Keep(UMeshComponent& Blade) const
{
	Blade.AttachToComponent(Own.Get(), FAttachmentTransformRules::KeepRelativeTransform);
	Blade.SetRelativeTransform(FTransform::Identity);
}

void FSDSaya::Follow(const USkeletalMeshComponent& Body, UMeshComponent& Blade, FName Hand, const FTransform& Held, const FTransform& Fist,
	bool& bIn, const FSDWeaponPlay* Play, double Time) const
{
	// (it was made in the sword's own space: the sword is in it when both are at the same place)
	const bool bNow = Play && Play->IsSheathed(Time);
	if (bNow != bIn)
	{
		bIn = bNow;
		if (bNow)
		{
			Blade.AttachToComponent(Own.Get(), FAttachmentTransformRules::KeepRelativeTransform);
		}
		else
		{
			Blade.AttachToComponent(const_cast<USkeletalMeshComponent*>(&Body), FAttachmentTransformRules::KeepRelativeTransform, Hand);
		}
	}
	const FTransform InHand = Play ? FSDScabbard::Turn(Held, Fist, Play->Turned(Time)) : Held;
	Blade.SetRelativeTransform(bNow ? FTransform::Identity : InHand);
	const double Share = Play ? Play->Meeting(Time) : 0.0;
	FTransform At = AtHip;
	if (Share > 0.0)
	{
		// brought to the blade, which is still as far out of it as its guard is ahead of the mouth
		constexpr double kMouth = 23.5;
		const FTransform Hips = Body.GetSocketTransform(Bone);
		const FTransform Hang = AtHip * Hips, Sword = InHand * Body.GetSocketTransform(Hand);
		const FVector Along = Sword.TransformVectorNoScale(FVector::XAxisVector);
		const FVector Mouth(kMouth, 0.0, 0.0);
		const double Out = FMath::Max(0.0, (Hang.TransformPosition(Mouth) - Sword.TransformPosition(Mouth)) | Along);
		FTransform InLine = Sword;
		InLine.AddToTranslation(Along * Out);
		At.Blend(AtHip, InLine.GetRelativeTransform(Hips), float(Share));
		At.SetScale3D(AtHip.GetScale3D());
	}
	Own->SetRelativeTransform(At);
}
