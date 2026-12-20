#include "SDLoadingScreen.h"

#include "AssetCompilingManager.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/UserInterfaceSettings.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/Parse.h"
#include "MoviePlayer.h"
#include "PipelineStateCache.h"
#include "ShaderCompiler.h"
#include "UnrealEngine.h"
#include "SDLoadingRing.h"
#include "SDPreload.h"
#include "SDScreenWidget.h"
#include "ContentStreaming.h"
#include "UObject/UObjectGlobals.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SDPIScaler.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "Styling/CoreStyle.h"

void FSDLoadingScreen::Start(UGameInstance* InOwner)
{
	Owner = InOwner;
	if (FParse::Param(FCommandLine::Get(), TEXT("sdnoloading")) || IsRunningCommandlet())
	{
		return;
	}
	LeavingHandle = FCoreUObjectDelegates::PreLoadMap.AddRaw(this, &FSDLoadingScreen::OnLeaving);
	LoadedHandle = FCoreUObjectDelegates::PostLoadMapWithWorld.AddRaw(this, &FSDLoadingScreen::OnLoaded);
	TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this, &FSDLoadingScreen::Tick));
}

void FSDLoadingScreen::Stop()
{
	FCoreUObjectDelegates::PreLoadMap.Remove(LeavingHandle);
	FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(LoadedHandle);
	FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
	Hide();
}

namespace
{
	constexpr int32 kWord = 26;            // its size
	constexpr int32 kWordSpacing = 420;
	constexpr float kAbove = 0.76f;        // the share of the screen's height above the ring
	const FLinearColor kInk(0.86f, 0.86f, 0.88f);
}

TSharedRef<SWidget> FSDLoadingScreen::Make()
{
	return SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
		.BorderBackgroundColor(FLinearColor::Black)
		.Padding(0.f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().FillHeight(kAbove)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[
				SNew(SSDLoadingRing).Radius(24.f).Thickness(4.f).Color(kInk)
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 22.f, 0.f, 0.f)
			[
				SNew(STextBlock).Text(FText::FromString(TEXT("LOADING")))
					.Font(USDScreenWidget::MenuFont(kWord, true, kWordSpacing)).ColorAndOpacity(kInk)
			]
			+ SVerticalBox::Slot().FillHeight(1.f - kAbove)
		];
}

void FSDLoadingScreen::OnLeaving(const FString& Map)
{
	if (IGameMoviePlayer* Player = IsMoviePlayerEnabled() ? GetMoviePlayer() : nullptr)
	{
		FLoadingScreenAttributes Screen;
		// (the game's own picture is scaled to its size by the engine, the movie player's is not: the same here, or the
		// word would change size as one takes over from the other)
		const FIntPoint Size(GSystemResolution.ResX, GSystemResolution.ResY);
		Screen.WidgetLoadingScreen = SNew(SDPIScaler).DPIScale(GetDefault<UUserInterfaceSettings>()->GetDPIScaleBasedOnSize(Size))[Make()];
		Screen.bMoviesAreSkippable = false;
		Screen.MinimumLoadingScreenDisplayTime = 0.f;
		Player->SetupLoadingScreen(Screen);
	}
}

void FSDLoadingScreen::OnLoaded(UWorld* World)
{
	// (a map of the game: its world belongs to our game instance)
	if (!World || !Owner.IsValid() || World->GetGameInstance() != Owner.Get() || !World->IsGameWorld())
	{
		return;
	}
	Waiting = World;
	Frames = 0;
	Still = 0;
	FadeLeft = -1.f;
	bAsked = false;
	Since = ReadBy = FPlatformTime::Seconds();
	Show(World);
	SetWorldTime(kTimeCrawl);
	HurryReading(true);
}

void FSDLoadingScreen::SetWorldTime(float Dilation)
{
	if (UWorld* World = Waiting.Get())
	{
		if (AWorldSettings* Settings = World->GetWorldSettings())
		{
			Settings->SetTimeDilation(Dilation);
		}
	}
}

void FSDLoadingScreen::HurryReading(bool bOn)
{
	if (const UWorld* World = Waiting.Get())
	{
		if (AWorldSettings* Settings = World->GetWorldSettings())
		{
			Settings->bHighPriorityLoadingLocal = bOn;
		}
	}
}

void FSDLoadingScreen::Show(UWorld* World)
{
	UGameViewportClient* Viewport = World->GetGameViewport();
	if (!Viewport)
	{
		return;
	}
	Hide();
	Overlay = Make();
	Viewport->AddViewportWidgetContent(Overlay.ToSharedRef(), 10000);
}

void FSDLoadingScreen::Hide()
{
	if (Overlay.IsValid())
	{
		if (GEngine && GEngine->GameViewport)
		{
			GEngine->GameViewport->RemoveViewportWidgetContent(Overlay.ToSharedRef());
		}
		Overlay.Reset();
	}
}

// something the new map shows is still on its way
bool FSDLoadingScreen::IsLoading() const
{
	return FSDPreload::IsAnyLoading() || (GShaderCompilingManager && GShaderCompilingManager->IsCompiling())
		|| FAssetCompilingManager::Get().GetNumRemainingAssets() > 0
		|| IStreamingManager::Get().GetNumWantingResources() > 0
		|| IsAsyncLoading()
		// (a model whose shaders the graphics card has not got yet is not drawn at all)
		|| PipelineStateCache::NumActivePrecacheRequests() > 0;
}

bool FSDLoadingScreen::Tick(float DeltaTime)
{
	UWorld* World = Waiting.Get();
	if (!World || !Overlay.IsValid())
	{
		return true;
	}
	if (FadeLeft >= 0.f)
	{
		FadeLeft -= DeltaTime;
		Overlay->SetRenderOpacity(FMath::Clamp(FadeLeft / kFade, 0.f, 1.f));
		if (FadeLeft <= 0.f)
		{
			Hide();
			Waiting.Reset();
		}
		return true;
	}
	++Frames;
	bAsked |= Frames >= kBeginFrames && World->HasBegunPlay();
	if (bAsked && Frames % kAskEvery == 0)
	{
		// everything the map has made so far is asked for, a moment at a time (waiting for all of it at once, the
		// ring would stand still)
		IStreamingManager::Get().StreamAllResources(kAskFor);
	}
	const double Now = FPlatformTime::Seconds();
	if (FSDPreload::IsAnyLoading())
	{
		ReadBy = Now;
	}
	const bool bTimeUp = Now - ReadBy > kLongest || Now - Since > kLongestRead;
	Still = bAsked && !IsLoading() ? Still + 1 : 0;
	if (Still >= kStillFrames || bTimeUp)
	{
		UE_LOG(LogTemp, Display, TEXT("[SD] loading screen held %.2f s (%s)"), FPlatformTime::Seconds() - Since, bTimeUp ? TEXT("time up") : TEXT("all loaded"));
		SetWorldTime(1.f);
		HurryReading(false);
		FadeLeft = kFade;
	}
	return true;
}
