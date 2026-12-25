#include "SDPortraitStudio.h"

#include "Components/PointLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/PointLight.h"
#include "Engine/SceneCapture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "SDFateStage.h"
#include "SDShowcaseFighter.h"

namespace
{
	const FVector kStudio(0.0, 40000.0, -20000.0);   // far off the stage, below it
	constexpr double kBooth = 600.0;
	constexpr int32 kPictureSize = 160;
	constexpr float kCaptureEvery = 1.f / 30.f;       // seconds between pictures (each fighter in turn)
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
#if !UE_BUILD_SHIPPING
	// (testing: -sdfaces=0 no pictures at all, =1 painted at once, =2 painted with the main view; -sdfacesstorm=N: N of them every frame)
	static int32 How = 1, Storm = 0;
	static const bool bRead = (FParse::Value(FCommandLine::Get(), TEXT("sdfaces="), How), FParse::Value(FCommandLine::Get(), TEXT("sdfacesstorm="), Storm), true);
	if (How == 0)
	{
		return;
	}
	for (int32 k = 0; k < Storm; ++k)
	{
		for (ASceneCapture2D* Cam : Cameras)
		{
			if (!Cam) continue;
			if (How == 2) Cam->GetCaptureComponent2D()->CaptureSceneDeferred();
			else Cam->GetCaptureComponent2D()->CaptureScene();
		}
	}
#endif
	SinceCapture += DeltaSeconds;
	if (SinceCapture < kCaptureEvery || Sitters.IsEmpty())
	{
		return;
	}
	SinceCapture = 0.f;
	// one picture at a time, in turn: both in the same frame would hold that frame up
	Next = (Next + 1) % Sitters.Num();
	if (const int32 i = Next; Sitters[i] && Cameras[i])
	{
		// the camera follows the head (it moves with the stance), a little below it, looking slightly up
		const FVector Head = Sitters[i]->HeadLocation();
		// a little above the guard, so the raised fists stay under the face
		const FVector Pos = Head + FVector(Sides[i] == 0 ? 10.0 : -10.0, kDistance, 6.0);
		Cameras[i]->SetActorLocationAndRotation(Pos, (Head + FVector(0.0, 0.0, -4.0) - Pos).Rotation());
#if !UE_BUILD_SHIPPING
		if (How == 2) Cameras[i]->GetCaptureComponent2D()->CaptureSceneDeferred();
		else
#endif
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
