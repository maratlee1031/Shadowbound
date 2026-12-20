#include "SDFightStage.h"

#include "SDArenaStage.h"
#include "SDPlaceStage.h"

TUniquePtr<FSDFightStage> FSDFightStage::Make(UWorld* World, const FString& Id, double HalfWidth)
{
	if (const FSDPlace* Place = FSDPlace::Find(Id))
	{
		TUniquePtr<FSDFightStage> Stage = MakeUnique<FSDPlaceFightStage>(*Place);
		if (Stage->Build(World, HalfWidth))
		{
			UE_LOG(LogTemp, Log, TEXT("[SD] stage: %s"), *Stage->Describe());
			return Stage;
		}
		UE_LOG(LogTemp, Warning, TEXT("[SD] stage %s: its map is not there, the arena instead"), *Id);
	}
	TUniquePtr<FSDFightStage> Arena = MakeUnique<FSDArenaStage>();
	Arena->Build(World, HalfWidth);
	UE_LOG(LogTemp, Log, TEXT("[SD] stage: %s"), *Arena->Describe());
	return Arena;
}
