#include "SDShowcaseFighter.h"
#include "SDShadowBreath.h"
#include "SDFace.h"
#include "SDDarkSelf.h"
#include "SDFighterActor.h"
#include "SDFiles.h"
#include "SDLookAsideAnimInstance.h"
#include "SDRetargetLook.h"
#include "SDSpeakingClip.h"

#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "AnimationRuntime.h"
#include "AssetRegistry/AssetData.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/MeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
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

	// a movement of the story's films that everybody can do, whatever folder its own clips are in ("": there is none so called)
	FString ActingClip(const FString& Name)
	{
		const FString Path = TEXT("/Game/Frank_Fighting_Set3/Animations/Extra/Acting/") + Name;
		return !Name.IsEmpty() && FPackageName::DoesPackageExist(Path) ? Path + TEXT(".") + Name : FString();
	}
}

TArray<FString> ASDShowcaseFighter::ClipsOf(const FSDCharacterInfo& Info, const FString& More)
{
	TArray<FString> Out;
	const TMap<FString, FString> Paths = PathsIn(Info.AnimFolder);
	for (const FString& Name : {Info.IdleClip, TextOf(Info.Id, TEXT("idle")), TextOf(Info.Id, TEXT("taunt")), More})
	{
		if (const FString* Path = Paths.Find(Name))
		{
			Out.Add(*Path);
		}
		else if (Name.StartsWith(TEXT("/")))
		{
			Out.Add(Name);
		}
		else if (const FString Acting = ActingClip(Name); !Acting.IsEmpty())
		{
			Out.Add(Acting);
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
	Mesh->EmptyOverrideMaterials();   // (the last one's: they would stay on, slot by slot, over the new model's own)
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
	HeldIn.Reset();
	Grip = FSDHandGrip();
	Saya = FSDSaya();
	Sword.Reset();
	bSheathed = bPutAway = false;
	for (const FSDPropInfo& P : Info.Props)
	{
		UMeshComponent* C = Model ? ASDFighterActor::AttachProp(Shown(), P, Info.HideMaterials) : nullptr;
		if (C)
		{
			Props.Add(C);
			if (P.Hold == TEXT("scabbard"))
			{
				Saya.Hang(C, P.Socket);
			}
			else if (!Look && !P.bWorn && P.Pommel != P.Guard && ASDFighterActor::HoldFrame(Shown(), P.Socket, TEXT("fist"), SwordFist))
			{
				Sword = C;
				SwordHand = P.Socket;
				SwordHeld = C->GetRelativeTransform();
			}
			// the hands close round what is in them, and the left one finds the grip of a weapon for both
			if (!Look && !P.bWorn && P.Socket.ToString().StartsWith(TEXT("hand_")))
			{
				HeldIn += P.Socket.ToString().Right(1);
				if (P.Pommel != P.Guard)
				{
					const FTransform Own = C->GetRelativeTransform();
					Grip = FSDHandGrip(Own.TransformPosition(P.Pommel), Own.TransformPosition(P.Guard));
				}
			}
		}
	}
	TauntLeft = 0.f;
	ShowAtBest();
	LetSpeak();   // (its own clip player: it also sets a shoulder plate right, and moves a face)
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

void ASDShowcaseFighter::SetLitBy(bool bStage, bool bOwn, bool bSecond)
{
	TInlineComponentArray<UPrimitiveComponent*> Parts(this);
	for (UPrimitiveComponent* Part : Parts)
	{
		Part->SetLightingChannels(bStage, bOwn, bSecond);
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

void ASDShowcaseFighter::TurnIntoShadow()
{
	ASDFighterActor::PaintShadow(*Shown());
	ASDFighterActor::PaintShadow(*Mesh);
}

void ASDShowcaseFighter::BecomeDarkSelf()
{
	USDDarkSelf* Dark = NewObject<USDDarkSelf>(this);
	Dark->RegisterComponent();
	Dark->Begin(Shown());
}

void ASDShowcaseFighter::DimShadow()
{
	for (int32 i = 0; i < Shown()->GetNumMaterials(); ++i)
	{
		if (UMaterialInstanceDynamic* M = Shown()->CreateAndSetMaterialInstanceDynamic(i))
		{
			M->SetVectorParameterValue(TEXT("Edge"), FLinearColor(0.012f, 0.013f, 0.016f));
		}
	}
}

void ASDShowcaseFighter::LieAsShadow(const FVector& Feet, const FVector2D& Away, float Length, float Rise)
{
	if (!Lying)
	{
		UMaterialInterface* Look3 = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/SD/Materials/M_FloorShadow.M_FloorShadow"));
		if (!Look3)
		{
			return;
		}
		Lying = UMaterialInstanceDynamic::Create(Look3, this);
		ASDFighterActor::PaintShadow(*Shown(), Lying);
		ASDFighterActor::PaintShadow(*Mesh, Lying);
		TInlineComponentArray<UMeshComponent*> Parts(this);
		for (UMeshComponent* Part : Parts)
		{
			Part->SetRenderCustomDepth(true);   // (its outline is made soft from this: M_ShadowSoft)
			Part->SetCustomDepthStencilValue(ASDFighterActor::kShadowMark);
			Part->SetCastShadow(false);
			Part->SetBoundsScale(8.f);          // (it is drawn far from where its bones are)
		}
	}
	Lying->SetVectorParameterValue(TEXT("Feet"), FLinearColor(Feet));
	Lying->SetVectorParameterValue(TEXT("Away"), FLinearColor(float(Away.X), float(Away.Y), 0.f, 0.f));
	Lying->SetScalarParameterValue(TEXT("Length"), Length);
	Lying->SetScalarParameterValue(TEXT("Rise"), Rise);
}

void ASDShowcaseFighter::Breathe(float Left)
{
	if (!Breath)
	{
		Breath = NewObject<USDShadowBreath>(this);
		Breath->RegisterComponent();
		Breath->Begin(Shown());
	}
	Breath->Show(true, IsHidden());
	Breath->ShowInLight(Left);
}

void ASDShowcaseFighter::PoseByAngles(float Share)
{
	if (USDRetargetAnimInstance* Follows = Look ? Cast<USDRetargetAnimInstance>(Look->GetAnimInstance()) : nullptr)
	{
		Follows->ByAngles = Share;
	}
}

void ASDShowcaseFighter::SetFacing(bool bFaceRight, float TurnToCamera)
{
	// facing left is the mirror image of facing right (as in the fight): turning round would show the
	// stance's back to the camera. The camera is on +Y; the models turn towards it with a negative yaw.
	SetActorRotation(FRotator(0.0, bFaceRight ? -TurnToCamera : TurnToCamera, 0.0));
	const bool bMirrored = (GetActorScale3D().X > 0.0) != bFaceRight;
	SetActorScale3D(FVector(bFaceRight ? 1.0 : -1.0, 1.0, 1.0) * BodyScale);
	if (bMirrored)
	{
		// made ready to draw again, or what they hold and wear is drawn inside out (see ASDFighterActor)
		TInlineComponentArray<UMeshComponent*> Parts(this);
		for (UMeshComponent* Part : Parts)
		{
			Part->MarkRenderStateDirty();
		}
	}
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
	const FString Acting = Path ? *Path : ActingClip(Name);
	return Acting.IsEmpty() ? nullptr : LoadObject<UAnimSequence>(nullptr, *Acting);
}

void ASDShowcaseFighter::Run(UAnimSequence* Clip, bool bLoop)
{
	if (USDSpeakingClip* Speaks = Cast<USDSpeakingClip>(Mesh->GetAnimInstance()))
	{
		Speaks->SetAnimationAsset(Clip, bLoop);
		Speaks->PlayAnim(bLoop);
		return;
	}
	Mesh->PlayAnimation(Clip, bLoop);
}

void ASDShowcaseFighter::LetSpeak()
{
	Mesh->SetAnimInstanceClass(USDSpeakingClip::StaticClass());
	if (USDSpeakingClip* Speaks = Cast<USDSpeakingClip>(Mesh->GetAnimInstance()))
	{
		Speaks->HeldIn = HeldIn;
		Speaks->HeldAs = FindClip(IdleClip);
		Speaks->Grip = Grip;
	}
	PlayIdle();
}

void ASDShowcaseFighter::PutAway()
{
	if (Sword.IsValid() && Saya.IsOn())
	{
		Saya.Keep(*Sword);
		bPutAway = true;
		HeldIn.Reset();
		Grip = FSDHandGrip();
	}
}

void ASDShowcaseFighter::HandleSword()
{
	UAnimSingleNodeInstance* Player = Cast<UAnimSingleNodeInstance>(Mesh->GetAnimInstance());
	const UAnimationAsset* Clip = Player ? Player->GetCurrentAsset() : nullptr;
	if (!bPutAway && Clip && Sword.IsValid() && Saya.IsOn())
	{
		Saya.Follow(*Shown(), *Sword, SwordHand, SwordHeld, SwordFist, bSheathed, FSDWeaponPlay::Of(Clip->GetName()), Player->GetCurrentTime());
	}
}

void ASDShowcaseFighter::SetFace(const sd::story::Speech::Face& Now)
{
	if (USDSpeakingClip* Speaks = Cast<USDSpeakingClip>(Mesh->GetAnimInstance()))
	{
		Speaks->Face = FSDFace::Of(Mesh, Now);
	}
}

void ASDShowcaseFighter::PlayIdle()
{
	// showcase.json may give a calmer idle for the screens (hands down, face visible): it breathes slowly
	// back and forth over only the start of the clip (Tick), so the body barely moves
	if (UAnimSequence* Calm = FindClip(TextOf(CharacterId, TEXT("idle"))))
	{
		Run(Calm, false);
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
		Run(Idle, true);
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

void ASDShowcaseFighter::SettleCloth()
{
	Mesh->ForceClothNextUpdateTeleportAndReset();
}

void ASDShowcaseFighter::HoldPose(const FString& Name, float At)
{
	if (UAnimSequence* Clip = FindClip(Name))
	{
		Run(Clip, false);
		Mesh->SetPosition(FMath::Min(At, Clip->GetPlayLength()), false);
		Mesh->SetPlayRate(0.f);
		TauntLeft = 0.f;
		CalmLength = 0.f;
		HandleSword();
	}
}

float ASDShowcaseFighter::PlayTaunt()
{
	return PlayClip(TextOf(CharacterId, TEXT("taunt")));
}

float ASDShowcaseFighter::PlayClip(const FString& Name, float From, bool bLoop)
{
	UAnimSequence* Clip = FindClip(Name);
	if (!Clip)
	{
		return 0.f;
	}
	Run(Clip, bLoop);
	Mesh->SetPlayRate(Speed);
	Mesh->SetPosition(From, false);
	CalmLength = 0.f;
	const float Long = FMath::Max(Clip->GetPlayLength() - From, 0.01f) / Speed;
	TauntLeft = bLoop ? 0.f : Long;
	return Long;
}

double ASDShowcaseFighter::ClipPace(const FString& Name) const
{
	const UAnimSequence* Clip = FindClip(Name);
	return Clip ? Clip->ExtractRootMotionFromRange(0.0, Clip->GetPlayLength(), FAnimExtractContext()).GetTranslation().Size2D() / Clip->GetPlayLength() : 0.0;
}

double ASDShowcaseFighter::ClipLength(const FString& Name) const
{
	const UAnimSequence* Clip = FindClip(Name);
	return Clip ? Clip->GetPlayLength() : 0.0;
}

void ASDShowcaseFighter::WantSharp(float Seconds)
{
	Shown()->PrestreamTextures(Seconds, true);
	for (UMeshComponent* Prop : Props)
	{
		if (Prop)
		{
			Prop->PrestreamTextures(Seconds, true);
		}
	}
}

void ASDShowcaseFighter::PoseNow()
{
	Mesh->TickAnimation(0.f, false);
	Mesh->RefreshBoneTransforms();
	if (Shown() != Mesh)   // (the model that follows it: else it would still stand as it last did)
	{
		Shown()->TickAnimation(0.f, false);
		Shown()->RefreshBoneTransforms();
	}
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
	HandleSword();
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
