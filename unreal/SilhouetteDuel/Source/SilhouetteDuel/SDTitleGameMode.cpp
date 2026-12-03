#include "SDTitleGameMode.h"

#include "Blueprint/UserWidget.h"
#include "Camera/CameraActor.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetSystemLibrary.h"
#include "SDGameInstance.h"
#include "SDShowcaseFighter.h"
#include "SDTitleWidget.h"

namespace
{
	// the camera: low, in front, looking a little up at the two fighters
	const FVector kCameraAt(0.0, 760.0, 70.0);
	const FRotator kCameraLook(7.0, -90.0, 0.0);   // (pitch, yaw, roll)
	const FLinearColor kSilhouette(0.012f, 0.012f, 0.014f);
}

USDScreenWidget* ASDTitleGameMode::CreateScreen()
{
	return CreateWidget<USDTitleWidget>(GetWorld(), USDTitleWidget::StaticClass());
}

void ASDTitleGameMode::BeginPlay()
{
	BuildScene();
	Super::BeginPlay();
}

void ASDTitleGameMode::BuildScene()
{
	// the backdrop: a glowing wall from the fighters' feet up and a sun sitting on that horizon; there is
	// no floor, so below the horizon is black and the fighters stand on the line between glow and dark
	SpawnShape(TEXT("Cube"), FVector(0.0, -700.0, 700.0), FVector(80.0, 0.5, 14.0), FLinearColor(0.9f, 0.32f, 0.08f));
	SpawnShape(TEXT("Sphere"), FVector(0.0, -660.0, 210.0), FVector(4.2, 0.05, 4.2), FLinearColor(1.f, 0.85f, 0.5f));
	// lit from the front so the backdrop glows; the fighters are near black, so they stay silhouettes
	SpawnLight(FRotator(-15.0, -90.0, 0.0), 9.f, FLinearColor(1.f, 0.8f, 0.6f), false, 2);
	// a cold rim from behind traces their edges
	SpawnLight(FRotator(-25.0, 90.0, 0.0), 4.f, FLinearColor(0.6f, 0.75f, 1.f), false, 1);
	SpawnExposure(0.f);
	Camera = SpawnCamera(kCameraAt, kCameraLook, 60.f);

	// the two fighters: the first two playable characters (the same one twice if there is only one)
	TArray<FSDCharacterInfo> Playable;
	if (USDGameInstance* GI = USDGameInstance::Get(this))
	{
		for (const FSDCharacterInfo& C : GI->GetRoster())
		{
			if (C.IsPlayable())
			{
				Playable.Add(C);
			}
		}
	}
	if (Playable.Num() == 0)
	{
		return;
	}
	for (int32 i = 0; i < 2; ++i)
	{
		const FSDCharacterInfo& Info = Playable[FMath::Min(i, Playable.Num() - 1)];
		ASDShowcaseFighter* F = GetWorld()->SpawnActor<ASDShowcaseFighter>(FVector(i == 0 ? -125.0 : 125.0, 0.0, 0.0), FRotator::ZeroRotator);
		F->SetCharacter(Info, kSilhouette, i == 0, 12.f);
		F->MakeSilhouette();
		Fighters.Add(F);
	}
}

void ASDTitleGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Time += DeltaSeconds;
	if (Camera)
	{
		// a slow drift, so the picture lives
		const double Sway = FMath::Sin(Time * 0.25) * 25.0;
		Camera->SetActorLocation(kCameraAt + FVector(Sway, -FMath::Min(Time, 8.f) * 6.0, 0.0));
	}
}

void ASDTitleGameMode::StartSelect(bool bVersusCpu)
{
	USDGameInstance* GI = USDGameInstance::Get(this);
	if (!GI)
	{
		return;
	}
	FSDMatchSetup Setup = GI->GetMatchSetup();
	Setup.bVersusCpu = bVersusCpu;
	GI->SetMatchSetup(Setup);
	GI->OpenScreen(ESDScreen::Select);
}

void ASDTitleGameMode::QuitGame()
{
	UKismetSystemLibrary::QuitGame(this, GetWorld()->GetFirstPlayerController(), EQuitPreference::Quit, false);
}
