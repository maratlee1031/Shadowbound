#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SDBlood.generated.h"

class FSDPreload;
class USkeletalMeshComponent;
class UDecalComponent;
class USDBloodFloor;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;

// The fight's blood, as liquid behaves: a blow throws it out in threads. The front of a thread is faster than its end,
// so it is drawn out thin, tears, and goes on as single drops; all of it falls as things fall (9.8 m/s2), the small
// drops held back by the air more than the big ones. On the floor each leaves a spot, long and narrow when it came in
// flat, round when it came straight down: a fine one stays a speck, the others are one liquid there (USDBloodFloor),
// which runs on and joins what it meets. A wound, or a wet blade, gives off more for a moment (Pour), which starts
// with the speed of what it comes from.
// What a hard blow opens stays open (Wound): it lies on the body, blood running down from it further and further, and
// falls from it in a string that thins out as it falls: without a break at first, then a short one now and then, till
// the round is over.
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
	// (Fine: times the size of its drops)
	void Splash(const FVector& At, const FVector& Way, double Speed, double Wide, int32 Threads, const FVector& Along = FVector::ZeroVector, float Fine = 1.f);
	// for Seconds, PerSecond threads out of a moving thing: Offset in the space of its bone or socket (NAME_None: its
	// own). Beats: a pump's strokes a second (0: evenly)
	void Pour(USceneComponent* From, FName Bone, const FVector& Offset, const FVector& Way, double Speed, double Wide, double Seconds, double PerSecond, double Beats = 0.0);
	// Count threads out of At that do not fall: they fly, winding, to To's Bone, and into it (the leech's power)
	void Draw(const FVector& At, USceneComponent* To, FName Bone, int32 Count);
	// a body opened at At (near Bone), seen from Out: Hard 1 a usual heavy blow; bCut: a blade's, long, sloping by Slope.
	// One opened there already is opened again
	void Wound(USceneComponent* Body, FName Bone, const FVector& At, const FVector& Out, float Hard, bool bCut, float Slope);
	// what an execution leaves of a body: a hole in it that can be looked into (M_Gash)
	struct FGash
	{
		enum EKind { Cut, Stab, Burst, Through } Kind = Cut;
		float Long = 9.f, Wide = 1.8f, Deep = 4.f;   // cm (half as long, half as wide)
		float Turn = 0.4f;                           // the way it goes, seen from outside (radians, 0: level)
		float Runs = 40.f;                           // how far down the blood gets that runs from it
		float Into = 15.f;                           // cm: what lies this far in front of it or behind it has it too (a body is thin)
		bool bWorn = false;                          // painted on the body itself (M_Hole, see Skin): a hole right through armour and cloth
	};
	// (Near: nearer to an old one than this it is only opened again)
	void Gash(USceneComponent* Body, FName Bone, const FVector& At, const FVector& Out, const FGash& Shape, double Near);
	// a hole is going to be made right through this body: what it is painted on is there in time
	void Ready(USkeletalMeshComponent& Body);
	// somebody else's blood on this body (M_Spatter): round a place Forward and Up of the Bone (cm, the body standing as it was
	// made), Wide on either side of it and High, thrown further in specks, and running down so far
	void Stain(USkeletalMeshComponent& Body, FName Bone, double Forward, double Up, float Wide, float High, float Runs);
	// as Pour, but in one stream that holds together, thick as Size (cm), stronger and weaker with the heart's Beats a second
	void Jet(USceneComponent* From, FName Bone, const FVector& Offset, const FVector& Way, double Speed, double Seconds, double Beats, float Size);
	// times its colour, from now on (under an execution's hard light it would be a bright red)
	void Deepen(float Dark);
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
		float Neck = 0.f;      // of a falling string: how thick it was as it left (0: thrown) ...
		float Left = 14.f;     // ... and how fast (cm/s)
		bool bGone = false;    // it is on the floor
	};
	struct FThread
	{
		int32 Id = 0;          // (a string that is still being fed)
		TArray<FBead, TInlineAllocator<8>> Beads;   // from its front to its end
		float Age = 0.f;
		TWeakObjectPtr<USceneComponent> To;   // one that is drawn to a body, and where there
		FName ToBone;
		FVector Winds = FVector::ZeroVector;  // (the way it goes round)
	};
	struct FSpot
	{
		FTransform Lies;
		float Age = 0.f;
		float Opens = 0.07f;   // seconds till it has spread
	};
	// blood running off something without a break: one thread, fed at its end
	struct FTrickle
	{
		int32 Id = 0;
		FVector Was = FVector::ZeroVector;
		float Owed = 0.f;
		float Waves = 0.f;     // where it is in its thicker and thinner stretches
	};
	// Uneven: how much thicker and thinner by turns (1: what runs off; more: a stream under pressure, which breaks up)
	void Feed(FTrickle& Of, const FVector& At, const FVector& V, float Size, float Seconds, float Uneven = 1.f);
	struct FWound
	{
		TWeakObjectPtr<USceneComponent> Body;
		TWeakObjectPtr<USceneComponent> Mark;
		TWeakObjectPtr<UMaterialInstanceDynamic> Look;
		FName Bone;
		FVector Offset;        // in the bone's space
		float Hard = 1.f;
		float Age = 0.f;       // since it was opened first: how far the blood has run
		float Fresh = 0.f;     // ... and last: how much falls from it
		FTrickle Out;
		float Runs = 0.f;      // seconds it still runs ...
		float Rests = 0.f;     // ... and then holds back
		FVector From = FVector::ZeroVector;   // where the string leaves the body, from the opening (cm)
		float Size = 0.3f;
		bool bGash = false;
		bool bWorn = false;                   // painted on the body itself: Across, Down and In, in the bone's space
		FVector Across, Down, In;
	};
	// The same body a second time, just outside itself, with this material on: what is painted there bends and folds with what
	// they wear. Nothing of it is to be seen until it is Shown
	struct FSkin
	{
		TWeakObjectPtr<USkeletalMeshComponent> Body;
		FString Material;
		TArray<TWeakObjectPtr<USkeletalMeshComponent>> Shells;
		TWeakObjectPtr<UMaterialInstanceDynamic> Look;
	};
	FSkin* Skin(USkeletalMeshComponent& Body, const TCHAR* Material);
	// ... painted at At, looking In, its Down that way (all of the world, now): into its material and into W
	void Paint(FSkin& On, FName Bone, const FVector& At, const FVector& In, const FVector& Down, FWound& W);
	TArray<FSkin> Skins;
	void Run(FWound& W, float Seconds);
	static void Lie(const FWound& W);   // (one painted on)
	struct FSource
	{
		TWeakObjectPtr<USceneComponent> From;
		FName Bone;
		FVector Offset, Way, Was;
		double Speed, Wide, Left, All, PerSecond, Beats, Owed = 0.0;
		bool bWas = false;
		FTrickle Out;          // (a slow one runs off in a string)
		float Jet = 0.f;       // cm: a stream this thick (0: threads)
	};
	void Throw(const FVector& At, const FVector& V, double Wide, float Size);
	void Land(FBead& B);
	void Show();
	void ShowSpots();

	UPROPERTY(VisibleAnywhere, Category = "Blood")
	TObjectPtr<UInstancedStaticMeshComponent> Liquid;   // in the air
	UPROPERTY(VisibleAnywhere, Category = "Blood")
	TObjectPtr<UInstancedStaticMeshComponent> Strings;  // what hangs between two drops
	UPROPERTY(VisibleAnywhere, Category = "Blood")
	TObjectPtr<UInstancedStaticMeshComponent> Lying;    // the specks on the floor: drawn anew only while they change
	UPROPERTY(VisibleAnywhere, Category = "Blood")
	TObjectPtr<USDBloodFloor> Floor;                    // ... and what runs there
	TArray<FThread> Threads;
	TArray<FSpot> Spots;
	TArray<FSource> Sources;
	TArray<FWound> Wounds;
	int32 LastId = 0;
	float Looked = 0.f;        // seconds since the specks were last looked over for what has run over them
	bool bSpotsMove = false;   // one was added, opens, dries or went since they were drawn
};
