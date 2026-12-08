#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SDCoreIncludes.h"
#include "SDFightPart.generated.h"

class ASDFighterActor;

// One part of how the fight is shown: the camera (USDFightCamera), the blood and smoke (USDFightFx), the
// round's opening shot (USDIntroShot) and the match's closing shot (USDVictoryShot). Each is a component
// of the fight GameMode, and each only shows the fight: none of them changes it.
// The GameMode gives every part the two fighters' bodies once (Begin) and each new fight as it starts
// (Watch, every round). It calls the parts itself each frame, always in the same order, so none of them
// ticks on its own and the order of a frame never changes.
UCLASS(Abstract)
class USDFightPart : public UActorComponent
{
	GENERATED_BODY()

public:
	USDFightPart();

	// the two fighters' bodies (0 left, 1 right)
	void Begin(const TArray<TObjectPtr<ASDFighterActor>>& InFighters);
	// a new fight (a new round): the one to show from now on
	virtual void Watch(const sd::fight::Fight& InFight) { Fight = &InFight; }

protected:
	const sd::fight::Fight* Fight = nullptr;
	UPROPERTY(Transient)
	TArray<TObjectPtr<ASDFighterActor>> Fighters;
};
