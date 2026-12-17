#include "SDMenuGameMode.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "ContentStreaming.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PointLight.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/SceneCapture2D.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "SDCaveStage.h"
#include "SDGameInstance.h"
#include "SDShowcaseFighter.h"

namespace
{
	// a screen opens black and stays so until the textures it shows are loaded in full (not sharpening in
	// front of the player) and the lighting has settled: at least kWarmMin, at most kWarmMax seconds; then the
	// picture and the words fade in over kWarmFade
	constexpr float kWarmMin = 1.5f;
	constexpr float kWarmMax = 6.f;
	constexpr float kWarmFade = 0.5f;
	// the portrait booths: far below the stage, side by side
	const FVector kStudio(0.0, 0.0, -20000.0);
	constexpr double kBooth = 600.0;
	const FLinearColor kSitterTint(0.22f, 0.21f, 0.22f);

	// the menus' backdrop (FSDCaveStage): kCaveSpot (a point on the pack's floor, in its own coordinates) is the
	// middle of our stage, and kCaveFacing (the direction, in the pack, the camera looks in) is the way our
	// camera looks (-Y)
	const FVector kCaveSpot(-7270.0, 940.0, 20.0);   // in front of the pack's own cine camera
	constexpr double kCaveFacing = -11.0;
}

FVector ASDMenuGameMode::HeadOf(const ASDShowcaseFighter* F)
{
	const USkeletalMeshComponent* M = F->Mesh;
	for (int32 i = 0; M && i < M->GetNumBones(); ++i)
	{
		const FName Bone = M->GetBoneName(i);
		if (Bone.ToString().Contains(TEXT("head")))
		{
			return M->GetBoneLocation(Bone);
		}
	}
	return F->GetActorLocation() + FVector(0.0, 0.0, 160.0);
}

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
	// -sdnowarm (testing): no waiting
	bWarm = FParse::Param(FCommandLine::Get(), TEXT("sdnowarm"));
	WarmShown = bWarm ? kWarmFade : 0.f;
	if (Screen)
	{
		Screen->AddToViewport();
		Screen->SetRenderOpacity(bWarm ? 1.f : 0.f);
	}
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		PC->SetInputMode(FInputModeGameOnly());
		PC->bShowMouseCursor = false;
		if (PC->PlayerCameraManager && !bWarm)
		{
			PC->PlayerCameraManager->SetManualCameraFade(1.f, FLinearColor::Black, false);
		}
	}
}

void ASDMenuGameMode::UpdateWarmUp(float DeltaSeconds)
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!bWarm)
	{
		WarmTime += DeltaSeconds;
		const int32 Loading = IStreamingManager::Get().GetNumWantingResources();
		if ((WarmTime >= kWarmMin && Loading == 0) || WarmTime >= kWarmMax)
		{
			bWarm = true;
			UE_LOG(LogTemp, Log, TEXT("[SD] warmed up after %.1f s (%d still loading)"), WarmTime, Loading);
			if (PC && PC->PlayerCameraManager)
			{
				PC->PlayerCameraManager->StartCameraFade(1.f, 0.f, kWarmFade, FLinearColor::Black, false, false);
			}
		}
	}
	else
	{
		WarmShown += DeltaSeconds;
	}
	if (Screen)
	{
		Screen->SetRenderOpacity(bWarm ? FMath::Clamp(WarmShown / kWarmFade, 0.f, 1.f) : 0.f);
	}
}

void ASDMenuGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateWarmUp(DeltaSeconds);
	if (bWarm)
	{
		ReadPlayer(0);
		ReadPlayer(1);
	}
	UpdatePortraits();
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
	if (Pressed({EKeys::Q, EKeys::Gamepad_LeftShoulder})) OnMenuInput(Player, ESDMenuInput::PrevTab);
	if (Pressed({EKeys::E, EKeys::Gamepad_RightShoulder})) OnMenuInput(Player, ESDMenuInput::NextTab);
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

bool ASDMenuGameMode::AnyKeyJustPressed() const
{
	static TArray<FKey> Keys;
	if (Keys.Num() == 0)
	{
		EKeys::GetAllKeys(Keys);
		// buttons only: not the catch-all AnyKey, not the mouse's wheel, not a stick leaning (a worn stick drifts)
		Keys.RemoveAll([](const FKey& K)
		{
			return K.IsAxis1D() || K.IsAxis2D() || K.IsAxis3D() || K.IsTouch() || K.IsGesture() || K == EKeys::AnyKey
				|| K == EKeys::MouseScrollUp || K == EKeys::MouseScrollDown || K == EKeys::MouseWheelAxis
				|| K.GetFName().ToString().Contains(TEXT("Stick_"));
		});
	}
	for (int32 Player = 0; Player < 2; ++Player)
	{
		if (const APlayerController* PC = UGameplayStatics::GetPlayerController(this, Player))
		{
			for (const FKey& K : Keys)
			{
				if (PC->WasInputKeyJustPressed(K))
				{
					UE_LOG(LogTemp, Log, TEXT("[SD] any key: %s (player %d)"), *K.ToString(), Player);
					return true;
				}
			}
		}
	}
	return false;
}

bool ASDMenuGameMode::LoadCave(FVector& Centre)
{
	// -sdcave=X,Y,Facing[,Z] (testing): another spot of the cave
	FVector Spot = kCaveSpot;
	double Facing = kCaveFacing;
	FString Test;
	if (FParse::Value(FCommandLine::Get(), TEXT("sdcave="), Test, false))
	{
		TArray<FString> Parts;
		Test.ParseIntoArray(Parts, TEXT(","));
		if (Parts.Num() >= 3)
		{
			Spot = FVector(FCString::Atod(*Parts[0]), FCString::Atod(*Parts[1]), Parts.Num() > 3 ? FCString::Atod(*Parts[3]) : Spot.Z);
			Facing = FCString::Atod(*Parts[2]);
		}
	}
	return Cave.Load(GetWorld(), Spot, Facing, Centre);
}

void ASDMenuGameMode::Lens(float& SensorWidth, float& Fstop)
{
	FString Test;
	if (FParse::Value(FCommandLine::Get(), TEXT("sdlens="), Test, false))
	{
		TArray<FString> Parts;
		Test.ParseIntoArray(Parts, TEXT(","));
		if (Parts.Num() >= 2)
		{
			SensorWidth = FCString::Atof(*Parts[0]);
			Fstop = FCString::Atof(*Parts[1]);
		}
	}
}

TArray<ULightComponent*> ASDMenuGameMode::SpawnFighterLights(const FVector& Feet)
{
	return FSDCaveStage::SpawnFighterLights(GetWorld(), Feet);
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

APointLight* ASDMenuGameMode::SpawnPointLight(const FVector& At, float Candelas, const FLinearColor& Color, float Radius)
{
	APointLight* L = GetWorld()->SpawnActor<APointLight>(At, FRotator::ZeroRotator);
	L->SetMobility(EComponentMobility::Movable);
	UPointLightComponent* C = L->PointLightComponent;
	C->SetIntensityUnits(ELightUnits::Candelas);
	C->SetIntensity(Candelas);
	C->SetLightColor(Color);
	C->SetAttenuationRadius(Radius);
	C->SetCastShadows(false);
	return L;
}

void ASDMenuGameMode::SpawnLook(float ExposureBias, float Saturation)
{
	APostProcessVolume* PP = GetWorld()->SpawnActor<APostProcessVolume>();
	PP->bUnbound = true;
	FPostProcessSettings& S = PP->Settings;
	S.bOverride_AutoExposureMethod = true;
	S.AutoExposureMethod = EAutoExposureMethod::AEM_Manual;
	S.bOverride_AutoExposureBias = true;
	S.AutoExposureBias = ExposureBias;
	S.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	S.AutoExposureApplyPhysicalCameraExposure = 0;
	S.bOverride_MotionBlurAmount = true;
	S.MotionBlurAmount = 0.f;
	S.bOverride_ColorSaturation = true;
	S.ColorSaturation = FVector4(Saturation, Saturation, Saturation, 1.f);
	S.bOverride_ColorContrast = true;
	S.ColorContrast = FVector4(1.12f, 1.12f, 1.12f, 1.f);
	S.bOverride_VignetteIntensity = true;
	S.VignetteIntensity = 0.75f;
	S.bOverride_BloomIntensity = true;
	S.BloomIntensity = 1.2f;
	S.bOverride_FilmGrainIntensity = true;
	S.FilmGrainIntensity = 0.12f;
}

void ASDMenuGameMode::SpawnFog(const FLinearColor& Color, float Density)
{
	AExponentialHeightFog* Fog = GetWorld()->SpawnActor<AExponentialHeightFog>(FVector(0.0, 0.0, -200.0), FRotator::ZeroRotator);
	UExponentialHeightFogComponent* C = Fog->GetComponent();
	C->SetFogDensity(Density);
	C->SetFogHeightFalloff(0.08f);
	C->SetFogInscatteringColor(Color);
	C->SetStartDistance(400.f);
}

UTexture* ASDMenuGameMode::AddPortrait(const FSDCharacterInfo& Info, int32 Width, int32 Height, float Fov, double Distance)
{
	const FVector At = kStudio + FVector(PortraitSitters.Num() * kBooth, 0.0, 0.0);
	ASDShowcaseFighter* F = GetWorld()->SpawnActor<ASDShowcaseFighter>(At, FRotator::ZeroRotator);
	F->SetCharacter(Info, kSitterTint, true, 80.f);   // turned to show its face to the camera (+Y)
	// a grey wall behind the head, and the booth's own lights (the stage's are too far away)
	AStaticMeshActor* Wall = SpawnShape(TEXT("Plane"), At + FVector(0.0, -120.0, 150.0), FVector(8.0, 5.0, 1.0), FLinearColor(0.12f, 0.12f, 0.13f));
	if (Wall)
	{
		Wall->SetActorRotation(FRotator(0.0, 0.0, 90.0));   // stood up, facing the camera
	}
	SpawnPointLight(At + FVector(-80.0, 120.0, 200.0), 10.f, FLinearColor(0.9f, 0.9f, 1.f), 400.f);
	SpawnPointLight(At + FVector(90.0, -80.0, 190.0), 120.f, FLinearColor(1.f, 0.3f, 0.25f), 300.f);

	ASceneCapture2D* Cam = GetWorld()->SpawnActor<ASceneCapture2D>(At, FRotator::ZeroRotator);
	USceneCaptureComponent2D* C = Cam->GetCaptureComponent2D();
	C->TextureTarget = UKismetRenderingLibrary::CreateRenderTarget2D(this, Width, Height, RTF_RGBA8);
	C->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
	C->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
	C->ShowOnlyActors.Add(F);
	if (Wall)
	{
		C->ShowOnlyActors.Add(Wall);
	}
	C->FOVAngle = Fov;
	C->bCaptureEveryFrame = true;
	// only the booth's own lights: not the stage's sun, sky or haze (a backdrop level brings its own, and
	// its height fog is thick this far down)
	C->ShowFlags.SetFog(false);
	C->ShowFlags.SetVolumetricFog(false);
	C->ShowFlags.SetAtmosphere(false);
	C->ShowFlags.SetDirectionalLights(false);
	C->ShowFlags.SetSkyLighting(false);
	FPostProcessSettings& S = C->PostProcessSettings;
	C->PostProcessBlendWeight = 1.f;
	S.bOverride_AutoExposureMethod = true;
	S.AutoExposureMethod = EAutoExposureMethod::AEM_Manual;
	S.bOverride_AutoExposureBias = true;
	S.AutoExposureBias = 0.f;
	S.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	S.AutoExposureApplyPhysicalCameraExposure = 0;
	S.bOverride_ColorSaturation = true;
	S.ColorSaturation = FVector4(0.25f, 0.25f, 0.25f, 1.f);
	S.bOverride_VignetteIntensity = true;
	S.VignetteIntensity = 0.5f;
	S.bOverride_FilmGrainIntensity = true;
	S.FilmGrainIntensity = 0.f;
	PortraitSitters.Add(F);
	PortraitCameras.Add(Cam);
	PortraitDistances.Add(Distance);
	UpdatePortraits();
	return C->TextureTarget;
}

void ASDMenuGameMode::UpdatePortraits()
{
	for (int32 i = 0; i < PortraitSitters.Num(); ++i)
	{
		if (!PortraitSitters[i] || !PortraitCameras[i])
		{
			continue;
		}
		// the camera follows the head (it moves with the stance), a little below it, looking slightly up
		const FVector Head = HeadOf(PortraitSitters[i]);
		const FVector Pos = Head + FVector(10.0, PortraitDistances[i], -12.0 * PortraitDistances[i] / 120.0);
		PortraitCameras[i]->SetActorLocationAndRotation(Pos, (Head + FVector(0.0, 0.0, -8.0) - Pos).Rotation());
	}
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
