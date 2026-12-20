#include "SDArenaStage.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

bool FSDArenaStage::Build(UWorld* World, double HalfWidth)
{
	UWorld* W = World;
	if (!W)
	{
		return false;
	}
	if (UStaticMesh* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")))
	{
		// from under the camera to the back wall, dark stone (MK1: the floor is a strip at the bottom)
		AStaticMeshActor* Floor = W->SpawnActor<AStaticMeshActor>(FVector(0.0, 400.0, 0.0), FRotator::ZeroRotator);
		Floor->SetMobility(EComponentMobility::Movable);
		Floor->GetStaticMeshComponent()->SetStaticMesh(Plane);
		Floor->SetActorScale3D(FVector(60.0, 22.0, 1.0));
		if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
		{
			UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(M, Floor);
			D->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.045f, 0.04f, 0.038f));
			Floor->GetStaticMeshComponent()->SetMaterial(0, D);
		}
	}
	// behind the fight: a back wall with pillars, so the picture is not mostly floor and black
	if (UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")))
	{
		UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
		auto Block = [&](const FVector& At, const FVector& Scale, const FLinearColor& Color)
		{
			AStaticMeshActor* B = W->SpawnActor<AStaticMeshActor>(At, FRotator::ZeroRotator);
			B->SetMobility(EComponentMobility::Movable);
			B->GetStaticMeshComponent()->SetStaticMesh(Cube);
			B->SetActorScale3D(Scale);
			if (M)
			{
				UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(M, B);
				D->SetVectorParameterValue(TEXT("Color"), Color);
				B->GetStaticMeshComponent()->SetMaterial(0, D);
			}
		};
		Block(FVector(0.0, -560.0, 900.0), FVector(60.0, 0.4, 18.0), FLinearColor(0.05f, 0.055f, 0.07f));
		for (int32 k = -6; k <= 6; ++k)
		{
			Block(FVector(k * 420.0, -480.0, 450.0), FVector(0.9, 0.9, 9.0), FLinearColor(0.13f, 0.12f, 0.11f));
		}
		Block(FVector(0.0, -520.0, 30.0), FVector(60.0, 1.2, 0.6), FLinearColor(0.16f, 0.15f, 0.14f));   // a step along the wall's foot
	}
	// the walls at the stage's edges (the fight core stops the fighters there: corner pressure)
	if (UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")))
	{
		const double Half = HalfWidth;
		for (int32 Side = -1; Side <= 1; Side += 2)
		{
			AStaticMeshActor* Wall = W->SpawnActor<AStaticMeshActor>(FVector(Side * (Half + 20.0), 0.0, 250.0), FRotator::ZeroRotator);
			Wall->SetMobility(EComponentMobility::Movable);
			Wall->GetStaticMeshComponent()->SetStaticMesh(Cube);
			Wall->SetActorScale3D(FVector(0.4, 13.0, 5.0));   // 40 cm thick, 13 m deep (to the back wall), 5 m tall
			Wall->SetActorHiddenInGame(true);   // MK1: the stage's edge is an invisible boundary
			if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
			{
				UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(M, Wall);
				D->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.35f, 0.33f, 0.3f));
				Wall->GetStaticMeshComponent()->SetMaterial(0, D);
			}
		}
	}
	ADirectionalLight* Key = W->SpawnActor<ADirectionalLight>(FVector(0.0, 0.0, 500.0), FRotator(-35.0, -60.0, 0.0));
	Key->SetMobility(EComponentMobility::Movable);
	Key->GetLightComponent()->SetIntensity(6.f);
	Cast<UDirectionalLightComponent>(Key->GetLightComponent())->SetForwardShadingPriority(2);   // the one light used for forward shading
	ADirectionalLight* Rim = W->SpawnActor<ADirectionalLight>(FVector(0.0, 0.0, 500.0), FRotator(-20.0, 100.0, 0.0));
	Rim->SetMobility(EComponentMobility::Movable);
	Rim->GetLightComponent()->SetIntensity(3.f);
	Rim->GetLightComponent()->SetLightColor(FLinearColor(0.6f, 0.7f, 1.0f));
	Rim->GetLightComponent()->SetCastShadows(false);
	Cast<UDirectionalLightComponent>(Rim->GetLightComponent())->SetForwardShadingPriority(1);
	ADirectionalLight* Fill = W->SpawnActor<ADirectionalLight>(FVector(0.0, 0.0, 500.0), FRotator(-10.0, -90.0, 0.0));
	Fill->SetMobility(EComponentMobility::Movable);
	Fill->GetLightComponent()->SetIntensity(1.2f);
	Fill->GetLightComponent()->SetCastShadows(false);

	APostProcessVolume* PP = W->SpawnActor<APostProcessVolume>();
	PP->bUnbound = true;
	PP->Settings.bOverride_AutoExposureMethod = true;
	PP->Settings.AutoExposureMethod = EAutoExposureMethod::AEM_Manual;
	PP->Settings.bOverride_AutoExposureBias = true;
	PP->Settings.AutoExposureBias = 0.f;
	// plain exposure (not a physical camera's): a light of a few lux shows as it should
	PP->Settings.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	PP->Settings.AutoExposureApplyPhysicalCameraExposure = 0;
	PP->Settings.bOverride_MotionBlurAmount = true;
	PP->Settings.MotionBlurAmount = 0.f;
	return true;
}
