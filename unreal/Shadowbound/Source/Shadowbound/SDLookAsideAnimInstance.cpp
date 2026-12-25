#include "SDLookAsideAnimInstance.h"
#include "SDShoulderPlate.h"

#include "Animation/AnimNodeBase.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "BonePose.h"

void USDLookAsideAnimInstance::Set(UAnimSequence* InClip, float InRate, float InDegrees, bool bInBreathe)
{
	Clip = InClip;
	Rate = InRate;
	Degrees = InDegrees;
	bBreathe = bInBreathe;
	Clock = 0.f;
	Time = 0.f;
}

void USDLookAsideAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	if (!Clip)
	{
		return;
	}
	Clock += DeltaSeconds * Rate;
	const float Length = FMath::Max(Clip->GetPlayLength(), 0.01f);
	if (bBreathe)
	{
		// one slow breath every kBreathSeconds, over the first kBreathDepth of the clip
		constexpr float kBreathSeconds = 5.f;
		constexpr float kBreathDepth = 0.25f;
		Time = (0.5f - 0.5f * FMath::Cos(2.f * PI * Clock / kBreathSeconds)) * kBreathDepth * Length;
	}
	else
	{
		Time = FMath::Fmod(Clock, Length);
	}
}

void FSDLookAsideProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);
	const USDLookAsideAnimInstance* I = CastChecked<USDLookAsideAnimInstance>(InAnimInstance);
	Clip = I->Clip.Get();
	Time = I->Time;
	Degrees = I->Degrees;
}

bool FSDLookAsideProxy::Evaluate(FPoseContext& Output)
{
	if (!Clip || Output.Pose.GetNumBones() == 0)
	{
		Output.ResetToRefPose();
		return true;
	}
	FAnimationPoseData Data(Output);
	Clip->GetAnimationPose(Data, FAnimExtractContext(double(Time), false));
	FSDShoulderPlate::Apply(Output);

	// the turn, shared by the top of the spine, the neck and the head, about the mesh's up axis (each bone's
	// share turns it in its parent's frame as the pose stood before any of this)
	const TCHAR* Names[] = {TEXT("spine_03"), TEXT("neck_01"), TEXT("neck_02"), TEXT("head")};
	const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
	TArray<FCompactPoseBoneIndex> Turned;
	for (const TCHAR* Name : Names)
	{
		const int32 Mesh = Bones.GetPoseBoneIndexForBoneName(FName(Name));
		if (Mesh != INDEX_NONE)
		{
			const FCompactPoseBoneIndex I = Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Mesh));
			if (I.GetInt() > 0)
			{
				Turned.Add(I);
			}
		}
	}
	if (Turned.Num() == 0 || FMath::IsNearlyZero(Degrees))
	{
		return true;
	}
	FCSPose<FCompactPose> CS;
	CS.InitPose(Output.Pose);
	const FQuat Q(FVector::ZAxisVector, FMath::DegreesToRadians(Degrees / Turned.Num()));
	for (const FCompactPoseBoneIndex I : Turned)
	{
		const FQuat Parent = CS.GetComponentSpaceTransform(Bones.GetParentBoneIndex(I)).GetRotation();
		FTransform& Local = Output.Pose[I];
		Local.SetRotation((Parent.Inverse() * Q * Parent) * Local.GetRotation());
	}
	return true;
}
