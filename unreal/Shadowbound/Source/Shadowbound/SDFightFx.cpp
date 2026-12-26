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
#include "SDBlood.h"
#include "SDFilmFx.h"
#include "SDGoreBits.h"
#include "SDFightCamera.h"
#include "SDFateStage.h"
#include "SDBlade.h"
#include "SDFighterActor.h"
#include "SDPreload.h"
#include "SDShockwave.h"

using namespace sd::fight;

namespace
{
	const FLinearColor kBlinkColor(0.5f, 0.62f, 0.8f);   // the blur of a blink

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
	Blood = World->SpawnActor<ASDBlood>();
	// smoke: one instanced mesh of spheres
	if (UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")))
	{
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
	if (Blood)
	{
		Blood->Clear();
	}
	PoolUnder = -1;
	Puffs.Reset();
	bShownHidden[0] = bShownHidden[1] = false;
}

void USDFightFx::WantAll(FSDPreload& Preload)
{
	Preload.Want(kImpactFrames);
	ASDBlood::WantAll(Preload);
	FSDFilmFx::WantAll(Preload);
	ASDGoreBits::WantAll(Preload);
	ASDShockwave::WantAll(Preload);
	ASDAfterimage::WantAll(Preload);
}

void USDFightFx::Rehearse(const FVector& At)
{
	EndRehearsal();
	UWorld* World = GetWorld();
	if (UNiagaraSystem* System = Effect(kImpactFrames))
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
	Blood->Splash(At, FVector::UpVector, 60.0, 1.0, 12);
	Blood->Pool(At, 20.f);   // (the floor's liquid is made ready with it)
	Blood->Advance(1.0 / 60.0);
	Rehearsed.Add(ASDShockwave::Spawn(World, At, kWaveHeavy, kPushHeavy));
	for (int32 i = 0; i < Fighters.Num(); ++i)
	{
		Rehearsed.Add(ASDAfterimage::Spawn(World, Fighters[i]->Shown(), FVector(40.0, 0.0, 0.0), kBlinkColor));
		Fighters[i]->MakeAura(i);
	}
}

void USDFightFx::EndRehearsal()
{
	Blood->Clear();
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

void USDFightFx::NoteBlinked(const Fighter& F, int32 Index)
{
	bShownHidden[Index] = F.hidden();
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
	if (Camera && Camera->IsFilmStaged())   // (the film shows its own)
	{
		return;
	}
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
			Fighters[1 - E.attacker]->FlashShield(E.perfect);
		}
		return;
	}
	const Fighter& A = Fight->fighter(E.attacker);
	const Fighter& V = Fight->fighter(1 - E.attacker);
	const double WoundX = V.x() - A.facing() * V.data().width * 0.4;
	const double Z = BladeHeight(E, A, V, WoundX);
	const FVector At = E.paired ? WhereHeld(E.attacker) : FVector(E.x, 0.0, Z);
	// the air bends round where it lands: ripples running out, more on a heavy blow, the most on a close-up. No flash
	const bool bHard = E.heavy || (E.paired && E.hitstop > 2);   // (a throw's blows are heavy but for those of a flurry)
	const bool Fatal = E.paired && Camera && Camera->IsFatalityPlaying();
	if (Fatal)
	{
		// (seen as near as a film is, it bends the whole picture)
	}
	else if (E.closeup)
	{
		ASDShockwave::Spawn(GetWorld(), At, kWaveClose, kPushClose, 0.26f);
	}
	else
	{
		ASDShockwave::Spawn(GetWorld(), At, bHard ? kWaveHeavy : kWaveLight, bHard ? kPushHeavy : kPushLight, bHard ? 0.42f : 0.32f);
	}
	const FVector Wound = E.paired ? At : FVector(WoundX, 0.0, Z);
	Bleed(E, Wound, Fatal);
	if (Fatal && E.last)
	{
		FlashFrames(Wound);
	}
}

FVector USDFightFx::WhereHeld(int32 Attacker) const
{
	if (!Fighters.IsValidIndex(Attacker) || !Fighters.IsValidIndex(1 - Attacker))
	{
		return FVector::ZeroVector;
	}
	// held up, thrown, on the floor: wherever the body is, and there the part a hand, a foot or a blade is at
	constexpr double kAtIt = 45.0;
	const ASDFighterActor& Giver = *Fighters[Attacker];
	const USkeletalMeshComponent& Body = *Fighters[1 - Attacker]->Mesh;
	TArray<FVector> Struck;
	for (const TCHAR* Limb : {TEXT("hand_r"), TEXT("hand_l"), TEXT("foot_r"), TEXT("foot_l")})
	{
		Struck.Add(Giver.Mesh->GetBoneLocation(Limb));
	}
	FVector At = Body.GetBoneLocation(TEXT("spine_02"));
	double Best = kAtIt;
	for (const TCHAR* Part : {TEXT("spine_02"), TEXT("head"), TEXT("neck_01"), TEXT("pelvis")})
	{
		const FVector Here = Body.GetBoneLocation(Part);
		TArray<FVector> All = Struck;
		FVector Tip;
		if (const UMeshComponent* Blade = Giver.NearestBlade(Here, Tip))
		{
			FVector Hilt, End;
			FSDBlade::Ends(Blade, Hilt, End);
			const FTransform T = Blade->GetComponentTransform();
			All.Add(FMath::ClosestPointOnSegment(Here, T.TransformPosition(Hilt), T.TransformPosition(End)));
		}
		for (const FVector& P : All)
		{
			const double Away = FVector::Dist(P, Here);
			if (Away < Best)
			{
				Best = Away;
				At = Here;
			}
		}
	}
	return FVector(At.X, At.Y, FMath::Max(20.0, At.Z));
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

void USDFightFx::Bleed(const FightEvent& E, const FVector& Wound, bool bExecution)
{
	const int32 Victim = 1 - E.attacker;
	if (!Blood || !Fighters.IsValidIndex(E.attacker) || !Fighters.IsValidIndex(Victim))
	{
		return;
	}
	const Fighter& A = Fight->fighter(E.attacker);
	const double Facing = A.facing();
	double ToUs = 1.0;
	if (const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0))
	{
		ToUs = Cam->GetCameraLocation().Y >= Wound.Y ? 1.0 : -1.0;
	}
	// what struck: the fist, foot or blade that is near the wound and fast; and how it went
	FVector Swing(Facing * 500.0, 0.0, 0.0);
	const bool bCut = IsBlade(WhatStruck(E.attacker, Wound, Swing)) || E.cut;
	// out of the body itself, not out of the air in front of it where the blow is counted
	USkeletalMeshComponent* Body = Fighters[Victim]->Mesh;
	const FName Bone = NearestBone(*Body, Wound);
	const FVector Inside = Body->GetBoneLocation(Bone);
	const FVector From(FMath::Lerp(Inside.X, Wound.X, 0.3), Inside.Y + ToUs * 12.0, Wound.Z);
	// it is carried along by what opened it, past the body on our side of it, and up a little: it flies in a bow
	const FVector Swung = Swing.GetSafeNormal();
	const FVector Way = FVector(Facing * (bCut ? 0.85 : 0.6), ToUs * 0.3, 0.35)
		+ FVector(0.0, Swung.Y * 0.25, FMath::Clamp(Swung.Z, -0.5, 0.8)) * (bCut ? 0.8 : 0.4);
	// how much: a few threads for a jab, more the harder it lands. A fist or a foot draws less than a blade
	const double Hard = E.closeup ? 1.7 : E.heavy || E.paired
		|| E.type == FightEvent::Type::Launch || E.type == FightEvent::Type::Knockdown ? 1.25 : 0.7;
	const int32 Threads = FMath::RoundToInt((bCut ? 30.0 : 17.0) * Hard);
	const double Speed = FMath::Clamp(Swing.Size() * 0.45, 380.0, 600.0) * (0.8 + 0.25 * Hard);
	// out of all of the cut the blade makes, not of one point
	const FVector Along = bCut ? FVector(0.3, 0.0, FMath::Sign(Swung.Z)).GetSafeNormal() * FMath::Min(12.0, 6.0 * Hard) : FVector::ZeroVector;
	if (bExecution)
	{
		Blood->Deepen(0.5f);
		OpenUp(E, *Body, Bone, From, Way, Swung, bCut, ToUs);
		return;
	}
	Blood->Splash(From, Way, Speed, bCut ? 0.42 : 0.46, Threads, Along);
	// the wound goes on for a moment, on the body as it moves; what runs from it falls
	Blood->Pour(Body, Bone, Body->GetSocketTransform(Bone).InverseTransformPosition(From), FVector(Facing * 0.3, ToUs * 0.6, 0.2), 90.0, 0.5, 0.35 + 0.35 * Hard, (bCut ? 34.0 : 15.0) * Hard,
		0.0);
	// what a blade or a hard blow opens stays open: it runs down the body and drips from it till the round is over
	if (bCut || Hard > 1.0)
	{
		// (over the hips: one on the belt runs down between the legs)
		const double Hips = Body->GetBoneLocation(TEXT("pelvis")).Z;
		const FVector Open(From.X, From.Y, FMath::Abs(From.Z - Hips) < 20.0 ? Hips + 20.0 : From.Z);
		Blood->Wound(Body, Bone, Open, FVector(-Facing * 0.5, ToUs, 0.0), float(FMath::Min(Hard, 2.0)), bCut, float(FMath::Clamp(Swung.Z, -0.9, 0.9)));
	}
	// a blade that brings one down leaves some under them too
	if (bCut && PoolUnder < 0 && ((E.paired && E.last) || E.type == FightEvent::Type::Knockdown))
	{
		PoolUnder = Victim;
		PoolWide = 22.f;
	}
	// and a blade throws off what it took along
	FVector Tip;
	UMeshComponent* Blade = bCut ? Fighters[E.attacker]->NearestBlade(Wound, Tip) : nullptr;
	if (Blade)
	{
		Blood->Pour(Blade, NAME_None, Tip, FVector::DownVector, 20.0, 0.3, 0.16 + 0.05 * Hard, 40.0 * Hard);
	}
}

void USDFightFx::OpenUp(const FightEvent& E, USkeletalMeshComponent& Body, FName Bone, const FVector& From, const FVector& Way, const FVector& Swung, bool bCut, double ToUs)
{
	const double Facing = Fight->fighter(E.attacker).facing();
	const bool bHard = E.last || E.hitstop > 2;
	const double Hard = E.last ? 1.6 : bHard ? 1.0 : 0.5;
	const FVector In = Body.GetSocketTransform(Bone).InverseTransformPosition(From);
	// a blade that goes the way it points is put in, else it is drawn across
	FVector Tip;
	UMeshComponent* Blade = bCut ? Fighters[E.attacker]->NearestBlade(From, Tip) : nullptr;
	bool bStab = false;
	if (Blade)
	{
		FVector Hilt, End;
		FSDBlade::Ends(Blade, Hilt, End);
		const FTransform T = Blade->GetComponentTransform();
		bStab = FMath::Abs((T.TransformPosition(End) - T.TransformPosition(Hilt)).GetSafeNormal() | Swung) > 0.72;
	}
	// a fine spray the way it went, and streams that hold together: how many, how long, by how hard it was
	Blood->Splash(From, Way, 430.0 + 170.0 * Hard, bCut ? 0.34 : 0.5, FMath::RoundToInt32((bCut ? 34.0 : 22.0) * Hard), bStab ? FVector::ZeroVector : FVector(0.0, 0.0, 6.0), 0.62f);
	const int32 Streams = bCut ? (E.last ? 5 : bHard ? 3 : 1) : E.last ? 3 : bHard ? 1 : 0;
	for (int32 i = 0; i < Streams; ++i)
	{
		const FVector Off(FMath::FRandRange(-0.35, 0.35), FMath::FRandRange(-0.35, 0.35), FMath::FRandRange(-0.1, 0.55));
		Blood->Jet(&Body, Bone, In, FVector(Facing * (bStab ? -0.45 : 0.5), ToUs * 0.55, 0.45) + Off, FMath::FRandRange(130.0, 260.0) * (0.75 + 0.25 * Hard),
			FMath::FRandRange(0.5, 0.9) + 0.6 * Hard, i == 0 ? 0.0 : 2.4, FMath::FRandRange(0.3f, 0.5f));
	}
	// the wound itself: to the camera's side of the front, where it is seen
	const FVector Outward = FVector(-Facing * 0.75, ToUs, 0.0).GetSafeNormal();
	const double Hips = Body.GetBoneLocation(TEXT("pelvis")).Z;
	const FVector Inside = Body.GetBoneLocation(Bone);
	const bool bLies = FMath::Abs(Body.GetBoneLocation(TEXT("neck_01")).Z - Hips) < 25.0;
	FVector At = Inside + (bLies ? FVector(0.0, 0.0, 9.0) : Outward * 9.0);
	At.Z = bLies ? At.Z : FMath::Max(FMath::Lerp(At.Z, From.Z, 0.6), Hips + 14.0);
	if (Bone == TEXT("head") || (!bCut && !bHard))   // (a face is not opened; a head comes off or bursts: FSDKillFilm)
	{
		return;
	}
	ASDBlood::FGash Shape;
	if (!bCut)
	{
		Shape.Kind = ASDBlood::FGash::Burst;
		Shape.Long = E.last ? 8.5f : 5.f;
		Shape.Deep = E.last ? 5.5f : 2.2f;
		Shape.Runs = E.last ? 46.f : 24.f;
	}
	else if (bStab)
	{
		// (each beside the last ones)
		At += FVector(FMath::FRandRange(-3.0, 3.0), FMath::FRandRange(-6.0, 6.0), FMath::FRandRange(-7.0, 7.0));
		Shape.Kind = ASDBlood::FGash::Stab;
		Shape.Long = E.last ? 4.6f : 3.2f;
		Shape.Wide = E.last ? 1.7f : 1.15f;
		Shape.Deep = 6.f;
		Shape.Turn = FMath::FRandRange(0.9f, 1.9f);
		Shape.Runs = 44.f;
	}
	else
	{
		Shape.Long = E.last ? 17.f : bHard ? 13.f : 9.f;
		Shape.Wide = E.last ? 3.2f : bHard ? 2.3f : 1.5f;
		Shape.Deep = E.last ? 6.f : 4.f;
		Shape.Turn = float(FMath::Atan2(-Swung.Z, FMath::Max(0.25, FMath::Abs(Swung.X) + FMath::Abs(Swung.Y)))) * float(Facing * ToUs) + FMath::FRandRange(-0.15f, 0.15f);
		Shape.Runs = 48.f;
	}
	Blood->Gash(&Body, Bone, At, bLies ? FVector(0.0, ToUs * 0.35, 1.0) : Outward, Shape, bStab ? 4.0 : 6.0);
	PoolUnder = 1 - E.attacker;
	PoolWide = E.last ? 58.f : FMath::Max(PoolWide, 30.f);
	if (Blade)
	{
		Blood->Pour(Blade, NAME_None, Tip, FVector::DownVector, 20.0, 0.3, 0.5 + 0.6 * Hard, 40.0);
	}
}

FName USDFightFx::NearestBone(const USkeletalMeshComponent& Body, const FVector& To)
{
	// the main bones only: an IK, cloth or prop bone can be anywhere
	static const FName kBodyBones[] = {TEXT("head"), TEXT("neck_01"), TEXT("spine_03"), TEXT("spine_02"), TEXT("spine_01"),
		TEXT("pelvis"), TEXT("upperarm_l"), TEXT("upperarm_r"), TEXT("thigh_l"), TEXT("thigh_r"), TEXT("calf_l"), TEXT("calf_r")};
	FName Bone(TEXT("pelvis"));
	double Best = TNumericLimits<double>::Max();
	for (const FName& Name : kBodyBones)
	{
		const double Away = Body.GetBoneIndex(Name) != INDEX_NONE ? FVector::DistSquared(Body.GetBoneLocation(Name), To) : Best;
		if (Away < Best)
		{
			Best = Away;
			Bone = Name;
		}
	}
	return Bone;
}

int32 USDFightFx::WhatStruck(int32 Attacker, const FVector& At, FVector& Way) const
{
	int32 Struck = INDEX_NONE;
	double Best = 0.0;
	for (int32 i = 0; i < Strikes[Attacker].Num(); ++i)
	{
		const FStrike& Limb = Strikes[Attacker][i];
		const double Counts = Limb.V.Size() / (40.0 + FVector::Dist(Limb.P, At));
		if (Counts > Best)
		{
			Best = Counts;
			Struck = i;
			Way = Limb.V;
		}
	}
	return Struck;
}

void USDFightFx::WatchStrikes(float DeltaSeconds)
{
	TArray<FVector> Now;
	for (int32 i = 0; i < FMath::Min(2, Fighters.Num()); ++i)
	{
		Fighters[i]->StrikingPoints(Now);
		TArray<FStrike>& Before = Strikes[i];
		if (Before.Num() != Now.Num())
		{
			Before.Reset();
			for (const FVector& P : Now)
			{
				Before.Add({P, FVector::ZeroVector});
			}
			continue;
		}
		for (int32 k = 0; k < Now.Num(); ++k)
		{
			// (the way over the last few pictures; kept while the fight stands still on a blow)
			const FVector V = (Now[k] - Before[k].P) / FMath::Max(1e-3f, DeltaSeconds);
			if (V.SizeSquared() > 1.0)
			{
				Before[k].V = V.SizeSquared() > FMath::Square(6000.0) ? Before[k].V : FMath::Lerp(Before[k].V, V, 0.6);
			}
			Before[k].P = Now[k];
		}
	}
}

void USDFightFx::FlashFrames(const FVector& At)
{
	if (UNiagaraSystem* Frames = Camera && Camera->IsFilmDark() ? nullptr : Effect(kImpactFrames))
	{
		if (UNiagaraComponent* Fx = UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Frames, At))
		{
			Fx->GetOwner()->Tags.AddUnique(USDFateStage::KeepTag);
		}
	}
}

void USDFightFx::Advance(float DeltaSeconds)
{
	WatchStrikes(DeltaSeconds);
	if (Blood)
	{
		// slow motion slows it too, but never so much that it hangs in the air
		const double Pace = !Camera ? 1.0 : Camera->IsFatalityPlaying() ? FMath::Clamp(Camera->TimeScale() * 1.6, kBloodSlowest, 1.0)
			: Camera->IsSlowZoom() ? FMath::Clamp(Camera->TimeScale() * 1.3, kBloodSlowest, 1.0) : 1.0;
		Blood->Advance(DeltaSeconds * Pace);
		constexpr double kLies = 48.0;   // cm: its hips lower than this
		if (Fighters.IsValidIndex(PoolUnder))
		{
			const FVector Hips = Fighters[PoolUnder]->Mesh->GetBoneLocation(TEXT("pelvis"));
			if (Hips.Z < kLies)
			{
				Blood->Pool(FMath::Lerp(Hips, Fighters[PoolUnder]->Mesh->GetBoneLocation(TEXT("neck_01")), 0.6), PoolWide);
				PoolUnder = -1;
			}
		}
	}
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
