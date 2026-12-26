#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SDCutHead.generated.h"

class UPoseableMeshComponent;
class USkeletalMeshComponent;
class UStaticMeshComponent;

// A head cut off in an execution's film. No model has to be made for it: the body's own mesh is shown twice, once with
// the head's bones shrunk to nothing and once with all but the head's. It stays on the neck, moving with it, until Fall:
// then it slides forward over the front of the neck, tips off, drops past the chest and the legs (never through them),
// bounces and rolls till it lies still. The one who films it moves it on (Advance), so slow motion slows it as well.
UCLASS()
class ASDCutHead : public AActor
{
	GENERATED_BODY()

public:
	ASDCutHead();
	// Facing: +1 or -1, the way along the stage the one it belongs to looks
	static ASDCutHead* Cut(USkeletalMeshComponent& From, double Facing);
	// Aside: the way across the stage (+1 or -1) it rolls once it is down, out from under the body that falls after it
	void Fall(double Aside);
	void Fly(const FVector& Off);   // struck off the neck by the blade itself, this fast (cm/s)
	void Burst(const FVector& Way);  // crushed or shot to pieces: nothing of it is left but what flies (cm/s) and the neck
	bool IsFalling() const { return Slid >= 0.0; }
	bool IsBurst() const { return Pieces != nullptr; }
	void Advance(double Seconds);
	// the body has its head again, and this one is gone
	void PutBack();
	FVector Where() const { return At; }

private:
	void Show();
	void TakeOff();          // the body's own head shrinks into the cut: done to each pose it gets
	void Rest();             // where it stands on the neck now
	FMatrix Neck() const;    // the bone below it, in the world
	FVector Up() const;      // the way the neck goes
	void KeepOff(const FVector& From, const FVector& To, double Thick);   // out of this part of the body

	UPROPERTY(Transient)
	TObjectPtr<UPoseableMeshComponent> Head;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Ends;   // the dark cut itself: on the head, on the neck
	TArray<TWeakObjectPtr<USceneComponent>> Worn;    // a hat, hair: hung on the head, gone with it and given back
	UPROPERTY(Transient)
	TObjectPtr<class ASDGoreBits> Pieces;            // what is left of one that burst
	TArray<TWeakObjectPtr<USceneComponent>> Hid;     // ... and what it wore, not seen till it is given back
	TWeakObjectPtr<USkeletalMeshComponent> Body;
	TArray<bool> Gone;                               // of the body's bones: the head and its own
	FDelegateHandle Posed;
	// from the neck's bone: the head's mesh, the middle of the cut, the head's middle
	FMatrix Stands = FMatrix::Identity;
	FVector Joint = FVector::ZeroVector;
	FVector Middle = FVector::ZeroVector;
	// the same in the world, as it last stood on the neck
	FMatrix Rests = FMatrix::Identity;
	FVector RestsAt = FVector::ZeroVector;
	FVector RestsJoint = FVector::ZeroVector;
	FVector RestsUp = FVector::UpVector;
	FVector Way = FVector::ForwardVector;   // off the neck, over its front
	double Front = 1.0;
	double Beside = 1.0;
	double Flown = -1.0;                    // seconds since it flew off (below 0: it did not)
	double Slid = -1.0;                     // seconds since it began to slide (below 0: it stands)
	FVector At = FVector::ZeroVector;       // its middle now
	FVector Speed = FVector::ZeroVector;
	FQuat Turned = FQuat::Identity;
	FVector Spin = FVector::ZeroVector;     // radians a second, about this
};
