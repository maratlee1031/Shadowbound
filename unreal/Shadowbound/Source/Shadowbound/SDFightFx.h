#pragma once

#include "CoreMinimal.h"
#include "SDFightPart.h"
#include "SDFightFx.generated.h"

class UInstancedStaticMeshComponent;
class UNiagaraComponent;
class FSDPreload;
class USDFightCamera;

// What a blow leaves in the picture: the air bending where it lands (ASDShockwave), blood out of
// the body that was hit (the RealisticBlood pack's when it is in Content, else drops of its own that fly and
// lie on the floor a while; liquid in an execution, ASDBloodBurst), the picture flashing black and white on an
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
	// what the blows will show, to be had ready before the first one; and each drawn once at At, where the camera sees
	// it (behind the black: their shaders get ready), then taken off again
	static void WantAll(FSDPreload& Preload);
	void Rehearse(const FVector& At);
	void EndRehearsal();
	// the drops fly and fall, the smoke clears, the pack's blood moves with the bodies
	void Advance(float DeltaSeconds);

private:
	// the air bending where a blow lands (ASDShockwave): cm across, and how far it pushes the picture
	static constexpr float kWaveLight = 105.f;
	static constexpr float kPushLight = 0.15f;
	static constexpr float kWaveHeavy = 140.f;
	static constexpr float kPushHeavy = 0.22f;
	static constexpr float kWaveClose = 115.f;
	static constexpr float kPushClose = 0.18f;
	static constexpr float kBloodSlowest = 0.2f;   // how slow an execution's slow motion makes its blood at most
	void SpawnPuff(const FVector& At);
	// how high a blow of A's lands on V (cm): a blade's where the blade is seen crossing V at WoundX, else the
	// fight's own E.z
	double BladeHeight(const sd::fight::FightEvent& E, const sd::fight::Fighter& A, const sd::fight::Fighter& V, double WoundX) const;
	void SpawnBlood(const FVector& At, double Facing, int32 Count, float Power);
	// the RealisticBlood pack's blood at At, sprayed Facing's way: Level 0 a blow, 1 a heavy one, 2 a
	// close-up, 3 an execution. False when the pack isn't in Content (it is not in git): the drops then stand in
	// The blood goes along with the body that was hit (Victim): each frame it is moved with the bone it came out of
	bool SpawnPackBlood(const FVector& At, double Facing, int32 Level, int32 Victim);
	// the whole picture flashing black and white for a moment (the Vefects pack's impact frames), where At is hit
	void FlashFrames(const FVector& At);

	UPROPERTY(Transient)
	TObjectPtr<USDFightCamera> Camera;
	// blood: droplets flying off a blow, then lying on the floor a while (stand-ins until real effects come)
	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> Blood;
	struct FDrop
	{
		FVector P, V;
		float Size = 3.f;
		float Life = 5.f;
		bool bLanded = false;
	};
	TArray<FDrop> Drops;
	// smoke where a fighter vanishes or comes back (a stand-in for a real effect)
	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> Smoke;
	TArray<FDrop> Puffs;
	bool bShownHidden[2] = {false, false};
	struct FFollow
	{
		TWeakObjectPtr<UNiagaraComponent> Fx;
		int32 Who = 0;
		FName Bone;                             // the bone of that fighter's nearest the wound
		FVector Offset = FVector::ZeroVector;   // from that bone (in the world's axes: it doesn't turn)
	};
	TArray<FFollow> Following;
	TArray<TWeakObjectPtr<AActor>> Rehearsed;   // (Rehearse)
	TArray<TWeakObjectPtr<UNiagaraComponent>> RehearsedFx;
};
