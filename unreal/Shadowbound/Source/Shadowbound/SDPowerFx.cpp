#include "SDPowerFx.h"

#include "Components/PointLightComponent.h"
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
#include "SDMist.h"
#include "SDPreload.h"
#include "SDShockwave.h"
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
	const TCHAR* const kCharge = TEXT(SD_KWANG "Ultimate/FX/P_Kwang_Ult_ArmCharge.P_Kwang_Ult_ArmCharge");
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

	const TCHAR* const kAll[] = {kFist, kBolt, kShock, kArrive, kCharge};

	// what each rival's rule looks and sounds like
	enum class ERule { Shield, Thunder, Quake, Blood, Poison, Heat };
	struct FRuleLook { const char* Rival; ERule Rule; const TCHAR* Comes; const TCHAR* Breaks; };   // (its sounds: it comes on, it is broken)
	const FRuleLook kRules[] = {{"knight", ERule::Shield, TEXT("boost"), TEXT("crack")}, {"oni", ERule::Thunder, TEXT("spark"), nullptr},
		{"murdock", ERule::Quake, TEXT("rumble"), nullptr}, {"cyborg", ERule::Blood, TEXT("leech"), TEXT("crack")},
		{"monk", ERule::Poison, TEXT("gas"), nullptr}, {"twinblast", ERule::Heat, TEXT("flare"), TEXT("steam")}};
	const FRuleLook& LookOf(const std::string& Rival)
	{
		for (const FRuleLook& L : kRules)
		{
			if (Rival == L.Rival) return L;
		}
		return kRules[0];
	}

	constexpr double kEdge = 45.0;     // cm: half a puff, so the poison is seen as far as it stings
	constexpr float kLampAt = 6.f;    // candela, when he is hottest
	const FLinearColor kHot(1.f, 0.08f, 0.012f), kSick(0.2f, 1.f, 0.1f);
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
	ASDMist::WantAll(Preload);
}

void USDPowerFx::Rehearse(const FVector& At)
{
	EndRehearsal();
	for (const TCHAR* Path : kAll)
	{
		Rehearsed.Add(Burst(Path, At, FRotator::ZeroRotator, 1.f));
	}
	Mist = ASDMist::Of(GetWorld());
	for (int32 k = 0; Mist.IsValid() && k < int32(ESDMist::Count); ++k)
	{
		ASDMist::FPuff P;
		P.At = At;
		P.Life = 60.f;
		Mist->Puff(ESDMist(k), P);
	}
	if (Mist.IsValid()) Mist->Advance(0.02f, true);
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
	if (Mist.IsValid()) Mist->Clear();
}

void USDPowerFx::Watch(const sd::fight::Fight& InFight)
{
	Super::Watch(InFight);
	for (int32 i = 0; i < 2; ++i)
	{
		Crackle(i, false);
		for (const TWeakObjectPtr<UParticleSystemComponent>& Fx : {Sides[i].Shocked, Sides[i].Sword[0], Sides[i].Sword[1]})
		{
			if (Fx.IsValid())
			{
				Fx->DestroyComponent();
			}
		}
		if (Sides[i].Lamp.IsValid()) Sides[i].Lamp->DestroyComponent();
		Sides[i] = FSide();
	}
	if (Mist.IsValid()) Mist->Clear();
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

void USDPowerFx::Hold(TWeakObjectPtr<UParticleSystemComponent>& Fx, const TCHAR* Path, int32 Who, FName Bone, float Scale, const FVector& Off, bool bOn)
{
	if (bOn && !Fx.IsValid())
	{
		Fx = Attach(Path, Who, Bone, Scale, Off);
	}
	else if (!bOn && Fx.IsValid())
	{
		Fx->DestroyComponent();
		Fx = nullptr;
	}
}

int32 USDPowerFx::Due(float& Left, float PerSecond, float Seconds)
{
	Left += PerSecond * Seconds;
	const int32 Now = FMath::FloorToInt(Left);
	Left -= Now;
	return Now;
}

FVector USDPowerFx::OnBody(int32 Who, bool bArmsOnly) const
{
	static const TPair<const TCHAR*, const TCHAR*> Limbs[] = {{TEXT("upperarm_l"), TEXT("lowerarm_l")}, {TEXT("lowerarm_l"), TEXT("hand_l")}, {TEXT("upperarm_r"), TEXT("lowerarm_r")},
		{TEXT("lowerarm_r"), TEXT("hand_r")}, {TEXT("spine_01"), TEXT("neck_01")}, {TEXT("spine_02"), TEXT("head")}, {TEXT("thigh_l"), TEXT("calf_l")}, {TEXT("thigh_r"), TEXT("calf_r")}};
	const TPair<const TCHAR*, const TCHAR*>& Limb = Limbs[FMath::RandHelper(bArmsOnly ? 4 : UE_ARRAY_COUNT(Limbs))];
	const USkeletalMeshComponent* Body = Fighters[Who]->Shown();
	return FMath::Lerp(Body->GetBoneLocation(Limb.Key), Body->GetBoneLocation(Limb.Value), FMath::FRand()) + FMath::VRand() * 9.0;
}

void USDPowerFx::Dust(double X, double Way, float Hard, int32 Count)
{
	for (int32 i = 0; Mist.IsValid() && i < Count; ++i)
	{
		ASDMist::FPuff P;
		P.At = FVector(X + FMath::FRandRange(-12.0, 12.0), FMath::FRandRange(-45.0, 45.0), FMath::FRandRange(3.0, 14.0));
		P.Speed = FVector(Way * FMath::FRandRange(0.5, 1.2) + FMath::FRandRange(-40.0, 40.0), FMath::FRandRange(-30.0, 30.0), Hard * FMath::FRandRange(90.0, 330.0));
		P.Life = FMath::FRandRange(0.4f, 1.f);
		P.Size = FMath::FRandRange(9.f, 20.f);
		P.Grown = P.Size + Hard * FMath::FRandRange(25.f, 62.f);
		P.Thick = 0.6f;
		P.Slows = 2.6f;
		P.Falls = 260.f;
		Mist->Puff(ESDMist::Dust, P);
	}
}

void USDPowerFx::Steam(int32 Who, float PerSecond, float Seconds)
{
	for (int32 n = Due(Sides[Who].DueSteam, PerSecond, Seconds); Mist.IsValid() && n > 0; --n)
	{
		ASDMist::FPuff P;
		P.At = OnBody(Who);
		P.Speed = FVector(FMath::FRandRange(-35.0, 35.0), FMath::FRandRange(-15.0, 15.0), FMath::FRandRange(90.0, 190.0));
		P.Life = FMath::FRandRange(0.7f, 1.3f);
		P.Size = FMath::FRandRange(12.f, 22.f);
		P.Grown = P.Size + FMath::FRandRange(35.f, 65.f);
		P.Thick = 0.5f;
		P.Slows = 0.9f;
		Mist->Puff(ESDMist::Steam, P);
	}
}

void USDPowerFx::Glow(int32 Who, float Strength, const FLinearColor& Colour)
{
	TWeakObjectPtr<UPointLightComponent>& Lamp = Sides[Who].Lamp;
	if (!Lamp.IsValid())
	{
		if (Strength <= 0.f) return;
		UPointLightComponent* New = NewObject<UPointLightComponent>(Fighters[Who]);
		New->SetupAttachment(Fighters[Who]->Mesh, kChest);
		New->SetIntensityUnits(ELightUnits::Candelas);
		New->SetAttenuationRadius(210.f);
		New->SetSourceRadius(20.f);
		New->SetCastShadows(false);
		New->SetUsingAbsoluteRotation(true);
		New->RegisterComponent();
		Lamp = New;
	}
	// (before him, towards the camera: it lights him, not only the wall behind)
	Lamp->SetWorldLocation(Fighters[Who]->Shown()->GetBoneLocation(kChest) + FVector(0.0, 65.0, 10.0));
	Lamp->SetLightColor(Colour);
	Lamp->SetIntensity(kLampAt * Strength * (0.85f + 0.15f * FMath::Sin(float(GetWorld()->GetTimeSeconds()) * 17.f)));
}

void USDPowerFx::ShowHeat(int32 Who, float Hot, float Seconds, bool bArmsOnly)
{
	for (int32 n = Hot > 0.f ? Due(Sides[Who].DueEmbers, 12.f + 75.f * Hot, Seconds) : 0; Mist.IsValid() && n > 0; --n)
	{
		ASDMist::FPuff P;
		P.At = OnBody(Who, bArmsOnly);
		P.Speed = FVector(FMath::FRandRange(-60.0, 60.0), FMath::FRandRange(-30.0, 30.0), FMath::FRandRange(70.0, 240.0));
		P.Life = FMath::FRandRange(0.35f, 0.9f);
		P.Size = FMath::FRandRange(1.8f, 4.5f);
		P.Grown = P.Size * 0.5f;
		P.Thick = FMath::FRandRange(3.f, 9.f) * (0.5f + 0.5f * Hot);
		P.Slows = 1.2f;
		Mist->Puff(ESDMist::Ember, P);
	}
	Glow(Who, Hot, kHot);
}

void USDPowerFx::ShowQuake(int32 Who, const Trial& Rule, float Seconds)
{
	FSide& Side = Sides[Who];
	const double X = Fight->fighter(Who).x();
	const double Side1 = Fight->fighter(Who).facing();
	// he gathers himself: the dust jumps round his feet, more and more
	for (int32 n = Rule.strength() > 0.0 ? Due(Side.DueFloor, 14.f + 60.f * float(Rule.strength()), Seconds) : 0; n > 0; --n)
	{
		Dust(X + FMath::FRandRange(-70.0, 70.0), 0.0, 0.25f + 0.35f * float(Rule.strength()), 1);
	}
	if (Rule.bursts() != Side.Bursts)
	{
		Side.Bursts = Rule.bursts();
		Side.Wave = 0.0;
		Dust(X + Side1 * 50.0, 0.0, 1.3f, 26);
		ASDShockwave::Spawn(GetWorld(), FVector(X + Side1 * 50.0, 0.0, 10.0), 190.f, 0.16f, 0.35f);
		USDSounds::Play(this, TEXT("quake"));
		Shaken = 9.f;
	}
	// and the ground goes up, further and further away, on both sides of him
	for (; Side.Wave < Rule.reach(); Side.Wave += 26.0)
	{
		for (const double Way : {-1.0, 1.0})
		{
			Dust(X + Way * (50.0 + Side.Wave), Way * 170.0, 0.95f, Way == Side1 ? 7 : 3);
		}
	}
}

void USDPowerFx::ShowPoison(int32 Who, const Trial& Rule, float Seconds)
{
	FSide& Side = Sides[Who];
	const float Thick = float(Rule.strength());
	if (Thick <= 0.f || !Mist.IsValid())
	{
		return;
	}
	const FVector Middle(Fight->fighter(Who).x(), 0.0, 0.0);
	const double Far = FMath::Max(40.0, Rule.reach() * Thick - kEdge);
	for (int32 n = Due(Side.DueMist, 58.f, Seconds); n > 0; --n)
	{
		// (a third of them at its edge, on the floor: how far it reaches is what has to be seen)
		const bool bEdge = FMath::FRand() < 0.34f;
		const double Way = FMath::RandBool() ? 1.0 : -1.0;
		ASDMist::FPuff P;
		P.At = Middle + FVector(Way * Far * (bEdge ? FMath::FRandRange(0.88, 1.0) : FMath::FRand()), FMath::FRandRange(-60.0, 45.0), bEdge ? FMath::FRandRange(5.0, 70.0) : FMath::FRandRange(10.0, 165.0));
		P.Speed = FVector(FMath::FRandRange(-22.0, 22.0), FMath::FRandRange(-10.0, 10.0), FMath::FRandRange(4.0, 34.0));
		P.Life = FMath::FRandRange(0.9f, 1.6f);
		P.Size = FMath::FRandRange(40.f, 70.f);
		P.Grown = P.Size + FMath::FRandRange(30.f, 60.f);
		P.Thick = 0.6f;
		P.Slows = 0.5f;
		Mist->Puff(ESDMist::Poison, P);
	}
}

void USDPowerFx::ShowTrial(float Seconds, bool bShown)
{
	for (int32 i = 0; i < 2; ++i)
	{
		FSide& Side = Sides[i];
		const Trial* Rule = Fight->trial(i);
		const Fighter& F = Fight->fighter(i);
		const bool bShocked = F.health() > 0 && FCStringAnsi::Strcmp(F.stateName(), "shocked") == 0;
		if (bShocked && !Side.bWasShocked)
		{
			Attach(kBolt, i, kChest, 0.5f);
			USDSounds::Play(this, TEXT("thunder"), 1.2f);
		}
		Side.bWasShocked = bShocked;
		if (bShocked)
		{
			Side.Shock = FMath::Max(Side.Shock, 0.1f);
			if (!Side.Shocked.IsValid() && bShown)
			{
				Side.Shocked = Attach(kShock, i, kChest, 1.4f);
			}
		}
		if (!Rule)
		{
			continue;
		}
		const bool bAlive = F.health() > 0 && Fight->fighter(1 - i).health() > 0;
		const bool bOn = Rule->mood() == Trial::Mood::Danger && bAlive;
		const bool bOpen = Rule->mood() == Trial::Mood::Open && bAlive;
		const FRuleLook& Look = LookOf(F.data().id);
		Fighters[i]->KeepWard(Look.Rule == ERule::Shield && bOn && bShown, Rule->mood() == Trial::Mood::Open);
		for (int32 k = 0; k < 2; ++k)
		{
			Hold(Side.Sword[k], k ? kFist : kCharge, i, TEXT("hand_r"), k ? 1.3f : 0.55f, FVector::ZeroVector, Look.Rule == ERule::Thunder && bOn && bShown);
		}
		if (bShown && bAlive)
		{
			switch (Look.Rule)
			{
			case ERule::Quake: ShowQuake(i, *Rule, Seconds); break;
			case ERule::Poison: ShowPoison(i, *Rule, Seconds); break;
			case ERule::Heat:
				ShowHeat(i, bOn ? float(Rule->strength()) : 0.f, Seconds, false);
				if (bOpen) Steam(i, 38.f, Seconds);
				break;
			case ERule::Blood:
				if (ASDBlood* Blood = bOn ? ASDBlood::In(GetWorld()) : nullptr)
				{
					// (out of the other one's breast and arms, over to her)
					for (int32 n = Due(Side.DueBlood, Rule->harder() ? 30.f : 18.f, Seconds); n > 0; --n)
					{
						Blood->Draw(OnBody(1 - i), Fighters[i]->Shown(), kChest, 1);
					}
				}
				break;
			default: break;
			}
			// (what goes on for long is heard again and again)
			Side.Again = bOn ? Side.Again - Seconds : 0.f;
			if (bOn && Side.Again <= 0.f && (Look.Rule == ERule::Blood || Look.Rule == ERule::Poison || Look.Rule == ERule::Heat))
			{
				Side.Again = Look.Rule == ERule::Poison ? 1.2f : 0.8f;
				USDSounds::Play(this, Look.Comes, Side.bWasUp ? 0.7f : 1.4f);
			}
		}
		else
		{
			Glow(i, 0.f, kHot);
		}
		if (bOn != Side.bWasUp)
		{
			Side.bWasUp = bOn;
			if (bOpen && Look.Breaks)
			{
				ASDShockwave::Spawn(GetWorld(), Fighters[i]->Shown()->GetComponentLocation() + FVector(0.0, 0.0, 110.0), 150.f, Look.Rule == ERule::Shield ? 0.5f : 0.14f, 0.4f);
				USDSounds::Play(this, Look.Breaks, 1.4f);
			}
			else if (bOn && (Look.Rule == ERule::Shield || Look.Rule == ERule::Thunder || Look.Rule == ERule::Quake))
			{
				USDSounds::Play(this, Look.Comes, 1.4f);
			}
		}
	}
}

void USDPowerFx::Ignite(int32 Who, int32 N)
{
	if (const Trial* Rule = Fight && Fighters.IsValidIndex(Who) ? Fight->trial(Who) : nullptr)
	{
		const FRuleLook& Look = LookOf(Fight->fighter(Who).data().id);
		Sides[Who].Lit = 1.0e6f;   // (till the fight opens)
		USDSounds::Play(this, Look.Rule == ERule::Thunder ? TEXT("thunder") : Look.Comes);
		return;
	}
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
	if (!E.stopped.empty())
	{
		Fighters[Taker]->StrikeWard();   // (a rule's shield; the player's own ward shows as a block does)
	}
	for (const PowerUse& Use : E.powers)
	{
		if (Use.id == "thunder" || Use.id == "paralyse")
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
		else if (Use.id == "quake")
		{
			// (the wave has come to where the taker stands. The player's own begins under the one who came down)
			const double X = Fight->fighter(Taker).x(), From = Fight->fighter(E.attacker).x();
			Dust(X, 0.0, 1.2f, 12);
			if (!Fight->trial(E.attacker))
			{
				for (double At01 = 0.0; At01 < 1.0; At01 += 0.12) Dust(FMath::Lerp(From, X, At01), (X > From ? 170.0 : -170.0), 0.9f, 7);
				ASDShockwave::Spawn(GetWorld(), FVector(From, 0.0, 10.0), 190.f, 0.16f, 0.35f);
				Shaken = 7.f;
			}
		}
		else if (Use.id == "leech" || Use.id == "blood")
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

void USDPowerFx::Advance(float DeltaSeconds, bool bShown, double Speed)
{
	const float Seconds = float(DeltaSeconds * Speed);
	if (Fight && Fighters.Num() == 2)
	{
		if (!Mist.IsValid() && (Fight->trial(0) || Fight->trial(1) || !Fight->fighter(0).powers().empty() || !Fight->fighter(1).powers().empty()))
		{
			Mist = ASDMist::Of(GetWorld());
		}
		ShowTrial(Seconds, bShown);
	}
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
		// what was won: how hot he is by now, and the poison in whoever he struck
		const Fighter& F = Fight->fighter(i);
		if (const Power* Heat = PowerOf(i, "heat"))
		{
			ShowHeat(i, bShown && F.health() > 0 ? float(Heat->ready()) : 0.f, Seconds, true);
		}
		const bool bSick = F.poisoned() > 0 && F.health() > 0 && bShown;
		if (bSick || Side.bSick)
		{
			Side.bSick = bSick;
			Glow(i, bSick ? 0.14f : 0.f, kSick);
		}
		for (int32 n = bSick ? Due(Side.DueVenom, 42.f, Seconds) : 0; Mist.IsValid() && n > 0; --n)
		{
			// (before him as well: it has to be seen on him)
			ASDMist::FPuff P;
			P.At = OnBody(i) + FVector(0.0, FMath::FRandRange(0.0, 22.0), 0.0);
			P.Speed = FVector(FMath::FRandRange(-20.0, 20.0), 12.0, FMath::FRandRange(25.0, 75.0));
			P.Life = FMath::FRandRange(0.6f, 1.2f);
			P.Size = FMath::FRandRange(18.f, 30.f);
			P.Grown = P.Size + 34.f;
			P.Thick = 0.85f;
			Mist->Puff(ESDMist::Poison, P);
		}
		// thunder: the next blow brings it
		const Power* Thunder = PowerOf(i, "paralyse") ? PowerOf(i, "paralyse") : PowerOf(i, "thunder");
		Crackle(i, Thunder && bShown && !Fight->fighter(i).hidden() && (Side.Lit > 0.f || Thunder->ready() >= 1.0));
	}
	if (Mist.IsValid())
	{
		Mist->Advance(Seconds, bShown);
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
