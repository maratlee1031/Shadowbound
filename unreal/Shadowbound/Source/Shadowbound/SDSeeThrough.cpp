#include "SDSeeThrough.h"

#include "Components/SceneCaptureComponent2D.h"
#include "Engine/SceneCapture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "SDFateStage.h"

namespace
{
	// (Tools/make_gash_material.py makes it with the material)
	const TCHAR* const kBehind = TEXT("/Game/SD/Materials/RT_Behind.RT_Behind");
}

void FSDSeeThrough::Look(const AActor& Body, const FVector& Loc, const FRotator& Rot, float Fov)
{
	if (!Eye.IsValid())
	{
		UTextureRenderTarget2D* Into = LoadObject<UTextureRenderTarget2D>(nullptr, kBehind);
		ASceneCapture2D* New = Into ? Body.GetWorld()->SpawnActor<ASceneCapture2D>(Loc, Rot) : nullptr;
		if (!New)
		{
			return;
		}
		New->Tags.AddUnique(USDFateStage::KeepTag);
		USceneCaptureComponent2D* C = New->GetCaptureComponent2D();
		C->TextureTarget = Into;
		C->CaptureSource = ESceneCaptureSource::SCS_SceneColorHDR;   // (before the lens: it goes through the film's own with the rest)
		C->bCaptureEveryFrame = true;
		C->bCaptureOnMovement = false;
		C->bAlwaysPersistRenderingState = true;
		C->ShowFlags.SetMotionBlur(false);
		TArray<AActor*> With;
		Body.GetAttachedActors(With, true, true);
		C->HiddenActors.Append(With);
		C->HiddenActors.Add(const_cast<AActor*>(&Body));
		Eye = New;
	}
	Eye->SetActorLocationAndRotation(Loc, Rot);
	Eye->GetCaptureComponent2D()->FOVAngle = Fov;
}

void FSDSeeThrough::End()
{
	if (Eye.IsValid())
	{
		Eye->Destroy();
	}
	Eye.Reset();
}
