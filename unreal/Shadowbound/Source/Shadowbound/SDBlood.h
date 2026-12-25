#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SDBlood.generated.h"

class FSDPreload;
class UDecalComponent;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;

// The fight's blood, as liquid behaves: a blow throws it out in threads. The front of a thread is faster than its end,
// so it is drawn out thin, tears, and goes on as single drops; all of it falls as things fall (9.8 m/s2), the small
// drops held back by the air more than the big ones. On the floor each leaves a spot, long and narrow when it came in
// flat, round when it came straight down. A wound, or a wet blade, gives off more for a moment (Pour), which starts
// with the speed of what it comes from.
// What a hard blow opens stays open (Wound): it lies on the body, blood running down from it further and further, and
// drops fall from it to the floor, many at first, then one now and then, till the round is over.
UCLASS()
class ASDBlood : public AActor
{
	GENERATED_BODY()

public:
	ASDBlood();
	static void WantAll(FSDPreload& Preload);
	// the world's own (nullptr: none has been spawned)
	static ASDBlood* In(const UWorld* World);

	// thrown out at At: Way (any length) and Speed (cm/s) of the fastest; Wide: how far it spreads round that way (0: a
	// jet, 1: to all sides); Along: the cut it comes out of, from its middle to its end (zero: one point)
	void Splash(const FVector& At, const FVector& Way, double Speed, double Wide, int32 Threads, const FVector& Along = FVector::ZeroVector);
	// for Seconds, PerSecond threads out of a moving thing: Offset in the space of its bone or socket (NAME_None: its
	// own). Beats: a pump's strokes a second (0: evenly)
	void Pour(USceneComponent* From, FName Bone, const FVector& Offset, const FVector& Way, double Speed, double Wide, double Seconds, double PerSecond, double Beats = 0.0);
	// a body opened at At (near Bone), seen from Out: Hard 1 a usual heavy blow; bCut: a blade's, long, sloping by Slope.
	// One opened there already is opened again
	void Wound(USceneComponent* Body, FName Bone, const FVector& At, const FVector& Out, float Hard, bool bCut, float Slope);
	// blood spreading on the floor under a body that lies there
	void Pool(const FVector& At, float Radius);
	// moved on by this much of the fight's time; the one who shows the fight calls it every frame
	void Advance(double Seconds);
	void Clear();

private:
	struct FBead
	{
		FVector P, V;
		float R = 0.5f;        // cm
		bool bGone = false;    // it is on the floor
	};
	struct FThread
	{
		TArray<FBead, TInlineAllocator<8>> Beads;   // from its front to its end
		float Age = 0.f;
	};
	struct FSpot
	{
		FTransform Lies;
		float Age = 0.f;
		float Opens = 0.07f;   // seconds till it has spread
	};
	struct FWound
	{
		TWeakObjectPtr<USceneComponent> Body;
		TWeakObjectPtr<UDecalComponent> Mark;
		TWeakObjectPtr<UMaterialInstanceDynamic> Look;
		FName Bone;
		FVector Offset;        // in the bone's space
		float Hard = 1.f;
		float Age = 0.f;       // since it was opened first: how far the blood has run
		float Fresh = 0.f;     // ... and last: how much falls from it
		float Owed = 0.f;
	};
	void Run(FWound& W, float Seconds);
	struct FSource
	{
		TWeakObjectPtr<USceneComponent> From;
		FName Bone;
		FVector Offset, Way, Was;
		double Speed, Wide, Left, All, PerSecond, Beats, Owed = 0.0;
		bool bWas = false;
	};
	void Throw(const FVector& At, const FVector& V, double Wide, float Size);
	void Land(FBead& B);
	void Show();
	void ShowSpots();

	UPROPERTY(VisibleAnywhere, Category = "Blood")
	TObjectPtr<UInstancedStaticMeshComponent> Liquid;   // in the air
	UPROPERTY(VisibleAnywhere, Category = "Blood")
	TObjectPtr<UInstancedStaticMeshComponent> Lying;    // on the floor: drawn anew only while it changes
	TArray<FThread> Threads;
	TArray<FSpot> Spots;
	TArray<FSource> Sources;
	TArray<FWound> Wounds;
	bool bSpotsMove = false;   // one was added, opens, dries or went since they were drawn
};
