#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SDCutBody.generated.h"

class UPoseableMeshComponent;
class USkeletalMeshComponent;
class UStaticMeshComponent;

// A body cut through at the waist in an execution. As with ASDCutHead no model is made for it: the body's own mesh is
// shown twice, once without its legs and once with nothing but them. Both go on moving as the clip moves the whole body, so
// both come to lie on the floor as it does; the legs only fall behind, off to one side and turned a little. The film moves
// it on (Advance), so slow motion slows it as well.
UCLASS()
class ASDCutBody : public AActor
{
	GENERATED_BODY()

public:
	ASDCutBody();
	static ASDCutBody* Cut(USkeletalMeshComponent& From);
	// the legs part from the rest: so far (cm) and turned so (degrees), in so many seconds
	void Part(const FVector& By, double Degrees, double Seconds);
	void Advance(double Seconds);
	void PutBack();
	// the middle of the cut on the upper part, and on the legs
	FVector Upper() const { return AtUpper; }
	FVector Lower() const { return AtLower; }
	USceneComponent* LegsCut() const;

private:
	void TakeOff();   // the body's own legs shrink into the cut: done to each pose it gets
	void Show();

	UPROPERTY(Transient)
	TObjectPtr<UPoseableMeshComponent> Legs;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Ends;   // what is seen in the cut: of the upper part, of the legs
	TArray<TWeakObjectPtr<USceneComponent>> Worn;    // a scabbard, boots: hung on the legs, given back with them
	TWeakObjectPtr<USkeletalMeshComponent> Body;
	TArray<bool> Above;                              // of the body's bones: those over the cut
	TArray<FTransform> Whole;                        // the last pose, before its legs were taken
	FDelegateHandle Posed;
	FVector AtUpper = FVector::ZeroVector, AtLower = FVector::ZeroVector;
	FVector Apart = FVector::ZeroVector;
	double Turns = 0.0, Lasts = 0.5, Since = 0.0;
};
