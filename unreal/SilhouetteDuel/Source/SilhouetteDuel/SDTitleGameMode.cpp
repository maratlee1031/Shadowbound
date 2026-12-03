#include "SDTitleGameMode.h"

#include "Blueprint/UserWidget.h"
#include "Camera/CameraActor.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SceneCapture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "SDGameInstance.h"
#include "SDShowcaseFighter.h"
#include "SDTitleWidget.h"

namespace
{
	// the camera drifts round the middle of the stage, never stopping
	const FVector kCentre(0.0, 0.0, 0.0);
	constexpr double kOrbit = 430.0;        // the camera's distance from the middle
	constexpr double kCameraHeight = 140.0;

	// the character page's stage: behind the menu camera, so it never sees it
	const FVector kStoryStage(0.0, 3000.0, 0.0);
	const FLinearColor kStoryTint(0.22f, 0.21f, 0.22f);
	constexpr double kStoryDistance = 340.0;   // its camera: the whole body, room for kicks
	constexpr float kStoryFov = 34.f;
	constexpr float kStoryPause = 0.9f;        // the stance between two moves
}

USDScreenWidget* ASDTitleGameMode::CreateScreen()
{
	TitleScreen = CreateWidget<USDTitleWidget>(GetWorld(), USDTitleWidget::StaticClass());
	return TitleScreen;
}

void ASDTitleGameMode::BeginPlay()
{
	BuildScene();
	BuildStoryStage();
	Super::BeginPlay();   // (creates the screen)
	if (!TitleScreen)
	{
		return;
	}
	TitleScreen->SetStoryPicture(StoryView->GetCaptureComponent2D()->TextureTarget);
	// the character cards: a live portrait, a sentence and a story about each playable character
	if (USDGameInstance* GI = USDGameInstance::Get(this))
	{
		for (const FSDCharacterInfo& C : GI->GetRoster())
		{
			if (C.IsPlayable())
			{
				Playable.Add(C);
				TitleScreen->AddCharacterCard(C.DisplayName(), ASDShowcaseFighter::TextOf(C.Id, TEXT("intro")),
					ASDShowcaseFighter::TextOf(C.Id, TEXT("style")), ASDShowcaseFighter::TextOf(C.Id, TEXT("story")),
					AddPortrait(C, USDTitleWidget::CardPictureWidth, USDTitleWidget::CardPictureHeight, 40.f, 230.0));
			}
		}
	}
	// -sdstory=N (testing): opens the character page of card N
	int32 Story = -1;
	if (FParse::Value(FCommandLine::Get(), TEXT("sdstory="), Story))
	{
		TitleScreen->ShowStory(Story);
	}
}

void ASDTitleGameMode::BuildStoryStage()
{
	// lit from the front and, in red, from behind; the camera films only while the page is open
	SpawnPointLight(kStoryStage + FVector(-120.0, 260.0, 260.0), 40.f, FLinearColor(0.9f, 0.9f, 1.f), 600.f);
	SpawnPointLight(kStoryStage + FVector(160.0, -150.0, 240.0), 300.f, FLinearColor(1.f, 0.15f, 0.1f), 500.f);
	StoryFighter = GetWorld()->SpawnActor<ASDShowcaseFighter>(kStoryStage, FRotator::ZeroRotator);
	StoryFighter->Mesh->SetVisibility(false);
	StoryView = GetWorld()->SpawnActor<ASceneCapture2D>(kStoryStage + FVector(0.0, kStoryDistance, 115.0), FRotator(-3.0, -90.0, 0.0));
	USceneCaptureComponent2D* C = StoryView->GetCaptureComponent2D();
	C->TextureTarget = UKismetRenderingLibrary::CreateRenderTarget2D(this, 960, 1080, RTF_RGBA8);
	C->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
	C->FOVAngle = kStoryFov;
	C->bCaptureEveryFrame = false;
}

void ASDTitleGameMode::ShowStory(int32 Index)
{
	if (!StoryFighter || !StoryView)
	{
		return;
	}
	StoryShown = Playable.IsValidIndex(Index) ? Index : -1;
	StoryView->GetCaptureComponent2D()->bCaptureEveryFrame = StoryShown >= 0;
	if (StoryShown < 0)
	{
		StoryFighter->Mesh->SetVisibility(false);
		return;
	}
	// facing right, towards the story, turned a little to the camera; a moment in its stance first
	StoryFighter->SetCharacter(Playable[StoryShown], kStoryTint, true, 30.f);
	StoryFighter->Mesh->SetVisibility(true);
	StoryFighter->PlayIdle();
	StoryMoveLeft = 0.8f;
	StoryView->SetActorLocation(kStoryStage + FVector(0.0, kStoryDistance, 115.0));
}

void ASDTitleGameMode::BuildScene()
{
	// a stand-in stage until the real backdrop: a dark floor fading into haze
	SpawnShape(TEXT("Plane"), FVector(0.0, 0.0, 0.0), FVector(80.0, 80.0, 1.0), FLinearColor(0.02f, 0.02f, 0.022f));
	SpawnFog(FLinearColor(0.05f, 0.03f, 0.03f), 0.01f);
	SpawnLight(FRotator(-30.0, -60.0, 0.0), 2.f, FLinearColor(0.75f, 0.8f, 0.95f), true, 2);
	SpawnLight(FRotator(-20.0, 90.0, 0.0), 4.f, FLinearColor(1.f, 0.2f, 0.12f), false, 1);
	SpawnLook(0.f, 0.55f);
	Camera = SpawnCamera(kCentre + FVector(0.0, kOrbit, kCameraHeight), FRotator(0.0, -90.0, 0.0), 50.f);

	UpdateCamera();
}

void ASDTitleGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Time += DeltaSeconds;
	UpdateCamera();
	// the character page: one move after another, a breath in the stance between them
	if (StoryShown >= 0 && StoryFighter)
	{
		StoryMoveLeft -= DeltaSeconds;
		if (StoryMoveLeft <= 0.f)
		{
			StoryMoveLeft = FMath::Max(StoryFighter->PlayRandomMove(), 0.5f) + kStoryPause;
		}
		// the moves carry it about (a dash, a flying kick): the camera follows it sideways and keeps its distance
		const FVector Head = HeadOf(StoryFighter);
		const FVector At(Head.X, Head.Y + kStoryDistance, 115.0);
		const FVector Pos = FMath::VInterpTo(StoryView->GetActorLocation(), At, DeltaSeconds, 3.f);
		const FVector Look(Pos.X, Head.Y, 100.0);
		StoryView->SetActorLocationAndRotation(Pos, (Look - Pos).Rotation());
	}
}

void ASDTitleGameMode::UpdateCamera()
{
	if (!Camera)
	{
		return;
	}
	// it never stops: a slow swing round the middle, moving in and out a little
	const double Angle = FMath::DegreesToRadians(25.0 * FMath::Sin(Time * 0.11) - 8.0);
	const double Range = kOrbit + 45.0 * FMath::Sin(Time * 0.23);
	const FVector Pos = kCentre + FVector(FMath::Sin(Angle) * Range, FMath::Cos(Angle) * Range, kCameraHeight + 12.0 * FMath::Sin(Time * 0.17));
	const FVector Look = kCentre + FVector(0.0, 0.0, 115.0);
	Camera->SetActorLocationAndRotation(Pos, (Look - Pos).Rotation());
}

void ASDTitleGameMode::QuitGame()
{
	UKismetSystemLibrary::QuitGame(this, GetWorld()->GetFirstPlayerController(), EQuitPreference::Quit, false);
}

void ASDTitleGameMode::StartSelect(bool bVersusCpu, bool bPractice)
{
	USDGameInstance* GI = USDGameInstance::Get(this);
	if (!GI)
	{
		return;
	}
	FSDMatchSetup Setup = GI->GetMatchSetup();
	Setup.bVersusCpu = bVersusCpu;
	Setup.bPractice = bPractice;
	GI->SetMatchSetup(Setup);
	GI->OpenScreen(ESDScreen::Select);
}
