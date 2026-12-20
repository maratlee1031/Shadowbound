#include "SDFightFx.h"

#include "SDAfterimage.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "UObject/StrongObjectPtr.h"
#include "SDBloodBurst.h"
#include "SDFightCamera.h"
#include "SDFateStage.h"
#include "SDFighterActor.h"
#include "SDPreload.h"
#include "SDShockwave.h"

using namespace sd::fight;

namespace
{
	const FLinearColor kBlinkColor(0.5f, 0.62f, 0.8f);   // the blur of a blink

	// a splash on a blow, bursts growing with the blow (the user's effect pack, Content/RealisticBlood)
	const TCHAR* const kBloodSystems[4] = {
		TEXT("/Game/RealisticBlood/Splash/Niagara/NS_BloodSplash_Low.NS_BloodSplash_Low"),
		TEXT("/Game/RealisticBlood/Burst/Niagara/NS_BloodBurst_Low.NS_BloodBurst_Low"),
		TEXT("/Game/RealisticBlood/Burst/Niagara/NS_BloodBurst_Med.NS_BloodBurst_Med"),
		TEXT("/Game/RealisticBlood/Burst/Niagara/NS_BloodBurst_High.NS_BloodBurst_High"),
	};
	const TCHAR* const kImpactFrames =
		TEXT("/Game/Vefects/Easy_Impact_Frames/VFX/Frames/Particles/NS_Impact_Frame_Advanced_10_Always.NS_Impact_Frame_Advanced_10_Always");

	// a pack's effect, kept once read (null, looked for once only: its pack isn't in the project)
	UNiagaraSystem* Effect(const TCHAR* Path)
	{
		static TMap<FString, TStrongObjectPtr<UNiagaraSystem>> Read;
		if (const TStrongObjectPtr<UNiagaraSystem>* Known = Read.Find(Path))
		{
			return Known->Get();
		}
		UNiagaraSystem* System = LoadObject<UNiagaraSystem>(nullptr, Path);
		Read.Add(Path, TStrongObjectPtr<UNiagaraSystem>(System));
		return System;
	}
}

void USDFightFx::Begin(UWorld* World, const TArray<TObjectPtr<ASDFighterActor>>& InFighters, USDFightCamera* InCamera)
{
	USDFightPart::Begin(InFighters);
	Camera = InCamera;
	// blood: one instanced mesh of small spheres, dark red
	if (UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")))
	{
		AActor* Holder = World->SpawnActor<AActor>();
		Blood = NewObject<UInstancedStaticMeshComponent>(Holder);
		Blood->SetStaticMesh(Sphere);
		Blood->SetMobility(EComponentMobility::Movable);
		Blood->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Blood->SetCastShadow(false);
		if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
		{
			UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(M, Holder);
			D->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.22f, 0.0f, 0.005f));
			Blood->SetMaterial(0, D);
		}
		Holder->SetRootComponent(Blood);
		Blood->RegisterComponent();
		AActor* SmokeHolder = World->SpawnActor<AActor>();
		Smoke = NewObject<UInstancedStaticMeshComponent>(SmokeHolder);
		Smoke->SetStaticMesh(Sphere);
		Smoke->SetMobility(EComponentMobility::Movable);
		Smoke->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Smoke->SetCastShadow(false);
		if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
		{
			UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(M, SmokeHolder);
			D->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.3f, 0.3f, 0.32f));
			Smoke->SetMaterial(0, D);
		}
		SmokeHolder->SetRootComponent(Smoke);
		Smoke->RegisterComponent();
	}
}

void USDFightFx::Watch(const sd::fight::Fight& InFight)
{
	Super::Watch(InFight);
	Drops.Reset();
	Puffs.Reset();
	bShownHidden[0] = bShownHidden[1] = false;
}

void USDFightFx::WantAll(FSDPreload& Preload)
{
	for (const TCHAR* Path : kBloodSystems)
	{
		Preload.Want(Path);
	}
	Preload.Want(kImpactFrames);
	ASDBloodBurst::WantAll(Preload);
	ASDShockwave::WantAll(Preload);
	ASDAfterimage::WantAll(Preload);
}

void USDFightFx::Rehearse(const FVector& At)
{
	EndRehearsal();
	UWorld* World = GetWorld();
	TArray<const TCHAR*> Systems(kBloodSystems, UE_ARRAY_COUNT(kBloodSystems));
	Systems.Add(kImpactFrames);
	for (const TCHAR* Path : Systems)
	{
		if (UNiagaraSystem* System = Effect(Path))
		{
#if WITH_EDITOR
			System->WaitForCompilationComplete();
#endif
			if (UNiagaraComponent* Fx = UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, System, At))
			{
				Fx->AdvanceSimulation(6, 1.f / 60.f);   // (the world's own time stands nearly still meanwhile)
				RehearsedFx.Add(Fx);
			}
		}
	}
	Rehearsed.Add(ASDBloodBurst::Spawn(World, false, At, 1.0));
	Rehearsed.Add(ASDBloodBurst::Spawn(World, true, At, 1.0));
	Rehearsed.Add(ASDShockwave::Spawn(World, At, kWaveHeavy, kPushHeavy));
	for (int32 i = 0; i < Fighters.Num(); ++i)
	{
		Rehearsed.Add(ASDAfterimage::Spawn(World, Fighters[i]->Shown(), FVector(40.0, 0.0, 0.0), kBlinkColor));
		Fighters[i]->MakeAura(i);
	}
}

void USDFightFx::EndRehearsal()
{
	for (const TWeakObjectPtr<AActor>& A : Rehearsed)
	{
		if (A.IsValid())
		{
			A->Destroy();
		}
	}
	for (const TWeakObjectPtr<UNiagaraComponent>& Fx : RehearsedFx)
	{
		if (Fx.IsValid())
		{
			Fx->DestroyComponent();
		}
	}
	Rehearsed.Reset();
	RehearsedFx.Reset();
}

bool USDFightFx::NoteHidden(const Fighter& F, int32 Index)
{
	if (Index < 0 || Index > 1 || !Fighters.IsValidIndex(Index) || F.hidden() == bShownHidden[Index])
	{
		return false;
	}
	bShownHidden[Index] = F.hidden();
	const sd::fight::Paired* Move = F.paired();
	if (!Move || Move->behindAt < 0.0)
	{
		SpawnPuff(FVector(F.x(), 0.0, F.bodyHeight() + 10.0));
	}
	else if (F.hidden())   // (its body is still drawn where it was: F is already where it will come back)
	{
		USkeletalMeshComponent* Body = Fighters[Index]->Shown();
		ASDAfterimage::Spawn(GetWorld(), Body, FVector(F.x() - Body->GetComponentLocation().X, 0.0, 0.0), kBlinkColor);
	}
	return true;
}

double USDFightFx::BladeHeight(const FightEvent& E, const Fighter& A, const Fighter& V, double WoundX) const
{
	const sd::fight::AttackData* Blow = A.data().attack(E.attack);
	if (E.paired || V.airborne() || !Blow || Blow->hit.limb.rfind("blade", 0) != 0 || !Fighters.IsValidIndex(E.attacker))
	{
		return E.z;
	}
	// a blade's blow lands where the blade is seen: where it crosses the body that was hit (the clip's own
	// measure of it, taken on another skeleton, is only near that), on that body, a tip stopping just short of
	// it counted
	double Z = E.z;
	if (!Fighters[E.attacker]->BladeCrossing(WoundX, E.z, V.data().width * 0.6, Z))
	{
		return E.z;
	}
	const double Top = V.crouching() ? sd::fight::HitInfo::kCrouchTop : 170.0 * V.data().meshScale;
	return FMath::Clamp(Z, 20.0, Top);
}

void USDFightFx::onFightEvent(const FightEvent& E)
{
	if (E.type == FightEvent::Type::FinishHim || E.type == FightEvent::Type::KO || E.type == FightEvent::Type::Fatality
		|| E.type == FightEvent::Type::Throw)
	{
		return;   // (words and camera work: the HUD's and USDFightCamera's)
	}
	if (E.type == FightEvent::Type::ThrowEscape)   // hands knocked away
	{
		ASDShockwave::Spawn(GetWorld(), FVector(E.x, 0.0, E.z), kWaveLight, kPushLight, 0.32f);
		return;
	}
	if (E.type == FightEvent::Type::Block)
	{
		if (Fighters.IsValidIndex(1 - E.attacker))
		{
			Fighters[1 - E.attacker]->FlashShield(E.z, E.perfect);
		}
		return;
	}
	const Fighter& A = Fight->fighter(E.attacker);
	const Fighter& V = Fight->fighter(1 - E.attacker);
	const double WoundX = V.x() - A.facing() * V.data().width * 0.4;
	const double Z = BladeHeight(E, A, V, WoundX);
	const FVector At(E.x, 0.0, Z);
	// the air bends round where it lands: ripples running out, more on a heavy blow, the most on a close-up. No flash
	if (E.closeup)
	{
		ASDShockwave::Spawn(GetWorld(), At, kWaveClose, kPushClose, 0.26f);
	}
	else
	{
		ASDShockwave::Spawn(GetWorld(), At, E.heavy ? kWaveHeavy : kWaveLight, E.heavy ? kPushHeavy : kPushLight, E.heavy ? 0.42f : 0.32f);
	}
	// blood, the way MK has it: a little on every blow, a burst on a close-up, a lot in an execution. It comes
	// out of the body that was hit, just behind where the blow landed (not out of the attacker's fist, not
	// out of the victim's back), and flies on the way the blow went
	FVector Wound(WoundX, 0.0, Z);
	if (E.paired && Fighters.IsValidIndex(1 - E.attacker))   // (held up, thrown, on the floor: wherever the body is)
	{
		const FVector Body = Fighters[1 - E.attacker]->Mesh->GetBoneLocation(TEXT("spine_02"));
		Wound = FVector(Body.X, 0.0, FMath::Max(20.0, Body.Z));
	}
	const double Out = A.facing();
	const bool Fatal = E.paired && Camera && Camera->IsFatalityPlaying();
	if (Fatal && (E.last || E.hitstop > 2))   // an execution: the liquid blood, if its pack is there
	{
		const FVector Near = Wound + FVector(0.0, 25.0, 0.0);   // (the side the camera sees)
		if (!ASDBloodBurst::Spawn(GetWorld(), E.last, Near, Out) && !SpawnPackBlood(Wound, Out, 3, 1 - E.attacker)) SpawnBlood(Wound, Out, 90, 1.8f);
	}
	else if (E.closeup)
	{
		if (!SpawnPackBlood(Wound, Out, 2, 1 - E.attacker)) SpawnBlood(Wound, Out, 60, 1.5f);
	}
	else if (E.paired || E.type == FightEvent::Type::Launch || E.type == FightEvent::Type::Knockdown)
	{
		if (!SpawnPackBlood(Wound, Out, 1, 1 - E.attacker)) SpawnBlood(Wound, Out, 30, 1.3f);
	}
	else
	{
		if (!SpawnPackBlood(Wound, Out, 0, 1 - E.attacker)) SpawnBlood(Wound, Out, 6 + E.damage / 6, 1.f);
	}
	if (Fatal && E.last)
	{
		FlashFrames(Wound);
	}
}

void USDFightFx::SpawnPuff(const FVector& At)
{
	for (int32 i = 0; i < 26; ++i)
	{
		FDrop D;
		D.P = At + FVector(FMath::FRandRange(-25.f, 25.f), FMath::FRandRange(-15.f, 15.f), FMath::FRandRange(-60.f, 60.f));
		D.V = FVector(FMath::FRandRange(-160.f, 160.f), FMath::FRandRange(-60.f, 60.f), FMath::FRandRange(-40.f, 160.f));
		D.Size = FMath::FRandRange(14.f, 26.f);
		D.Life = FMath::FRandRange(0.35f, 0.6f);
		Puffs.Add(D);
	}
}

bool USDFightFx::SpawnPackBlood(const FVector& At, double Facing, int32 Level, int32 Victim)
{
	constexpr double kBloodRise = 25.0;   // degrees up
	constexpr double kBloodLean = 60.0;   // degrees towards the camera
	const int32 L = FMath::Clamp(Level, 0, 3);
	UNiagaraSystem* Spray = Effect(kBloodSystems[L]);
	if (!Spray)
	{
		return false;
	}
	// the systems spray along their +X: here Facing's way along the floor, up a little and turned well
	// towards the camera, started on the body's near side (the one the camera sees), so it bursts out of
	// the body that was hit and the body doesn't hide it
	double Yaw = Facing > 0.0 ? 0.0 : 180.0;
	FVector From = At;
	if (const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0))
	{
		const double Side = FMath::Sign(Cam->GetCameraLocation().Y - At.Y);
		Yaw += kBloodLean * Side * (Facing > 0.0 ? 1.0 : -1.0);
		From.Y += Side * 20.0;
	}
	UNiagaraComponent* Fx = UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Spray, From, FRotator(kBloodRise, Yaw, 0.0));
	// less blood than the pack's own: its main burst and the spots left out, the smaller second burst kept (a fatality keeps them all)
	if (Fx && L < 3)
	{
		Fx->SetEmitterEnable(TEXT("DirectionalBurst"), false);
		Fx->SetEmitterEnable(TEXT("Spots"), false);
	}
	if (Fx && Fighters.IsValidIndex(Victim) && Fighters[Victim] && Fighters[Victim]->Mesh)
	{
		// the main bones only (an IK, cloth or prop bone can be anywhere): the nearest of the body's own
		const USkeletalMeshComponent* Body = Fighters[Victim]->Mesh;
		static const FName kBodyBones[] = {TEXT("head"), TEXT("neck_01"), TEXT("spine_03"), TEXT("spine_02"), TEXT("spine_01"),
			TEXT("pelvis"), TEXT("upperarm_l"), TEXT("upperarm_r"), TEXT("thigh_l"), TEXT("thigh_r"), TEXT("calf_l"), TEXT("calf_r")};
		FName Bone;
		double Best = TNumericLimits<double>::Max();
		for (const FName& Name : kBodyBones)
		{
			if (Body->GetBoneIndex(Name) != INDEX_NONE)
			{
				const double D = FVector::DistSquared(Body->GetBoneLocation(Name), From);
				if (D < Best)
				{
					Best = D;
					Bone = Name;
				}
			}
		}
		if (Bone.IsNone())
		{
			Bone = Body->FindClosestBone(From, nullptr, 0.f, true);
		}
		if (!Bone.IsNone())
		{
			Following.Add({Fx, Victim, Bone, From - Body->GetBoneLocation(Bone)});
			UE_LOG(LogTemp, Verbose, TEXT("[SD] blood L%d on %s at %s"), L, *Bone.ToString(), *From.ToString());
		}
	}
	return true;
}

void USDFightFx::FlashFrames(const FVector& At)
{
	if (UNiagaraSystem* Frames = Effect(kImpactFrames))
	{
		if (UNiagaraComponent* Fx = UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Frames, At))
		{
			Fx->GetOwner()->Tags.AddUnique(USDFateStage::KeepTag);
		}
	}
}

void USDFightFx::SpawnBlood(const FVector& At, double Facing, int32 Count, float Power)
{
	for (int32 i = 0; i < Count; ++i)
	{
		FDrop D;
		D.P = At + FVector(FMath::FRandRange(-6.f, 6.f), FMath::FRandRange(-6.f, 6.f), FMath::FRandRange(-6.f, 6.f));
		// mostly away from the blow and up, spread out
		D.V = FVector(Facing * FMath::FRandRange(60.f, 420.f), FMath::FRandRange(-160.f, 160.f), FMath::FRandRange(-40.f, 380.f)) * Power;
		D.Size = FMath::FRandRange(2.f, 5.f) * (Power > 1.4f ? 1.2f : 1.f);
		D.Life = FMath::FRandRange(3.f, 6.f);
		Drops.Add(D);
	}
	if (Drops.Num() > 900)
	{
		Drops.RemoveAt(0, Drops.Num() - 900);
	}
}

void USDFightFx::Advance(float DeltaSeconds)
{
	// an execution's blood hangs in the air with its slow motion
	if (Camera && Camera->IsFatalityPlaying())
	{
		for (TActorIterator<ASDBloodBurst> It(GetWorld()); It; ++It)
		{
			It->CustomTimeDilation = FMath::Clamp(float(Camera->TimeScale()) * 1.5f, kBloodSlowest, 1.f);
		}
	}
	// the pack's blood rides along with the bone it came out of (moved, not turned: it doesn't spin when
	// the body flips over); gone once the effect is done
	for (int32 i = Following.Num() - 1; i >= 0; --i)
	{
		const FFollow& F = Following[i];
		if (!F.Fx.IsValid() || F.Fx->IsBeingDestroyed() || !Fighters.IsValidIndex(F.Who) || !Fighters[F.Who] || !Fighters[F.Who]->Mesh)
		{
			Following.RemoveAtSwap(i);
			continue;
		}
		F.Fx->SetWorldLocation(Fighters[F.Who]->Mesh->GetBoneLocation(F.Bone) + F.Offset);
	}
	if (!Blood)
	{
		return;
	}
	TArray<FTransform> Shown;
	Shown.Reserve(Drops.Num());
	for (int32 i = Drops.Num() - 1; i >= 0; --i)
	{
		FDrop& D = Drops[i];
		D.Life -= DeltaSeconds;
		if (D.Life <= 0.f)
		{
			Drops.RemoveAtSwap(i);
			continue;
		}
		if (!D.bLanded)
		{
			D.V.Z -= 980.f * DeltaSeconds;
			D.P += D.V * DeltaSeconds;
			if (D.P.Z <= 0.4f)   // on the floor: a flat spot
			{
				D.P.Z = 0.4f;
				D.bLanded = true;
			}
		}
		const float S = D.Size / 100.f * FMath::Min(1.f, D.Life);   // the sphere is 1 m across
		if (D.bLanded)
		{
			Shown.Add(FTransform(FRotator::ZeroRotator, D.P, FVector(S * 2.2f, S * 2.2f, S * 0.08f)));
		}
		else   // a drop in the air is drawn stretched along its way
		{
			const float Stretch = 1.f + FMath::Min(2.f, float(D.V.Size()) / 250.f);
			Shown.Add(FTransform(D.V.Rotation(), D.P, FVector(S * Stretch, S, S)));
		}
	}
	Blood->ClearInstances();
	Blood->AddInstances(Shown, false);
	if (Smoke)
	{
		TArray<FTransform> Clouds;
		for (int32 i = Puffs.Num() - 1; i >= 0; --i)
		{
			FDrop& D = Puffs[i];
			D.Life -= DeltaSeconds;
			if (D.Life <= 0.f)
			{
				Puffs.RemoveAtSwap(i);
				continue;
			}
			D.V *= FMath::Exp(-4.f * DeltaSeconds);
			D.P += D.V * DeltaSeconds;
			const float S = D.Size / 100.f * FMath::Min(1.f, D.Life / 0.25f);
			Clouds.Add(FTransform(FRotator::ZeroRotator, D.P, FVector(S)));
		}
		Smoke->ClearInstances();
		Smoke->AddInstances(Clouds, false);
	}
}
