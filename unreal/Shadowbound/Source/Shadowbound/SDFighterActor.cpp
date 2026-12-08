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
#include "Materials/MaterialInstanceDynamic.h"
#include "SDAnimInstance.h"
#include "SDCoreIncludes.h"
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
	// a pack keeps its clips in sub-folders (Punches/, Damages/, ...): index them by name
	IAssetRegistry& AR = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
	FString Root = AnimFolder;
	Root.RemoveFromEnd(TEXT("/"));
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

void ASDFighterActor::AddProp(const FString& MeshPath, const FName& Socket, const FVector& Loc, const FRotator& Rot, double Scale)
{
	UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *MeshPath);
	if (!M)
	{
		UE_LOG(LogTemp, Warning, TEXT("[SD] missing prop %s"), *MeshPath);
		return;
	}
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetStaticMesh(M);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetupAttachment(Mesh, Socket);
	C->SetRelativeLocationAndRotation(Loc, Rot);
	C->SetRelativeScale3D(FVector(Scale));
	C->RegisterComponent();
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

void ASDFighterActor::Knocked(float Spin, float Kick, bool bFlip)
{
	SwingSpeed += Spin;
	FlailSpeed += Kick;
	if (bFlip && FlipLeft == 0)
	{
		FlipLeft = kFlipFrames;
	}
}

// the actor at `Loc`, turned `Turn` degrees backwards about `Pivot` (the hips)
void ASDFighterActor::PlaceTurned(const FVector& Loc, const FVector& Pivot, float Turn)
{
	static const bool bNoTurn = FParse::Param(FCommandLine::Get(), TEXT("sdnoturn"));   // (to compare without)
	if (bNoTurn)
	{
		Turn = 0.f;
	}
	// backwards: the head away from the way the fighter faces (pitch turns +X up towards +Z)
	// (a turn in the world's X-Z plane on top of the mesh's own -90 yaw: the mesh is the root)
	const FQuat R(FRotator(Facing * Turn, 0.0, 0.0));
	SetActorRotation(R * FQuat(FRotator(0.0, -90.0, 0.0)));
	SetActorLocation(Pivot + R.RotateVector(Loc - Pivot));
}

void ASDFighterActor::Present(float A)
{
	// a jump in place (a throw putting the body where the recording has it) isn't smoothed
	const bool bSmooth = FVector::Dist(PrevLoc, CurLoc) < 80.0;
	const FVector Loc = bSmooth ? FMath::Lerp(PrevLoc, CurLoc, double(A)) : CurLoc;
	PlaceTurned(Loc, bSmooth ? FMath::Lerp(PrevPivot, CurPivot, double(A)) : CurPivot, FMath::Lerp(PrevTurn, CurTurn, A));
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
		Anim->SetLayer(nullptr, 0.f, 0.f);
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
		Anim->SetLayer(A.layer.empty() ? nullptr : Clip(UTF8_TO_TCHAR(A.layer.c_str())), float(A.layerTime), float(A.layerWeight));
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
	// a body juggled in the air (MK1): it turns about its hips as it flies, swinging back at each
	// blow and springing back, flipping right over at a big one; its limbs flail
	const bool bJuggled = F.airborne() && FCString::Strcmp(UTF8_TO_TCHAR(F.stateName()), TEXT("juggle")) == 0;
	const float Dt = 1.f / 60.f;
	if (bJuggled)
	{
		// a spring: each blow rocks the body, it settles back level (the clips fly head low: a little up)
		SwingSpeed += (-90.f * (Swing + 15.f) - 8.f * SwingSpeed) * Dt;
		Swing += SwingSpeed * Dt;
	}
	else
	{
		Swing *= 0.75f;
		SwingSpeed = 0.f;
	}
	if (FlipLeft > 0 && bJuggled)
	{
		--FlipLeft;
		const float U = 1.f - float(FlipLeft) / float(kFlipFrames);
		Flip = 360.f * (1.f - FMath::Square(1.f - U));
		if (FlipLeft == 0)
		{
			Flip = 0.f;
		}
	}
	else
	{
		FlipLeft = 0;
		Flip *= 0.6f;
	}
	const float FlailWant = bJuggled ? 0.4f : 0.f;
	FlailSpeed += (150.f * (FlailWant - FlailNow) - 11.f * FlailSpeed) * Dt;
	FlailNow = FMath::Clamp(FlailNow + FlailSpeed * Dt, 0.f, 1.5f);
	Facing = F.facing() > 0 ? 1 : -1;
	PrevTurn = CurTurn;
	CurTurn = FMath::Clamp(Swing, -22.f, 22.f) + Flip;
	PrevPivot = CurPivot;
	CurPivot = FVector(F.x(), 0.0, F.airborne() ? F.bodyHeight() : 95.0);
	if (bWasHidden)
	{
		PrevTurn = CurTurn;
		PrevPivot = CurPivot;
	}
	PlaceTurned(CurLoc, CurPivot, CurTurn);
	// (the root is the mesh, whose own +Y is the way the mannequin faces: flipping Y turns it
	// round and mirrors it in one go)
	SetActorScale3D(FVector(1.0, F.facing() > 0 ? 1.0 : -1.0, 1.0) * BodyScale);
	const sd::fight::AnimFrame& A = F.anim();
	if (USDAnimInstance* Anim = Cast<USDAnimInstance>(Mesh->GetAnimInstance()))
	{
		UAnimSequence* Upper = A.upper.empty() ? nullptr : Clip(UTF8_TO_TCHAR(A.upper.c_str()));
		Anim->SetPose(Clip(UTF8_TO_TCHAR(A.clip.c_str())), float(A.time), A.serial, A.blend, float(A.anchor), float(F.y()),
			Upper, float(A.upperTime));
		Anim->SetLayer(A.layer.empty() ? nullptr : Clip(UTF8_TO_TCHAR(A.layer.c_str())), float(A.layerTime), float(A.layerWeight));
		Anim->SetFlail(FlailNow);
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
		Shield->SetWorldScale3D(FVector(0.38, 0.1, 0.38) * Pop);
		if (ShieldMaterial)
		{
			ShieldMaterial->SetScalarParameterValue(TEXT("Strength"), 0.9f * ShieldFlash);
			ShieldMaterial->SetVectorParameterValue(TEXT("Color"), FMath::Lerp(FLinearColor(0.25f, 0.65f, 1.f), FLinearColor(0.8f, 0.95f, 1.f), ShieldFlash * 0.5f));
		}
	}
}
