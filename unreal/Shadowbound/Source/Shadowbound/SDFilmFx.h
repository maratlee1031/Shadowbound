#pragma once

#include "CoreMinimal.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/WeakObjectPtr.h"

class AActor;
class ASDFighterActor;
class FJsonObject;
class FSDPreload;
class UGeometryCacheComponent;
class UNiagaraComponent;
class UStaticMeshComponent;

// The effects of an execution's film that are simulated ones, out of the packs (RealisticBlood, BloodFX_Alembic): what a
// neck, a crushed head or a body cut open throws out. The film says which, when and out of what ("fx" in data/films.json);
// they go as slowly as the film does. Without the packs there is only the blood of ASDBlood.
class FSDFilmFx
{
public:
	void Read(const FJsonObject& Film);
	void Stop();
	// it has simulated blood of its own, and the pack it is from is here (then ASDBlood only adds the fine drops)
	bool HasBlood() const { return bHere; }
	// Now: the film's moment (its clip's); Seconds: how much of it has gone by since the last picture, which took DeltaSeconds;
	// Here: the camera's side of the stage (+1 or -1)
	void Advance(double Now, double Seconds, float DeltaSeconds, const ASDFighterActor& Killer, const ASDFighterActor& Victim, double Side, double Here);
	// what all the films play, for the preload and the package
	static void WantAll(FSDPreload& Preload);

private:
	struct FOne
	{
		double At = 0.0, For = 0.0;           // seconds of the clip (For 0: till it is over by itself)
		FString Play;
		bool bKiller = false;
		FName Bone, To;                       // out of Bone, or so far (Part) on the way from it to To
		double Part = 0.0;
		FVector Off = FVector::ZeroVector;    // cm: on the killer's way, towards the camera, up
		FVector Way = FVector::UpVector;      // the same: where its own +X (Up: +Z) goes
		bool bUp = false;
		double Size = 1.0, Rate = 1.0;
		double From = 0.0;                    // a geometry cache: seconds into it
		bool bStays = false;                  // it does not go on with the bone
		bool bMade = false, bPlayed = false, bOver = false;
		FVector Where = FVector::ZeroVector;
		TWeakObjectPtr<UNiagaraComponent> Spray;
		TWeakObjectPtr<UGeometryCacheComponent> Liquid;
	};
	void Make(FOne& One, const ASDFighterActor& Of);
	AActor& Held(UWorld& World);


	TArray<FOne> All;
	bool bHere = false;
	bool bHole = false;              // somebody is hit right through in it (ASDBlood::FGash::bWorn)
	TWeakObjectPtr<AActor> Holder;   // what they hang on
};
