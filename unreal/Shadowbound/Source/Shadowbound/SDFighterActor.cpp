#include "SDFighterActor.h"
#include "SDBoostAura.h"
#include "SDRetargetLook.h"
#include "ChaosCloth/ChaosClothingSimulationInteractor.h"
#include "ClothingAssetBase.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "AnimationRuntime.h"
#include "AssetRegistry/AssetData.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/Material.h"
#include "Materials/MaterialInterface.h"
#include "Engine/Texture2D.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/GameModeBase.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "SDAnimInstance.h"
#include "SDBlade.h"
#include "SDCoreIncludes.h"
#include "SDDarkSelf.h"
#include "SDFace.h"
#include "SDGameInstance.h"
#include "SDShowcaseFighter.h"
#include "SDStab.h"
#include "SDWeaponGlow.h"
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
	// (unless SwingCloth says otherwise: a coat hangs clear of the legs)
	Mesh->bDisableClothSimulation = true;
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> Mannequin(TEXT("/Game/Unleashed_Boxer/Demo/UEmannequin/Skeleton/SK_Mannequin.SK_Mannequin"));
	if (Mannequin.Succeeded())
	{
		Mesh->SetSkeletalMeshAsset(Mannequin.Object);
	}
	Shield = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Shield"));
	Shield->SetupAttachment(Mesh);
	Ward = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Ward"));
	Ward->SetupAttachment(Shield);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShieldMat(TEXT("/Game/SD/Materials/M_Shield.M_Shield"));
	for (UStaticMeshComponent* Disc : {Shield.Get(), Ward.Get()})
	{
		// placed in world terms each frame (the actor is mirrored for a fighter facing left)
		Disc->SetUsingAbsoluteLocation(true);
		Disc->SetUsingAbsoluteRotation(true);
		Disc->SetUsingAbsoluteScale(true);
		Disc->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Disc->SetCastShadow(false);
		Disc->SetVisibility(false);
		if (Sphere.Succeeded())
		{
			Disc->SetStaticMesh(Sphere.Object);
		}
		if (ShieldMat.Succeeded())
		{
			Disc->SetMaterial(0, ShieldMat.Object);
		}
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
	Mesh->SetTextureForceResidentFlag(true);   // a body in the fight is never drawn with its textures half in
	ShieldMaterial = Shield->CreateAndSetMaterialInstanceDynamic(0);
	WardMaterial = Ward->CreateAndSetMaterialInstanceDynamic(0);
	BodyTint = Tint;
	TintModel(Mesh);
}

void ASDFighterActor::SwingCloth(bool bSwing)
{
	LetClothSwing(*Mesh, bSwing);
}

void ASDFighterActor::LetClothSwing(USkeletalMeshComponent& Body, bool bSwing)
{
	Body.bDisableClothSimulation = !bSwing;
	Body.SetClothMaxDistanceScale(kClothReach);
	Body.ClothBlendWeight = kClothShare;
}

void ASDFighterActor::TintModel(USkeletalMeshComponent* Body) const
{
	for (int32 i = 0; i < Body->GetNumMaterials(); ++i)
	{
		if (UMaterialInstanceDynamic* M = Body->CreateAndSetMaterialInstanceDynamic(i))
		{
			M->SetVectorParameterValue(TEXT("BodyColor"), BodyTint);
			M->SetVectorParameterValue(TEXT("Color"), BodyTint);
		}
	}
}

void ASDFighterActor::ShowModel(const FString& ModelPath, const FString& RetargeterPath)
{
	USDRetargetAnimInstance::Undress(Mesh, Look);
	Look = USDRetargetAnimInstance::Dress(Mesh, ModelPath, RetargeterPath);
	if (Look)
	{
		ShowAfterFight(Look);
		Look->SetTextureForceResidentFlag(true);
		TintModel(Look);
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
	// a long one is a blade: where it is shows where its blows land
	UMeshComponent* Held = AttachProp(Shown(), Prop, HideWords);
	USDAnimInstance* Anim = Cast<USDAnimInstance>(Mesh->GetAnimInstance());
	USDRetargetAnimInstance* Borrowed = Look ? Cast<USDRetargetAnimInstance>(Look->GetAnimInstance()) : nullptr;
	if (Held && Borrowed && !Prop.Hold.IsEmpty())
	{
		Borrowed->CloseFist(Prop.Socket.ToString().Right(2));
	}
	if (Held && Anim && !Borrowed && !Prop.bWorn && !HoldClip.IsEmpty() && Prop.Socket.ToString().StartsWith(TEXT("hand_")))
	{
		Anim->SetHolding(Clip(HoldClip), Anim->Holding() + Prop.Socket.ToString().Right(1));
	}
	if (Held && Prop.Hold == TEXT("forearm"))
	{
		OnForearm.Add(Held);
	}
	if (Held && Anim && Prop.Pommel != Prop.Guard)
	{
		// held in both hands: the left one finds the grip
		const FTransform Own = Held->GetRelativeTransform();
		Anim->SetGrip(FSDHandGrip(Own.TransformPosition(Prop.Pommel), Own.TransformPosition(Prop.Guard)));
	}
	if (Held && Prop.Hold == TEXT("scabbard"))
	{
		Saya.Hang(Held, Prop.Socket);
		return;
	}
	if (Held && !Prop.bWorn && FSDBlade::Is(Held))
	{
		Blades.Add(Held);
		FTransform Fist;
		if (HoldFrame(Shown(), Prop.Socket, TEXT("fist"), Fist))
		{
			InHands.Add({Held, Prop.Socket, Held->GetRelativeTransform(), Fist, Prop.Down});
			if (Prop.Below > 0.0 && HoldFrame(Mesh, Prop.Socket, TEXT("fist"), Fist))   // (the moving body's own fist, not the borrowed look's)
			{
				BothHands = FSDHandGrip(Fist.TransformPosition(FVector(-Prop.Below, 0.0, 0.0)), Fist.TransformPosition(FVector(8.0, 0.0, 0.0)), 2.2);
				bHasBoth = true;
			}
			if (Anim && !Look && Mesh->GetBoneIndex(FSDScabbard::Bone) != INDEX_NONE)
			{
				FSDScabbard Scabbard;
				Scabbard.SetBlade(Held->GetRelativeTransform(), Fist);
				Anim->SetScabbard(Scabbard);
			}
		}
	}
}

void ASDFighterActor::AddGlow(const FLinearColor& Colour)
{
	// its weapon's light, the band of a swing and the boost's glow are all this one colour. Every character's looks as
	// bright as another's: the eye sees a blue or a red darker than a green
	GlowColour = Colour * FMath::Clamp(0.42f / FMath::Max(Colour.GetLuminance(), 0.01f), 0.7f, 2.2f);
	Glow = NewObject<USDWeaponGlow>(this);
	Glow->RegisterComponent();
	Glow->Light(Shown(), Blades, GlowColour);
}

void ASDFighterActor::LightWeapons(bool bOn)
{
	if (Glow)
	{
		Glow->SetLit(bOn);
	}
}

bool ASDFighterActor::HoldFrame(const USkeletalMeshComponent* Model, FName Bone, const FString& Hold, FTransform& Out)
{
	const USkeletalMesh* Asset = Model ? Model->GetSkeletalMeshAsset() : nullptr;
	if (!Asset)
	{
		return false;
	}
	const FReferenceSkeleton& Ref = Asset->GetRefSkeleton();
	const bool bRight = Bone.ToString().EndsWith(TEXT("_r"));
	const TCHAR* Side = bRight ? TEXT("_r") : TEXT("_l");
	// where a bone is in the reference pose (the mesh's own space)
	auto Where = [&Ref](const FString& Name, FTransform& At)
	{
		const int32 Index = Ref.FindBoneIndex(FName(*Name));
		if (Index == INDEX_NONE)
		{
			return false;
		}
		At = FAnimationRuntime::GetComponentSpaceTransformRefPose(Ref, Index);
		return true;
	};
	FTransform On, Wrist, Index, Pinky, Middle, Elbow;
	if (!Where(Bone.ToString(), On) || !Where(FString(TEXT("hand")) + Side, Wrist) || !Where(FString(TEXT("index_01")) + Side, Index)
		|| !Where(FString(TEXT("pinky_01")) + Side, Pinky) || !Where(FString(TEXT("middle_01")) + Side, Middle))
	{
		return false;
	}
	// the hand: across its knuckles from the little finger to the first (past the thumb), the way the knuckles
	// point, and out of its back (a right hand and a left are each other's mirror image)
	const FVector Across = (Index.GetLocation() - Pinky.GetLocation()).GetSafeNormal();
	const FVector ToKnuckles = Middle.GetLocation() - Wrist.GetLocation();
	const FVector Ahead = FVector::VectorPlaneProject(ToKnuckles, Across).GetSafeNormal();
	const FVector Back = bRight ? (Across ^ Ahead) : (Ahead ^ Across);
	FTransform Frame;
	if (Hold == TEXT("fist"))
	{
		// in the fist's middle, a little in from the back of the hand
		Frame = FTransform(FRotationMatrix::MakeFromXZ(Across, Ahead).ToQuat(), Wrist.GetLocation() + 0.8 * ToKnuckles - 2.5 * Back);
	}
	else if (Hold == TEXT("forearm") && Where(FString(TEXT("lowerarm")) + Side, Elbow))
	{
		// halfway down the forearm, facing out of its back
		const FVector Along = Wrist.GetLocation() - Elbow.GetLocation();
		Frame = FTransform(FRotationMatrix::MakeFromXZ(Along, Back).ToQuat(), Elbow.GetLocation() + 0.55 * Along);
	}
	else
	{
		return false;
	}
	Out = Frame.GetRelativeTransform(On);
	return true;
}

void ASDFighterActor::StrikingPoints(TArray<FVector>& Out) const
{
	Out.Reset();
	for (const TCHAR* Bone : {TEXT("hand_l"), TEXT("hand_r"), TEXT("foot_l"), TEXT("foot_r")})
	{
		Out.Add(Mesh->GetBoneLocation(Bone));
	}
	for (const UMeshComponent* Blade : Blades)
	{
		if (Blade)
		{
			FVector Hilt, Tip;
			FSDBlade::Ends(Blade, Hilt, Tip);
			Out.Add(Blade->GetComponentTransform().TransformPosition(FMath::Lerp(Hilt, Tip, kStrikesAt)));
		}
	}
}

TArray<const UMeshComponent*> ASDFighterActor::LongProps() const
{
	TArray<const UMeshComponent*> Out;
	for (const UMeshComponent* Blade : Blades)
	{
		if (Blade && Blade->IsVisible())
		{
			Out.Add(Blade);
		}
	}
	return Out;
}

void ASDFighterActor::ShowBetween(float Share)
{
	if (USDAnimInstance* Anim = Cast<USDAnimInstance>(Mesh->GetAnimInstance()))
	{
		Anim->SetRenderAlpha(Share);
	}
}

void ASDFighterActor::PoseNow()
{
	Mesh->TickAnimation(0.f, false);
	Mesh->RefreshBoneTransforms();
}

void ASDFighterActor::DrawArm(TCHAR Side, const FTransform (&Arm)[3], double Lean)
{
	if (USDAnimInstance* Anim = Cast<USDAnimInstance>(Mesh->GetAnimInstance()))
	{
		const FTransform Own = Mesh->GetComponentTransform();
		const FTransform Local[3] = {Arm[0].GetRelativeTransform(Own), Arm[1].GetRelativeTransform(Own), Arm[2].GetRelativeTransform(Own)};
		Anim->ArmDrawn().Put(Local, Side);
		Anim->ArmDrawn().Lean = float(Lean);
	}
}

void ASDFighterActor::StandBack(TCHAR Side, const FVector& By, double Lean)
{
	AddActorWorldOffset(By);
	if (USDAnimInstance* Anim = Cast<USDAnimInstance>(Mesh->GetAnimInstance()))
	{
		Anim->ArmDrawn().Off(Mesh->GetComponentTransform().InverseTransformVector(-By), Side);
		Anim->ArmDrawn().Lean = float(Lean);
	}
}

void ASDFighterActor::LetArm()
{
	if (USDAnimInstance* Anim = Cast<USDAnimInstance>(Mesh->GetAnimInstance()))
	{
		Anim->ArmDrawn().Rest();
	}
}

UMeshComponent* ASDFighterActor::NearestBlade(const FVector& To, FVector& OutTip) const
{
	UMeshComponent* Best = nullptr;
	double Nearest = TNumericLimits<double>::Max();
	for (UMeshComponent* Blade : Blades)
	{
		if (!Blade || !Blade->IsVisible())
		{
			continue;
		}
		FVector Hilt, Tip;
		FSDBlade::Ends(Blade, Hilt, Tip);
		const FVector At = FMath::Lerp(Hilt, Tip, kStrikesAt);
		const double Away = FVector::Dist(To, Blade->GetComponentTransform().TransformPosition(At));
		if (Away < Nearest)
		{
			Nearest = Away;
			Best = Blade;
			OutTip = At;
		}
	}
	return Best;
}

bool ASDFighterActor::BladeCrossing(double AtX, double NearZ, double Short, double& OutZ) const
{
	bool bFound = false;
	for (const UMeshComponent* Blade : Blades)
	{
		if (!Blade || !Blade->IsVisible())
		{
			continue;
		}
		// its two ends as drawn now; here the tip is the end further along the way it faces
		FVector EndA, EndB;
		FSDBlade::Ends(Blade, EndA, EndB);
		EndA = Blade->GetComponentTransform().TransformPosition(EndA);
		EndB = Blade->GetComponentTransform().TransformPosition(EndB);
		const bool bForward = (EndB.X - EndA.X) * Facing >= 0.0;
		const FVector Tip = bForward ? EndB : EndA;
		const FVector Hilt = bForward ? EndA : EndB;
		double Z;
		if ((AtX - Hilt.X) * (AtX - Tip.X) <= 0.0 && !FMath::IsNearlyEqual(Tip.X, Hilt.X))
		{
			Z = FMath::Lerp(Hilt.Z, Tip.Z, (AtX - Hilt.X) / (Tip.X - Hilt.X));
		}
		else if (FMath::Abs(AtX - Tip.X) <= Short)
		{
			Z = Tip.Z;
		}
		else
		{
			continue;
		}
		if (!bFound || FMath::Abs(Z - NearZ) < FMath::Abs(OutZ - NearZ))
		{
			OutZ = Z;
			bFound = true;
		}
	}
	return bFound;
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
	// held as the model's hand shows: its own place and turn moved on from there
	FTransform Held;
	const FTransform Own(Prop.Rotation, Prop.Location);
	C->SetRelativeTransform(!Prop.Hold.IsEmpty() && HoldFrame(To, Prop.Socket, Prop.Hold, Held) ? Own * Held : Own);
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

FString ASDFighterActor::PathOf(const FString& Name) const
{
	const FString* Found = ClipPaths.Find(Name);
	// a whole path (/Game/Pack/Clip) reaches a clip outside the character's folder
	return Found ? *Found
		: Name.StartsWith(TEXT("/")) ? Name + TEXT(".") + FPaths::GetBaseFilename(Name)
		: AnimFolder + Name + TEXT(".") + Name;
}

UAnimSequence* ASDFighterActor::Clip(const FString& Name)
{
	if (TObjectPtr<UAnimSequence>* Found = Clips.Find(Name))
	{
		return *Found;
	}
	const FString Path = PathOf(Name);
	UAnimSequence* Seq = FindObject<UAnimSequence>(nullptr, *Path);
	if (!Seq)
	{
		// (FSDPreload has those of the fight ready: one read here holds the picture up)
		UE_LOG(LogTemp, Log, TEXT("[SD] clip %s read as it is played"), *Name);
		Seq = LoadObject<UAnimSequence>(nullptr, *Path);
	}
	if (!Seq)
	{
		UE_LOG(LogTemp, Warning, TEXT("[SD] missing clip %s"), *Path);
	}
	Clips.Add(Name, Seq);
	return Seq;
}

void ASDFighterActor::Place(const FVector& Loc)
{
	SetActorRotation(FRotator(0.0, Turn - 90.0, 0.0));   // (the mesh, with its own -90 yaw, is the root)
	if (!bPosed)   // (a staged film puts it where it wants it)
	{
		SetActorLocation(Loc);
	}
	if (USDAnimInstance* Anim = Cast<USDAnimInstance>(Mesh->GetAnimInstance()))
	{
		Anim->SetStance({float(Loc.X), float(Loc.Z), float(Facing), float(BodyScale), bOnFeet, bReeling, Thrown, bAtEase, bGuarding, bChoreo, Aim + Knock});
	}
}

void ASDFighterActor::SetTurn(double Yaw)
{
	if (Yaw == Turn)
	{
		return;
	}
	Turn = Yaw;
	SetActorRotation(FRotator(0.0, Turn - 90.0, 0.0));
	// at once, not a spin: its loose cloth goes with it
	Mesh->ForceClothNextUpdateTeleportAndReset();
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
	HandleBlades();
}

void ASDFighterActor::StabInto(const ASDFighterActor& Other)
{
	USDAnimInstance* Anim = Cast<USDAnimInstance>(Mesh->GetAnimInstance());
	if (!Anim)
	{
		return;
	}
	const FString Shows = Anim->ClipShown();
	for (int32 i = 0; i < 2; ++i)
	{
		const TCHAR Side = i == 0 ? TEXT('r') : TEXT('l');
		const FSDStab* Stab = FSDStab::Of(Shows, Side, Anim->DrawnTime());
		const FHeld* Has = InHands.FindByPredicate([Side](const FHeld& H) { return H.Blade.IsValid() && H.Hand.ToString().EndsWith(FString::Chr(Side)); });
		if (!Stab || !Has || !FSDBlade::Is(Has->Blade.Get()))
		{
			Anim->Stab(i).Rest();
			continue;
		}
		const FVector At = Other.Shown()->GetBoneLocation(Stab->Bone) + FVector(Stab->Off.X * Facing, Stab->Off.Y, Stab->Off.Z);
		Anim->Stab(i).Follow(*Mesh, *Has->Blade, At, Stab->Deep, Stab->Share(Anim->DrawnTime()));
	}
}

void ASDFighterActor::ShowClip(const FString& ClipName, float Time, uint32 Serial)
{
	if (USDAnimInstance* Anim = Cast<USDAnimInstance>(Mesh->GetAnimInstance()))
	{
		Anim->SetPose(Clip(ClipName), Time, Serial, 0, 0.f);
	}
	ShowWeapon(ClipName, Time);
	HandleBlades();
}

void ASDFighterActor::HandleBlades()
{
	constexpr double kSettle = 0.12;   // seconds the guard takes to the scabbard's mouth
	const USDAnimInstance* Anim = Cast<USDAnimInstance>(Mesh->GetAnimInstance());
	const FSDWeaponPlay* Play = Anim ? Anim->Play() : nullptr;
	const double Time = Anim ? Anim->DrawnTime() : 0.0;
	for (FHeld& H : InHands)
	{
		UMeshComponent* Blade = H.Blade.Get();
		if (!Blade)
		{
			continue;
		}
		if (Saya.IsOn())
		{
			Saya.Follow(*Shown(), *Blade, H.Hand, H.Held, H.Fist, H.bSheathed, Play, Time, bSwordAway);
			continue;
		}
		const bool bIn = Play && Play->IsSheathed(Time) && Shown()->GetBoneIndex(FSDScabbard::Bone) != INDEX_NONE;
		if (bIn != H.bSheathed)
		{
			H.bSheathed = bIn;
			H.Entered = Blade->GetComponentTransform().GetRelativeTransform(Shown()->GetSocketTransform(FSDScabbard::Bone));
			Blade->AttachToComponent(Shown(), FAttachmentTransformRules::KeepRelativeTransform, bIn ? FSDScabbard::Bone : H.Hand);
		}
		if (bIn)
		{
			FTransform Now;
			Now.Blend(H.Entered, FSDScabbard::Rest(), Play->InFrom > 0.0 ? float(FMath::SmoothStep(0.0, kSettle, Play->SinceSheathed(Time))) : 1.f);
			Blade->SetRelativeTransform(Now);
		}
		else
		{
			FTransform InHand = Play ? FSDScabbard::Turn(H.Held, H.Fist, Play->Turned(Time)) : H.Held;
			if (bInBoth)
			{
				InHand.AddToTranslation(-H.Down * H.Fist.GetUnitAxis(EAxis::X));
			}
			Blade->SetRelativeTransform(InHand);
		}
	}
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

void ASDFighterActor::SetFace(const sd::story::Speech::Face& Now)
{
	if (USDAnimInstance* Anim = Cast<USDAnimInstance>(Mesh->GetAnimInstance()))
	{
		Anim->SetFace(FSDFace::Of(Mesh, Now));
	}
}

void ASDFighterActor::TurnIntoShadow()
{
	DarkSelf = NewObject<USDDarkSelf>(this);
	DarkSelf->RegisterComponent();
	DarkSelf->Begin(Shown(), Shield);   // (the guard's light stays as it is)
}

void ASDFighterActor::ShowInLight(float Left)
{
	if (DarkSelf)
	{
		DarkSelf->UnderTint(Left);
	}
}

void ASDFighterActor::PaintShadow(USkeletalMeshComponent& Body, UMaterialInterface* Black)
{
	Black = Black ? Black : LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/SD/Materials/M_Shadow.M_Shadow"));
	TArray<USceneComponent*> Worn;
	Body.GetChildrenComponents(true, Worn);
	Worn.Add(&Body);
	for (USceneComponent* Part : Worn)
	{
		UMeshComponent* Drawn = Cast<UMeshComponent>(Part);
		if (!Black || !Drawn || !(Drawn->IsA<USkeletalMeshComponent>() || Drawn->IsA<UStaticMeshComponent>()))
		{
			continue;
		}
		for (int32 i = 0; i < Drawn->GetNumMaterials(); ++i)
		{
			Drawn->SetMaterial(i, Black);
		}
	}
}

void ASDFighterActor::HoldExtra(const FString& ClipName, float Time, int32 Blend, int32 Part)
{
	if (USDAnimInstance* Anim = Cast<USDAnimInstance>(Mesh->GetAnimInstance()))
	{
		Anim->SetPose(Clip(ClipName), Time, kExtraSerial + uint32(Part), Blend, 0.f);
		Anim->SetPair(ESDPair::None);
	}
	HandleBlades();
}

void ASDFighterActor::SetPair(const sd::fight::Fighter& F)
{
	if (USDAnimInstance* Anim = Cast<USDAnimInstance>(Mesh->GetAnimInstance()))
	{
		Anim->SetPair(F.pairedVictim() ? ESDPair::Done : F.opponent() && F.opponent()->pairedVictim() ? ESDPair::Doer : ESDPair::None);
	}
}

void ASDFighterActor::BackToFight(const sd::fight::Fighter& F)
{
	SetPair(F);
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

void ASDFighterActor::MakeAura(int32 Side)
{
	if (!Aura)
	{
		Aura = NewObject<USDBoostAura>(this);
		Aura->RegisterComponent();
		constexpr int32 kMark = 10;   // (10 and 11: one for each side)
		Aura->Begin(Shown(), GlowColour, kMark + Side);
	}
}

void ASDFighterActor::ShowBoost(const sd::fight::Fighter& F)
{
	if (F.boostStacks() > 0)
	{
		MakeAura(F.opponent() && &F > F.opponent() ? 1 : 0);
	}
	if (Aura)
	{
		// stronger with the second bar, and fading over its last second
		const float Fade = FMath::Min(1.f, F.boostLeft() / 60.f);
		const float On = F.boostStacks() > 0 && !F.hidden() ? (F.boostStacks() >= 2 ? 1.f : 0.6f) * Fade : 0.f;
		Aura->SetStrength(On * (0.9f + 0.1f * FMath::Sin(float(GetWorld()->GetTimeSeconds()) * 5.f)));   // it breathes
	}
}

void ASDFighterActor::ShowPaired(const sd::fight::Fighter& F)
{
	const sd::fight::Paired* Move = F.paired();
	const bool bVictim = F.pairedVictim();
	const bool bTurned = bVictim ? Move && F.finished() && !Move->fromBehind : bTurnedVictim && F.lying();
	if (bTurned != bTurnedVictim)
	{
		bTurnedVictim = bTurned;
		SetTurn(bTurned ? 180.0 : 0.0);
	}
	const UAnimSequence* Seq = Move ? Clip(UTF8_TO_TCHAR(F.anim().clip.c_str())) : nullptr;
	if (Seq)
	{
		const double Across = Seq->ExtractRootTrackTransform(FAnimExtractContext(F.anim().time), nullptr).GetTranslation().X;
		Aside = Across * BodyScale * (bTurned ? 1.0 : -1.0);
	}
	else if (!F.lying())
	{
		Aside *= kAsideBack;
	}
}

void ASDFighterActor::ShowFrame(const sd::fight::Fighter& F)
{
	ShowBoost(F);
	// a fighter facing left is mirrored rather than turned round, so both show their front to the
	// camera (as in 2D fighting games)
	ShowPaired(F);
	const FVector At(F.x(), Aside, F.y());
	PrevLoc = bHasLoc ? CurLoc : At;
	CurLoc = At;
	if (bWasHidden)   // back from a teleport: it appears there, it doesn't slide there
	{
		PrevLoc = CurLoc;
	}
	bHasLoc = true;
	bWasHidden = F.hidden();
	Mesh->SetVisibility(!F.hidden(), true);
	bInBoth = F.paired() && F.paired()->twoHanded && !F.pairedVictim();
	// one who is being executed fights no more: its sword is in its scabbard, or it would swing about in a hand that is thrown about
	bSwordAway = F.finished() && (bSwordAway || F.pairedVictim());
	for (UMeshComponent* Held : OnForearm)
	{
		Held->SetVisibility(!F.hidden() && !bInBoth);
	}
	if (USDAnimInstance* Anim = bHasBoth ? Cast<USDAnimInstance>(Mesh->GetAnimInstance()) : nullptr)
	{
		Anim->SetGrip(bInBoth ? BothHands : FSDHandGrip());
	}
	Facing = F.facing() > 0 ? 1 : -1;
	bOnFeet = !F.airborne() && !F.lying() && !F.pairedVictim() && !F.hidden() && F.y() < 1.0;
	// (a two-person move's feet are both its clips' own: the one doing it is not held to the floor either)
	bChoreo = F.opponent() && F.opponent()->pairedVictim();
	SetPair(F);
	const FString State(F.stateName());
	bReeling = State == TEXT("hitstun") || State == TEXT("blockstun") || State == TEXT("knockdown") || State == TEXT("juggle");
	Thrown = State == TEXT("hitstun") ? float(F.travelAhead()) : 0.f;
	bAtEase = State == TEXT("neutral") || State == TEXT("block");
	bGuarding = State == TEXT("block") || State == TEXT("blockstun");
	// a blade aimed up at the body: a string's next swing takes over from the last one's aim without a jerk
	const sd::fight::AttackData* Doing = F.currentAttack();
	const double WantAim = Doing && !bChoreo && !F.pairedVictim() && Doing->anim.clip == F.anim().clip ? Doing->aimAt(F.anim().time) : 0.0;
	Aim += FMath::Clamp(float(WantAim) - Aim, -kAimPace, kAimPace);
	const bool bCutNow = Cut == kCutFrames;
	Cut = FMath::Max(0, Cut - 1);
	if (bCutNow)
	{
		Mesh->ForceClothNextUpdateTeleportAndReset();
	}
	if (Glow)
	{
		const bool bIntoBlow = Doing && F.attackPhase() == 1 && F.anim().time > Doing->hit.time - kSwingLead;
		Glow->SetSwinging(Cut <= 0 && !bPosed && (bChoreo || bIntoBlow || F.attackPhase() == 2));
	}
	// a blocked blow knocks the guard back, the guard held up all the while (MK1)
	Knock = float(F.guardKnock()) * kKnockLean;
	Place(CurLoc);
	// (the root is the mesh, whose own +Y is the way the mannequin faces: flipping Y turns it
	// round and mirrors it in one go)
	const FVector Scale = FVector(1.0, (F.facing() > 0) != bTurnedVictim ? 1.0 : -1.0, 1.0) * BodyScale;
	const bool bMirrored = Scale.Y * GetActorScale3D().Y < 0.0;   // turned round in one picture
	SetActorScale3D(Scale);
	if (bMirrored)
	{
		Mesh->ForceClothNextUpdateTeleportAndReset();   // the cloth isn't dragged through the body
		// which side of its faces is the outside is kept from when a model was made ready to draw: made ready again,
		// or it is drawn inside out from now on
		TInlineComponentArray<UMeshComponent*> Parts(this);
		for (UMeshComponent* Part : Parts)
		{
			Part->MarkRenderStateDirty();
		}
		OnTurned.Broadcast();
	}
	if (!Mesh->bDisableClothSimulation)
	{
		// a coat follows the body more than the world's motion: backing away, it isn't left in front of the legs
		const USkeletalMesh* Model = Mesh->GetSkeletalMeshAsset();
		if (UClothingSimulationInteractor* Sim = Mesh->GetClothingSimulationInteractor())
		{
			for (const UClothingAssetBase* Asset : Model ? Model->GetMeshClothingAssets() : TArray<UClothingAssetBase*>())
			{
				if (UChaosClothingInteractor* Cloth = Cast<UChaosClothingInteractor>(Sim->GetClothingInteractor(Asset->GetFName())))
				{
					Cloth->SetVelocityScale(FVector(kClothInertia), kClothInertia, kClothInertia);
				}
			}
		}
	}
	const sd::fight::AnimFrame& A = F.anim();
	if (USDAnimInstance* Anim = Cast<USDAnimInstance>(Mesh->GetAnimInstance()))
	{
		UAnimSequence* Upper = A.upper.empty() ? nullptr : Clip(UTF8_TO_TCHAR(A.upper.c_str()));
		Anim->SetPose(Clip(UTF8_TO_TCHAR(A.clip.c_str())), float(A.time), A.serial, bCutNow ? 0 : A.blend, float(A.anchor), float(F.y()),
			Upper, float(A.upperTime), bCutNow ? 0 : A.blendMost);
	}

	// the guard shield: a small disc where the blow was blocked, popping out and fading (whatever stopped it)
	ShieldFlash = FMath::Max(0.f, ShieldFlash - 1.f / 14.f);
	Shield->SetVisibility(ShieldFlash > 0.f);
	if (ShieldFlash > 0.f)
	{
		// before the upper chest, wherever the blow came (standing or crouching), on the camera side of the body
		const double Z = FMath::Max(Mesh->GetBoneLocation(TEXT("spine_03")).Z, F.y() + kLowestShield);
		// (a duel's shield up: before that one, and brighter, or it would be lost in it)
		Shield->SetWorldLocation(FVector(F.x() + F.facing() * (bWard ? 62.0 : 38.0), bWard ? 62.0 : 35.0, Z));
		// its face to the blow (along the fight line), turned a little towards the camera
		Shield->SetWorldRotation(FRotator(0.0, F.facing() * kFlashTurn, 0.0));
		const float Pop = 0.75f + 0.25f * FMath::Min(1.f, (1.f - ShieldFlash) * 4.f);   // grows in the first frames
		Shield->SetWorldScale3D(FVector(0.06, 0.38, 0.42) * Pop * (bPerfectShield ? 1.2 : 1.0));
		if (ShieldMaterial)
		{
			ShieldMaterial->SetScalarParameterValue(TEXT("Strength"), (bPerfectShield ? 0.42f : bWard ? 0.5f : 0.28f) * ShieldFlash);
			const FLinearColor Shade = bPerfectShield ? FLinearColor(1.f, 0.5f, 0.06f) : FLinearColor(0.25f, 0.65f, 1.f);
			const FLinearColor Bright = bPerfectShield ? FLinearColor(1.f, 0.7f, 0.25f) : FLinearColor(0.8f, 0.95f, 1.f);
			ShieldMaterial->SetVectorParameterValue(TEXT("Color"), FMath::Lerp(Shade, Bright, ShieldFlash * 0.5f));
		}
	}

	// a duel's shield, as tall as he is, cold and clear: he has to be seen through it
	WardIn = bWard ? FMath::Min(1.f, WardIn + 1.f / 20.f) : 0.f;
	WardStruck = FMath::Max(0.f, WardStruck - 1.f / 18.f);
	WardBurst = FMath::Max(0.f, WardBurst - 1.f / 16.f);
	Ward->SetVisibility(bWard || WardBurst > 0.f);
	if (bWard || WardBurst > 0.f)
	{
		const double Middle = FMath::Max(Mesh->GetBoneLocation(TEXT("spine_01")).Z, F.y() + 60.0);
		Ward->SetWorldLocation(FVector(F.x() + F.facing() * 46.0, 30.0, Middle));
		Ward->SetWorldRotation(FRotator(0.0, F.facing() * kFlashTurn, 0.0));
		Ward->SetWorldScale3D(FVector(0.08, 0.95, 1.75) * (bWard ? 0.8 + 0.2 * WardIn + 0.06 * WardStruck : 1.0 + 0.6 * (1.0 - WardBurst)));
		if (WardMaterial)
		{
			WardMaterial->SetScalarParameterValue(TEXT("Strength"), bWard ? 0.15f * WardIn + 0.05f * WardStruck : 0.45f * WardBurst);
			WardMaterial->SetVectorParameterValue(TEXT("Color"), FMath::Lerp(FLinearColor(0.22f, 0.5f, 0.75f), FLinearColor(0.7f, 0.85f, 0.95f), FMath::Max(0.25f * WardStruck, WardBurst)));
		}
	}
}
