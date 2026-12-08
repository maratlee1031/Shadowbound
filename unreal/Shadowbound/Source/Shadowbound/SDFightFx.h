#pragma once

#include "CoreMinimal.h"
#include "SDFightPart.h"
#include "SDFightFx.generated.h"

class UInstancedStaticMeshComponent;
class UNiagaraComponent;
class USDFightCamera;

// What a blow leaves in the picture: the see-through hit spark where it lands (ASDHitSpark), blood out of
// the body that was hit (the RealisticBlood pack's when it is in Content, else drops of its own that fly and
// lie on the floor a while), the round guard flashing on a block, a body in the air swinging back, and a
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
	// fighter Index vanished or came back (bHidden): a puff of smoke At it. True when it changed
	bool NoteHidden(int32 Index, bool bHidden, const FVector& At);
	// the drops fly and fall, the smoke clears, the pack's blood moves with the bodies
	void Advance(float DeltaSeconds);

private:
	void SpawnPuff(const FVector& At);
	void SpawnBlood(const FVector& At, double Facing, int32 Count, float Power);
	// the RealisticBlood pack's blood at At, sprayed Facing's way: Level 0 a blow, 1 a heavy one, 2 a
	// close-up, 3 a fatality. False when the pack isn't in Content (it is not in git): the drops then stand in
	// The blood goes along with the body that was hit (Victim): each frame it is moved with the bone it came out of
	bool SpawnPackBlood(const FVector& At, double Facing, int32 Level, int32 Victim);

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
};
