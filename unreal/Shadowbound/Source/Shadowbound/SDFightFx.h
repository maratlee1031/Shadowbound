#pragma once

#include "CoreMinimal.h"
#include "SDFightPart.h"
#include "SDFightFx.generated.h"

class ASDBlood;
class UInstancedStaticMeshComponent;
class UNiagaraComponent;
class USkeletalMeshComponent;
class FSDPreload;
class USDFightCamera;

// What a blow leaves in the picture: the air bending where it lands (ASDShockwave), blood out of
// the body that was hit, thrown the way the blow went (ASDBlood), the picture flashing black and white on an
// execution's last blow, the round guard flashing on a block, a body in the air swinging back, and a
// puff of smoke where a fighter vanishes or comes back. It hears of the blows from the fight itself (a
// FightListener: the Observer pattern).
UCLASS()
class USDFightFx : public USDFightPart, public sd::fight::FightListener
{
	GENERATED_BODY()

public:
	// spawns the holders of the drops and the smoke; Camera tells when a fatality plays (the most blood)
	void Begin(UWorld* World, const TArray<TObjectPtr<ASDFighterActor>>& InFighters, USDFightCamera* InCamera);
	// a new fight: no drops, no smoke
	virtual void Watch(const sd::fight::Fight& InFight) override;
	// sd::fight::FightListener: the effects of a blow or a block
	virtual void onFightEvent(const sd::fight::FightEvent& E) override;
	// fighter F (Index), before it is shown: has it vanished, or come back? A puff of smoke; one that blinks behind the
	// other instead leaves a blur of itself along the way (ASDAfterimage). True when it changed
	bool NoteHidden(const sd::fight::Fighter& F, int32 Index);
	void NoteBlinked(const sd::fight::Fighter& F, int32 Index);   // ... by its power: USDPowerFx shows that
	// what the blows will show, to be had ready before the first one; and each drawn once at At, where the camera sees
	// it (behind the black: their shaders get ready), then taken off again
	static void WantAll(FSDPreload& Preload);
	void Rehearse(const FVector& At);
	void EndRehearsal();
	// the fist, foot or blade of this fighter's that is near At and fast, and the way it goes (-1: none is; Way as it was)
	int32 WhatStruck(int32 Attacker, const FVector& At, FVector& Way) const;
	static bool IsBlade(int32 Struck) { return Struck >= kLimbs; }
	// the blood flies and falls, the smoke clears
	void Advance(float DeltaSeconds);

private:
	// the air bending where a blow lands (ASDShockwave): cm across, and how far it pushes the picture
	static constexpr float kWaveLight = 105.f;
	static constexpr float kPushLight = 0.15f;
	static constexpr float kWaveHeavy = 140.f;
	static constexpr float kPushHeavy = 0.22f;
	static constexpr float kWaveClose = 115.f;
	static constexpr float kPushClose = 0.18f;
	static constexpr float kBloodSlowest = 0.3f;   // how slow an execution's slow motion makes its blood at most
	void SpawnPuff(const FVector& At);
	// how high a blow of A's lands on V (cm): a blade's where the blade is seen crossing V at WoundX, else the
	// fight's own E.z
	double BladeHeight(const sd::fight::FightEvent& E, const sd::fight::Fighter& A, const sd::fight::Fighter& V, double WoundX) const;
	// the blood of a blow that opened Wound: how much by how hard it was, the way what struck was going
	void Bleed(const sd::fight::FightEvent& E, const FVector& Wound, bool bExecution);
	// ... of an execution's: the body is opened there, and stays so
	void OpenUp(const sd::fight::FightEvent& E, USkeletalMeshComponent& Body, FName Bone, const FVector& From, const FVector& Way, const FVector& Swung, bool bCut, double ToUs);
	// where on the other one a throw's blow lands now
	FVector WhereHeld(int32 Attacker) const;
	static FName NearestBone(const USkeletalMeshComponent& Body, const FVector& To);
	// how fast each fighter's fists, feet and blades are going (ASDFighterActor::StrikingPoints)
	void WatchStrikes(float DeltaSeconds);
	// the whole picture flashing black and white for a moment (the Vefects pack's impact frames), where At is hit
	void FlashFrames(const FVector& At);

	UPROPERTY(Transient)
	TObjectPtr<USDFightCamera> Camera;
	UPROPERTY(Transient)
	TObjectPtr<ASDBlood> Blood;
	int32 PoolUnder = -1;   // executed, or cut down: its blood spreads on the floor once it lies there ...
	float PoolWide = 34.f;  // ... this far (cm)
	struct FStrike
	{
		FVector P, V;
	};
	TArray<FStrike> Strikes[2];
	static constexpr int32 kLimbs = 4;   // the first of them; the rest are blades
	struct FDrop
	{
		FVector P, V;
		float Size = 3.f;
		float Life = 5.f;
	};
	// smoke where a fighter vanishes or comes back (a stand-in for a real effect)
	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> Smoke;
	TArray<FDrop> Puffs;
	bool bShownHidden[2] = {false, false};
	TArray<TWeakObjectPtr<AActor>> Rehearsed;   // (Rehearse)
	TArray<TWeakObjectPtr<UNiagaraComponent>> RehearsedFx;
};
