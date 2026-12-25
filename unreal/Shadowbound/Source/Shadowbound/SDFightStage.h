#pragma once

#include "CoreMinimal.h"
#include "UObject/ObjectPtr.h"

class ASDFighterActor;
class UWorld;

// A view a stage is filmed from (a camera set on it in the editor): where the camera stands, which way it
// looks, and its lens (horizontal degrees), in the world
struct FSDStageShot
{
	FVector At = FVector::ZeroVector;
	FRotator Look = FRotator::ZeroRotator;
	float Fov = 40.f;
};

// Where a fight takes place: the backdrop and the lights round the stage. The fight core's stage runs along
// X, its middle at the origin, its floor at z 0; the fight's camera stands on +Y looking -Y. The fight only
// knows this base: which place it is (FSDMatchSetup::Stage) decides the kind, through Make.
class FSDFightStage
{
public:
	virtual ~FSDFightStage() = default;

	// the stage for a place id ("dojo": FSDPlace; "arena"), built in World. An unknown id, or a place whose map
	// cannot be loaded (its pack is not in the project), gives the plain arena.
	// HalfWidth: cm from the stage's middle to each edge, as the fight core has it
	static TUniquePtr<FSDFightStage> Make(UWorld* World, const FString& Id, double HalfWidth);

	// cm from the stage's middle to each edge, here: the fight core's own, unless the place has less room
	virtual double HalfWidth(double Usual) const { return Usual; }
	// what it is (for the log)
	virtual FString Describe() const = 0;
	// each frame, after the fighters have moved: lights that follow them, ...
	virtual void Follow(const TArray<TObjectPtr<ASDFighterActor>>& Fighters) {}
	// its own view, if it has one (true): the fight is filmed from there (USDFightCamera::FilmFrom), not
	// from the fight camera's own close side view
	virtual bool GetShot(FSDStageShot& Out) const { return false; }
	// how much stronger a lamp of ours must be here to look the same as elsewhere
	virtual float Lamps() const { return 1.f; }
	virtual float FilmLift() const { return 1.f; }   // how much brighter an execution's picture is made there

protected:
	// builds it; false: it could not (nothing of it is left half built that matters)
	virtual bool Build(UWorld* World, double HalfWidth) = 0;
};
