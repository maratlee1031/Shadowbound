#include "SDPhotoGameMode.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/PointLight.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpectatorPawn.h"
#include "HAL/PlatformMisc.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "SDFightStage.h"
#include "SDGameInstance.h"
#include "SDShowcaseFighter.h"
#include "ShaderCompiler.h"
#include "UnrealClient.h"

namespace
{
	constexpr float kFirstWait = 12.f;   // seconds before the first picture: textures and shaders come in
	constexpr float kWait = 2.5f;        // ... before each of the others: cloth settles after a turn
	constexpr float kLeave = 0.5f;       // after a picture, before the next is set up (it is drawn a frame later)

	// the studio, the camera on +Y looking -Y
	constexpr double kDistance = 620.0;
	constexpr double kMiddle = 102.0;    // the height of the picture's middle
	constexpr float kFov = 22.5f;        // 247 cm across at the fighter
	constexpr float kStanceFov = 28.f;   // (a long blade held up)
	constexpr double kCloseDistance = 260.0;
	constexpr float kCloseFov = 18.f;
	const FLinearColor kGrey(0.16f, 0.16f, 0.165f);

	// soft and even, so every side shows its own colours: a key and a fill in front, two rims behind
	struct FStudioLight
	{
		FVector At;
		float Candelas;
		FLinearColor Color;
	};
	const FStudioLight kLights[] = {
		{FVector(-260.0, 360.0, 280.0), 34.f, FLinearColor(1.f, 0.97f, 0.93f)},
		{FVector(300.0, 340.0, 190.0), 24.f, FLinearColor(0.93f, 0.96f, 1.f)},
		{FVector(0.0, 420.0, 60.0), 10.f, FLinearColor::White},
		{FVector(-230.0, -190.0, 270.0), 34.f, FLinearColor::White},
		{FVector(230.0, -190.0, 270.0), 34.f, FLinearColor::White},
	};
}

ASDPhotoGameMode::ASDPhotoGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = ASpectatorPawn::StaticClass();
}

void ASDPhotoGameMode::BeginPlay()
{
	Super::BeginPlay();
	Camera = GetWorld()->SpawnActor<ACameraActor>();
	// (its lens is across, whatever the picture's shape)
	Camera->GetCameraComponent()->SetConstraintAspectRatio(false);
	Camera->GetCameraComponent()->bOverrideAspectRatioAxisConstraint = true;
	Camera->GetCameraComponent()->SetAspectRatioAxisConstraint(AspectRatio_MaintainXFOV);
	FString Place;
	FString List;
	if (FParse::Value(FCommandLine::Get(), TEXT("sdphotopair="), List, false))
	{
		AddPair(List);
	}
	else if (FParse::Value(FCommandLine::Get(), TEXT("sdphotoplace="), Place))
	{
		AddPlace(Place);
	}
	else if (FParse::Value(FCommandLine::Get(), TEXT("sdphoto="), List, false))
	{
		BuildStudio();
		TArray<FString> Ids;
		List.ParseIntoArray(Ids, TEXT(","));
		for (const FString& Id : Ids)
		{
			AddCharacter(Id);
		}
	}
}

void ASDPhotoGameMode::BuildStudio()
{
	// a floor and a wall of one plain grey
	UStaticMesh* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
	UMaterialInterface* Plain = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	for (const bool bWall : {false, true})
	{
		AStaticMeshActor* A = GetWorld()->SpawnActor<AStaticMeshActor>(bWall ? FVector(0.0, -420.0, 0.0) : FVector::ZeroVector,
			bWall ? FRotator(0.0, 0.0, 90.0) : FRotator::ZeroRotator);
		A->SetMobility(EComponentMobility::Movable);
		A->GetStaticMeshComponent()->SetStaticMesh(Plane);
		A->SetActorScale3D(FVector(60.0, 60.0, 1.0));
		UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Plain, A);
		M->SetVectorParameterValue(TEXT("Color"), kGrey);
		A->GetStaticMeshComponent()->SetMaterial(0, M);
	}
	for (const FStudioLight& Light : kLights)
	{
		APointLight* L = GetWorld()->SpawnActor<APointLight>(Light.At, FRotator::ZeroRotator);
		L->SetMobility(EComponentMobility::Movable);
		UPointLightComponent* C = L->PointLightComponent;
		C->SetIntensityUnits(ELightUnits::Candelas);
		C->SetIntensity(Light.Candelas);
		C->SetLightColor(Light.Color);
		C->SetSourceRadius(60.f);
		C->SetAttenuationRadius(1500.f);
		C->SetCastShadows(&Light == &kLights[0]);
	}
	APostProcessVolume* Look = GetWorld()->SpawnActor<APostProcessVolume>();
	Look->bUnbound = true;
	Look->Priority = 20.f;
	FPostProcessSettings& S = Look->Settings;
	S.bOverride_AutoExposureMethod = true;
	S.AutoExposureMethod = EAutoExposureMethod::AEM_Manual;
	S.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	S.AutoExposureApplyPhysicalCameraExposure = 0;
	S.bOverride_AutoExposureBias = true;
	S.AutoExposureBias = 0.4f;
	FParse::Value(FCommandLine::Get(), TEXT("sdexposure="), S.AutoExposureBias);
	S.bOverride_MotionBlurAmount = true;
	S.MotionBlurAmount = 0.f;
	S.bOverride_VignetteIntensity = true;
	S.VignetteIntensity = 0.f;
	S.bOverride_BloomIntensity = true;
	S.BloomIntensity = 0.15f;
}

void ASDPhotoGameMode::AddCharacter(const FString& Entry)
{
	FString Id = Entry;
	FString Pose;
	Entry.Split(TEXT(":"), &Id, &Pose);
	USDGameInstance* Game = USDGameInstance::Get(this);
	const FSDCharacterInfo* Info = Game ? Game->GetRoster().FindByPredicate([&Id](const FSDCharacterInfo& C) { return C.Id == Id; }) : nullptr;
	if (!Info)
	{
		UE_LOG(LogTemp, Warning, TEXT("[SD] photo: no character %s"), *Id);
		return;
	}
	ASDShowcaseFighter* F = GetWorld()->SpawnActor<ASDShowcaseFighter>();
	F->SetCharacter(*Info, FLinearColor::White, true);
	if (!Pose.IsEmpty())
	{
		F->HoldPose(Pose, 0.f);
	}
	const int32 Sitter = Sitters.Add(F);
	Fronts.Add(0.0);
	struct FSide { const TCHAR* Name; float Turn; bool bCloseUp; bool bStance = false; };
	// (turned clockwise from above, its right side comes to the camera)
	static const FSide kSides[] = {{TEXT("1_front"), 0.f, false}, {TEXT("2_left"), -90.f, false}, {TEXT("3_right"), 90.f, false},
		{TEXT("4_back"), 180.f, false}, {TEXT("5_close"), 0.f, true}, {TEXT("6_stance"), 0.f, false, true}};
	for (const FSide& Side : kSides)
	{
		FShot& Shot = Shots.AddDefaulted_GetRef();
		Shot.Name = Id + TEXT("_") + Side.Name;
		Shot.Sitter = Sitter;
		Shot.Turn = Side.Turn;
		Shot.bCloseUp = Side.bCloseUp;
		Shot.Stance = Side.bStance ? Info->IdleClip : FString();
	}
}

void ASDPhotoGameMode::AddPlace(const FString& Id)
{
	TUniquePtr<FSDFightStage> Stage = FSDFightStage::Make(GetWorld(), Id, 750.0);
	FSDStageShot Own;
	if (Stage && Stage->GetShot(Own))
	{
		FShot& Shot = Shots.AddDefaulted_GetRef();
		Shot.Name = Id + TEXT("_1");
		Shot.At = Own.At;
		Shot.Look = Own.Look;
		Shot.Fov = Own.Fov;
	}
	constexpr int32 kRound = 8;
	for (int32 i = 0; i < kRound; ++i)
	{
		FShot& Shot = Shots.AddDefaulted_GetRef();
		Shot.Name = FString::Printf(TEXT("%s_%d"), *Id, i + 2);
		Shot.At = FVector(0.0, 0.0, 165.0);
		Shot.Look = FRotator(4.0, -90.0 + 360.0 * i / kRound, 0.0);
		Shot.Fov = 80.f;
	}
}

void ASDPhotoGameMode::AddPair(const FString& Pair)
{
	FSDFightStage::Make(GetWorld(), TEXT("dojo"), 750.0);
	USDGameInstance* Game = USDGameInstance::Get(this);
	TArray<FString> Two;
	Pair.ParseIntoArray(Two, TEXT(";"));
	for (const FString& One : Two)
	{
		TArray<FString> Words;   // who | its clip | its x (| its own moment)
		One.ParseIntoArray(Words, TEXT("|"));
		const FSDCharacterInfo* Info = Game && Words.Num() >= 3 ? Game->GetRoster().FindByPredicate([&Words](const FSDCharacterInfo& C) { return C.Id == Words[0]; }) : nullptr;
		if (!Info)
		{
			UE_LOG(LogTemp, Warning, TEXT("[SD] photo: not a character, a clip and an x: %s"), *One);
			continue;
		}
		ASDShowcaseFighter* F = GetWorld()->SpawnActor<ASDShowcaseFighter>(FVector(FCString::Atod(*Words[2]), 0.0, 0.0), FRotator::ZeroRotator);
		F->SetCharacter(*Info, FLinearColor::White, Sitters.IsEmpty());
		F->ShowAtBest();
		Sitters.Add(F);
		Fronts.Add(0.0);
		PairClips.Add(Words[1]);
		PairHeld.Add(Words.Num() > 3 ? FCString::Atof(*Words[3]) : -1.f);
	}
	FString Text;
	TArray<FString> Moments;
	FParse::Value(FCommandLine::Get(), TEXT("sdphototimes="), Text, false);
	Text.ParseIntoArray(Moments, TEXT(","));
	TArray<FString> Cameras;
	Text.Empty();
	FParse::Value(FCommandLine::Get(), TEXT("sdphotocam="), Text, false);
	Text.ParseIntoArray(Cameras, TEXT(";"));
	for (const FString& Where : Cameras)
	{
		TArray<FString> N;
		Where.ParseIntoArray(N, TEXT(","));
		for (int32 i = 0; i < Moments.Num() && N.Num() == 6; ++i)
		{
			FShot& Shot = Shots.AddDefaulted_GetRef();
			Shot.Name = FString::Printf(TEXT("pair_%02d"), Shots.Num());
			Shot.At = FVector(FCString::Atod(*N[0]), FCString::Atod(*N[1]), FCString::Atod(*N[2]));
			Shot.Look = FRotator(FCString::Atod(*N[3]), FCString::Atod(*N[4]), 0.0);
			Shot.Fov = FCString::Atof(*N[5]);
			Shot.Moment = FCString::Atof(*Moments[i]);
		}
	}
}

double ASDPhotoGameMode::ChestYaw(const ASDShowcaseFighter& Fighter)
{
	const USkeletalMeshComponent* M = Fighter.Shown();
	if (M->GetBoneIndex(TEXT("upperarm_l")) == INDEX_NONE || M->GetBoneIndex(TEXT("upperarm_r")) == INDEX_NONE)
	{
		return Fighter.FaceFacing().Rotation().Yaw;
	}
	// square to the line between the shoulders, from the right one to the left one (Z up, left-handed)
	const FVector Across = (M->GetBoneLocation(TEXT("upperarm_l")) - M->GetBoneLocation(TEXT("upperarm_r"))).GetSafeNormal2D();
	return FVector(-Across.Y, Across.X, 0.0).Rotation().Yaw;
}

void ASDPhotoGameMode::SetUp(const FShot& Shot)
{
	for (int32 i = 0; i < Sitters.Num(); ++i)
	{
		Sitters[i]->SetActorHiddenInGame(Shot.Moment < 0.f && i != Shot.Sitter);
		if (Shot.Moment >= 0.f && PairClips.IsValidIndex(i))
		{
			Sitters[i]->HoldPose(PairClips[i], PairHeld[i] >= 0.f ? PairHeld[i] : Shot.Moment);
		}
	}
	FVector At = Shot.At;
	FRotator Look = Shot.Look;
	float Fov = Shot.Fov;
	if (Sitters.IsValidIndex(Shot.Sitter))
	{
		ASDShowcaseFighter* F = Sitters[Shot.Sitter];
		if (!Shot.Stance.IsEmpty())
		{
			F->HoldPose(Shot.Stance, 0.f);
			F->SetFacing(true, 30.f);   // side-on, as in a fight, a little towards the camera
		}
		else
		{
			F->SetActorRotation(FRotator(0.0, Fronts[Shot.Sitter] + Shot.Turn, 0.0));
		}
		At = FVector(0.0, kDistance, kMiddle);
		Look = FRotator(0.0, -90.0, 0.0);
		Fov = Shot.Stance.IsEmpty() ? kFov : kStanceFov;
		if (Shot.bCloseUp)
		{
			const FVector Head = F->HeadLocation();
			At = FVector(Head.X, Head.Y + kCloseDistance, Head.Z - 12.0);
			Fov = kCloseFov;
		}
	}
	Camera->SetActorLocationAndRotation(At, Look);
	Camera->GetCameraComponent()->SetFieldOfView(Fov);
}

void ASDPhotoGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		PC->SetViewTarget(Camera);
	}
	if (Current == 0 && GShaderCompilingManager && GShaderCompilingManager->IsCompiling())
	{
		return;   // (a look never drawn before is plain grey until its shaders are made)
	}
	const float Before = Waited;
	Waited += DeltaSeconds;
	if (Current < 0)
	{
		// the poses are in: which way each one's chest faces
		if (Waited < 1.f)
		{
			return;
		}
		for (int32 i = 0; i < Sitters.Num(); ++i)
		{
			Fronts[i] = Sitters[i]->GetActorRotation().Yaw + FMath::FindDeltaAngleDegrees(ChestYaw(*Sitters[i]), 90.0);
		}
		Current = 0;
		Waited = 0.f;
		if (Shots.Num() > 0)
		{
			SetUp(Shots[0]);
		}
		return;
	}
	if (!Shots.IsValidIndex(Current))
	{
		FPlatformMisc::RequestExit(false, TEXT("SD photos done"));
		return;
	}
	const float Wait = Current == 0 ? kFirstWait : kWait;
	if (Before < Wait && Waited >= Wait)
	{
		FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Shots") / (Shots[Current].Name + TEXT(".png")), false, false);
	}
	else if (Waited >= Wait + kLeave)
	{
		++Current;
		Waited = 0.f;
		if (Shots.IsValidIndex(Current))
		{
			SetUp(Shots[Current]);
		}
	}
}
