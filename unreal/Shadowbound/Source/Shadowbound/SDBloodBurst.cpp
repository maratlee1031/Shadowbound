#include "SDBloodBurst.h"

#include "Engine/World.h"
#include "GeometryCache.h"
#include "GeometryCacheComponent.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "SDFateStage.h"
#include "SDPreload.h"
#include "UObject/StrongObjectPtr.h"

namespace
{
	// dark and wet (Tools/make_blood_material.py)
	const TCHAR* const kLiquid = TEXT("/Game/SD/Materials/M_ExecutionBlood.M_ExecutionBlood");
}

ASDBloodBurst::ASDBloodBurst()
{
	PrimaryActorTick.bCanEverTick = true;
	Tags.Add(USDFateStage::KeepTag);   // (seen on the execution's black stage too)
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Liquid = CreateDefaultSubobject<UGeometryCacheComponent>(TEXT("Liquid"));
	Liquid->SetupAttachment(RootComponent);
	Liquid->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Liquid->SetCastShadow(false);
	Liquid->SetLooping(false);
}

const ASDBloodBurst::FKind& ASDBloodBurst::Of(bool bLast)
{
	// (the pack's clips that tear into threads and sheets, from where they have; its others hang together in lumps)
	static const FKind Blow = {{TEXT("BloodExplosion01"), TEXT("BloodExplosion05")}, 0.38f, 1.5f, 0.9f, 130.0, 130.0, 0.16f, 1.3f};
	static const FKind Last = {{TEXT("BloodExplosion08")}, 0.42f, 2.f, 15.f, 0.0, 0.0, 0.2f, 1.f};
	return bLast ? Last : Blow;
}

FString ASDBloodBurst::PathOf(const TCHAR* Name)
{
	return FString::Printf(TEXT("/Game/BloodFX_Alembic/Alembic/%s.%s"), Name, Name);
}

UGeometryCache* ASDBloodBurst::Load(const TCHAR* Name)
{
	static TMap<FString, TStrongObjectPtr<UGeometryCache>> Loaded;   // (a clip that isn't there is looked for once only)
	if (const TStrongObjectPtr<UGeometryCache>* Known = Loaded.Find(Name))
	{
		return Known->Get();
	}
	// (test switch: -sdnoblood plays without the pack, as on a computer that has not got it)
	static const bool bNone = FParse::Param(FCommandLine::Get(), TEXT("sdnoblood"));
	UGeometryCache* Clip = bNone ? nullptr : LoadObject<UGeometryCache>(nullptr, *PathOf(Name));
	Loaded.Add(Name, TStrongObjectPtr<UGeometryCache>(Clip));
	return Clip;
}

void ASDBloodBurst::WantAll(FSDPreload& Preload)
{
	Preload.Want(kLiquid);
	for (const bool bLast : {false, true})
	{
		for (const TCHAR* Name : Of(bLast).Clips)
		{
			Preload.Want(PathOf(Name));
		}
	}
}

ASDBloodBurst* ASDBloodBurst::Spawn(UWorld* World, bool bLast, const FVector& At, double Facing)
{
	const FKind& K = Of(bLast);
	UGeometryCache* Clip = World ? Load(K.Clips[FMath::RandHelper(K.Clips.Num())]) : nullptr;
	ASDBloodBurst* Burst = Clip ? World->SpawnActor<ASDBloodBurst>(At, FRotator::ZeroRotator) : nullptr;
	if (!Burst)
	{
		return nullptr;
	}
	Burst->bLies = bLast;
	Burst->Life = K.Life;
	Burst->Long = K.Long;
	Burst->Velocity = FVector(Facing * K.Out, 40.0, K.Up);
	Burst->Roll = FMath::FRand() * 360.f;
	Burst->Liquid->SetRelativeLocation(FVector(0.0, 0.0, -kMiddle));   // turned about its own middle
	if (bLast)
	{
		// as high as it lies on our floor
		Burst->Scale = FMath::Clamp(float(At.Z / kMiddle), 0.35f, K.Scale);
		Burst->SetActorLocationAndRotation(FVector(At.X, At.Y, kMiddle * Burst->Scale + 0.5), FRotator(0.0, Burst->Roll, 0.0));
	}
	else
	{
		Burst->Scale = K.Scale * FMath::FRandRange(0.9f, 1.1f);
	}
	Burst->Show();
	Burst->Liquid->SetGeometryCache(Clip);
	if (UMaterialInterface* Dark = LoadObject<UMaterialInterface>(nullptr, kLiquid))
	{
		Burst->Liquid->SetMaterial(0, Dark);
	}
	Burst->Liquid->SetPlaybackSpeed(K.Speed);
	Burst->Liquid->SetStartTimeOffset(K.Start);
	Burst->Liquid->PlayFromStart();
	return Burst;
}

void ASDBloodBurst::Show()
{
	if (!bLies)   // along its way
	{
		const FRotator Way = Velocity.Rotation();
		SetActorRotation(FRotator(Way.Pitch, Way.Yaw, Roll));
	}
	// drawn together at the end: gone, not cut off
	const float S = Scale * FMath::Clamp((Life - Age) / 0.15f, 0.05f, 1.f);
	SetActorScale3D(FVector(S * Long, S, S));
}

void ASDBloodBurst::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	if (Age >= Life)
	{
		Destroy();
		return;
	}
	if (!bLies)
	{
		Velocity.Z -= kGravity * DeltaSeconds;
		SetActorLocation(GetActorLocation() + Velocity * DeltaSeconds);
	}
	Show();
}
