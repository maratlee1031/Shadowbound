#include "SDShowcaseFighter.h"

#include "Animation/AnimSequence.h"
#include "AssetRegistry/AssetData.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

ASDShowcaseFighter::ASDShowcaseFighter()
{
	PrimaryActorTick.bCanEverTick = true;
	Mesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	// the models face +Y in their own space; the actor faces +X
	Mesh->SetRelativeRotation(FRotator(0.0, -90.0, 0.0));
	Mesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
}

void ASDShowcaseFighter::SetCharacter(const FSDCharacterInfo& Info, const FLinearColor& Tint, bool bFaceRight, float TurnToCamera)
{
	CharacterId = Info.Id;
	IdleClip = Info.IdleClip;
	SetActorRotation(FRotator(0.0, bFaceRight ? TurnToCamera : 180.0 - TurnToCamera, 0.0));

	// the clips: index the character's anim folder by clip name
	ClipPaths.Reset();
	FString Root = Info.AnimFolder;
	Root.RemoveFromEnd(TEXT("/"));
	if (!Root.IsEmpty())
	{
		IAssetRegistry& AR = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
		AR.ScanPathsSynchronous({Root}, false);
		TArray<FAssetData> Assets;
		AR.GetAssetsByPath(FName(*Root), Assets, true);
		for (const FAssetData& A : Assets)
		{
			if (A.AssetClassPath == UAnimSequence::StaticClass()->GetClassPathName())
			{
				ClipPaths.Add(A.AssetName.ToString(), A.GetObjectPathString());
			}
		}
	}

	USkeletalMesh* Model = Info.MeshPath.IsEmpty() ? nullptr : LoadObject<USkeletalMesh>(nullptr, *Info.MeshPath);
	Mesh->SetSkeletalMeshAsset(Model);
	Mesh->SetVisibility(Model != nullptr);
	if (Model)
	{
		for (int32 i = 0; i < Mesh->GetNumMaterials(); ++i)
		{
			if (UMaterialInstanceDynamic* M = Mesh->CreateAndSetMaterialInstanceDynamic(i))
			{
				M->SetVectorParameterValue(TEXT("BodyColor"), Tint);
				M->SetVectorParameterValue(TEXT("Color"), Tint);
			}
		}
	}

	// the props (swords): the old ones go, the new character's are attached
	for (UStaticMeshComponent* P : Props)
	{
		if (P)
		{
			P->DestroyComponent();
		}
	}
	Props.Reset();
	for (const FSDPropInfo& P : Info.Props)
	{
		UStaticMesh* PropMesh = LoadObject<UStaticMesh>(nullptr, *P.MeshPath);
		if (!PropMesh || !Model)
		{
			continue;
		}
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetStaticMesh(PropMesh);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetupAttachment(Mesh, P.Socket);
		C->SetRelativeLocationAndRotation(P.Location, P.Rotation);
		C->SetRelativeScale3D(FVector(P.Scale));
		C->RegisterComponent();
		Props.Add(C);
	}
	TauntLeft = 0.f;
	PlayIdle();
}

UMaterialInstanceDynamic* ASDShowcaseFighter::MakeFlatMaterial(UObject* Outer, const FLinearColor& Color)
{
	// the mannequin's body material: it is made for skinned meshes (a plain shape material is not,
	// and a character drawn with it falls back to the engine's grey) and its colour is a parameter
	static const TCHAR* kMannequin = TEXT("/Game/Unleashed_Boxer/Demo/UEmannequin/Skeleton/SK_Mannequin.SK_Mannequin");
	const USkeletalMesh* Mannequin = LoadObject<USkeletalMesh>(nullptr, kMannequin);
	UMaterialInterface* Base = Mannequin && Mannequin->GetMaterials().Num() > 0 ? Mannequin->GetMaterials()[0].MaterialInterface.Get() : nullptr;
	if (!Base)
	{
		return nullptr;
	}
	UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Base, Outer);
	M->SetVectorParameterValue(TEXT("BodyColor"), Color);
	M->SetVectorParameterValue(TEXT("Color"), Color);
	return M;
}

void ASDShowcaseFighter::MakeSilhouette()
{
	UMaterialInstanceDynamic* Black = MakeFlatMaterial(this, FLinearColor(0.f, 0.f, 0.f));
	if (!Black)
	{
		return;
	}
	for (int32 i = 0; i < Mesh->GetNumMaterials(); ++i)
	{
		Mesh->SetMaterial(i, Black);
	}
	for (UStaticMeshComponent* P : Props)
	{
		for (int32 i = 0; P && i < P->GetNumMaterials(); ++i)
		{
			P->SetMaterial(i, Black);
		}
	}
}

UAnimSequence* ASDShowcaseFighter::FindClip(const FString& Name) const
{
	const FString* Path = ClipPaths.Find(Name);
	return Path ? LoadObject<UAnimSequence>(nullptr, **Path) : nullptr;
}

void ASDShowcaseFighter::PlayIdle()
{
	if (UAnimSequence* Idle = FindClip(IdleClip))
	{
		Mesh->PlayAnimation(Idle, true);
	}
}

float ASDShowcaseFighter::PlayTaunt()
{
	UAnimSequence* Taunt = FindClip(TauntOf(CharacterId));
	if (!Taunt)
	{
		return 0.f;
	}
	Mesh->PlayAnimation(Taunt, false);
	TauntLeft = Taunt->GetPlayLength();
	return TauntLeft;
}

void ASDShowcaseFighter::MoveTo(const FVector& Target, float Seconds)
{
	MoveFrom = GetActorLocation();
	MoveTarget = Target;
	MoveTotal = FMath::Max(Seconds, 0.01f);
	MoveTime = 0.f;
}

void ASDShowcaseFighter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (TauntLeft > 0.f)
	{
		TauntLeft -= DeltaSeconds;
		if (TauntLeft <= 0.f)
		{
			PlayIdle();
		}
	}
	if (MoveTime < MoveTotal)
	{
		MoveTime = FMath::Min(MoveTime + DeltaSeconds, MoveTotal);
		const float U = FMath::InterpEaseInOut(0.f, 1.f, MoveTime / MoveTotal, 2.f);
		SetActorLocation(FMath::Lerp(MoveFrom, MoveTarget, U));
	}
}

FString ASDShowcaseFighter::TauntOf(const FString& Id)
{
	// data/showcase.json: { "frank": { "taunt": "Frank_FS3_Provoke" }, ... }, read once
	static TMap<FString, FString> Taunts;
	static bool bRead = false;
	if (!bRead)
	{
		bRead = true;
		FString Text;
		const FString Path = FString(UTF8_TO_TCHAR(SD_REPO_DIR)) / TEXT("data/showcase.json");
		TSharedPtr<FJsonObject> Json;
		if (FFileHelper::LoadFileToString(Text, *Path) && FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Json) && Json)
		{
			for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Json->Values)
			{
				const TSharedPtr<FJsonObject>* Entry = nullptr;
				FString Taunt;
				if (Pair.Value->TryGetObject(Entry) && (*Entry)->TryGetStringField(TEXT("taunt"), Taunt))
				{
					Taunts.Add(Pair.Key, Taunt);
				}
			}
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("[SD] cannot read %s"), *Path);
		}
	}
	const FString* Found = Taunts.Find(Id);
	return Found ? *Found : FString();
}
