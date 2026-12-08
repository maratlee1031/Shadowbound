#include "SDHitSpark.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "UObject/StrongObjectPtr.h"

namespace
{
	const TCHAR* const kMaterial = TEXT("/Game/SD/Materials/M_HitSpark.M_HitSpark");
	const TCHAR* const kPlane = TEXT("/Engine/BasicShapes/Plane.Plane");   // 100 x 100 cm, facing +Z
}

ASDHitSpark::ASDHitSpark()
{
	PrimaryActorTick.bCanEverTick = true;
	Quad = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Quad"));
	RootComponent = Quad;
	Quad->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Quad->SetCastShadow(false);
	Quad->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, kPlane));
}

void ASDHitSpark::Preload()
{
	static TStrongObjectPtr<UMaterialInterface> Held;
	if (!Held.IsValid())
	{
		Held.Reset(LoadObject<UMaterialInterface>(nullptr, kMaterial));
	}
}

ASDHitSpark* ASDHitSpark::Spawn(UWorld* World, const FVector& At, float InSize, const FLinearColor& InTint, float InLife)
{
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.bDeferConstruction = true;
	ASDHitSpark* Spark = World->SpawnActor<ASDHitSpark>(At, FRotator::ZeroRotator, Params);
	if (Spark)
	{
		Spark->Size = InSize;
		Spark->Tint = InTint;
		Spark->Life = InLife;
		Spark->FinishSpawning(FTransform(At));
	}
	return Spark;
}

void ASDHitSpark::BeginPlay()
{
	Super::BeginPlay();
	// test switch: -sdfxslow=10 plays it ten times slower (a capture, a frame at a time, can see it then)
	static float Slow = [] { float V = 1.f; FParse::Value(FCommandLine::Get(), TEXT("sdfxslow="), V); return FMath::Max(V, 0.01f); }();
	Life *= Slow;
	Seed = FMath::FRand() * 100.f;   // each flash its own spikes
	UE_LOG(LogTemp, Verbose, TEXT("[SD] hit spark at %s, %.0f cm"), *GetActorLocation().ToString(), Size);
	Age = 0.f;
	Show(0.f);
}

void ASDHitSpark::Show(float T)
{
	if (!Mid)
	{
		if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, kMaterial))
		{
			Mid = UMaterialInstanceDynamic::Create(Base, this);
			Quad->SetMaterial(0, Mid);
		}
	}
	SetActorScale3D(FVector(Size / 100.f));
	if (Mid)
	{
		Mid->SetScalarParameterValue(TEXT("Age"), FMath::Clamp(T, 0.f, 1.f));
		Mid->SetScalarParameterValue(TEXT("Seed"), Seed);
		Mid->SetScalarParameterValue(TEXT("Rays"), Rays);
		Mid->SetScalarParameterValue(TEXT("Intensity"), T >= 1.f ? 0.f : Intensity);
		Mid->SetVectorParameterValue(TEXT("Tint"), Tint);
	}
	// the square faces whatever is looking at it: the player's camera, or the editor's view
	FVector From = FVector::ZeroVector;
	bool bHaveView = false;
	if (const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0))
	{
		From = Cam->GetCameraLocation();
		bHaveView = true;
	}
	else if (GetWorld() && GetWorld()->ViewLocationsRenderedLastFrame.Num() > 0)
	{
		From = GetWorld()->ViewLocationsRenderedLastFrame[0];
		bHaveView = true;
	}
	if (!bHaveOrigin)
	{
		Origin = GetActorLocation();
		bHaveOrigin = true;
	}
	if (bHaveView)
	{
		const FVector ToView = (From - Origin).GetSafeNormal();
		SetActorLocationAndRotation(Origin + ToView * TowardView, FRotationMatrix::MakeFromZ(ToView).Rotator());
	}
}

void ASDHitSpark::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	if (Age >= Life)
	{
		if (!bLoop)
		{
			Destroy();
			return;
		}
		if (Age >= Life + LoopGap)
		{
			Age = 0.f;
			Seed = FMath::FRand() * 100.f;
		}
	}
	Show(Age / Life);
}
