#include "SDMist.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "SDPreload.h"

namespace
{
	constexpr double kBall = 100.0;   // cm: the engine's sphere
	const TCHAR* const kMist = TEXT("/Game/SD/Materials/M_Mist.M_Mist");
	const TCHAR* const kEmber = TEXT("/Game/SD/Materials/M_Ember.M_Ember");
	struct FKind { const TCHAR* Material; int32 Most; FLinearColor Colour; };
	const FKind kLooks[] = {
		{kMist, 120, FLinearColor(0.07f, 0.115f, 0.026f)},   // poison: a sick, dark green
		{kMist, 220, FLinearColor(0.15f, 0.14f, 0.125f)},    // dust
		{kMist, 90, FLinearColor(0.3f, 0.29f, 0.28f)},       // steam
		{kEmber, 130, FLinearColor(1.0f, 0.2f, 0.03f)}};
}

ASDMist::ASDMist()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void ASDMist::WantAll(FSDPreload& Preload)
{
	Preload.Want(kMist);
	Preload.Want(kEmber);
}

ASDMist* ASDMist::Of(UWorld* World)
{
	if (TActorIterator<ASDMist> It(World); It)
	{
		return *It;
	}
	ASDMist* Mist = World->SpawnActor<ASDMist>();
	UStaticMesh* Ball = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	for (int32 k = 0; Mist && Ball && k < kKinds; ++k)
	{
		UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, kLooks[k].Material);
		if (!Base)
		{
			continue;
		}
		UMaterialInstanceDynamic* Look = UMaterialInstanceDynamic::Create(Base, Mist);
		Look->SetVectorParameterValue(TEXT("Colour"), kLooks[k].Colour);
		UInstancedStaticMeshComponent* All = NewObject<UInstancedStaticMeshComponent>(Mist);
		All->SetupAttachment(Mist->GetRootComponent());
		All->SetStaticMesh(Ball);
		All->SetMaterial(0, Look);
		All->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		All->SetCastShadow(false);
		All->SetReceivesDecals(false);
		All->SetTranslucentSortPriority(2 + k);
		All->SetNumCustomDataFloats(1);
		All->RegisterComponent();
		TArray<FTransform> None;
		None.Init(FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector), kLooks[k].Most);
		All->AddInstances(None, false, true);
		Mist->Balls[k] = All;
		Mist->Clouds[k].Puffs.SetNum(kLooks[k].Most);
		for (FPuff& P : Mist->Clouds[k].Puffs)
		{
			P.Age = P.Life;
		}
	}
	return Mist;
}

void ASDMist::Puff(ESDMist Kind, const FPuff& P)
{
	FCloud& Cloud = Clouds[int32(Kind)];
	if (Cloud.Puffs.Num())
	{
		Cloud.Next = (Cloud.Next + 1) % Cloud.Puffs.Num();
		Cloud.Puffs[Cloud.Next] = P;
		Cloud.Puffs[Cloud.Next].Age = 0.f;
	}
}

void ASDMist::Clear()
{
	for (FCloud& Cloud : Clouds)
	{
		for (FPuff& P : Cloud.Puffs)
		{
			P.Age = P.Life;
		}
	}
	Advance(0.f, true);
}

void ASDMist::Advance(float Seconds, bool bShown)
{
	for (int32 k = 0; k < kKinds; ++k)
	{
		FCloud& Cloud = Clouds[k];
		if (!Balls[k])
		{
			continue;
		}
		Balls[k]->SetVisibility(bShown);
		bool bAny = false;
		for (FPuff& P : Cloud.Puffs)
		{
			if (P.Age < P.Life)
			{
				bAny = true;
				P.Age += Seconds;
				P.At += P.Speed * Seconds;
				P.At.Z = FMath::Max(P.At.Z, 1.0);
				P.Speed *= FMath::Exp(-P.Slows * Seconds);
				P.Speed.Z -= P.Falls * Seconds;
			}
		}
		if (!bAny && !Cloud.bDrawn)
		{
			continue;   // (nothing there, and nothing there before)
		}
		Cloud.bDrawn = bAny;
		for (int32 i = 0; i < Cloud.Puffs.Num(); ++i)
		{
			const FPuff& P = Cloud.Puffs[i];
			const float U = FMath::Clamp(P.Age / FMath::Max(P.Life, 0.01f), 0.f, 1.f);
			const double Size = U < 1.f ? FMath::Lerp(P.Size, P.Grown, FMath::Sqrt(U)) / kBall : 0.0;
			Balls[k]->UpdateInstanceTransform(i, FTransform(FQuat::Identity, P.At, FVector(Size)), true, false, true);
			Balls[k]->SetCustomDataValue(i, 0, P.Thick * FMath::Min(1.f, U * 7.f) * (1.f - U * U), false);   // (it comes quickly and goes slowly)
		}
		Balls[k]->MarkRenderStateDirty();
	}
}
