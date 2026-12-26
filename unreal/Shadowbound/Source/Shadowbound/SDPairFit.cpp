#include "SDPairFit.h"

#include "Animation/AnimNodeBase.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "BonePose.h"
#include "Misc/ScopeRWLock.h"
#include "TwoBoneIK.h"

namespace
{
// (set by the game's thread, read by those that pose the bodies)
FRWLock ReachLock;
FString ReachClip;
TArray<FSDPairFit::FReach> Reaches;

// how far the hands are to be moved at this moment (as FReach), all together
FSDPairFit::FReach ReachAt(const UAnimSequence& Clip, double Time)
{
	FSDPairFit::FReach Out;
	FReadScopeLock Lock(ReachLock);
	if (Reaches.IsEmpty() || Clip.GetName() != ReachClip)
	{
		return Out;
	}
	for (const FSDPairFit::FReach& R : Reaches)
	{
		const double Share = FMath::SmoothStep(R.From - R.Ease, R.From, Time) * (1.0 - FMath::SmoothStep(R.To, R.To + R.Ease, Time));
		Out.Hands += R.Hands * Share;
		Out.In += R.In * Share;
		Out.Tips += R.Tips * Share;
	}
	return Out;
}

FCompactPoseBoneIndex Find(const FBoneContainer& Bones, const FString& Name)
{
	const int32 Mesh = Bones.GetPoseBoneIndexForBoneName(FName(*Name));
	return Mesh == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Mesh));
}

// where the recorded body itself has a bone, from its root
FTransform Recorded(const UAnimSequence& Clip, const FReferenceSkeleton& Ref, int32 Bone, const FAnimExtractContext& At)
{
	FTransform Out;
	for (int32 i = Bone; i > 0; i = Ref.GetParentIndex(i))
	{
		FTransform Local;
		Clip.GetBoneTransform(Local, FSkeletonPoseBoneIndex(i), At, false);
		Out = Out * Local;
	}
	return Out;
}

// Lifted off the floor, a body is where the hands that carry it are, whatever its own size: the middle of its trunk goes
// where the recorded one had it. On the floor it stands and lies as its own legs and back have it.
void Carry(FPoseContext& Pose, const UAnimSequence& Clip, const FReferenceSkeleton& Ref, const FAnimExtractContext& At, FCompactPoseBoneIndex Hips)
{
	constexpr double kFeetFrom = 14.0, kFeetTo = 34.0;    // cm the lower foot's ankle is off the floor
	constexpr double kTrunkFrom = 35.0, kTrunkTo = 60.0;  // ... and the lowest of hips and head: it is not lying there
	auto Height = [&](const TCHAR* Name)
	{
		const int32 Bone = Ref.FindBoneIndex(Name);
		return Bone < 0 ? 0.0 : Recorded(Clip, Ref, Bone, At).GetTranslation().Z;
	};
	const double Share = FMath::SmoothStep(kFeetFrom, kFeetTo, FMath::Min(Height(TEXT("foot_l")), Height(TEXT("foot_r"))))
		* FMath::SmoothStep(kTrunkFrom, kTrunkTo, FMath::Min(Height(TEXT("pelvis")), Height(TEXT("head"))));
	const FCompactPoseBoneIndex Trunk = Find(Pose.Pose.GetBoneContainer(), TEXT("spine_02"));
	const int32 OwnTrunk = Ref.FindBoneIndex(TEXT("spine_02"));
	if (Share <= 0.0 || Trunk.GetInt() < 0 || OwnTrunk < 0)
	{
		return;
	}
	FCSPose<FCompactPose> CS;
	CS.InitPose(Pose.Pose);
	const FTransform Root = Pose.Pose[FCompactPoseBoneIndex(0)];
	const FVector Is = Root.InverseTransformPosition(CS.GetComponentSpaceTransform(Trunk).GetLocation());
	Pose.Pose[Hips].AddToTranslation(Share * (Recorded(Clip, Ref, OwnTrunk, At).GetTranslation() - Is));
}
}

void FSDPairFit::Reach(const FString& Clip, const TArray<FReach>& All)
{
	FWriteScopeLock Lock(ReachLock);
	ReachClip = Clip;
	Reaches = All;
}

void FSDPairFit::Apply(FPoseContext& Pose, const UAnimSequence& Clip, double Time, bool bHands)
{
	const FBoneContainer& Bones = Pose.Pose.GetBoneContainer();
	const USkeleton* Own = Clip.GetSkeleton();
	const FCompactPoseBoneIndex Hips = Find(Bones, TEXT("pelvis"));
	if (!Own || Hips.GetInt() <= 0 || Bones.GetParentBoneIndex(Hips).GetInt() != 0)
	{
		return;
	}
	const FReferenceSkeleton& Ref = Own->GetReferenceSkeleton();
	const int32 OwnHips = Ref.FindBoneIndex(TEXT("pelvis"));
	if (OwnHips <= 0 || Ref.GetParentIndex(OwnHips) != 0)
	{
		return;
	}
	const FAnimExtractContext At(Time, false);
	const FVector Was = Recorded(Clip, Ref, OwnHips, At).GetTranslation();
	Pose.Pose[Hips].SetTranslation(FVector(Was.X, Was.Y, Pose.Pose[Hips].GetTranslation().Z));
	if (!bHands)
	{
		Carry(Pose, Clip, Ref, At, Hips);
		return;
	}
	FCSPose<FCompactPose> CS;
	CS.InitPose(Pose.Pose);
	const FTransform Root = Pose.Pose[FCompactPoseBoneIndex(0)];
	TArray<FBoneTransform> Set;
	const FReach Off = ReachAt(Clip, Time);
	const FVector Moved = Root.TransformVector(FVector(-Off.Hands.Y, Off.Hands.X, Off.Hands.Z));   // (the mannequin faces +Y, its left is +X)
	const FQuat Tipped(Root.TransformVectorNoScale(FVector::XAxisVector).GetSafeNormal(), -FMath::DegreesToRadians(Off.Tips));
	for (const TCHAR* Side : {TEXT("_l"), TEXT("_r")})
	{
		const FCompactPoseBoneIndex Shoulder = Find(Bones, FString(TEXT("upperarm")) + Side), Elbow = Find(Bones, FString(TEXT("lowerarm")) + Side),
			Wrist = Find(Bones, FString(TEXT("hand")) + Side);
		const int32 OwnWrist = Ref.FindBoneIndex(FName(*(FString(TEXT("hand")) + Side)));
		if (Shoulder.GetInt() < 0 || Elbow.GetInt() < 0 || Wrist.GetInt() < 0 || OwnWrist < 0)
		{
			continue;
		}
		const FVector Want = Root.TransformPosition(Recorded(Clip, Ref, OwnWrist, At).GetTranslation()) + Moved
			+ Root.TransformVector(FVector(Side[1] == TEXT('l') ? -Off.In : Off.In, 0.0, 0.0));
		FTransform Upper = CS.GetComponentSpaceTransform(Shoulder), Lower = CS.GetComponentSpaceTransform(Elbow), Hand = CS.GetComponentSpaceTransform(Wrist);
		const FQuat Turn = Tipped * Hand.GetRotation();
		const FVector Bend = Lower.GetLocation();
		AnimationCore::SolveTwoBoneIK(Upper, Lower, Hand, Bend, Want, false, 1.0, 1.0);
		Hand.SetRotation(Turn);
		Set.Add(FBoneTransform(Shoulder, Upper));
		Set.Add(FBoneTransform(Elbow, Lower));
		Set.Add(FBoneTransform(Wrist, Hand));
	}
	if (Set.Num() > 0)
	{
		Set.Sort(FCompareBoneTransformIndex());
		CS.SafeSetCSBoneTransforms(Set);
		FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(MoveTemp(CS), Pose.Pose);
	}
}

double FSDPairFit::Calm(const UAnimSequence& Clip, double Time)
{
	struct FLoop
	{
		const TCHAR* Clip;
		double From, To;   // seconds of the clip it goes round in ...
		double Once;       // ... how long once round is ...
		double Rounds;     // ... and how many times round it is to be drawn (whole ones: it ends in the pose it goes on from)
	};
	static const FLoop All[] = {
		{TEXT("DF_Damage_Rapid_Combo_ALL_Root"), 1.26667, 3.56667, 0.1, 7.0},
		{TEXT("SC_TB5_Hit"), 1.76667, 3.76667, 0.4, 3.0},
	};
	const FString Name = Clip.GetName();
	for (const FLoop& L : All)
	{
		if (Name == L.Clip && Time > L.From && Time < L.To)
		{
			const double Round = (Time - L.From) / (L.To - L.From) * L.Rounds;
			const double Recorded = FMath::RoundToDouble((L.To - L.From) / L.Once);
			// (each round drawn is another one of the recorded ones, spread over all of them: the body sinks slowly meanwhile)
			const double Which = FMath::RoundToDouble(FMath::Min(FMath::Floor(Round), L.Rounds - 1.0) * (Recorded - 1.0) / (L.Rounds - 1.0));
			double At = FMath::Frac(Round) * L.Once;
			// (a recording has thirty poses a second. Drawn this slowly each is seen by itself: from one to the next softly)
			constexpr double kPose = 1.0 / 30.0;
			const double Into = FMath::Frac(At / kPose);
			At += (FMath::SmoothStep(0.0, 1.0, Into) - Into) * kPose * 0.7;
			return L.From + Which * L.Once + At;
		}
	}
	return Time;
}
