#include "SDFightPart.h"

#include "SDFighterActor.h"

USDFightPart::USDFightPart()
{
	PrimaryComponentTick.bCanEverTick = false;   // the GameMode calls it (USDFightPart)
}

void USDFightPart::Begin(const TArray<TObjectPtr<ASDFighterActor>>& InFighters)
{
	Fighters = InFighters;
}
