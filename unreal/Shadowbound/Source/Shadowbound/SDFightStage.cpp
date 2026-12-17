#include "SDFightStage.h"

#include "SDArenaStage.h"
#include "SDCaveStage.h"

TUniquePtr<FSDFightStage> FSDFightStage::Make(UWorld* World, const FString& Id, double HalfWidth)
{
	if (const FSDCavePlace* Place = FSDCaveStage::FindPlace(Id))
	{
		TUniquePtr<FSDFightStage> Cave = MakeUnique<FSDCaveFightStage>(*Place);
		if (Cave->Build(World, HalfWidth))
		{
			UE_LOG(LogTemp, Log, TEXT("[SD] stage: %s"), *Cave->Describe());
			return Cave;
		}
		UE_LOG(LogTemp, Warning, TEXT("[SD] stage %s: the cave is not there, the arena instead"), *Id);
	}
	TUniquePtr<FSDFightStage> Arena = MakeUnique<FSDArenaStage>();
	Arena->Build(World, HalfWidth);
	UE_LOG(LogTemp, Log, TEXT("[SD] stage: %s"), *Arena->Describe());
	return Arena;
}
