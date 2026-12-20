#include "SDAfterimage.h"

#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "SDPreload.h"

namespace
{
	const TCHAR* const kLook = TEXT("/Game/SD/Materials/M_Afterimage.M_Afterimage");
}

ASDAfterimage::ASDAfterimage()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ASDAfterimage::WantAll(FSDPreload& Preload)
{
	Preload.Want(kLook);
}

ASDAfterimage* ASDAfterimage::Spawn(UWorld* World, USkeletalMeshComponent* Body, const FVector& By, const FLinearColor& Color)
{
	UMaterialInterface* Look = LoadObject<UMaterialInterface>(nullptr, kLook);
	ASDAfterimage* Trail = World && Body && Look ? World->SpawnActor<ASDAfterimage>() : nullptr;
	if (!Trail)
	{
		return nullptr;
	}
	for (int32 i = 0; i < kCopies; ++i)
	{
		UPoseableMeshComponent* Copy = NewObject<UPoseableMeshComponent>(Trail);
		Copy->SetSkinnedAssetAndUpdate(Body->GetSkeletalMeshAsset());
		Copy->SetupAttachment(Trail->RootComponent);
		Copy->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Copy->SetCastShadow(false);
		Copy->RegisterComponent();
		FTransform At = Body->GetComponentTransform();
		At.AddToTranslation(By * (double(i) / (kCopies - 1)));
		Copy->SetWorldTransform(At);
		Copy->CopyPoseFromSkeletalComponent(Body);
		UMaterialInstanceDynamic* Own = UMaterialInstanceDynamic::Create(Look, Trail);
		Own->SetVectorParameterValue(TEXT("Color"), Color);
		Own->SetScalarParameterValue(TEXT("Strength"), 0.f);
		for (int32 m = 0; m < Copy->GetNumMaterials(); ++m)
		{
			Copy->SetMaterial(m, Own);
		}
		Trail->Copies.Add(Copy);
		Trail->Materials.Add(Own);
	}
	Trail->SetLifeSpan(kLife + kApart * kCopies + 0.1f);
	return Trail;
}

void ASDAfterimage::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	for (int32 i = 0; i < Materials.Num(); ++i)
	{
		const float Own = Age - i * kApart;
		Materials[i]->SetScalarParameterValue(TEXT("Strength"), Own < 0.f ? 0.f : FMath::Square(FMath::Max(0.f, 1.f - Own / kLife)));
	}
}
