#include "SDFighterActor.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "AssetRegistry/AssetData.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/GameModeBase.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "SDAnimInstance.h"
#include "SDCoreIncludes.h"
#include "SDGameInstance.h"
#include "SDShowcaseFighter.h"
#include "UObject/ConstructorHelpers.h"

ASDFighterActor::ASDFighterActor()
{
	PrimaryActorTick.bCanEverTick = false;
	Mesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	// the mannequin faces +Y in its own space; the actor faces +X
	Mesh->SetRelativeRotation(FRotator(0.0, -90.0, 0.0));
	Mesh->SetAnimInstanceClass(USDAnimInstance::StaticClass());
	Mesh->SetAnimationMode(EAnimationMode::AnimationBlueprint);
	Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	// no cloth simulation: the model is mirrored (a negative scale) to face the other way, and the
	// simulated cloth (a skirt, a loincloth) jitters and flickers between the legs then; it follows the body instead
	Mesh->bDisableClothSimulation = true;
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> Mannequin(TEXT("/Game/Unleashed_Boxer/Demo/UEmannequin/Skeleton/SK_Mannequin.SK_Mannequin"));
	if (Mannequin.Succeeded())
	{
		Mesh->SetSkeletalMeshAsset(Mannequin.Object);
	}
	Shield = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Shield"));
	Shield->SetupAttachment(Mesh);
	// placed in world terms each frame (the actor is mirrored for a fighter facing left)
	Shield->SetUsingAbsoluteLocation(true);
	Shield->SetUsingAbsoluteRotation(true);
	Shield->SetUsingAbsoluteScale(true);
	Shield->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Shield->SetCastShadow(false);
	Shield->SetVisibility(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (Sphere.Succeeded())
	{
		Shield->SetStaticMesh(Sphere.Object);
	}
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShieldMat(TEXT("/Game/SD/Materials/M_Shield.M_Shield"));
	if (ShieldMat.Succeeded())
	{
		Shield->SetMaterial(0, ShieldMat.Object);
	}
}

void ASDFighterActor::Setup(const FString& InAnimFolder, const FString& MeshPath, const FLinearColor& Tint, double InBodyScale)
{
	AnimFolder = InAnimFolder;
	BodyScale = InBodyScale > 0.0 ? InBodyScale : 1.0;
	// the pose is worked out after the GameMode has stepped the fight: the other way round the body would be
	// drawn where it is now in the pose of the frame before (a clip that flies lower or higher than the last
	// one: the whole body jumps for one frame)
	ShowAfterFight(Mesh);
	FindClipsIn(AnimFolder);
	if (!MeshPath.IsEmpty())
	{
		if (USkeletalMesh* M = LoadObject<USkeletalMesh>(nullptr, *MeshPath))
		{
			Mesh->SetSkeletalMeshAsset(M);
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("[SD] missing mesh %s"), *MeshPath);
		}
	}
	Mesh->SetAnimInstanceClass(USDAnimInstance::StaticClass());
	ShieldMaterial = Shield->CreateAndSetMaterialInstanceDynamic(0);
	for (int32 i = 0; i < Mesh->GetNumMaterials(); ++i)
	{
		if (UMaterialInstanceDynamic* M = Mesh->CreateAndSetMaterialInstanceDynamic(i))
		{
			M->SetVectorParameterValue(TEXT("BodyColor"), Tint);
			M->SetVectorParameterValue(TEXT("Color"), Tint);
		}
	}
}

void ASDFighterActor::ShowAfterFight(USkeletalMeshComponent* Body)
{
	if (AGameModeBase* Mode = GetWorld()->GetAuthGameMode())
	{
		Body->AddTickPrerequisiteActor(Mode);
	}
}

// the first material of the model whose slot's or own name contains one of `Words`, or the one at the path a word is
static UMaterialInterface* MaterialOf(const USkeletalMeshComponent* Body, const TArray<FString>& Words)
{
	const USkeletalMesh* Model = Body ? Body->GetSkeletalMeshAsset() : nullptr;
	for (const FString& Word : Words)
	{
		if (Word.StartsWith(TEXT("/")))
		{
			return LoadObject<UMaterialInterface>(nullptr, *Word);
		}
		for (const FSkeletalMaterial& M : Model ? Model->GetMaterials() : TArray<FSkeletalMaterial>())
		{
			if (M.MaterialInterface && (M.MaterialSlotName.ToString().Contains(Word) || M.MaterialInterface->GetName().Contains(Word)))
			{
				return M.MaterialInterface;
			}
		}
	}
	return nullptr;
}

void ASDFighterActor::HideMaterialsOf(USkeletalMeshComponent* Body, const TArray<FString>& Words)
{
	const USkeletalMesh* Model = Body ? Body->GetSkeletalMeshAsset() : nullptr;
	if (!Model)
	{
		return;
	}
	const TArray<FSkeletalMaterial>& Materials = Model->GetMaterials();
	for (int32 Lod = 0; Lod < Body->GetNumLODs(); ++Lod)
	{
		Body->ShowAllMaterialSections(Lod);
		for (int32 i = 0; i < Materials.Num(); ++i)
		{
			// by the slot's name or its material's (a hero's skins name the same weapon a little differently)
			const FString Slot = Materials[i].MaterialSlotName.ToString();
			const FString Material = Materials[i].MaterialInterface ? Materials[i].MaterialInterface->GetName() : FString();
			for (const FString& Word : Words)
			{
				if (Slot.Contains(Word) || Material.Contains(Word))
				{
					Body->ShowMaterialSection(i, INDEX_NONE, false, Lod);
					break;
				}
			}
		}
	}
}

void ASDFighterActor::AddProp(const FSDPropInfo& Prop, const TArray<FString>& HideWords)
{
	AttachProp(Mesh, Prop, HideWords);
}

UMeshComponent* ASDFighterActor::AttachProp(USkeletalMeshComponent* To, const FSDPropInfo& Prop, const TArray<FString>& HideWords)
{
	UObject* Asset = LoadObject<UObject>(nullptr, *Prop.MeshPath);
	UMeshComponent* C = nullptr;
	if (UStaticMesh* Still = Cast<UStaticMesh>(Asset))
	{
		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(To->GetOwner());
		Part->SetStaticMesh(Still);
		C = Part;
	}
	else if (USkeletalMesh* Skinned = Cast<USkeletalMesh>(Asset))
	{
		USkeletalMeshComponent* Part = NewObject<USkeletalMeshComponent>(To->GetOwner());
		Part->SetSkeletalMeshAsset(Skinned);
		if (Prop.bWorn)
		{
			Part->SetLeaderPoseComponent(To);
			Part->bDisableClothSimulation = true;   // (see the constructor)
		}
		C = Part;
	}
	if (!C)
	{
		UE_LOG(LogTemp, Warning, TEXT("[SD] missing prop %s"), *Prop.MeshPath);
		return nullptr;
	}
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetupAttachment(To, Prop.Socket);
	C->SetRelativeLocationAndRotation(Prop.Location, Prop.Rotation);
	C->SetRelativeScale3D(FVector(Prop.Scale));
	C->RegisterComponent();
	if (UMaterialInterface* Own = MaterialOf(To, Prop.Material))
	{
		for (int32 i = 0; i < C->GetNumMaterials(); ++i)
		{
			C->SetMaterial(i, Own);
		}
	}
	HideMaterialsOf(Cast<USkeletalMeshComponent>(C), HideWords);   // (a glow around the blade)
	return C;
}

void ASDFighterActor::FindClipsIn(const FString& Folder)
{
	IAssetRegistry& AR = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
	FString Root = Folder;
	Root.RemoveFromEnd(TEXT("/"));
	AR.ScanPathsSynchronous({Root}, false);
	TArray<FAssetData> Assets;
	AR.GetAssetsByPath(FName(*Root), Assets, true);
	for (const FAssetData& A : Assets)
	{
		const FString Name = A.AssetName.ToString();
		if (A.AssetClassPath == UAnimSequence::StaticClass()->GetClassPathName() && !ClipPaths.Contains(Name))
		{
			ClipPaths.Add(Name, A.GetObjectPathString());
		}
	}
}

UAnimSequence* ASDFighterActor::Clip(const FString& Name)
{
	if (TObjectPtr<UAnimSequence>* Found = Clips.Find(Name))
	{
		return *Found;
	}
	const FString* Found = ClipPaths.Find(Name);
	// a whole path (/Game/Pack/Clip) reaches a clip outside the character's folder
	const FString Path = Found ? *Found
		: Name.StartsWith(TEXT("/")) ? Name + TEXT(".") + FPaths::GetBaseFilename(Name)
		: AnimFolder + Name + TEXT(".") + Name;
	UAnimSequence* Seq = LoadObject<UAnimSequence>(nullptr, *Path);
	if (!Seq)
	{
		UE_LOG(LogTemp, Warning, TEXT("[SD] missing clip %s"), *Path);
	}
	Clips.Add(Name, Seq);
	return Seq;
}

void ASDFighterActor::Place(const FVector& Loc)
{
	SetActorRotation(FRotator(0.0, -90.0, 0.0));   // (the mesh, with its own -90 yaw, is the root)
	SetActorLocation(Loc);
	if (USDAnimInstance* Anim = Cast<USDAnimInstance>(Mesh->GetAnimInstance()))
	{
		Anim->SetStance({float(Loc.X), float(Loc.Z), float(Facing), float(BodyScale), bOnFeet, bReeling, bAtEase, bGuarding});
	}
}

void ASDFighterActor::Present(float A)
{
	// a jump in place (a throw putting the body where the recording has it) isn't smoothed
	const bool bSmooth = FVector::Dist(PrevLoc, CurLoc) < 80.0;
	Place(bSmooth ? FMath::Lerp(PrevLoc, CurLoc, double(A)) : CurLoc);
	if (USDAnimInstance* Anim = Cast<USDAnimInstance>(Mesh->GetAnimInstance()))
	{
		Anim->SetRenderAlpha(A);
	}
}

void ASDFighterActor::ShowClip(const FString& ClipName, float Time, uint32 Serial)
{
	if (USDAnimInstance* Anim = Cast<USDAnimInstance>(Mesh->GetAnimInstance()))
	{
		Anim->SetPose(Clip(ClipName), Time, Serial, 0, 0.f);
	}
	ShowWeapon(ClipName, Time);
}

void ASDFighterActor::AddAnimatedWeapon(const FString& MeshPath, const FString& InClipFrom, const FString& InClipTo)
{
	USkeletalMesh* Model = LoadObject<USkeletalMesh>(nullptr, *MeshPath);
	if (!Model)
	{
		UE_LOG(LogTemp, Warning, TEXT("[SD] missing weapon %s"), *MeshPath);
		return;
	}
	Weapon = NewObject<USkeletalMeshComponent>(this);
	Weapon->SetSkeletalMeshAsset(Model);
	Weapon->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	Weapon->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	Weapon->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	// its clips move it from the right hand (its root bone is "hand_r_Align"): it rides on that bone
	Weapon->SetupAttachment(Mesh, TEXT("hand_r"));
	Weapon->RegisterComponent();
	ShowAfterFight(Weapon);
	// painted plain and dark (leather, dark metal for the blades) instead of its own red and black
	// stripes, which make each of its stiff pieces stand out
	for (int32 i = 0; i < Weapon->GetNumMaterials(); ++i)
	{
		const bool bBlade = Weapon->GetMaterialSlotNames().IsValidIndex(i) && Weapon->GetMaterialSlotNames()[i].ToString().Contains(TEXT("Blade"));
		const FLinearColor Dark = bBlade ? FLinearColor(0.035f, 0.035f, 0.04f) : FLinearColor(0.03f, 0.02f, 0.012f);
		if (UMaterialInstanceDynamic* M = ASDShowcaseFighter::MakeFlatMaterial(this, Dark))
		{
			Weapon->SetMaterial(i, M);
		}
	}
	WeaponClipFrom = InClipFrom;
	WeaponClipTo = InClipTo;
}

void ASDFighterActor::ShowWeapon(const FString& BodyClip, float Time)
{
	if (!Weapon)
	{
		return;
	}
	FString Name = FPaths::GetBaseFilename(BodyClip).Replace(*WeaponClipFrom, *WeaponClipTo);
	// the weapon's clips sit in its pack, found by name through the asset registry
	FString& Path = WeaponClipPaths.FindOrAdd(Name);
	if (Path.IsEmpty())
	{
		IAssetRegistry& AR = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
		TArray<FAssetData> Found;
		AR.GetAssetsByClass(UAnimSequence::StaticClass()->GetClassPathName(), Found);
		for (const FAssetData& A : Found)
		{
			if (A.AssetName.ToString() == Name)
			{
				Path = A.GetObjectPathString();
				break;
			}
		}
	}
	UAnimSequence* Seq = Path.IsEmpty() ? nullptr : LoadObject<UAnimSequence>(nullptr, *Path);
	if (!Seq)
	{
		return;
	}
	if (Weapon->GetSingleNodeInstance() == nullptr || Weapon->GetSingleNodeInstance()->GetAnimationAsset() != Seq)
	{
		Weapon->PlayAnimation(Seq, false);
		Weapon->SetPlayRate(0.f);
	}
	Weapon->SetPosition(FMath::Min(Time, Seq->GetPlayLength()), false);
}

namespace
{
	constexpr uint32 kExtraSerial = 0xFFFFFF00u;   // a pose from outside the fight (not one of the core's)
	constexpr int32 kBackBlend = 12;               // rendered frames to blend from it back to the fight's pose
}

void ASDFighterActor::HoldExtra(const FString& ClipName, float Time, int32 Blend, int32 Part)
{
	if (USDAnimInstance* Anim = Cast<USDAnimInstance>(Mesh->GetAnimInstance()))
	{
		Anim->SetPose(Clip(ClipName), Time, kExtraSerial + uint32(Part), Blend, 0.f);
	}
}

void ASDFighterActor::BackToFight(const sd::fight::Fighter& F)
{
	const sd::fight::AnimFrame& A = F.anim();
	if (USDAnimInstance* Anim = Cast<USDAnimInstance>(Mesh->GetAnimInstance()))
	{
		UAnimSequence* Upper = A.upper.empty() ? nullptr : Clip(UTF8_TO_TCHAR(A.upper.c_str()));
		Anim->SetPose(Clip(UTF8_TO_TCHAR(A.clip.c_str())), float(A.time), A.serial, kBackBlend, float(A.anchor), float(F.y()),
			Upper, float(A.upperTime));
	}
}

float ASDFighterActor::ClipLength(const FString& ClipName)
{
	UAnimSequence* S = Clip(ClipName);
	return S ? S->GetPlayLength() : 0.f;
}

void ASDFighterActor::ShowFrame(const sd::fight::Fighter& F)
{
	// a fighter facing left is mirrored rather than turned round, so both show their front to the
	// camera (as in 2D fighting games)
	PrevLoc = bHasLoc ? CurLoc : FVector(F.x(), 0.0, F.y());
	CurLoc = FVector(F.x(), 0.0, F.y());
	if (bWasHidden)   // back from a teleport: it appears there, it doesn't slide there
	{
		PrevLoc = CurLoc;
	}
	bHasLoc = true;
	bWasHidden = F.hidden();
	Mesh->SetVisibility(!F.hidden(), true);
	Facing = F.facing() > 0 ? 1 : -1;
	bOnFeet = !F.airborne() && !F.lying() && !F.pairedVictim() && !F.hidden() && F.y() < 1.0;
	const FString State(F.stateName());
	bReeling = State == TEXT("hitstun") || State == TEXT("blockstun") || State == TEXT("knockdown") || State == TEXT("juggle");
	bAtEase = State == TEXT("neutral") || State == TEXT("block");
	bGuarding = State == TEXT("block") || State == TEXT("blockstun");
	Place(CurLoc);
	// (the root is the mesh, whose own +Y is the way the mannequin faces: flipping Y turns it
	// round and mirrors it in one go)
	SetActorScale3D(FVector(1.0, F.facing() > 0 ? 1.0 : -1.0, 1.0) * BodyScale);
	const sd::fight::AnimFrame& A = F.anim();
	if (USDAnimInstance* Anim = Cast<USDAnimInstance>(Mesh->GetAnimInstance()))
	{
		UAnimSequence* Upper = A.upper.empty() ? nullptr : Clip(UTF8_TO_TCHAR(A.upper.c_str()));
		Anim->SetPose(Clip(UTF8_TO_TCHAR(A.clip.c_str())), float(A.time), A.serial, A.blend, float(A.anchor), float(F.y()),
			Upper, float(A.upperTime), A.blendMost);
	}

	// the guard shield: a small disc where the blow was blocked, popping out and fading
	ShieldFlash = FMath::Max(0.f, ShieldFlash - 1.f / 14.f);
	const bool bShow = ShieldFlash > 0.f;
	Shield->SetVisibility(bShow);
	if (bShow)
	{
		const double Z = F.crouching() ? FMath::Min(ShieldHeight, 75.0) : ShieldHeight;
		Shield->SetWorldLocation(FVector(F.x() + F.facing() * 38.0, 35.0, F.y() + Z));   // on the camera side of the body
		Shield->SetWorldRotation(FRotator::ZeroRotator);
		const float Pop = 0.75f + 0.25f * FMath::Min(1.f, (1.f - ShieldFlash) * 4.f);   // grows in the first frames
		Shield->SetWorldScale3D(FVector(0.38, 0.1, 0.38) * Pop * (bPerfectShield ? 1.2 : 1.0));
		if (ShieldMaterial)
		{
			ShieldMaterial->SetScalarParameterValue(TEXT("Strength"), (bPerfectShield ? 0.35f : 0.9f) * ShieldFlash);
			const FLinearColor Shade = bPerfectShield ? FLinearColor(1.f, 0.5f, 0.06f) : FLinearColor(0.25f, 0.65f, 1.f);
			const FLinearColor Bright = bPerfectShield ? FLinearColor(1.f, 0.7f, 0.25f) : FLinearColor(0.8f, 0.95f, 1.f);
			ShieldMaterial->SetVectorParameterValue(TEXT("Color"), FMath::Lerp(Shade, Bright, ShieldFlash * 0.5f));
		}
	}
}
