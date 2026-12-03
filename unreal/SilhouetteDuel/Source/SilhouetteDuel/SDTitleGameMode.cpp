#include "SDTitleGameMode.h"

#include "Blueprint/UserWidget.h"
#include "Camera/CameraActor.h"
#include "Engine/World.h"
#include "Kismet/KismetSystemLibrary.h"
#include "SDGameInstance.h"
#include "SDShowcaseFighter.h"
#include "SDTitleWidget.h"

namespace
{
	// the camera drifts round the middle of the stage, never stopping
	const FVector kCentre(0.0, 0.0, 0.0);
	constexpr double kOrbit = 430.0;        // the camera's distance from the middle
	constexpr double kCameraHeight = 140.0;
}

USDScreenWidget* ASDTitleGameMode::CreateScreen()
{
	TitleScreen = CreateWidget<USDTitleWidget>(GetWorld(), USDTitleWidget::StaticClass());
	return TitleScreen;
}

void ASDTitleGameMode::BeginPlay()
{
	BuildScene();
	Super::BeginPlay();   // (creates the screen)
	// the character cards: a live portrait and a sentence about each playable character
	if (USDGameInstance* GI = USDGameInstance::Get(this); GI && TitleScreen)
	{
		for (const FSDCharacterInfo& C : GI->GetRoster())
		{
			if (C.IsPlayable())
			{
				TitleScreen->AddCharacterCard(C.DisplayName(), ASDShowcaseFighter::TextOf(C.Id, TEXT("intro")), AddPortrait(C, USDTitleWidget::CardPictureWidth, USDTitleWidget::CardPictureHeight, 40.f, 230.0));
			}
		}
	}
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
