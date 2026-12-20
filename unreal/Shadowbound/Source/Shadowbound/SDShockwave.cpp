#include "SDShockwave.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "SDPreload.h"

namespace
{
	const TCHAR* const kMaterial = TEXT("/Game/SD/Materials/M_Shockwave.M_Shockwave");
	const TCHAR* const kPlane = TEXT("/Engine/BasicShapes/Plane.Plane");   // 100 x 100 cm, facing +Z
	constexpr float kStartRadius = 0.12f;   // where the ring starts and ends, of the square's half width
	constexpr float kEndRadius = 0.92f;
}

ASDShockwave::ASDShockwave()
{
	PrimaryActorTick.bCanEverTick = true;
	Quad = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Quad"));
	RootComponent = Quad;
	Quad->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Quad->SetCastShadow(false);
	Quad->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, kPlane));
}

void ASDShockwave::WantAll(FSDPreload& Preload)
{
	Preload.Want(kMaterial);
}

ASDShockwave* ASDShockwave::Spawn(UWorld* World, const FVector& At, float InSize, float InStrength, float InLife)
{
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.bDeferConstruction = true;
	ASDShockwave* Wave = World->SpawnActor<ASDShockwave>(At, FRotator::ZeroRotator, Params);
	if (Wave)
	{
		Wave->Size = InSize;
		Wave->Strength = InStrength;
		Wave->Life = InLife;
		Wave->FinishSpawning(FTransform(At));
	}
	return Wave;
}

void ASDShockwave::BeginPlay()
{
	Super::BeginPlay();
	// test switch: -sdfxslow=10 plays it ten times slower (a capture, a frame at a time, can see it then)
	static float Slow = [] { float V = 1.f; FParse::Value(FCommandLine::Get(), TEXT("sdfxslow="), V); return FMath::Max(V, 0.01f); }();
	Life *= Slow;
	UE_LOG(LogTemp, Verbose, TEXT("[SD] shockwave at %s, %.0f cm, strength %.3f"), *GetActorLocation().ToString(), Size, Strength);
	Age = 0.f;
	Show(0.f);
}

void ASDShockwave::Show(float T)
{
	if (!Mid)
	{
		if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, kMaterial))
		{
			Mid = UMaterialInstanceDynamic::Create(Base, this);
			Quad->SetMaterial(0, Mid);
			Mid->SetScalarParameterValue(TEXT("Seed"), FMath::FRand() * 100.f);   // each one uneven in its own way
		}
	}
	SetActorScale3D(FVector(Size / 100.f));
	// the ring runs out fast and slows down; its push dies away as it goes
	const float Out = 1.f - FMath::Square(1.f - FMath::Clamp(T, 0.f, 1.f));
	if (Mid)
	{
		Mid->SetScalarParameterValue(TEXT("Radius"), FMath::Lerp(kStartRadius, kEndRadius, Out));
		Mid->SetScalarParameterValue(TEXT("Strength"), T >= 1.f ? 0.f : Strength * (1.f - T));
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

void ASDShockwave::Tick(float DeltaSeconds)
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
		}
	}
	Show(Age / Life);
}
