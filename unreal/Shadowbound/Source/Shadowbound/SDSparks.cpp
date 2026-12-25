#include "SDSparks.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	const TCHAR* const kGlow = TEXT("/Game/SD/Materials/M_WeaponGlow.M_WeaponGlow");
	const TCHAR* const kShape = TEXT("/Engine/BasicShapes/Sphere.Sphere");
	const FLinearColor kHot(1.f, 0.62f, 0.3f);
	constexpr float kBright = 60.f;
	constexpr double kFall = 620.0;      // cm/s2
	constexpr double kDrag = 2.6;        // 1/s
	constexpr double kDrawnOut = 0.022;  // seconds of its way each bit is long
	constexpr double kShapeSize = 100.0; // cm: the engine's sphere
}

ASDSparks::ASDSparks()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

ASDSparks* ASDSparks::Spawn(UWorld* World, const FVector& At, int32 Count, float Speed)
{
	UStaticMesh* Shape = LoadObject<UStaticMesh>(nullptr, kShape);
	UMaterialInterface* Glow = LoadObject<UMaterialInterface>(nullptr, kGlow);
	ASDSparks* Sparks = World && Shape && Glow ? World->SpawnActor<ASDSparks>() : nullptr;
	if (!Sparks)
	{
		return nullptr;
	}
	UMaterialInstanceDynamic* Look = UMaterialInstanceDynamic::Create(Glow, Sparks);
	Look->SetVectorParameterValue(TEXT("Color"), kHot);
	Look->SetScalarParameterValue(TEXT("Strength"), kBright);
	for (int32 i = 0; i < Count; ++i)
	{
		FVector Way = FMath::VRand();
		Way.Z = FMath::Abs(Way.Z) * 0.8 + 0.1;
		Way.Y *= 0.7;
		Sparks->Bits.Add({At, Way * Speed * FMath::FRandRange(0.25f, 1.f), FMath::FRandRange(0.25f, 0.7f), FMath::FRandRange(0.9f, 2.f)});
		UStaticMeshComponent* Bit = NewObject<UStaticMeshComponent>(Sparks);
		Bit->SetupAttachment(Sparks->RootComponent);
		Bit->SetMobility(EComponentMobility::Movable);
		Bit->SetStaticMesh(Shape);
		Bit->SetMaterial(0, Look);
		Bit->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Bit->SetCastShadow(false);
		Bit->RegisterComponent();
		Sparks->Steel.Add(Bit);
	}
	Sparks->Tick(0.f);
	return Sparks;
}

void ASDSparks::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const double Step = double(DeltaSeconds) * Pace;
	Age += float(Step);
	bool bAny = false;
	for (int32 i = 0; i < Bits.Num(); ++i)
	{
		FBit& B = Bits[i];
		B.Speed *= FMath::Exp(-kDrag * Step);
		B.Speed.Z -= kFall * Step;
		B.At += B.Speed * Step;
		const double Left = FMath::Clamp(1.0 - double(Age) / B.Life, 0.0, 1.0);
		bAny |= Left > 0.0;
		Steel[i]->SetVisibility(Left > 0.0);
		// (as long as its way in a moment, thinner and thinner)
		const double Thick = B.Thick * FMath::Sqrt(Left);
		const double Long = FMath::Max(Thick, B.Speed.Size() * kDrawnOut);
		Steel[i]->SetWorldTransform(FTransform(B.Speed.Rotation(), B.At, FVector(Long, Thick, Thick) / kShapeSize));
	}
	if (!bAny)
	{
		Destroy();
	}
}
