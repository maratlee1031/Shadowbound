#include "SDMenuGameMode.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

ASDMenuGameMode::ASDMenuGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = nullptr;
	HUDClass = nullptr;
}

void ASDMenuGameMode::BeginPlay()
{
	Super::BeginPlay();
	Screen = CreateScreen();
	if (Screen)
	{
		Screen->AddToViewport();
	}
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		PC->SetInputMode(FInputModeGameOnly());
		PC->bShowMouseCursor = false;
	}
}

void ASDMenuGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ReadPlayer(0);
	ReadPlayer(1);
	if (Camera)
	{
		ViewFrom(Camera);
	}
}

void ASDMenuGameMode::ReadPlayer(int32 Player)
{
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, Player);
	if (!PC)
	{
		return;
	}
	auto Pressed = [PC](std::initializer_list<FKey> Keys)
	{
		for (const FKey& K : Keys)
		{
			if (PC->WasInputKeyJustPressed(K))
			{
				return true;
			}
		}
		return false;
	};
	// (the keyboard only ever reaches player 0)
	if (Pressed({EKeys::Up, EKeys::W, EKeys::Gamepad_DPad_Up, EKeys::Gamepad_LeftStick_Up})) OnMenuInput(Player, ESDMenuInput::Up);
	if (Pressed({EKeys::Down, EKeys::S, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_LeftStick_Down})) OnMenuInput(Player, ESDMenuInput::Down);
	if (Pressed({EKeys::Left, EKeys::A, EKeys::Gamepad_DPad_Left, EKeys::Gamepad_LeftStick_Left})) OnMenuInput(Player, ESDMenuInput::Left);
	if (Pressed({EKeys::Right, EKeys::D, EKeys::Gamepad_DPad_Right, EKeys::Gamepad_LeftStick_Right})) OnMenuInput(Player, ESDMenuInput::Right);
	if (Pressed({EKeys::Enter, EKeys::SpaceBar, EKeys::J, EKeys::Gamepad_FaceButton_Bottom, EKeys::Gamepad_Special_Right}))
	{
		OnMenuInput(Player, ESDMenuInput::Confirm);
	}
	if (Pressed({EKeys::Escape, EKeys::BackSpace, EKeys::K, EKeys::Gamepad_FaceButton_Right}))
	{
		OnMenuInput(Player, ESDMenuInput::Back);
	}
}

void ASDMenuGameMode::OnMenuInput(int32 Player, ESDMenuInput Input)
{
	if (Screen)
	{
		Screen->OnMenuInput(Player, Input);
	}
}

void ASDMenuGameMode::EnsureSecondPlayer()
{
	if (!UGameplayStatics::GetPlayerController(this, 1))
	{
		UGameplayStatics::CreatePlayer(this, 1, true);
	}
}

AStaticMeshActor* ASDMenuGameMode::SpawnShape(const TCHAR* Shape, const FVector& At, const FVector& Scale, const FLinearColor& Color)
{
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), Shape, Shape));
	if (!Mesh)
	{
		return nullptr;
	}
	AStaticMeshActor* A = GetWorld()->SpawnActor<AStaticMeshActor>(At, FRotator::ZeroRotator);
	A->SetMobility(EComponentMobility::Movable);
	A->GetStaticMeshComponent()->SetStaticMesh(Mesh);
	A->SetActorScale3D(Scale);
	if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
	{
		UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(M, A);
		D->SetVectorParameterValue(TEXT("Color"), Color);
		A->GetStaticMeshComponent()->SetMaterial(0, D);
	}
	return A;
}

ADirectionalLight* ASDMenuGameMode::SpawnLight(const FRotator& Direction, float Intensity, const FLinearColor& Color, bool bShadows, int32 Priority)
{
	ADirectionalLight* L = GetWorld()->SpawnActor<ADirectionalLight>(FVector(0.0, 0.0, 500.0), Direction);
	L->SetMobility(EComponentMobility::Movable);
	L->GetComponent()->SetIntensity(Intensity);
	L->GetComponent()->SetLightColor(Color);
	L->GetComponent()->SetCastShadows(bShadows);
	Cast<UDirectionalLightComponent>(L->GetComponent())->SetForwardShadingPriority(Priority);
	return L;
}

void ASDMenuGameMode::SpawnExposure(float Bias)
{
	APostProcessVolume* PP = GetWorld()->SpawnActor<APostProcessVolume>();
	PP->bUnbound = true;
	PP->Settings.bOverride_AutoExposureMethod = true;
	PP->Settings.AutoExposureMethod = EAutoExposureMethod::AEM_Manual;
	PP->Settings.bOverride_AutoExposureBias = true;
	PP->Settings.AutoExposureBias = Bias;
	PP->Settings.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	PP->Settings.AutoExposureApplyPhysicalCameraExposure = 0;
	PP->Settings.bOverride_MotionBlurAmount = true;
	PP->Settings.MotionBlurAmount = 0.f;
}

ACameraActor* ASDMenuGameMode::SpawnCamera(const FVector& At, const FRotator& Rotation, float Fov)
{
	ACameraActor* Cam = GetWorld()->SpawnActor<ACameraActor>(At, Rotation);
	Cam->GetCameraComponent()->SetFieldOfView(Fov);
	Cam->GetCameraComponent()->SetConstraintAspectRatio(false);
	return Cam;
}

void ASDMenuGameMode::ViewFrom(ACameraActor* Cam)
{
	for (int32 i = 0; i < 2; ++i)
	{
		APlayerController* PC = UGameplayStatics::GetPlayerController(this, i);
		if (PC && PC->GetViewTarget() != Cam)
		{
			PC->SetViewTarget(Cam);
		}
	}
}
