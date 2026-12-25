#include "SDSpeakingClip.h"

#include "Animation/AnimNodeBase.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstanceProxy.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "SDFace.h"
#include "SDFilmFeet.h"
#include "SDShoulderPlate.h"

namespace
{
constexpr double kReach = 1.5;   // (a film goes near: a hand that is nearly on the grip is on it)

struct FSDSpeakingProxy : public FAnimSingleNodeInstanceProxy
{
	explicit FSDSpeakingProxy(UAnimInstance* Instance) : FAnimSingleNodeInstanceProxy(Instance) {}

	sd::story::Speech::Face Face;
	FString HeldIn;
	UAnimSequence* HeldAs = nullptr;
	UAnimSequence* Playing = nullptr;
	FSDHandGrip Grip;
	float Was = 0.f;       // where the clip was, one picture ago ...
	double Slow = 0.0;     // ... and so how much of slow motion this is (0..1)

	virtual void PreUpdate(UAnimInstance* Instance, float DeltaSeconds) override
	{
		FAnimSingleNodeInstanceProxy::PreUpdate(Instance, DeltaSeconds);
		USDSpeakingClip* Own = CastChecked<USDSpeakingClip>(Instance);
		Face = Own->Face;
		HeldIn = Own->HeldIn;
		HeldAs = Own->HeldAs;
		Grip = Own->Grip;
		UAnimSequence* Before = Playing;
		Playing = Cast<UAnimSequence>(Own->GetCurrentAsset());
		if (DeltaSeconds > 0.f)
		{
			const double Pace = FMath::Abs(GetCurrentTime() - Was) / DeltaSeconds;
			Slow = Before == Playing ? 1.0 - FMath::SmoothStep(0.45, 0.8, Pace) : 0.0;
			Was = GetCurrentTime();
		}
	}

	virtual bool Evaluate(FPoseContext& Output) override
	{
		const bool bPosed = FAnimSingleNodeInstanceProxy::Evaluate(Output);
		if (bPosed)
		{
			if (Playing)
			{
				Soften(Output);
				FSDFilmFeet::Apply(Output, *Playing, GetCurrentTime());
			}
			TakeHold(Output);
			FSDShoulderPlate::Apply(Output);
			FSDFace::Apply(Output, Face);
		}
		return bPosed;
	}

	// A clip has thirty poses a second and goes straight from one to the next: slowed down, every one of them is a jerk. Then
	// it is shown as the mean of what is just before and just after, so that it goes through them in a curve
	void Soften(FPoseContext& Output) const
	{
		if (Slow <= 0.0)
		{
			return;
		}
		constexpr int32 kEach = 3;                 // so many before and after ...
		constexpr double kSpan = 1.0 / 45.0;      // ... within so many seconds
		TArray<FTransform, TInlineAllocator<128>> Sum;
		for (FCompactPoseBoneIndex I : Output.Pose.ForEachBoneIndex())
		{
			Sum.Add(Output.Pose[I]);
		}
		for (int32 n = -kEach; n <= kEach; ++n)
		{
			if (n == 0)
			{
				continue;
			}
			FPoseContext Near(Output);
			FAnimationPoseData Data(Near);
			const double At = FMath::Clamp(GetCurrentTime() + kSpan * Slow * n / kEach, 0.0, double(Playing->GetPlayLength()));
			Playing->GetAnimationPose(Data, FAnimExtractContext(At, Playing->bEnableRootMotion));
			for (FCompactPoseBoneIndex I : Output.Pose.ForEachBoneIndex())
			{
				FTransform& Into = Sum[I.GetInt()];
				FQuat Turn = Near.Pose[I].GetRotation();
				Turn.EnforceShortestArcWith(Output.Pose[I].GetRotation());
				const FQuat So = Into.GetRotation();
				Into.SetRotation(FQuat(So.X + Turn.X, So.Y + Turn.Y, So.Z + Turn.Z, So.W + Turn.W));
				Into.AddToTranslation(Near.Pose[I].GetTranslation());
			}
		}
		for (FCompactPoseBoneIndex I : Output.Pose.ForEachBoneIndex())
		{
			Output.Pose[I].SetRotation(Sum[I.GetInt()].GetRotation().GetNormalized());
			Output.Pose[I].SetTranslation(Sum[I.GetInt()].GetTranslation() / (2.0 * kEach + 1.0));
		}
	}

	void TakeHold(FPoseContext& Output) const
	{
		if (HeldIn.IsEmpty())
		{
			return;
		}
		const double OnGrip = Grip.Apply(Output, 1.0, kReach);
		static const bool bTell = FParse::Param(FCommandLine::Get(), TEXT("sdgrip"));
		if (bTell)
		{
			UE_LOG(LogTemp, Log, TEXT("[SD] grip %.2f in %s at %.2f held as %s"), OnGrip, *HeldIn, GetCurrentTime(), HeldAs ? *HeldAs->GetName() : TEXT("-"));
		}
		if (!HeldAs)
		{
			return;
		}
		FPoseContext Held(Output);
		FAnimationPoseData Fingers(Held);
		HeldAs->GetAnimationPose(Fingers, FAnimExtractContext(0.0));
		for (const TCHAR Side : HeldIn)
		{
			FSDHandGrip::Close(Output, Held.Pose, Side, 1.0);
		}
		if (OnGrip > 0.0)
		{
			FSDHandGrip::Close(Output, Held.Pose, TEXT('l'), OnGrip);
		}
	}
};
}

FAnimInstanceProxy* USDSpeakingClip::CreateAnimInstanceProxy()
{
	return new FSDSpeakingProxy(this);
}

void USDSpeakingClip::DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy)
{
	delete static_cast<FSDSpeakingProxy*>(Proxy);
}
