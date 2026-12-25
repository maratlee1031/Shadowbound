#include "SDFateStage.h"

#include "Camera/CameraActor.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "SDAnnouncer.h"
#include "SDFighterActor.h"
#include "SDWordBoard.h"

const FName USDFateStage::KeepTag(TEXT("SDKeep"));

namespace
{
	USpotLightComponent* MakeLight(AActor* Owner, const FLinearColor& Color, float Cone, bool bShadows)
	{
		USpotLightComponent* L = NewObject<USpotLightComponent>(Owner);
		L->SetMobility(EComponentMobility::Movable);
		L->SetupAttachment(Owner->GetRootComponent());
		L->SetIntensityUnits(ELightUnits::Candelas);
		L->SetLightColor(Color);
		L->SetInnerConeAngle(Cone * 0.6f);
		L->SetOuterConeAngle(Cone);
		L->SetAttenuationRadius(2500.f);
		L->SetCastShadows(bShadows);
		L->RegisterComponent();
		return L;
	}

	void Aim(USpotLightComponent* L, const FVector& From, const FVector& To)
	{
		L->SetWorldLocationAndRotation(From, (To - From).Rotation());
	}

	// is this actor a fighter, or held by one (a sword)?
	bool IsFighters(const AActor* A)
	{
		for (; A; A = A->GetAttachParentActor())
		{
			if (A->IsA<ASDFighterActor>())
			{
				return true;
			}
		}
		return false;
	}
}

void USDFateStage::Begin(UWorld* InWorld, bool bFightersToo, bool bInLamps, float InStrength)
{
	End();
	if (!InWorld)
	{
		return;
	}
	World = InWorld;
	bOn = true;
	bFightersHidden = bFightersToo;
	bLamps = bInLamps;
	Strength = InStrength;
	Time = 0.f;

	Holder = InWorld->SpawnActor<AActor>();
	Holder->Tags.Add(KeepTag);
	USceneComponent* Root = NewObject<USceneComponent>(Holder);
	Holder->SetRootComponent(Root);
	Root->RegisterComponent();

	LightWeapons(false);
	// the stage goes black: everything that is not the fighters (or kept) is hidden, lights and sky too
	for (TActorIterator<AActor> It(InWorld); It; ++It)
	{
		AActor* A = *It;
		// the fighters, as a whole actor (they show and hide their meshes themselves every frame)
		if (bFightersToo && IsFighters(A) && !A->IsHidden())
		{
			A->SetActorHiddenInGame(true);
			HiddenFighters.Add(A);
			continue;
		}
		if (A == Holder || A->Tags.Contains(KeepTag) || IsFighters(A) || (A->GetClass() == AActor::StaticClass() && !A->Tags.Contains(TEXT("SDPlace")))
			|| A->IsA<APlayerController>() || A->IsA<APlayerCameraManager>() || A->IsA<ACameraActor>())
		{
			continue;
		}
		TInlineComponentArray<USceneComponent*> Parts(A);
		for (USceneComponent* Part : Parts)
		{
			// (a sky's light taken out of the scene and put back makes the engine set up everything in it again: a stutter)
			if (USkyLightComponent* Sky = Cast<USkyLightComponent>(Part))
			{
				Dimmed.Emplace(Sky, Sky->Intensity);
				Sky->SetIntensity(0.f);
				continue;
			}
			if (Part->IsVisible())
			{
				Part->SetVisibility(false, false);
				Darkened.Add(Part);
			}
		}
	}

	// a few lights for the fighters alone: a cold lamp from above, a red edge from behind each, a faint
	// cold fill from the front
	if (!bLamps)
	{
		return;
	}
	Lamp = MakeLight(Holder, FLinearColor(0.75f, 0.85f, 1.f), 30.f, true);
	for (int32 s = 0; s < 2; ++s)
	{
		Edges.Add(MakeLight(Holder, FLinearColor(1.f, 0.07f, 0.03f), 35.f, false));
	}
	Fill = MakeLight(Holder, FLinearColor(0.5f, 0.6f, 0.9f), 40.f, false);

	Place();
}

void USDFateStage::Place()
{
	FSDStageView S;
	if (!Holder || !S.Read(World.Get()))
	{
		return;
	}
	const FVector& Middle = S.Middle;
	const FVector& Forward = S.Forward;
	const FVector& Up = S.Up;
	const FVector& Eye = S.Eye;
	const TArray<FVector>& Bodies = S.Bodies;

	// the lights: the lamp hangs over the middle and flickers like a failing bulb
	const float Flicker = 0.8f + 0.12f * FMath::Sin(Time * 23.f) * FMath::Sin(Time * 7.3f) + (FMath::Fmod(Time, 2.7f) < 0.07f ? -0.5f : 0.f);
	if (Lamp)
	{
		Lamp->SetIntensity(Strength * 18.f * Flicker);
		Aim(Lamp, Middle + FVector(0.0, 0.0, 420.0), Middle);
	}
	const FVector Side = FVector::CrossProduct(Up, Forward).GetSafeNormal();
	for (int32 s = 0; s < Edges.Num(); ++s)
	{
		const FVector Body = Bodies.IsValidIndex(s) ? Bodies[s] : Middle;
		const double Out = FVector::DotProduct(Body - Middle, Side) >= 0.0 ? 1.0 : -1.0;
		Edges[s]->SetIntensity(Strength * 34.f * (0.55f + 1.6f * USDAnnouncer::Heartbeat(Time - 0.6f)));   // (with the word's heart)
		Aim(Edges[s], Body + Forward * 300.0 + Side * (Out * 140.0) + FVector(0.0, 0.0, 170.0), Body + FVector(0.0, 0.0, 30.0));
	}
	if (Fill)
	{
		Fill->SetIntensity(Strength * 4.f);
		Aim(Fill, Eye + FVector(0.0, 0.0, -60.0), Middle);
	}
}

void USDFateStage::Tick(float DeltaSeconds)
{
	if (!bOn)
	{
		return;
	}
	Time += DeltaSeconds;
	Place();
}

void USDFateStage::LightWeapons(bool bOn) const
{
	for (TActorIterator<ASDFighterActor> It(World.Get()); It; ++It)
	{
		It->LightWeapons(bOn);
	}
}

void USDFateStage::End()
{
	if (bOn && World.IsValid())
	{
		LightWeapons(true);
	}
	for (const TWeakObjectPtr<USceneComponent>& Part : Darkened)
	{
		if (Part.IsValid())
		{
			Part->SetVisibility(true, false);
		}
	}
	Darkened.Reset();
	for (const TPair<TWeakObjectPtr<USkyLightComponent>, float>& Sky : Dimmed)
	{
		if (Sky.Key.IsValid())
		{
			Sky.Key->SetIntensity(Sky.Value);
		}
	}
	Dimmed.Reset();
	for (const TWeakObjectPtr<AActor>& A : HiddenFighters)
	{
		if (A.IsValid())
		{
			A->SetActorHiddenInGame(false);
		}
	}
	HiddenFighters.Reset();
	bFightersHidden = false;
	if (Holder)
	{
		Holder->Destroy();
	}
	Holder = nullptr;
	Lamp = nullptr;
	Fill = nullptr;
	Edges.Reset();
	bOn = false;
}
