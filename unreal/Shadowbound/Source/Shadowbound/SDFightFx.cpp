#include "SDFightFx.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "UObject/StrongObjectPtr.h"
#include "SDFightCamera.h"
#include "SDFighterActor.h"
#include "SDHitSpark.h"

using namespace sd::fight;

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

bool USDFightFx::NoteHidden(int32 Index, bool bHidden, const FVector& At)
{
	if (Index < 0 || Index > 1 || bHidden == bShownHidden[Index])
	{
		return false;
	}
	bShownHidden[Index] = bHidden;
	SpawnPuff(At);
	return true;
}

void USDFightFx::onFightEvent(const FightEvent& E)
{
	if (E.type == FightEvent::Type::FinishHim || E.type == FightEvent::Type::KO || E.type == FightEvent::Type::Fatality
		|| E.type == FightEvent::Type::FatalBlow || E.type == FightEvent::Type::Throw)
	{
		return;   // (words and camera work: the HUD's and USDFightCamera's)
	}
	if (E.type == FightEvent::Type::Block)
	{
		if (Fighters.IsValidIndex(1 - E.attacker))
		{
			Fighters[1 - E.attacker]->FlashShield(E.z);
		}
		return;
	}
	const Fighter& A = Fight->fighter(E.attacker);
	const FVector At(E.x, 0.0, E.z);
	// a body knocked into or about the air swings and flails (a big blow flips it right over)
	const Fighter& V = Fight->fighter(1 - E.attacker);
	if (Fighters.IsValidIndex(1 - E.attacker) && !E.paired && (V.airborne() || E.type == FightEvent::Type::Launch))
	{
		const bool bBig = E.type == FightEvent::Type::Knockdown;   // a blow that ends it: right over backwards
		Fighters[1 - E.attacker]->Knocked(E.type == FightEvent::Type::Launch ? 110.f : 70.f, bBig ? 9.f : 6.f, bBig);
	}
	// MK1's hit spark: a see-through pale flash where the blow lands, bigger for a heavy one or a close-up, red-tinged
	// on a Kounter
	const FLinearColor SparkTint = E.counter ? FLinearColor(1.f, 0.5f, 0.45f) : FLinearColor(0.8f, 0.9f, 1.f);
	ASDHitSpark::Spawn(GetWorld(), At, E.closeup ? 120.f : FMath::Min(65.f + 0.4f * E.damage, 95.f), SparkTint, E.closeup ? 0.28f : 0.22f);
	// blood, the way MK has it: a little on every blow, a burst on a close-up, a lot in a fatality. It comes
	// out of the body that was hit, just behind where the blow landed (not out of the attacker's fist, not
	// out of the victim's back), and flies on the way the blow went
	const FVector Wound(V.x() - A.facing() * V.data().width * 0.4, 0.0, E.z);
	const double Out = A.facing();
	const bool Fatal = E.paired && Camera && Camera->IsFatalityPlaying();
	if (Fatal)
	{
		if (!SpawnPackBlood(Wound + FVector(0.0, 0.0, 20.0), Out, 3, 1 - E.attacker)) SpawnBlood(Wound + FVector(0.0, 0.0, 20.0), Out, 90, 1.8f);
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
	// a splash on a blow, bursts growing with the blow (the user's effect pack, Content/RealisticBlood)
	static const TCHAR* const kSystems[4] = {
		TEXT("/Game/RealisticBlood/Splash/Niagara/NS_BloodSplash_Low.NS_BloodSplash_Low"),
		TEXT("/Game/RealisticBlood/Burst/Niagara/NS_BloodBurst_Low.NS_BloodBurst_Low"),
		TEXT("/Game/RealisticBlood/Burst/Niagara/NS_BloodBurst_Med.NS_BloodBurst_Med"),
		TEXT("/Game/RealisticBlood/Burst/Niagara/NS_BloodBurst_High.NS_BloodBurst_High"),
	};
	static TStrongObjectPtr<UNiagaraSystem> Loaded[4];
	static bool bTried[4] = {false, false, false, false};
	const int32 L = FMath::Clamp(Level, 0, 3);
	if (!bTried[L])
	{
		bTried[L] = true;
		Loaded[L].Reset(LoadObject<UNiagaraSystem>(nullptr, kSystems[L]));
	}
	if (!Loaded[L])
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
	UNiagaraComponent* Fx = UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Loaded[L].Get(), From, FRotator(kBloodRise, Yaw, 0.0));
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
