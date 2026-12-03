#include "SDGameInstance.h"

#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "SDCoreIncludes.h"

void USDGameInstance::SetMatchSetup(const FSDMatchSetup& InSetup)
{
	Setup = InSetup;
	bHasSetup = true;
}

const TArray<FSDCharacterInfo>& USDGameInstance::GetRoster()
{
	if (Roster.Num() == 0)
	{
		try
		{
			const std::string Data = std::string(SD_REPO_DIR) + "/data/";
			const sd::fight::KombatLibrary Library = sd::fight::KombatLibrary::fromFiles(Data + "kombat.json", Data + "kombat_clips.json");
			for (const auto& [Id, Character] : Library.characters())
			{
				Roster.Add({UTF8_TO_TCHAR(Id.c_str()), UTF8_TO_TCHAR(Character.name.c_str())});
			}
		}
		catch (const std::exception& Ex)
		{
			UE_LOG(LogTemp, Error, TEXT("[SD] cannot read the roster: %s"), UTF8_TO_TCHAR(Ex.what()));
		}
	}
	return Roster;
}

const TCHAR* USDGameInstance::MapOf(ESDScreen Screen)
{
	switch (Screen)
	{
	case ESDScreen::Title: return TEXT("/Game/SD/Maps/Title");
	case ESDScreen::Select: return TEXT("/Game/SD/Maps/Select");
	case ESDScreen::Fight: return TEXT("/Game/SD/Maps/Arena");
	case ESDScreen::Result: return TEXT("/Game/SD/Maps/Result");
	}
	return TEXT("/Game/SD/Maps/Arena");
}

void USDGameInstance::OpenScreen(ESDScreen Screen)
{
	UGameplayStatics::OpenLevel(this, FName(MapOf(Screen)));
}

USDGameInstance* USDGameInstance::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? Cast<USDGameInstance>(World->GetGameInstance()) : nullptr;
}
