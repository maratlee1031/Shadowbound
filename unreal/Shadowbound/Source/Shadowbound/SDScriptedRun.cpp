#include "SDScriptedRun.h"

#include "Components/SkeletalMeshComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "HAL/PlatformMisc.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "SDFighterActor.h"
#include "UnrealClient.h"

void FSDScriptedRun::Read(const TCHAR* CommandLine)
{
	FParse::Value(CommandLine, TEXT("sdshots="), ShotEvery);
	FParse::Value(CommandLine, TEXT("sdshotsfrom="), ShotFrom);
	FParse::Value(CommandLine, TEXT("sdframes="), MaxFrames);
	ShotDir = FPaths::ProjectSavedDir() / TEXT("Shots");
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
	if (ShotEvery > 0 && FramesRun >= ShotFrom && FramesRun % ShotEvery == 0)
	{
		// (-sdshotsui: with the HUD on them)
		static const bool bWithUi = FParse::Param(FCommandLine::Get(), TEXT("sdshotsui"));
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s/f%04d.png"), *ShotDir, FramesRun), bWithUi, false);
	}
	if (++FramesRun >= MaxFrames)
	{
		FPlatformMisc::RequestExit(false, TEXT("SD script done"));
	}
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
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s/p%02d_%03d.png"), *ShotDir, PreviewIndex, PreviewFrame), false, false);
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
