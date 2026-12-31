#include "SDAnimInstance.h"
#include "SDShoulderPlate.h"

#include "Animation/AnimNodeBase.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "AnimationRuntime.h"
#include "BonePose.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
// what is left of a change `Elapsed` fight frames after it began, when it takes `Length` (1 .. 0)
float BlendLeft(float Elapsed, float Length)
{
	const float S = Length > 0.f ? FMath::Clamp(Elapsed / Length, 0.f, 1.f) : 1.f;
	return 1.f - S * S * (3.f - 2.f * S);
}

// how far a speed of one a frame, dying away over the same time, has carried it by then
float SpeedLeft(float Elapsed, float Length)
{
	const float S = Length > 0.f ? FMath::Clamp(Elapsed / Length, 0.f, 1.f) : 1.f;
	return Length * S * (1.f - S) * (1.f - S);
}

// how fast BlendLeft and SpeedLeft change there (a frame)
float BlendLeftPace(float Elapsed, float Length)
{
	const float S = FMath::Clamp(Elapsed / Length, 0.f, 1.f);
	return -6.f * S * (1.f - S) / Length;
}
float SpeedLeftPace(float Elapsed, float Length)
{
	const float S = FMath::Clamp(Elapsed / Length, 0.f, 1.f);
	return (1.f - S) * (1.f - 3.f * S);
}

// a blend of one frame is a snap (a blow's contact): half way there on that frame, there on the next
float BlendLength(int32 Frames)
{
	return Frames < 1 ? 0.f : float(Frames + 1);
}
}

void USDAnimInstance::SetPose(UAnimSequence* Clip, float Time, uint32 Serial, int32 InBlendFrames, float InAnchor, float Height,
	UAnimSequence* InUpper, float InUpperTime, int32 InBlendMost)
{
	++Shown;
	if (BlendFrames > 0)
	{
		BlendFrames = FMath::Max(BlendFrames, GetProxyOnGameThread<FSDAnimProxy>().FramesNeeded(LastSerial));
	}
	const bool bNew = Serial != LastSerial;
	if (bNew)
	{
		if (Current && InBlendFrames > 0)
		{
			// what is left of a blend still going on, plus this frame's jump
			const float Done = float(BlendDone + 1), Whole = BlendLength(BlendFrames);
			const float Left = BlendLeft(Done, Whole);
			HeightFrom = HeightFrom * BlendLeft(Done - HeightSince, Whole - HeightSince)
				+ HeightPace * SpeedLeft(Done - HeightSince, Whole - HeightSince) + (LastHeight - Height);
			HeightPace = HeightSpeed;
			HeightSince = 0.f;
			PreviousAnchor = FMath::Lerp(CurrentAnchor, PreviousAnchor, Left);
			BlendFrames = InBlendFrames;
			BlendMost = InBlendMost;
			BlendDone = 0;
		}
		else
		{
			BlendFrames = 0;
			HeightFrom = HeightPace = 0.f;
		}
		LastSerial = Serial;
		HeightSpeed = 0.f;
	}
	else
	{
		HeightSpeed = Height - LastHeight;
		if (BlendDone <= BlendFrames)
		{
			++BlendDone;
		}
		if (BlendDone == 1 && BlendFrames > 0)
		{
			// the new action begins to rise or fall by itself: from here on only the difference dies away
			const float Whole = BlendLength(BlendFrames);
			const float Fix = HeightFrom * BlendLeft(1.f, Whole) + HeightPace * SpeedLeft(1.f, Whole);
			HeightPace = HeightFrom * BlendLeftPace(1.f, Whole) + HeightPace * SpeedLeftPace(1.f, Whole) - HeightSpeed;
			HeightFrom = Fix;
			HeightSince = 1.f;
		}
	}
	StepPrevTime = !bNew && Clip == Current ? CurrentTime : Time;   // (the same clip from another moment on is drawn from there)
	if (Clip != Current)
	{
		CurrentPlay = Clip ? FSDWeaponPlay::Of(Clip->GetName()) : nullptr;
	}
	Current = Clip;
	CurrentTime = Time;
	CurrentAnchor = InAnchor;
	LastHeight = Height;
	Upper = InUpper;
	UpperTime = InUpperTime;
}

double USDAnimInstance::DrawnTime() const
{
	// part way between the last two fight frames (not across a loop's wrap or a jump in the clip)
	const float Step = CurrentTime - StepPrevTime;
	return Step >= 0.f && Step < 0.25f ? FMath::Lerp(StepPrevTime, CurrentTime, RenderAlpha) : CurrentTime;
}

FString USDAnimInstance::ClipShown() const
{
	return Current ? Current->GetName() : FString();
}

void FSDAnimProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);
	USDAnimInstance* I = CastChecked<USDAnimInstance>(InAnimInstance);
	Current = I->Current;
	Upper = I->Upper.Get();
	UpperTime = I->UpperTime;
	Most = I->BlendMost;
	const float A = I->RenderAlpha;
	const float Step = I->CurrentTime - I->StepPrevTime;
	CurrentTime = float(I->Pair == ESDPair::Done && I->Current ? FSDPairFit::Calm(*I->Current, I->DrawnTime()) : I->DrawnTime());
	Serial = I->LastSerial;
	Length = BlendLength(I->BlendFrames > 0 ? FMath::Max(I->BlendFrames, FramesNeeded(Serial)) : 0);
	Elapsed = float(I->BlendDone) + A;
	Now = float(I->Shown) + A;
	const float Left = BlendLeft(Elapsed, Length);
	Anchor = FMath::Lerp(I->CurrentAnchor, I->PreviousAnchor, Left);
	HeightFix = I->HeightFrom * BlendLeft(Elapsed - I->HeightSince, Length - I->HeightSince)
		+ I->HeightPace * SpeedLeft(Elapsed - I->HeightSince, Length - I->HeightSince);
	if (I->BlendDone == 0)
	{
		HeightFix += I->LastHeight - I->Stance.Height;   // (drawn between two fight frames: the actor isn't there yet)
	}
	Pace = Step >= 0.f && Step < 0.25f ? Step * 60.f : 1.f;
	Stance = I->Stance;
	Grip = I->Grip;
	Face = I->Face;
	HeldAs = I->HeldAs;
	HeldIn = I->HeldIn;
	Scabbard = I->Scabbard;
	Play = I->CurrentPlay;
	Pair = I->Pair;
	Stabs[0] = I->Stabs[0];
	Stabs[1] = I->Stabs[1];
	Drawn = I->Drawn;
}

namespace
{
void SamplePose(UAnimSequence* Seq, float Time, FPoseContext& Ctx)
{
	FAnimationPoseData Data(Ctx);
	const FAnimExtractContext At(double(Time), false);
	Seq->GetAnimationPose(Data, At);
	// some models' skeletons keep their own root in place of the clip's: a jump recorded there would stay on the floor
	if (Ctx.Pose.GetNumBones() > 0)
	{
		FTransform& Root = Ctx.Pose[FCompactPoseBoneIndex(0)];
		FVector Place = Root.GetTranslation();
		Place.Z = Seq->ExtractRootTrackTransform(At, nullptr).GetTranslation().Z;
		Root.SetTranslation(Place);
	}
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
// the turn from `B` to `A`, the short way round, as axis * radians
FVector TurnBetween(const FQuat& A, const FQuat& B)
{
	FQuat D = A * B.Inverse();
	D.EnforceShortestArcWith(FQuat::Identity);
	return D.ToRotationVector();
}

// speed `V` (a frame) kept from carrying the bone more than `Most` past where it is over `Length` frames
FVector HeldBack(const FVector& V, float Length, float Most)
{
	const float Past = 0.148f * Length * float(V.Size());   // (4/27: the peak of the cubic's speed term)
	return Past > Most ? V * (Most / Past) : V;
}
}

// How many fight frames (at most `Most`) a person would take from the pose on the screen into the new action's:
// the hips and the chest turn only so fast, and the feet take their time to get to their new places.
int32 FSDAnimProxy::FramesToComeRound(const FPoseContext& To, int32 Most) const
{
	constexpr double kTurnPace = 5.0;   // degrees a frame
	constexpr double kFootPace = 4.5;   // cm a frame
	const FBoneContainer& Bones = To.Pose.GetBoneContainer();
	// a chain of bones in both poses, from the root down
	auto Walk = [&](std::initializer_list<const TCHAR*> Names, FTransform& Old, FTransform& New)
	{
		Old = New = FTransform::Identity;
		for (const TCHAR* Name : Names)
		{
			const int32 Mesh = Bones.GetPoseBoneIndexForBoneName(FName(Name));
			const FCompactPoseBoneIndex I = Mesh == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Mesh));
			if (I.GetInt() < 0)
			{
				return false;
			}
			Old = Last[I.GetInt()] * Old;
			New = To.Pose[I] * New;
		}
		return true;
	};
	auto Turned = [](const FTransform& Old, const FTransform& New)   // degrees round the upright
	{
		const FQuat D = New.GetRotation() * Old.GetRotation().Inverse();
		return FMath::Abs(FMath::UnwindDegrees(FMath::RadiansToDegrees(2.0 * FMath::Atan2(D.Z, D.W))));
	};
	FTransform OldHips, NewHips, Old, New;
	if (!Walk({TEXT("root"), TEXT("pelvis")}, OldHips, NewHips))
	{
		return 0;
	}
	double Frames = Turned(OldHips, NewHips) / kTurnPace;
	if (Walk({TEXT("root"), TEXT("pelvis"), TEXT("spine_01"), TEXT("spine_02"), TEXT("spine_03")}, Old, New))
	{
		Frames = FMath::Max(Frames, Turned(Old, New) / kTurnPace);
	}
	for (const TCHAR* Side : {TEXT("l"), TEXT("r")})
	{
		const FString Thigh = FString(TEXT("thigh_")) + Side, Calf = FString(TEXT("calf_")) + Side, Foot = FString(TEXT("foot_")) + Side;
		if (Walk({TEXT("root"), TEXT("pelvis"), *Thigh, *Calf, *Foot}, Old, New))
		{
			const FVector Way = (New.GetLocation() - NewHips.GetLocation()) - (Old.GetLocation() - OldHips.GetLocation());
			Frames = FMath::Max(Frames, Way.Size2D() / kFootPace);
		}
	}
	return FMath::Min(FMath::RoundToInt32(Frames), Most);
}

// How fast the clip itself moves each foot. A foot that stands in the clip may still slide over the fight's floor
// (the body doesn't go as far as the clip's steps do), and one that stands on the floor may move in the clip (a
// walk recorded on the spot): only one that moves in both is on its way somewhere.
void FSDAnimProxy::WatchFeet(const FPoseContext& Clip)
{
	static const TCHAR* Legs[2][6] = {{TEXT("root"), TEXT("pelvis"), TEXT("thigh_l"), TEXT("calf_l"), TEXT("foot_l"), TEXT("ball_l")},
									  {TEXT("root"), TEXT("pelvis"), TEXT("thigh_r"), TEXT("calf_r"), TEXT("foot_r"), TEXT("ball_r")}};
	const FBoneContainer& Bones = Clip.Pose.GetBoneContainer();
	const float Dt = Now - FeetAt;
	const bool bSame = FeetSerial == Serial && Dt < 5.f;
	if (bSame && Dt < 0.2f)
	{
		return;   // (drawn again within the same moment)
	}
	for (int32 L = 0; L < 2; ++L)
	{
		FTransform T = FTransform::Identity;
		FVector Root = FVector::ZeroVector;
		for (int32 B = 0; B < 6; ++B)
		{
			const int32 Mesh = Bones.GetPoseBoneIndexForBoneName(FName(Legs[L][B]));
			if (Mesh == INDEX_NONE)
			{
				return;
			}
			T = Clip.Pose[Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Mesh))] * T;
			Root = B == 0 ? T.GetLocation() : Root;
		}
		const FVector At = T.GetLocation();
		const FVector2D Own(At.X * Stance.Scale, At.Y * Stance.Scale);
		const FVector2D Over((At.X - Root.X) * Stance.Scale, Stance.X + Stance.Facing * Stance.Scale * (At.Y - Root.Y));
		FeetSpeed[L] = bSame ? float(FMath::Min(FVector2D::Distance(Own, FeetOwn[L]), FVector2D::Distance(Over, FeetOver[L]))) / Dt : 0.f;
		FeetOwn[L] = Own;
		FeetOver[L] = Over;
	}
	FeetSerial = Serial;
	FeetAt = Now;
}

// Remembers, bone by bone, how far the pose on the screen is from the new action's and how fast it
// was moving against it.
void FSDAnimProxy::StartBlend(const FPoseContext& To)
{
	BlendSerial = Serial;
	From = 0.f;
	Offsets.Reset();
	const int32 Num = To.Pose.GetNumBones();
	Needed = 0;
	if (Length <= 0.f || Last.Num() != Num)
	{
		return;
	}
	if (float(Most + 1) > Length)
	{
		Needed = FramesToComeRound(To, Most);
		Length = FMath::Max(Length, BlendLength(Needed));
	}
	// the new clip's own speed at this moment
	FPoseContext Next(To);
	SamplePose(Current, FMath::Min(CurrentTime + 1.f / 60.f, Current->GetPlayLength()), Next);
	OverlayUpper(Next, Upper, UpperTime + 1.f / 60.f);
	const float Dt = LastAt - BeforeAt;
	const bool bMoving = Before.Num() == Num && Dt > 0.05f && Dt < 5.f && Now - LastAt < 5.f;
	Offsets.SetNum(Num);
	for (FCompactPoseBoneIndex I : To.Pose.ForEachBoneIndex())
	{
		const int32 K = I.GetInt();
		const FTransform& New = To.Pose[I];
		FOffset& O = Offsets[K];
		O.Turn = TurnBetween(Last[K].GetRotation(), New.GetRotation());
		O.Move = Last[K].GetTranslation() - New.GetTranslation();
		if (bMoving)
		{
			O.TurnSpeed = HeldBack(TurnBetween(Last[K].GetRotation(), Before[K].GetRotation()) / Dt, Length, 0.2f);
			O.MoveSpeed = HeldBack((Last[K].GetTranslation() - Before[K].GetTranslation()) / Dt, Length, 4.f);
		}
		O.NewTurnSpeed = TurnBetween(Next.Pose[I].GetRotation(), New.GetRotation());
		O.NewMoveSpeed = Next.Pose[I].GetTranslation() - New.GetTranslation();
	}
}

// The new clip stands at its first pose for the action's first frame and moves from the second on, as fast
// as the fight runs it (a blow held back, a string's wait: not at all). From there on the offsets only make
// up for the difference in speed. (Taking the clip's speed off from the start made every change of action
// step back for a frame.)
void FSDAnimProxy::KeepPace()
{
	for (FOffset& O : Offsets)
	{
		const FVector Turn = O.Turn * BlendLeft(1.f, Length) + O.TurnSpeed * SpeedLeft(1.f, Length);
		const FVector Move = O.Move * BlendLeft(1.f, Length) + O.MoveSpeed * SpeedLeft(1.f, Length);
		const FVector Turning = O.Turn * BlendLeftPace(1.f, Length) + O.TurnSpeed * SpeedLeftPace(1.f, Length) - O.NewTurnSpeed * Pace;
		const FVector Moving = O.Move * BlendLeftPace(1.f, Length) + O.MoveSpeed * SpeedLeftPace(1.f, Length) - O.NewMoveSpeed * Pace;
		O.Turn = Turn;
		O.Move = Move;
		O.TurnSpeed = HeldBack(Turning, Length - 1.f, 0.2f);
		O.MoveSpeed = HeldBack(Moving, Length - 1.f, 4.f);
	}
	From = 1.f;
}

// The new clip's pose with what is left of the old one's way on top: a cubic that starts with the
// old offset and speed and ends at none of either.
void FSDAnimProxy::AddOffsets(FPoseContext& Pose) const
{
	if (Elapsed >= Length || Offsets.Num() != Pose.Pose.GetNumBones())
	{
		return;
	}
	const float Place = BlendLeft(Elapsed - From, Length - From);
	const float Speed = SpeedLeft(Elapsed - From, Length - From);
	for (FCompactPoseBoneIndex I : Pose.Pose.ForEachBoneIndex())
	{
		const FOffset& O = Offsets[I.GetInt()];
		FTransform& T = Pose.Pose[I];
		T.SetRotation((FQuat::MakeFromRotationVector(O.Turn * Place + O.TurnSpeed * Speed) * T.GetRotation()).GetNormalized());
		T.AddToTranslation(O.Move * Place + O.MoveSpeed * Speed);
	}
}

void FSDAnimProxy::Remember(const FPoseContext& Pose)
{
	if (Now - LastAt > 0.05f || Now < LastAt)   // (drawn again within the same moment: only the newest counts)
	{
		Swap(Last, Before);
		BeforeAt = LastAt;
		LastAt = Now;
	}
	Last.SetNum(Pose.Pose.GetNumBones(), EAllowShrinking::No);
	for (FCompactPoseBoneIndex I : Pose.Pose.ForEachBoneIndex())
	{
		Last[I.GetInt()] = Pose.Pose[I];
	}
}

void FSDAnimProxy::TurnUp(FPoseContext& Pose, float Degrees)
{
	if (FMath::Abs(Degrees) < 0.05f || Pose.Pose.GetNumBones() == 0)
	{
		return;
	}
	static const FName kBack[3] = {TEXT("spine_01"), TEXT("spine_02"), TEXT("spine_03")};
	const FBoneContainer& Bones = Pose.Pose.GetBoneContainer();
	FCSPose<FCompactPose> CS;
	CS.InitPose(Pose.Pose);
	// about the body's side: the mannequin faces +Y, so its side is X, and a turn about +X lifts what is ahead
	const FQuat Share(FVector::XAxisVector, FMath::DegreesToRadians(Degrees / UE_ARRAY_COUNT(kBack)));
	for (const FName& Name : kBack)
	{
		const int32 Index = Bones.GetPoseBoneIndexForBoneName(Name);
		const FCompactPoseBoneIndex Bone = Index == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE)
															   : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Index));
		if (!Bone.IsValid())
		{
			continue;
		}
		FTransform At = CS.GetComponentSpaceTransform(Bone);
		At.SetRotation(Share * At.GetRotation());
		TArray<FBoneTransform> One;
		One.Emplace(Bone, At);
		CS.SafeSetCSBoneTransforms(One);   // (what hangs from it goes along)
	}
	FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(MoveTemp(CS), Pose.Pose);
}

bool FSDAnimProxy::Evaluate(FPoseContext& Output)
{
	if (!Current)
	{
		Output.ResetToRefPose();
		return true;
	}
	SamplePose(Current, CurrentTime, Output);
	static const bool bNoFit = FParse::Param(FCommandLine::Get(), TEXT("sdnofit"));
	if (Pair != ESDPair::None && !bNoFit)
	{
		FSDPairFit::Apply(Output, *Current, CurrentTime, Pair == ESDPair::Doer);
	}
	WatchFeet(Output);
	OverlayUpper(Output, Upper, UpperTime);
	if (Serial != BlendSerial)
	{
		StartBlend(Output);
	}
	if (From < 1.f && Elapsed > 1.f && Length > 1.f)
	{
		KeepPace();
	}
	AddOffsets(Output);
	Remember(Output);
	Stabs[0].Apply(Output, TEXT('r'));
	Stabs[1].Apply(Output, TEXT('l'));
	static const bool bNoAim = FParse::Param(FCommandLine::Get(), TEXT("sdnoaim"));
	if (!bNoAim)
	{
		TurnUp(Output, Stance.Aim);   // (not remembered: it comes and goes smoothly by itself)
	}
	static const bool bNoSnap = FParse::Param(FCommandLine::Get(), TEXT("sdnosnap"));
	static const bool bNoFeet = FParse::Param(FCommandLine::Get(), TEXT("sdnofeet"));
	if (Output.Pose.GetNumBones() > 0)
	{
		// keep the body over the actor (only the root's height stays); the mannequin faces +Y
		FTransform& Root = Output.Pose[FCompactPoseBoneIndex(0)];
		Root.SetTranslation(FVector(0.0, -Anchor, Root.GetTranslation().Z + HeightFix));
		if (!bNoFeet)
		{
			Feet.Apply(Output, Stance, Now, FeetSpeed);
		}
		// (a body thrown about has other things to do than to reach for its sword: its arms are the clip's own)
		const double OnGrip = Pair == ESDPair::Done ? 0.0 : Grip.Apply(Output, Play ? 1.0 - FMath::Max(Play->Turned(CurrentTime), Play->Meeting(CurrentTime)) : 1.0);
		if (HeldAs && !(Play && Play->IsSheathed(CurrentTime)))
		{
			FPoseContext Held(Output);
			SamplePose(HeldAs, 0.f, Held);
			for (const TCHAR Side : HeldIn)
			{
				FSDHandGrip::Close(Output, Held.Pose, Side, 1.0);
			}
			if (OnGrip > 0.0)
			{
				FSDHandGrip::Close(Output, Held.Pose, TEXT('l'), OnGrip);
			}
		}
		Scabbard.Apply(Output, Play, CurrentTime);
		Drawn.Take(Output);
		TurnUp(Output, Drawn.Lean);
		Drawn.Apply(Output);
		FSDShoulderPlate::Apply(Output);
		if (!bNoSnap)
		{
			SnapIkBones(Output);
		}
		FSDFace::Apply(Output, Face);
	}
	return true;
}
