#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SDMovePair.generated.h"

class UAnimSequence;
class USkeletalMesh;
class USkeletalMeshComponent;
class UStaticMesh;
class UStaticMeshComponent;

// A move for two played over and over, for browsing the packs (the Pairs map, built by Tools/build_pairs.py): the
// attacker's clip and the victim's on two bodies as far apart as they are in a fight, seen from the side. Both
// follow one clock, so they stay together however long each clip is. It plays in the editor's viewport too,
// without pressing Play, and only while it is in sight.
UCLASS()
class ASDMovePair : public AActor
{
	GENERATED_BODY()

public:
	ASDMovePair();
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual bool ShouldTickIfViewportsOnly() const override { return true; }

	UPROPERTY(EditAnywhere, Category = "Pair")
	TObjectPtr<USkeletalMesh> AttackerMesh;
	UPROPERTY(EditAnywhere, Category = "Pair")
	TObjectPtr<UAnimSequence> AttackerClip;
	UPROPERTY(EditAnywhere, Category = "Pair")
	TObjectPtr<USkeletalMesh> VictimMesh;
	UPROPERTY(EditAnywhere, Category = "Pair")
	TObjectPtr<UAnimSequence> VictimClip;

	// cm the victim stands in front of the attacker
	UPROPERTY(EditAnywhere, Category = "Pair")
	float Distance = 150.f;
	// the victim has its back to the attacker (a stealth kill)
	UPROPERTY(EditAnywhere, Category = "Pair")
	bool bFromBehind = false;

	// the attacker's weapon, in its right hand and (a pair of blades) its left
	UPROPERTY(EditAnywhere, Category = "Pair")
	TObjectPtr<UStaticMesh> Weapon;
	UPROPERTY(EditAnywhere, Category = "Pair")
	FTransform RightGrip;
	UPROPERTY(EditAnywhere, Category = "Pair")
	bool bTwoWeapons = false;
	UPROPERTY(EditAnywhere, Category = "Pair")
	FTransform LeftGrip;

	// seconds both hold still at the end before they start again
	UPROPERTY(EditAnywhere, Category = "Pair")
	float Rest = 0.6f;

private:
	void Arrange();
	static void Show(USkeletalMeshComponent* Body, const UAnimSequence* Clip, float Time);
	static void Give(UStaticMeshComponent* Hand, UStaticMesh* Held, const FTransform& At);

	UPROPERTY(VisibleAnywhere, Category = "Pair")
	TObjectPtr<USkeletalMeshComponent> Attacker;
	UPROPERTY(VisibleAnywhere, Category = "Pair")
	TObjectPtr<USkeletalMeshComponent> Victim;
	UPROPERTY(VisibleAnywhere, Category = "Pair")
	TObjectPtr<UStaticMeshComponent> RightHand;
	UPROPERTY(VisibleAnywhere, Category = "Pair")
	TObjectPtr<UStaticMeshComponent> LeftHand;

	float Time = 0.f;
	bool bArranged = false;
};
