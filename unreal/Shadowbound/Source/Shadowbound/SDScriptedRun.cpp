#include "SDScriptedRun.h"
#include "Engine/Engine.h"

#include "Components/SkeletalMeshComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "SDBlade.h"
#include "SDFighterActor.h"
#include "Components/StaticMeshComponent.h"
#include "SDCoreIncludes.h"
#include "SDPictures.h"
#include "SDSounds.h"
#include "UnrealClient.h"

void FSDScriptedRun::Read(const TCHAR* CommandLine)
{
	FParse::Value(CommandLine, TEXT("sdshots="), ShotEvery);
	FParse::Value(CommandLine, TEXT("sdshotsfrom="), ShotFrom);
	FParse::Value(CommandLine, TEXT("sdframes="), MaxFrames);
	ShotDir = FPaths::ProjectSavedDir() / TEXT("Shots");
	bGrip = FParse::Param(FCommandLine::Get(), TEXT("sdgrip"));
	FParse::Value(FCommandLine::Get(), TEXT("sdshotdir="), ShotDir);   // (two runs at once: a folder each)
	bBones = FParse::Param(CommandLine, TEXT("sdbones"));
	FString Text;
	if (FParse::Value(CommandLine, TEXT("sdpreview="), Text, false))
	{
		Text.ParseIntoArray(Preview, TEXT(","));
	}
}

bool FSDScriptedRun::WindowReady(const UWorld* World) const
{
	const UGameViewportClient* VC = World ? World->GetGameViewport() : nullptr;
	return VC && VC->Viewport && VC->Viewport->GetSizeXY().X >= 64;
}

void FSDScriptedRun::AfterFightFrame()
{
	// the frame rate over about each second ("[SD] fps 58.2 at frame 1200")
	const double Now = FPlatformTime::Seconds();
	if (SecondFrames == 0)
	{
		SecondStart = Now;
	}
	else if (Now - SecondStart >= 1.0)
	{
		UE_LOG(LogTemp, Log, TEXT("[SD] fps %.1f at frame %d"), SecondFrames / (Now - SecondStart), FramesRun);
		SecondStart = Now;
		SecondFrames = 0;
	}
	++SecondFrames;
	// (-sdprofile=N: what the graphics card spent frame N on, in the log)
	int32 ProfileAt = -1;
	if (GEngine && FParse::Value(FCommandLine::Get(), TEXT("sdprofile="), ProfileAt) && FramesRun == ProfileAt)
	{
		GEngine->Exec(GWorld, TEXT("ProfileGPU"));
	}
	if (ShotEvery > 0 && FramesRun >= ShotFrom && FramesRun % ShotEvery == 0)
	{
		// (-sdshotsui: with the HUD on them)
		static const bool bWithUi = FParse::Param(FCommandLine::Get(), TEXT("sdshotsui"));
		if (USDSounds* Sounds = USDSounds::Get(GWorld))
		{
			Sounds->NotePicture(FramesRun);
		}
		FSDPictures::Take(FString::Printf(TEXT("%s/f%04d.png"), *ShotDir, FramesRun), bWithUi);
	}
	++FramesRun;
	if (bBones && (FramesRun >= MaxFrames || FramesRun % 60 == 0))   // (now and then: a match may end, and the game with it, before the last picture)
	{
		FFileHelper::SaveStringToFile(BoneLines, *(ShotDir / TEXT("bones.txt")));
	}
	if (FramesRun >= MaxFrames)
	{
		if (USDSounds* Sounds = USDSounds::Get(GWorld))
		{
			Sounds->EndRecording();
		}
		FPlatformMisc::RequestExit(false, TEXT("SD script done"));
	}
}

bool FSDScriptedRun::StepGrip(ASDFighterActor* Body, FVector& OutLoc, FRotator& OutRot)
{
	static const bool bFar = FParse::Param(FCommandLine::Get(), TEXT("sdgripfar"));   // (the whole body, from the front of the stage)
	const int32 kSettle = bFar ? 14 : 24;   // frames for each view
	const int32 kViews = bFar ? 1 : 3;
	TArray<FName> Hands;
	for (USceneComponent* C : Body->Shown()->GetAttachChildren())
	{
		if (C && C->GetAttachSocketName().ToString().StartsWith(TEXT("hand"))) Hands.AddUnique(C->GetAttachSocketName());
	}
	const int32 View = FramesRun / kSettle;
	if (bFar) Hands.SetNum(FMath::Min(Hands.Num(), 1));
	const int32 PerClip = FMath::Max(1, Hands.Num() * kViews);
	if (Hands.Num() == 0 || View / PerClip >= Preview.Num())
	{
		FPlatformMisc::RequestExit(false, TEXT("SD grips done"));
		return false;
	}
	const FString Name = Preview[View / PerClip];
	Body->SetActorLocation(FVector::ZeroVector);
	Body->ShowClip(Name, 0.4f * Body->ClipLength(Name), uint32(View / PerClip));
	// the fist: X along what it holds, Z the way the knuckles point
	FTransform Fist;
	const FName Hand = Hands[View % PerClip / kViews];
	ASDFighterActor::HoldFrame(Body->Shown(), Hand, TEXT("fist"), Fist);
	Fist = Fist * Body->Shown()->GetSocketTransform(Hand);
	const FVector Sides[3] = {Fist.GetUnitAxis(EAxis::Z), Fist.GetUnitAxis(EAxis::Y), -Fist.GetUnitAxis(EAxis::Y)};
	const FVector Along = Fist.GetUnitAxis(EAxis::X);
	const FVector From = (Sides[View % kViews] + 0.25 * Along).GetSafeNormal();
	OutLoc = Fist.GetLocation() + From * 95.0;
	OutRot = FRotationMatrix::MakeFromXZ(-From, Along).Rotator();
	if (bFar)
	{
		OutLoc = FVector(0.0, 420.0, 110.0);
		OutRot = FRotator(0.0, -90.0, 0.0);
	}
	if (FramesRun % kSettle == kSettle - 2)
	{
		FSDPictures::Take(FString::Printf(TEXT("%s/g%03d_%s_%s_%d.png"), *ShotDir, View, *Name, *Hand.ToString(), View % kViews), false);
	}
	++FramesRun;
	return true;
}

bool FSDScriptedRun::StepPreview(ASDFighterActor* Body, FVector& OutFocus, FString& OutLabel)
{
	if (PreviewIndex >= Preview.Num())
	{
		FPlatformMisc::RequestExit(false, TEXT("SD preview done"));
		return false;
	}
	const FString Name = Preview[PreviewIndex];
	const double Len = Body->ClipLength(Name);
	OutLabel = FString::Printf(TEXT("%s  %.2f s"), *Name, PreviewFrame / 60.0);
	Body->SetActorLocation(FVector(0.0, 0.0, 0.0));
	Body->ShowClip(Name, float(PreviewFrame / 60.0), uint32(PreviewIndex));
	if (++PreviewFrame > int32(Len * 60.0))
	{
		PreviewFrame = 0;
		++PreviewIndex;
	}
	// the camera follows the hips, so poses high in the air stay in the picture
	const double Hips = Body->Mesh->GetBoneLocation(TEXT("pelvis")).Z;
	OutFocus = FVector(30.0, 0.0, FMath::Max(100.0, Hips + 10.0));
	return true;
}

void FSDScriptedRun::AfterPreviewFrame()
{
	if (ShotEvery > 0 && FramesRun % ShotEvery == 0)
	{
		FSDPictures::Take(FString::Printf(TEXT("%s/p%02d_%03d.png"), *ShotDir, PreviewIndex, PreviewFrame), false);
	}
	++FramesRun;
}

void FSDScriptedRun::MarkSegment()
{
	SegmentStarts.Add(FramesRun);
	FString Lines;
	for (int32 i = 0; i < SegmentStarts.Num(); ++i)
	{
		Lines += FString::Printf(TEXT("%d %d\n"), i, SegmentStarts[i]);
	}
	FFileHelper::SaveStringToFile(Lines, *(ShotDir / TEXT("segments.txt")));
}

void FSDScriptedRun::LogBones(const TArray<TObjectPtr<ASDFighterActor>>& Bodies, const sd::fight::Fight& Fight)
{
	if (!bBones || FramesRun == 0)
	{
		return;
	}
	static const TCHAR* Names[] = {TEXT("pelvis"), TEXT("spine_03"), TEXT("neck_01"), TEXT("head"), TEXT("upperarm_r"), TEXT("lowerarm_r"),
		TEXT("hand_r"), TEXT("upperarm_l"), TEXT("lowerarm_l"), TEXT("hand_l"), TEXT("thigh_r"), TEXT("calf_r"), TEXT("foot_r"),
		TEXT("ball_r"), TEXT("thigh_l"), TEXT("calf_l"), TEXT("foot_l"), TEXT("ball_l")};
	for (int32 i = 0; i < Bodies.Num() && i < 2; ++i)
	{
		const sd::fight::Fighter& F = Fight.fighter(i);
		const sd::fight::AttackData* A = F.currentAttack();
		FString Line = FString::Printf(TEXT("%d %d %.2f %d %d %s %.4f %s"), FramesRun - 1, i, F.x(), F.facing(), F.health(),
			UTF8_TO_TCHAR(F.anim().clip.c_str()), F.anim().time, A ? UTF8_TO_TCHAR(A->id.c_str()) : TEXT("-"));
		USkeletalMeshComponent* M = Bodies[i]->Shown();
		for (const TCHAR* N : Names)
		{
			const FVector P = M->GetBoneIndex(N) != INDEX_NONE ? M->GetBoneLocation(N) : FVector::ZeroVector;
			Line += FString::Printf(TEXT(" %s=%.1f,%.1f,%.1f"), N, P.X, P.Y, P.Z);
		}
		// a weapon's two ends: along the longest side of what is held in a hand
		for (USceneComponent* C : M->GetAttachChildren())
		{
			UMeshComponent* Part = Cast<UMeshComponent>(C);
			if (!Part || Part == static_cast<UMeshComponent*>(Bodies[i]->Shield.Get()) || !Part->GetAttachSocketName().ToString().StartsWith(TEXT("hand")))
			{
				continue;
			}
			if (!FSDBlade::Is(Part)) continue;
			FVector P0, P1;   // (its hilt and its tip)
			FSDBlade::Ends(Part, P0, P1);
			P0 = Part->GetComponentTransform().TransformPosition(P0);
			P1 = Part->GetComponentTransform().TransformPosition(P1);
			Line += FString::Printf(TEXT(" %s=%.1f,%.1f,%.1f;%.1f,%.1f,%.1f"), *Part->GetAttachSocketName().ToString(),
				P0.X, P0.Y, P0.Z, P1.X, P1.Y, P1.Z);
		}
		BoneLines += Line + TEXT("\n");
	}
}
