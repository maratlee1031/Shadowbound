#include "SDShowcaseFighter.h"
#include "SDFighterActor.h"
#include "SDLookAsideAnimInstance.h"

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
	// no cloth simulation: the model is mirrored (a negative scale) to face the other way, and the
	// simulated cloth (a skirt, a loincloth) jitters and flickers between the legs then; it follows the body instead
	Mesh->bDisableClothSimulation = true;
}

void ASDShowcaseFighter::SetCharacter(const FSDCharacterInfo& Info, const FLinearColor& Tint, bool bFaceRight, float TurnToCamera)
{
	CharacterId = Info.Id;
	IdleClip = Info.IdleClip;
	BodyScale = Info.Scale > 0.f ? Info.Scale : 1.f;
	Moves.Reset();
	LastMove.Empty();
	SetFacing(bFaceRight, TurnToCamera);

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
	ASDFighterActor::HideMaterialsOf(Mesh, Info.HideMaterials);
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

void ASDShowcaseFighter::SetFacing(bool bFaceRight, float TurnToCamera)
{
	// facing left is the mirror image of facing right (as in the fight): turning round would show the
	// stance's back to the camera. The camera is on +Y; the models turn towards it with a negative yaw.
	SetActorRotation(FRotator(0.0, bFaceRight ? -TurnToCamera : TurnToCamera, 0.0));
	SetActorScale3D(FVector(bFaceRight ? 1.0 : -1.0, 1.0, 1.0) * BodyScale);
}

UAnimSequence* ASDShowcaseFighter::FindClip(const FString& Name) const
{
	const FString* Path = ClipPaths.Find(Name);
	return Path ? LoadObject<UAnimSequence>(nullptr, **Path) : nullptr;
}

void ASDShowcaseFighter::PlayIdle()
{
	// showcase.json may give a calmer idle for the screens (hands down, face visible): it breathes slowly
	// back and forth over only the start of the clip (Tick), so the body barely moves
	if (UAnimSequence* Calm = FindClip(TextOf(CharacterId, TEXT("idle"))))
	{
		Mesh->PlayAnimation(Calm, false);
		Mesh->SetPlayRate(0.f);
		Mesh->SetPosition(0.f, false);
		CalmLength = Calm->GetPlayLength();
		CalmTime = 0.f;
		return;
	}
	CalmLength = 0.f;
	// else the fight stance, played as made
	if (UAnimSequence* Idle = FindClip(IdleClip))
	{
		Mesh->PlayAnimation(Idle, true);
		Mesh->SetPlayRate(Speed);
	}
}

void ASDShowcaseFighter::StandLookingAside(float Degrees)
{
	UAnimSequence* Calm = FindClip(TextOf(CharacterId, TEXT("idle")));
	UAnimSequence* Clip = Calm ? Calm : FindClip(IdleClip);
	if (!Clip)
	{
		return;
	}
	TauntLeft = 0.f;
	CalmLength = 0.f;   // (the look-aside instance breathes for itself)
	Mesh->SetAnimInstanceClass(USDLookAsideAnimInstance::StaticClass());
	if (USDLookAsideAnimInstance* A = Cast<USDLookAsideAnimInstance>(Mesh->GetAnimInstance()))
	{
		A->Set(Clip, Speed, Degrees, Calm != nullptr);
	}
}

void ASDShowcaseFighter::HoldPose(const FString& Name, float At)
{
	if (UAnimSequence* Clip = FindClip(Name))
	{
		Mesh->PlayAnimation(Clip, false);
		Mesh->SetPosition(FMath::Min(At, Clip->GetPlayLength()), false);
		Mesh->SetPlayRate(0.f);
		TauntLeft = 0.f;
		CalmLength = 0.f;
	}
}

float ASDShowcaseFighter::PlayTaunt()
{
	return PlayClip(TextOf(CharacterId, TEXT("taunt")));
}

float ASDShowcaseFighter::PlayClip(const FString& Name, float From)
{
	UAnimSequence* Clip = FindClip(Name);
	if (!Clip)
	{
		return 0.f;
	}
	Mesh->PlayAnimation(Clip, false);
	Mesh->SetPlayRate(Speed);
	Mesh->SetPosition(From, false);
	CalmLength = 0.f;
	TauntLeft =FMath::Max(Clip->GetPlayLength() - From, 0.01f) / Speed;
	return TauntLeft;
}

float ASDShowcaseFighter::PlayRandomMove()
{
	if (Moves.Num() == 0)
	{
		// data/kombat.json: characters.<id>.attacks.<name>.clip
		FString Text;
		TSharedPtr<FJsonObject> Json;
		const FString Path = FString(UTF8_TO_TCHAR(SD_REPO_DIR)) / TEXT("data/kombat.json");
		const TSharedPtr<FJsonObject>* Chars = nullptr;
		const TSharedPtr<FJsonObject>* Char = nullptr;
		const TSharedPtr<FJsonObject>* Attacks = nullptr;
		if (FFileHelper::LoadFileToString(Text, *Path) && FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Json) && Json
			&& Json->TryGetObjectField(TEXT("characters"), Chars) && (*Chars)->TryGetObjectField(CharacterId, Char)
			&& (*Char)->TryGetObjectField(TEXT("attacks"), Attacks))
		{
			for (const auto& Pair : (*Attacks)->Values)
			{
				const TSharedPtr<FJsonObject>* Attack = nullptr;
				FString Clip;
				if (Pair.Value->TryGetObject(Attack) && (*Attack)->TryGetStringField(TEXT("clip"), Clip) && ClipPaths.Contains(Clip))
				{
					Moves.AddUnique(Clip);
				}
			}
		}
	}
	if (Moves.Num() == 0)
	{
		return PlayTaunt();
	}
	// never the same one twice in a row
	FString Pick = Moves[FMath::RandRange(0, Moves.Num() - 1)];
	if (Pick == LastMove && Moves.Num() > 1)
	{
		Pick = Moves[(Moves.IndexOfByKey(Pick) + 1) % Moves.Num()];
	}
	LastMove = Pick;
	return PlayClip(Pick);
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
	if (CalmLength > 0.f)
	{
		// one slow breath every kBreathSeconds, over the first kBreathDepth of the calm idle
		constexpr float kBreathSeconds = 5.f;
		constexpr float kBreathDepth = 0.25f;
		CalmTime += DeltaSeconds * Speed;
		const float In = 0.5f - 0.5f * FMath::Cos(2.f * PI * CalmTime / kBreathSeconds);
		Mesh->SetPosition(In * kBreathDepth * CalmLength, false);
	}
	if (MoveTime < MoveTotal)
	{
		MoveTime = FMath::Min(MoveTime + DeltaSeconds, MoveTotal);
		const float U = FMath::InterpEaseInOut(0.f, 1.f, MoveTime / MoveTotal, 2.f);
		SetActorLocation(FMath::Lerp(MoveFrom, MoveTarget, U));
	}
}

FString ASDShowcaseFighter::TextOf(const FString& Id, const FString& Field)
{
	// data/showcase.json: { "frank": { "taunt": "Frank_FS3_Provoke", "intro": "..." }, ... }, read once
	static TMap<FString, TMap<FString, FString>> Texts;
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
				if (!Pair.Value->TryGetObject(Entry))
				{
					continue;
				}
				TMap<FString, FString>& Fields = Texts.Add(Pair.Key);
				for (const TPair<FString, TSharedPtr<FJsonValue>>& F : (*Entry)->Values)
				{
					FString Value;
					if (F.Value->TryGetString(Value))
					{
						Fields.Add(F.Key, Value);
					}
				}
			}
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("[SD] cannot read %s"), *Path);
		}
	}
	const TMap<FString, FString>* Fields = Texts.Find(Id);
	const FString* Found = Fields ? Fields->Find(Field) : nullptr;
	return Found ? *Found : FString();
}
