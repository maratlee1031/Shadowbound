#include "SDShowcaseFighter.h"
#include "SDFighterActor.h"
#include "SDFiles.h"
#include "SDLookAsideAnimInstance.h"
#include "SDRetargetLook.h"

#include "Animation/AnimSequence.h"
#include "AnimationRuntime.h"
#include "AssetRegistry/AssetData.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/MeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/Paths.h"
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

namespace
{
	// the clips of an anim folder: name -> object path
	TMap<FString, FString> PathsIn(const FString& Folder)
	{
		TMap<FString, FString> Out;
		FString Root = Folder;
		Root.RemoveFromEnd(TEXT("/"));
		if (Root.IsEmpty())
		{
			return Out;
		}
		IAssetRegistry& AR = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
		AR.ScanPathsSynchronous({Root}, false);
		TArray<FAssetData> Assets;
		AR.GetAssetsByPath(FName(*Root), Assets, true);
		for (const FAssetData& A : Assets)
		{
			if (A.AssetClassPath == UAnimSequence::StaticClass()->GetClassPathName())
			{
				Out.Add(A.AssetName.ToString(), A.GetObjectPathString());
			}
		}
		return Out;
	}
}

TArray<FString> ASDShowcaseFighter::ClipsOf(const FSDCharacterInfo& Info)
{
	TArray<FString> Out;
	const TMap<FString, FString> Paths = PathsIn(Info.AnimFolder);
	for (const FString& Name : {Info.IdleClip, TextOf(Info.Id, TEXT("idle")), TextOf(Info.Id, TEXT("taunt"))})
	{
		if (const FString* Path = Paths.Find(Name))
		{
			Out.Add(*Path);
		}
		else if (Name.StartsWith(TEXT("/")))
		{
			Out.Add(Name);
		}
	}
	return Out;
}

void ASDShowcaseFighter::SetCharacter(const FSDCharacterInfo& Info, const FLinearColor& Tint, bool bFaceRight, float TurnToCamera)
{
	CharacterId = Info.Id;
	IdleClip = Info.IdleClip;
	BodyScale = Info.Scale > 0.f ? Info.Scale : 1.f;
	SetFacing(bFaceRight, TurnToCamera);

	ClipPaths = PathsIn(Info.AnimFolder);

	USkeletalMesh* Model = Info.MeshPath.IsEmpty() ? nullptr : LoadObject<USkeletalMesh>(nullptr, *Info.MeshPath);
	Mesh->SetSkeletalMeshAsset(Model);
	Mesh->SetVisibility(Model != nullptr, true);
	ASDFighterActor::LetClothSwing(*Mesh, Info.bCloth);
	// a model on other bones is shown in its place
	USDRetargetAnimInstance::Undress(Mesh, Look);
	Look = Model ? USDRetargetAnimInstance::Dress(Mesh, Info.ModelPath, Info.RetargeterPath) : nullptr;
	ASDFighterActor::HideMaterialsOf(Shown(), Info.HideMaterials);
	Shown()->SetTextureForceResidentFlag(true);   // (all its textures in at once: a fighter that was just picked is never see-through)
	if (Model)
	{
		for (int32 i = 0; i < Shown()->GetNumMaterials(); ++i)
		{
			if (UMaterialInstanceDynamic* M = Shown()->CreateAndSetMaterialInstanceDynamic(i))
			{
				M->SetVectorParameterValue(TEXT("BodyColor"), Tint);
				M->SetVectorParameterValue(TEXT("Color"), Tint);
			}
		}
	}

	// the props (swords): the old ones go, the new character's are attached
	for (UMeshComponent* P : Props)
	{
		if (P)
		{
			P->DestroyComponent();
		}
	}
	Props.Reset();
	for (const FSDPropInfo& P : Info.Props)
	{
		UMeshComponent* C = Model ? ASDFighterActor::AttachProp(Shown(), P, Info.HideMaterials) : nullptr;
		if (C)
		{
			Props.Add(C);
		}
	}
	TauntLeft = 0.f;
	ShowAtBest();
	PlayIdle();
}

void ASDShowcaseFighter::ShowAtBest()
{
	TInlineComponentArray<UMeshComponent*> Parts(this);
	for (UMeshComponent* Part : Parts)
	{
		if (USkinnedMeshComponent* Skinned = Cast<USkinnedMeshComponent>(Part))
		{
			Skinned->SetForcedLOD(1);   // (1: LOD 0)
		}
	}
}

void ASDShowcaseFighter::SetLitBy(bool bStage, bool bOwn)
{
	TInlineComponentArray<UPrimitiveComponent*> Parts(this);
	for (UPrimitiveComponent* Part : Parts)
	{
		Part->SetLightingChannels(bStage, bOwn, false);
	}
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
	for (int32 i = 0; i < Shown()->GetNumMaterials(); ++i)
	{
		Shown()->SetMaterial(i, Black);
	}
	for (UMeshComponent* P : Props)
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

FVector ASDShowcaseFighter::FaceFacing() const
{
	const USkeletalMesh* Asset = Mesh ? Mesh->GetSkeletalMeshAsset() : nullptr;
	const int32 Head = Asset ? Mesh->GetBoneIndex(TEXT("head")) : INDEX_NONE;
	if (Head == INDEX_NONE || !Mesh->GetComponentSpaceTransforms().IsValidIndex(Head))
	{
		return FVector::ZeroVector;
	}
	// a model looks along its own +Y in its reference pose: the head's turn since, applied to that
	const FQuat Ref = FAnimationRuntime::GetComponentSpaceTransformRefPose(Asset->GetRefSkeleton(), Head).GetRotation();
	const FQuat Now = Mesh->GetComponentSpaceTransforms()[Head].GetRotation();
	const FVector Look = (Now * Ref.Inverse()).RotateVector(FVector::YAxisVector);
	// into the world, mirror and all
	return Mesh->GetComponentTransform().TransformVector(Look).GetSafeNormal2D();
}

FVector ASDShowcaseFighter::HeadLocation() const
{
	const USkeletalMeshComponent* M = Shown();
	for (int32 i = 0; M && i < M->GetNumBones(); ++i)
	{
		const FName Bone = M->GetBoneName(i);
		if (Bone.ToString().Contains(TEXT("head")))
		{
			return M->GetBoneLocation(Bone);
		}
	}
	return GetActorLocation() + FVector(0.0, 0.0, 160.0);
}

UAnimSequence* ASDShowcaseFighter::FindClip(const FString& Name) const
{
	if (Name.StartsWith(TEXT("/")))
	{
		return LoadObject<UAnimSequence>(nullptr, *(Name + TEXT(".") + FPaths::GetBaseFilename(Name)));   // (a clip of another's folder)
	}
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
	// (a stance of its own for this, "hostIdle" in showcase.json: the weapon down at its side; else its calm idle)
	UAnimSequence* Calm = FindClip(TextOf(CharacterId, TEXT("hostIdle")));
	if (!Calm)
	{
		Calm = FindClip(TextOf(CharacterId, TEXT("idle")));
	}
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

double ASDShowcaseFighter::NumberOf(const FString& Id, const FString& Field, double Default)
{
	const FString Text = TextOf(Id, Field);
	return Text.IsNumeric() ? FCString::Atod(*Text) : Default;
}

FString ASDShowcaseFighter::TextOf(const FString& Id, const FString& Field)
{
	// data/showcase.json: { "murdock": { "taunt": "Frank_FS3_Provoke", "intro": "..." }, ... }, read once
	static TMap<FString, TMap<FString, FString>> Texts;
	static bool bRead = false;
	if (!bRead)
	{
		bRead = true;
		FString Text;
		const FString Path = FSDFiles::At(TEXT("showcase.json"));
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
