#include "SDFightSounds.h"

#include "Components/SkeletalMeshComponent.h"
#include "SDFightCamera.h"
#include "SDFightFx.h"
#include "SDFighterActor.h"
#include "SDSounds.h"
#include "SDStoryMode.h"

using sd::fight::Fighter;
using sd::fight::FightEvent;

namespace
{
	bool IsBlade(const std::string& Limb) { return Limb.rfind("blade", 0) == 0; }
}

void USDFightSounds::Begin(const TArray<TObjectPtr<ASDFighterActor>>& InFighters, const FString& Left, const FString& Right, USDFightFx* InEffects, USDFightCamera* InCamera)
{
	Super::Begin(InFighters);
	Bodies[0].Id = Left;
	Bodies[1].Id = Right;
	Effects = InEffects;
	Camera = InCamera;
}

void USDFightSounds::WantAll(FSDPreload& Preload) const
{
	if (const USDSounds* Sounds = USDSounds::Get(this))
	{
		Sounds->WantAll(Preload);
	}
}

void USDFightSounds::StartMusic(const FString& StageId)
{
	USDSounds* All = USDSounds::Get(this);
	if (bMusic || !All)
	{
		return;
	}
	bMusic = true;
	const USDStoryMode* Solo = USDStoryMode::Get(this);
	const FString Own = Solo && Solo->IsOn() ? Solo->Music() : FString();
	All->Music(Own.IsEmpty() ? TEXT("stage_") + StageId : Own);
}

void USDFightSounds::Watch(const sd::fight::Fight& InFight)
{
	Super::Watch(InFight);
	Quieten(1.f, 1.f);
	for (FBody& B : Bodies)
	{
		const FString Id = B.Id;
		B = FBody();
		B.Id = Id;
	}
}

void USDFightSounds::Quieten(float To, float Seconds) const
{
	if (USDSounds* All = USDSounds::Get(this))
	{
		All->Duck(To, Seconds);
	}
}

bool USDFightSounds::IsCut(const FightEvent& E) const
{
	const Fighter& A = Fight->fighter(E.attacker);
	const sd::fight::AttackData* Doing = E.paired ? nullptr : A.currentAttack();
	if (Doing)
	{
		const sd::fight::HitInfo* Live = A.liveHit();
		return IsBlade((Live ? *Live : Doing->hit).limb);
	}
	if (E.cut)
	{
		return true;
	}
	FVector Way;
	return Effects && Effects->IsBlade(Effects->WhatStruck(E.attacker, FVector(E.x, 0.0, E.z), Way));
}

void USDFightSounds::onFightEvent(const FightEvent& E)
{
	for (const sd::fight::PowerUse& Use : E.powers)   // (each power's sound has its name)
	{
		static const TMap<FString, const TCHAR*> Others = {{TEXT("paralyse"), TEXT("thunder")}, {TEXT("blood"), TEXT("leech")}, {TEXT("venom"), TEXT("gas")}, {TEXT("heat"), TEXT("flare")}};
		const FString Id = UTF8_TO_TCHAR(Use.id.c_str());
		const TCHAR* const* Other = Others.Find(Id);
		USDSounds::Play(this, Other ? *Other : *Id, Use.id == "heat" ? 0.5f + Use.amount / 80.f : 1.f);
	}
	switch (E.type)
	{
	case FightEvent::Type::Hit:
	case FightEvent::Type::Launch:
	case FightEvent::Type::Knockdown: Blow(E); break;
	case FightEvent::Type::Block:
		USDSounds::Play(this, IsCut(E) ? TEXT("block_blade") : TEXT("block"), E.heavy ? 1.25f : 1.f);
		if (E.perfect)
		{
			USDSounds::Play(this, TEXT("perfect"));
		}
		break;
	case FightEvent::Type::Throw:
		USDSounds::Play(this, TEXT("grab"));
		break;
	case FightEvent::Type::ThrowEscape: USDSounds::Play(this, TEXT("tech")); break;
	case FightEvent::Type::FinishHim:
		Quieten(0.25f, 0.3f);
		USDSounds::Play(this, TEXT("finish"));
		break;
	case FightEvent::Type::Fatality:
		Quieten(0.5f, 0.2f);
		USDSounds::Play(this, TEXT("rush"), 1.2f);
		break;
	case FightEvent::Type::KO:
		Quieten(0.5f, 0.2f);
		USDSounds::Play(this, TEXT("boom"));
		break;
	default: break;
	}
}

void USDFightSounds::Blow(const FightEvent& E)
{
	const bool bCut = IsCut(E);
	if (E.paired && Camera && Camera->IsFatalityPlaying())
	{
		Execute(E, bCut);
		return;
	}
	const bool bHeavy = E.heavy || E.closeup || E.paired || E.type != FightEvent::Type::Hit;
	USDSounds::Play(this, bCut ? (bHeavy ? TEXT("cut_heavy") : TEXT("cut_light")) : bHeavy ? TEXT("hit_heavy") : TEXT("hit_light"),
		E.closeup ? 1.15f : 1.f);
	if (E.paired && bCut)   // (a blade put into a body, and torn out of it at the end: flesh, not only steel)
	{
		USDSounds::Play(this, TEXT("gore"), E.last ? 1.6f : 1.1f, E.last ? 1.f : 1.15f);
	}
	if (E.closeup)
	{
		USDSounds::Play(this, TEXT("boom"), 0.45f);   // (the blow the camera goes in on)
	}
}

void USDFightSounds::LastBlow(bool bCut)
{
	// (the music goes down under it: nothing is as loud as this. First: a sound just heard is not played again)
	Quieten(0.12f, 0.05f);
	USDSounds::Play(this, TEXT("hit_heavy"), 2.7f, 0.8f);
	USDSounds::Play(this, bCut ? TEXT("crack") : TEXT("gore"), 2.3f, 0.85f);
	USDSounds::Play(this, TEXT("boom"), 2.5f);
	USDSounds::Play(this, bCut ? TEXT("cut_heavy") : TEXT("hit_heavy"));
	USDSounds::Play(this, bCut ? TEXT("gore") : TEXT("crack"));
}

void USDFightSounds::Execute(const FightEvent& E, bool bCut)
{
	if (E.last)
	{
		if (!Camera->HasFilmOwnBlow())   // (it is heard when it is seen: see Advance)
		{
			LastBlow(bCut);
		}
		return;
	}
	const bool bHard = E.hitstop > 2;
	USDSounds::Play(this, bCut ? (bHard ? TEXT("cut_heavy") : TEXT("cut_light")) : bHard ? TEXT("hit_heavy") : TEXT("hit_light"));
	if (bHard)
	{
		USDSounds::Play(this, bCut ? TEXT("gore") : TEXT("crack"));
	}
	else if (bCut)   // (one of many stabs, each in and out again: steel and flesh, no two the same)
	{
		USDSounds::Play(this, TEXT("stab"), FMath::FRandRange(0.85f, 1.15f));
	}
}

void USDFightSounds::Swing(FBody& B, const Fighter& F)
{
	const sd::fight::AttackData* Doing = F.currentAttack();
	const int32 Left = F.framesToBlow() >= 0 ? F.framesToBlow() : F.framesToNextBlow() > 0 ? F.framesToNextBlow() : -1;
	const bool bComing = Doing && Left >= 0 && Left <= kSwingEarly;
	if (bComing && !B.bSwung)
	{
		const sd::fight::HitInfo& Hit = Doing->hit;
		const bool bBlade = IsBlade(Hit.limb);
		const bool bHeavy = Doing->special || Hit.launch > 0.0 || Hit.reaction == "knockdown" || Hit.reaction == "heavy";
		USDSounds::Play(this, bBlade ? TEXT("swing_blade") : bHeavy ? TEXT("swing_heavy") : TEXT("swing_light"), bBlade && bHeavy ? 1.4f : 1.f,
			bBlade && bHeavy ? 0.85f : 1.f);
	}
	B.bSwung = bComing;
}

void USDFightSounds::NoteFrame()
{
	if (!Fight)
	{
		return;
	}
	for (int32 i = 0; i < 2; ++i)
	{
		const Fighter& F = Fight->fighter(i);
		FBody& B = Bodies[i];
		Swing(B, F);
		if (F.hidden() != B.bHidden)
		{
			B.bHidden = F.hidden();
			const bool bBlink = FCStringAnsi::Strcmp(F.stateName(), "blink") == 0;   // (one sound for going and coming back)
			if (!bBlink)
			{
				USDSounds::Play(this, TEXT("vanish"), 1.f, B.bHidden ? 1.f : 1.2f);
			}
			else if (B.bHidden)
			{
				USDSounds::Play(this, TEXT("blink"));
			}
		}
		if (F.boostCount() > B.Boosts)
		{
			USDSounds::Play(this, TEXT("boost"));
		}
		B.Boosts = F.boostCount();
		if (F.grabbing() && !B.bGrabbing)
		{
			USDSounds::Play(this, TEXT("swing_light"));
		}
		B.bGrabbing = F.grabbing();
		// off the ground by itself, and back on its feet
		const bool bAir = F.airborne() && !F.juggled() && !F.invulnerable();
		if (!bAir && B.bAir && !F.juggled() && !F.lying())
		{
			USDSounds::Play(this, TEXT("land"));
		}
		B.bAir = bAir;
	}
}

void USDFightSounds::Advance(float DeltaSeconds)
{
	if (Camera)
	{
		for (const FString& Name : Camera->TakeFilmSounds())
		{
			if (Name == TEXT("last_blow"))
			{
				LastBlow(false);
				continue;
			}
			USDSounds::Play(this, *Name);
		}
	}
	if (!Fight || DeltaSeconds <= 0.f || (Camera && Camera->IsFilmStaged()))
	{
		return;
	}
	for (int32 i = 0; i < FMath::Min(2, Fighters.Num()); ++i)
	{
		const Fighter& F = Fight->fighter(i);
		FBody& B = Bodies[i];
		const USkeletalMeshComponent* Mesh = Fighters[i]->Mesh;
		// a body comes down on the floor: thrown, knocked down, or dead
		const double Hips = Mesh->GetBoneLocation(TEXT("pelvis")).Z;
		if (B.bHipsUp && Hips < kHipsDown && (B.Hips - Hips) / DeltaSeconds > kFallSpeed)
		{
			B.bHipsUp = false;
			USDSounds::Play(this, TEXT("fall"));
		}
		B.bHipsUp = B.bHipsUp || Hips > kHipsUp;
		B.Hips = Hips;
		// a foot that was up is down again
		const FVector At = Fighters[i]->GetActorLocation();
		const double Pace = FMath::Abs(At.X - B.At.X) / DeltaSeconds;
		const std::string Doing = F.stateName();
		const bool bWalks = (Doing == "neutral" && Pace > 20.0) || Doing == "dash" || Doing == "backdash" || Doing == "attack";
		int32 k = 0;
		for (const TCHAR* Bone : {TEXT("foot_l"), TEXT("foot_r")})
		{
			const double Z = Mesh->GetBoneLocation(Bone).Z;
			B.Floor[k] = FMath::Min(B.Floor[k], Z);
			const double Up = Z - B.Floor[k];
			if (B.bFootUp[k] && Up < kFootDown)
			{
				B.bFootUp[k] = false;
				if (bWalks && !F.airborne())
				{
					USDSounds::Play(this, TEXT("step"), Doing == "neutral" ? 0.8f : 1.2f);
				}
			}
			B.bFootUp[k] = B.bFootUp[k] || Up > kFootUp;
			B.Foot[k++] = Z;
		}
		B.At = At;
	}
}
