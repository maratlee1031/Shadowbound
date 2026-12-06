#include "SDAnimInstance.h"

#include "Animation/AnimNodeBase.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "AnimationRuntime.h"
#include "BonePose.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

void USDAnimInstance::SetPose(UAnimSequence* Clip, float Time, uint32 Serial, int32 InBlendFrames, float InAnchor, float Height,
	UAnimSequence* InUpper, float InUpperTime)
{
	if (Serial != LastSerial)
	{
		if (Current && InBlendFrames > 0)
		{
			// what is left of a blend still going on, plus this frame's jump
			const bool bWasBlending = Previous && BlendDone < BlendFrames;
			const float Left = bWasBlending ? HeightFrom * FMath::Square(1.f - float(BlendDone + 1) / float(BlendFrames + 1)) : 0.f;
			HeightFrom = Left + (LastHeight - Height);
			Previous = Current;
			PreviousTime = CurrentTime;
			PreviousUpper = Upper;
			PreviousUpperTime = UpperTime;
			PreviousAnchor = CurrentAnchor;
			BlendFrames = InBlendFrames;
			BlendDone = 0;
		}
		else
		{
			Previous = nullptr;
			BlendFrames = 0;
			HeightFrom = 0.f;
		}
		LastSerial = Serial;
	}
	else if (BlendDone < BlendFrames)
	{
		++BlendDone;
	}
	StepPrevTime = (Serial == LastSerial && Clip == Current) ? CurrentTime : Time;
	Current = Clip;
	CurrentTime = Time;
	CurrentAnchor = InAnchor;
	LastHeight = Height;
	Upper = InUpper;
	UpperTime = InUpperTime;
}

void FSDAnimProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);
	const USDAnimInstance* I = CastChecked<USDAnimInstance>(InAnimInstance);
	Current = I->Current;
	const float A = I->RenderAlpha;
	// part way between the last two fight frames (not across a loop's wrap or a jump in the clip)
	const float Step = I->CurrentTime - I->StepPrevTime;
	CurrentTime = (Step >= 0.f && Step < 0.25f) ? FMath::Lerp(I->StepPrevTime, I->CurrentTime, A) : I->CurrentTime;
	const bool bBlending = I->Previous && I->BlendDone < I->BlendFrames;
	Previous = bBlending ? I->Previous.Get() : nullptr;
	PreviousTime = I->PreviousTime;
	Alpha = bBlending ? FMath::Min(1.f, (float(I->BlendDone) + A) / float(I->BlendFrames + 1)) : 1.f;
	Anchor = bBlending ? FMath::Lerp(I->PreviousAnchor, I->CurrentAnchor, Alpha) : I->CurrentAnchor;
	HeightFix = bBlending ? I->HeightFrom * FMath::Square(1.f - Alpha) : 0.f;
	Upper = I->Upper.Get();
	UpperTime = I->UpperTime;
	PreviousUpper = bBlending ? I->PreviousUpper.Get() : nullptr;
	PreviousUpperTime = I->PreviousUpperTime;
	Flail = I->Flail;
	Layer = I->LayerWeight > 0.f ? I->Layer.Get() : nullptr;
	LayerTime = I->LayerTime;
	LayerWeight = I->LayerWeight;
}

namespace
{
void SamplePose(UAnimSequence* Seq, float Time, FPoseContext& Ctx)
{
	FAnimationPoseData Data(Ctx);
	Seq->GetAnimationPose(Data, FAnimExtractContext(double(Time), false));
}

// the upper body from another clip: legs walking, guard up. The root, the hips and the legs keep
// the walk: thigh_l / thigh_r and every bone under them, and the foot IK bones (ik_foot_*, which
// some meshes skin the shoes to). Every other bone (the spine, the arms, the hand IK bones some
// meshes skin the gloves to) takes the other clip.
void OverlayUpper(FPoseContext& Pose, UAnimSequence* Upper, float Time)
{
	if (!Upper)
	{
		return;
	}
	FPoseContext U(Pose);
	SamplePose(Upper, Time, U);
	const FBoneContainer& Bones = Pose.Pose.GetBoneContainer();
	auto Compact = [&Bones](const TCHAR* Name)
	{
		const int32 Mesh = Bones.GetPoseBoneIndexForBoneName(FName(Name));
		return Mesh == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Mesh));
	};
	const FCompactPoseBoneIndex Pelvis = Compact(TEXT("pelvis"));
	const FCompactPoseBoneIndex ThighL = Compact(TEXT("thigh_l"));
	const FCompactPoseBoneIndex ThighR = Compact(TEXT("thigh_r"));
	if (Pelvis.GetInt() < 0 || ThighL.GetInt() < 0 || ThighR.GetInt() < 0)
	{
		return;
	}
	TArray<bool> IsLeg;
	IsLeg.SetNumZeroed(Pose.Pose.GetNumBones());
	for (FCompactPoseBoneIndex I : Pose.Pose.ForEachBoneIndex())   // parents come before children
	{
		const FCompactPoseBoneIndex P = Bones.GetParentBoneIndex(I);
		const FName Name = Bones.GetReferenceSkeleton().GetBoneName(Bones.MakeMeshPoseIndex(I).GetInt());
		const bool bLeg = I == ThighL || I == ThighR || (P.GetInt() >= 0 && IsLeg[P.GetInt()])
			|| Name.ToString().StartsWith(TEXT("ik_foot"));
		IsLeg[I.GetInt()] = bLeg;
		const bool bKeep = bLeg || I == Pelvis || I.GetInt() == 0;
		if (!bKeep)
		{
			Pose.Pose[I] = U.Pose[I];
		}
	}
}
}

namespace
{
// The IK bones follow the hands and feet. The mesh skins its gloves and shoes to ik_hand_* /
// ik_foot_*, and clips from other packs (mannequin packs) leave those bones where they were.
void SnapIkBones(FPoseContext& Pose)
{
	const FBoneContainer& Bones = Pose.Pose.GetBoneContainer();
	auto Compact = [&Bones](const TCHAR* Name)
	{
		const int32 Mesh = Bones.GetPoseBoneIndexForBoneName(FName(Name));
		return Mesh == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Mesh));
	};
	const TCHAR* Pairs[][2] = {{TEXT("ik_hand_r"), TEXT("hand_r")}, {TEXT("ik_hand_l"), TEXT("hand_l")},
							   {TEXT("ik_foot_r"), TEXT("foot_r")}, {TEXT("ik_foot_l"), TEXT("foot_l")}};
	FCSPose<FCompactPose> CS;
	CS.InitPose(Pose.Pose);
	TArray<FBoneTransform> Set;
	for (const auto& P : Pairs)
	{
		const FCompactPoseBoneIndex Ik = Compact(P[0]);
		const FCompactPoseBoneIndex Fk = Compact(P[1]);
		if (Ik.GetInt() >= 0 && Fk.GetInt() >= 0)
		{
			Set.Add(FBoneTransform(Ik, CS.GetComponentSpaceTransform(Fk)));
		}
	}
	if (Set.Num() == 0)
	{
		return;
	}
	Set.Sort(FCompareBoneTransformIndex());
	CS.SafeSetCSBoneTransforms(Set);
	FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(MoveTemp(CS), Pose.Pose);
}
}

namespace
{
// A body knocked about in the air (MK1): bones turned about the body's own axes (in the mesh's
// space: X across the body, Y the way it faces, Z up), as much as `S`. The back arches and the head
// goes back; the arms and legs swing forward, out to the sides, the knees bend: towards where the
// blow came from, as a body flying back trails them.
void ApplyFlail(FPoseContext& Pose, float S)
{
	if (S <= 0.01f || Pose.Pose.GetNumBones() == 0)
	{
		return;
	}
	const FBoneContainer& Bones = Pose.Pose.GetBoneContainer();
	FCSPose<FCompactPose> CS;   // the pose before any of this: the parents' turns
	CS.InitPose(Pose.Pose);
	auto Turn = [&](const TCHAR* Name, const FVector& Axis, float Degrees, bool bOutward)
	{
		const int32 Mesh = Bones.GetPoseBoneIndexForBoneName(FName(Name));
		if (Mesh == INDEX_NONE)
		{
			return;
		}
		const FCompactPoseBoneIndex I = Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Mesh));
		const FCompactPoseBoneIndex P = Bones.GetParentBoneIndex(I);
		if (I.GetInt() < 0 || P.GetInt() < 0)
		{
			return;
		}
		float Deg = Degrees * S;
		if (bOutward)   // away from the body's middle, whichever side it is on
		{
			Deg *= CS.GetComponentSpaceTransform(I).GetLocation().X > 0.0 ? -1.f : 1.f;
		}
		const FQuat Q(Axis, FMath::DegreesToRadians(Deg));
		const FQuat Parent = CS.GetComponentSpaceTransform(P).GetRotation();
		FTransform& Local = Pose.Pose[I];
		Local.SetRotation((Parent.Inverse() * Q * Parent) * Local.GetRotation());
	};
	const FVector X(1.0, 0.0, 0.0), Y(0.0, 1.0, 0.0);
	Turn(TEXT("spine_01"), X, 5.f, false);
	Turn(TEXT("spine_02"), X, 8.f, false);
	Turn(TEXT("spine_03"), X, 9.f, false);
	Turn(TEXT("neck_01"), X, 10.f, false);
	Turn(TEXT("head"), X, 14.f, false);
	Turn(TEXT("upperarm_l"), X, 45.f, false);
	Turn(TEXT("upperarm_r"), X, 45.f, false);
	Turn(TEXT("upperarm_l"), Y, 30.f, true);
	Turn(TEXT("upperarm_r"), Y, 30.f, true);
	Turn(TEXT("thigh_l"), X, 26.f, false);
	Turn(TEXT("thigh_r"), X, 32.f, false);
	Turn(TEXT("thigh_l"), Y, 10.f, true);
	Turn(TEXT("thigh_r"), Y, 10.f, true);
	Turn(TEXT("calf_l"), X, -30.f, false);
	Turn(TEXT("calf_r"), X, -22.f, false);
}
}

bool FSDAnimProxy::Evaluate(FPoseContext& Output)
{
	if (!Current)
	{
		Output.ResetToRefPose();
		return true;
	}
	auto Sample = [](UAnimSequence* Seq, float Time, FPoseContext& Ctx)
	{
		FAnimationPoseData Data(Ctx);
		Seq->GetAnimationPose(Data, FAnimExtractContext(double(Time), false));
	};
	if (Previous && Alpha < 1.f)
	{
		FPoseContext From(Output);
		FPoseContext To(Output);
		Sample(Previous, PreviousTime, From);
		Sample(Current, CurrentTime, To);
		OverlayUpper(From, PreviousUpper, PreviousUpperTime);
		OverlayUpper(To, Upper, UpperTime);
		// ease out: most of the change happens in the first blend frames, so the new action reads at once
		const float W = 1.f - FMath::Square(1.f - Alpha);
		FAnimationPoseData OutData(Output);
		FAnimationRuntime::BlendTwoPosesTogether(FAnimationPoseData(To), FAnimationPoseData(From), W, OutData);
	}
	else
	{
		Sample(Current, CurrentTime, Output);
		OverlayUpper(Output, Upper, UpperTime);
	}
	// a flinch blended over it (the root stays the base pose's: where the body is is physics)
	if (Layer && LayerWeight > 0.f && Output.Pose.GetNumBones() > 0)
	{
		FPoseContext L(Output);
		Sample(Layer, LayerTime, L);
		const FTransform Root = Output.Pose[FCompactPoseBoneIndex(0)];
		FPoseContext Base(Output);
		Base.Pose.CopyBonesFrom(Output.Pose);
		Base.Curve.CopyFrom(Output.Curve);
		FAnimationPoseData OutData(Output);
		FAnimationRuntime::BlendTwoPosesTogether(FAnimationPoseData(L), FAnimationPoseData(Base), LayerWeight, OutData);
		Output.Pose[FCompactPoseBoneIndex(0)] = Root;
	}
	static const bool bNoFlail = FParse::Param(FCommandLine::Get(), TEXT("sdnoflail"));   // (to compare without)
	static const bool bNoSnap = FParse::Param(FCommandLine::Get(), TEXT("sdnosnap"));
	if (!bNoFlail)
	{
		ApplyFlail(Output, Flail);
	}
	if (Output.Pose.GetNumBones() > 0 && !bNoSnap)
	{
		SnapIkBones(Output);
	}
	// keep the body over the actor (only the root's height stays); the mannequin faces +Y
	if (Output.Pose.GetNumBones() > 0)
	{
		FTransform& Root = Output.Pose[FCompactPoseBoneIndex(0)];
		Root.SetTranslation(FVector(0.0, -Anchor, Root.GetTranslation().Z + HeightFix));
	}
	return true;
}
