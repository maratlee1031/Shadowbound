#include "SDPictures.h"

#include "Async/Async.h"
#include "Engine/GameViewportClient.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Misc/CoreDelegates.h"
#include "UnrealClient.h"

static FThreadSafeCounter GPacking;

void FSDPictures::Take(const FString& File, bool bWithUi)
{
	static bool bReady = false;
	if (!bReady)
	{
		bReady = true;
		UGameViewportClient::OnScreenshotCaptured().AddStatic(&FSDPictures::Keep);   // (with this the engine writes no file itself)
		FCoreDelegates::OnPreExit.AddLambda([] { WaitFor(0); });
	}
	FScreenshotRequest::RequestScreenshot(File, bWithUi, false);
}

void FSDPictures::Keep(int32 Width, int32 Height, const TArray<FColor>& Colours)
{
	const FString File = FScreenshotRequest::GetFilename();
	if (File.IsEmpty() || Colours.Num() < Width * Height)
	{
		return;
	}
	WaitFor(23);   // (each is some 4 MB)
	GPacking.Increment();
	Async(EAsyncExecution::ThreadPool, [File, Width, Height, Copy = Colours]() mutable
	{
		for (FColor& Dot : Copy)
		{
			Dot.A = 255;
		}
		FImageUtils::SaveImageByExtension(*File, FImageView(Copy.GetData(), Width, Height));
		GPacking.Decrement();
	});
}

void FSDPictures::WaitFor(int32 Most)
{
	while (GPacking.GetValue() > Most)
	{
		FPlatformProcess::Sleep(0.002f);
	}
}
