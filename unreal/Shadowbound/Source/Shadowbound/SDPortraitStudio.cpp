#include "SDPortraitStudio.h"

#include "Components/PointLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/PointLight.h"
#include "Engine/SceneCapture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "SDFateStage.h"
#include "SDShowcaseFighter.h"

namespace
{
	const FVector kStudio(0.0, 40000.0, -20000.0);   // far off the stage, below it
	constexpr double kBooth = 600.0;
	constexpr int32 kPictureSize = 160;
	constexpr float kCaptureEvery = 1.f / 15.f;       // seconds between pictures
	constexpr double kDistance = 80.0;                 // camera to face

	APointLight* SpawnLight(UWorld* World, const FVector& At, float Candelas, const FLinearColor& Color, float Radius)
	{
		APointLight* L = World->SpawnActor<APointLight>(At, FRotator::ZeroRotator);
		L->Tags.Add(USDFateStage::KeepTag);   // the booth stays lit when the stage goes dark
		L->SetMobility(EComponentMobility::Movable);
		UPointLightComponent* C = L->PointLightComponent;
		C->SetIntensityUnits(ELightUnits::Candelas);
		C->SetIntensity(Candelas);
		C->SetLightColor(Color);
		C->SetAttenuationRadius(Radius);
		C->SetCastShadows(false);
		return L;
	}
}

FVector USDPortraitStudio::HeadOf(const ASDShowcaseFighter* F)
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

UTexture* USDPortraitStudio::Add(UWorld* World, const FSDCharacterInfo& Info, int32 Side)
{
	if (!World)
	{
		return nullptr;
	}
	const FVector At = kStudio + FVector(Sitters.Num() * kBooth, 0.0, 0.0);
	ASDShowcaseFighter* F = World->SpawnActor<ASDShowcaseFighter>(At, FRotator::ZeroRotator);
	if (!F)
	{
		return nullptr;
	}
	F->Tags.Add(USDFateStage::KeepTag);
	// the fight's own colours (the left fighter light, the right one dark), turned to show its face to the
	// camera (+Y); the left one looks right, towards the middle of the screen, the right one left
	const FLinearColor Tint = Side == 0 ? FLinearColor(0.8f, 0.75f, 0.7f) : FLinearColor(0.15f, 0.15f, 0.18f);
	F->SetCharacter(Info, Tint, Side == 0, 80.f);
	// a cool light from the front and a warm one from behind, for an edge round the face
	Lights.Add(SpawnLight(World, At + FVector(-60.0, 140.0, 200.0), 20.f, FLinearColor(0.85f, 0.9f, 1.f), 400.f));
	Lights.Add(SpawnLight(World, At + FVector(Side == 0 ? -90.0 : 90.0, -90.0, 190.0), 150.f, FLinearColor(1.f, 0.55f, 0.3f), 300.f));

	ASceneCapture2D* Cam = World->SpawnActor<ASceneCapture2D>(At, FRotator::ZeroRotator);
	Cam->Tags.Add(USDFateStage::KeepTag);
	USceneCaptureComponent2D* C = Cam->GetCaptureComponent2D();
	C->TextureTarget = UKismetRenderingLibrary::CreateRenderTarget2D(this, kPictureSize, kPictureSize, RTF_RGBA8);
	C->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
	C->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
	C->ShowOnlyActors.Add(F);
	C->FOVAngle = 30.f;
	C->bCaptureEveryFrame = false;
	C->bCaptureOnMovement = false;
	// only the booth's own lights: not the stage's sun, sky or haze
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
	S.ColorSaturation = FVector4(0.35f, 0.35f, 0.35f, 1.f);
	S.bOverride_VignetteIntensity = true;
	S.VignetteIntensity = 0.6f;
	S.bOverride_MotionBlurAmount = true;
	S.MotionBlurAmount = 0.f;
	Sitters.Add(F);
	Cameras.Add(Cam);
	Sides.Add(Side);
	SinceCapture = kCaptureEvery;   // paint the first picture on the next tick
	return C->TextureTarget;
}

void USDPortraitStudio::Tick(float DeltaSeconds)
{
	SinceCapture += DeltaSeconds;
	if (SinceCapture < kCaptureEvery)
	{
		return;
	}
	SinceCapture = 0.f;
	for (int32 i = 0; i < Sitters.Num(); ++i)
	{
		if (!Sitters[i] || !Cameras[i])
		{
			continue;
		}
		// the camera follows the head (it moves with the stance), a little below it, looking slightly up
		const FVector Head = HeadOf(Sitters[i]);
		// a little above the guard, so the raised fists stay under the face
		const FVector Pos = Head + FVector(Sides[i] == 0 ? 10.0 : -10.0, kDistance, 6.0);
		Cameras[i]->SetActorLocationAndRotation(Pos, (Head + FVector(0.0, 0.0, -4.0) - Pos).Rotation());
		Cameras[i]->GetCaptureComponent2D()->CaptureScene();
	}
}

void USDPortraitStudio::End()
{
	for (AActor* A : Sitters) { if (A) A->Destroy(); }
	for (AActor* A : Cameras) { if (A) A->Destroy(); }
	for (AActor* A : Lights) { if (A) A->Destroy(); }
	Sitters.Empty();
	Cameras.Empty();
	Lights.Empty();
	Sides.Empty();
}
