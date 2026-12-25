#include "SDPowerFx.h"

#include "Components/SkeletalMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "SDAfterimage.h"
#include "SDBlood.h"
#include "SDFighterActor.h"
#include "SDPreload.h"
#include "SDSounds.h"
#include "UObject/StrongObjectPtr.h"

using namespace sd::fight;

namespace
{
#define SD_KWANG "/Game/ParagonKwang/FX/Particles/Abilities/"
	const TCHAR* const kFist = TEXT("/Game/ParagonKwang/FX/Particles/FX/P_Kwang_FrontEnd_ArmCharge.P_Kwang_FrontEnd_ArmCharge");   // sparks along an arm
	const TCHAR* const kBolt = TEXT(SD_KWANG "LightStrike/FX/P_LightStrikeImpact.P_LightStrikeImpact");                          // the bolt goes in
	const TCHAR* const kShock = TEXT(SD_KWANG "LightStrike/FX/P_KwangBuff.P_KwangBuff");                                         // what is left of it in a body
	const TCHAR* const kArrive = TEXT("/Game/ParagonWraith/FX/Particles/Abilities/TeleportTarget/FX/P_Wraith_Teleport_Cast.P_Wraith_Teleport_Cast");
	const FLinearColor kGoes(0.16f, 0.75f, 0.85f);   // the body that a blink leaves behind
	constexpr float kLitFor = 3.f;     // seconds a power shows on the body before the fight
	constexpr float kShockFor = 0.7f;  // ... the bolt goes on in the body it hit
	const FName kChest(TEXT("spine_03"));

	// a pack's effect, kept once read (null, looked for once only: its pack isn't in the project)
	UParticleSystem* Effect(const FString& Path)
	{
		static TMap<FString, TStrongObjectPtr<UParticleSystem>> Read;
		if (const TStrongObjectPtr<UParticleSystem>* Known = Read.Find(Path))
		{
			return Known->Get();
		}
		UParticleSystem* System = LoadObject<UParticleSystem>(nullptr, *Path);
		Read.Add(Path, TStrongObjectPtr<UParticleSystem>(System));
		return System;
	}

	const TCHAR* const kAll[] = {kFist, kBolt, kShock, kArrive};
}

const Power* USDPowerFx::PowerOf(int32 Who, const char* Id) const
{
	if (Fight)
	{
		for (const std::unique_ptr<Power>& P : Fight->fighter(Who).powers())
		{
			if (std::string(P->id()) == Id) return P.get();
		}
	}
	return nullptr;
}

void USDPowerFx::WantAll(FSDPreload& Preload)
{
	for (const TCHAR* Path : kAll)
	{
		Preload.Want(Path);
	}
}

void USDPowerFx::Rehearse(const FVector& At)
{
	EndRehearsal();
	for (const TCHAR* Path : kAll)
	{
		Rehearsed.Add(Burst(Path, At, FRotator::ZeroRotator, 1.f));
	}
}

void USDPowerFx::EndRehearsal()
{
	for (const TWeakObjectPtr<UParticleSystemComponent>& Fx : Rehearsed)
	{
		if (Fx.IsValid())
		{
			Fx->DestroyComponent();
		}
	}
	Rehearsed.Reset();
}

void USDPowerFx::Watch(const sd::fight::Fight& InFight)
{
	Super::Watch(InFight);
	for (int32 i = 0; i < 2; ++i)
	{
		Crackle(i, false);
		if (Sides[i].Shocked.IsValid())
		{
			Sides[i].Shocked->DestroyComponent();
		}
		Sides[i] = FSide();
	}
}

UParticleSystemComponent* USDPowerFx::Attach(const TCHAR* Path, int32 Who, FName Bone, float Scale, const FVector& Off)
{
	UParticleSystem* System = Effect(Path);
	USkeletalMeshComponent* Body = Fighters.IsValidIndex(Who) ? Fighters[Who]->Mesh.Get() : nullptr;
	return System && Body ? UGameplayStatics::SpawnEmitterAttached(System, Body, Bone, Off, FRotator::ZeroRotator, FVector(Scale), EAttachLocation::KeepRelativeOffset, true) : nullptr;
}

UParticleSystemComponent* USDPowerFx::Burst(const TCHAR* Path, const FVector& At, const FRotator& Way, float Scale)
{
	UParticleSystem* System = Effect(Path);
	return System ? UGameplayStatics::SpawnEmitterAtLocation(GetWorld(), System, At, Way, FVector(Scale), true) : nullptr;
}

void USDPowerFx::Crackle(int32 Who, bool bOn)
{
	TArray<TWeakObjectPtr<UParticleSystemComponent>>& Fists = Sides[Who].Fists;
	if (bOn == !Fists.IsEmpty())
	{
		return;
	}
	if (bOn)
	{
		for (const TCHAR* Bone : {TEXT("hand_l"), TEXT("hand_r")})
		{
			Fists.Add(Attach(kFist, Who, Bone, 1.f));
		}
		return;
	}
	for (const TWeakObjectPtr<UParticleSystemComponent>& Fx : Fists)
	{
		if (Fx.IsValid())
		{
			Fx->DestroyComponent();
		}
	}
	Fists.Reset();
}

void USDPowerFx::Ignite(int32 Who, int32 N)
{
	if (!Fight || !Fighters.IsValidIndex(Who) || !Fight->fighter(Who).powers().size() || N >= int32(Fight->fighter(Who).powers().size()))
	{
		return;
	}
	const std::string Id = Fight->fighter(Who).powers()[N]->id();
	USkeletalMeshComponent* Body = Fighters[Who]->Shown();
	const FVector Feet = Body->GetComponentLocation();
	if (Id == "thunder")
	{
		Sides[Who].Lit = kLitFor;
		Attach(kBolt, Who, kChest, 0.9f);
		USDSounds::Play(this, TEXT("thunder"), 0.8f);
		USDSounds::Play(this, TEXT("spark"));
	}
	else if (Id == "leech")
	{
		if (ASDBlood* Blood = ASDBlood::In(GetWorld()))   // from below, on all sides of it, up into its breast
		{
			for (int32 i = 0; i < 26; ++i)
			{
				const FVector Round = FRotator(0.0, FMath::FRandRange(0.0, 360.0), 0.0).Vector() * FMath::FRandRange(45.0, 95.0);
				Blood->Draw(FVector(Feet.X, Feet.Y, FMath::FRandRange(20.0, 130.0)) + Round, Body, kChest, 1);
			}
		}
		USDSounds::Play(this, TEXT("leech"), 1.6f);
	}
	else if (Id == "blink")
	{
		for (const double Way : {-110.0, 110.0})
		{
			ASDAfterimage::Spawn(GetWorld(), Body, Body->GetRightVector() * Way, kGoes);
		}
		Burst(kArrive, FVector(Feet.X, Feet.Y, 100.0), Body->GetComponentRotation(), 1.f);
		USDSounds::Play(this, TEXT("blink"), 1.2f);
	}
}

void USDPowerFx::onFightEvent(const FightEvent& E)
{
	const int32 Taker = 1 - E.attacker;
	if (!Fight || !Fighters.IsValidIndex(E.attacker) || !Fighters.IsValidIndex(Taker))
	{
		return;
	}
	const FVector At(E.x, 0.0, E.z);
	for (const PowerUse& Use : E.powers)
	{
		if (Use.id == "thunder")
		{
			// (it goes with the body it went into)
			if (UParticleSystem* Bolt = Effect(kBolt))
			{
				UGameplayStatics::SpawnEmitterAttached(Bolt, Fighters[Taker]->Mesh, kChest, At, FRotator::ZeroRotator, FVector(0.9), EAttachLocation::KeepWorldPosition, true);
			}
			Sides[Taker].Shock = kShockFor;
			if (!Sides[Taker].Shocked.IsValid())
			{
				Sides[Taker].Shocked = Attach(kShock, Taker, kChest, 1.4f);
			}
		}
		else if (Use.id == "leech")
		{
			if (ASDBlood* Blood = ASDBlood::In(GetWorld()))
			{
				Blood->Draw(At, Fighters[E.attacker]->Shown(), kChest, FMath::Clamp(5 + Use.amount / 6, 5, 14));
			}
		}
	}
}

bool USDPowerFx::NoteHidden(const Fighter& F, int32 Who)
{
	if (!Fighters.IsValidIndex(Who) || FCStringAnsi::Strcmp(F.stateName(), "blink") != 0)
	{
		return false;
	}
	if (F.hidden() != Sides[Who].bGone)
	{
		Sides[Who].bGone = F.hidden();
		if (F.hidden())   // (its body is still drawn where it was)
		{
			ASDAfterimage::Spawn(GetWorld(), Fighters[Who]->Shown(), FVector(F.facing() * 70.0, 0.0, 0.0), kGoes);
		}
		else
		{
			Sides[Who].bArrives = true;   // (shown once its body stands there)
		}
	}
	return true;
}

void USDPowerFx::Advance(float DeltaSeconds, bool bShown)
{
	for (int32 i = 0; Fight && i < 2 && Fighters.Num() == 2; ++i)
	{
		FSide& Side = Sides[i];
		if (Side.bArrives)
		{
			Side.bArrives = false;
			USkeletalMeshComponent* Body = Fighters[i]->Shown();
			ASDAfterimage::Spawn(GetWorld(), Body, FVector(Fight->fighter(i).facing() * -55.0, 0.0, 0.0), kGoes);
			Burst(kArrive, Body->GetComponentLocation() + FVector(0.0, 0.0, 100.0), FRotator(0.0, Fight->fighter(i).facing() > 0 ? 0.0 : 180.0, 0.0), 1.f);
		}
		Side.Lit -= DeltaSeconds;
		Side.Shock -= DeltaSeconds;
		if (Side.Shocked.IsValid() && (Side.Shock <= 0.f || !bShown))
		{
			Side.Shocked->DestroyComponent();
		}
		// thunder: the next blow brings it
		const Power* Thunder = PowerOf(i, "thunder");
		Crackle(i, Thunder && bShown && !Fight->fighter(i).hidden() && (Side.Lit > 0.f || Thunder->ready() >= 1.0));
	}
#if !UE_BUILD_SHIPPING
	Try(DeltaSeconds);
#endif
}

void USDPowerFx::Try(float DeltaSeconds)
{
	if (!bTriesRead)
	{
		bTriesRead = true;
		FString File;
		if (FParse::Value(FCommandLine::Get(), TEXT("sdfxtry="), File))
		{
			FFileHelper::LoadFileToStringArray(Tries, *File);
		}
	}
	// a line: the effect's path, the bone (or "at" for where the other one stands), its scale
	if (Tries.IsValidIndex(TryAt) && Fight && Fight->frame() >= 30 + TryAt * 60)
	{
		TArray<FString> Part;
		Tries[TryAt].ParseIntoArray(Part, TEXT(" "));
		if (Part.Num() >= 3)
		{
			const float Scale = FCString::Atof(*Part[2]);
			UParticleSystemComponent* Fx = Part[1] == TEXT("at")
				? Burst(*Part[0], FVector(Fight->fighter(1).x(), 0.0, Part.Num() > 3 ? FCString::Atof(*Part[3]) : 110.0), FRotator::ZeroRotator, Scale)
				: Attach(*Part[0], 0, *Part[1], Scale);
			UE_LOG(LogTemp, Log, TEXT("[SD] fx %d at frame %d: %s %s"), TryAt, Fight->frame(), *Part[0], Fx ? TEXT("on") : TEXT("MISSING"));
			for (const TWeakObjectPtr<UParticleSystemComponent>& Old : Rehearsed)
			{
				if (Old.IsValid())
				{
					Old->DestroyComponent();
				}
			}
			Rehearsed = {Fx};
		}
		++TryAt;
	}
}
