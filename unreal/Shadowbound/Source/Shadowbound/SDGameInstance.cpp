#include "SDGameInstance.h"

#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "SDCoreIncludes.h"

TArray<FSDPropInfo> FSDPropInfo::Of(const sd::fight::CharacterData& Character, int32 Skin)
{
	TArray<FSDPropInfo> Out;
	for (const sd::fight::CharacterData::Prop& P : Character.props)
	{
		FSDPropInfo Prop;
		Prop.MeshPath = UTF8_TO_TCHAR(P.mesh.c_str());
		Prop.Socket = FName(UTF8_TO_TCHAR(P.socket.c_str()));
		Prop.Location = FVector(P.loc[0], P.loc[1], P.loc[2]);
		Prop.Rotation = FRotator(P.rot[0], P.rot[1], P.rot[2]);
		Prop.Scale = float(P.scale);
		for (const std::string& Word : P.material)
		{
			Prop.Material.Add(UTF8_TO_TCHAR(Word.c_str()));
		}
		Out.Add(Prop);
	}
	const bool bOwnLook = Skin < 1 || Skin > int32(Character.skins.size());
	for (const std::string& Model : bOwnLook ? Character.wear : Character.skins[Skin - 1].wear)
	{
		FSDPropInfo Worn;
		Worn.MeshPath = UTF8_TO_TCHAR(Model.c_str());
		Worn.bWorn = true;
		Out.Add(Worn);
	}
	return Out;
}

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
				if (!Character.selectable)
				{
					continue;
				}
				FSDCharacterInfo Info;
				Info.Id = UTF8_TO_TCHAR(Id.c_str());
				Info.Name = UTF8_TO_TCHAR(Character.name.c_str());
				Info.MeshPath = UTF8_TO_TCHAR(Character.mesh.c_str());
				Info.AnimFolder = UTF8_TO_TCHAR(Character.animFolder.c_str());
				Info.IdleClip = UTF8_TO_TCHAR(Character.idle.clip.c_str());
				Info.Scale = float(Character.meshScale);
				for (const std::string& Word : Character.hideMaterials)
				{
					Info.HideMaterials.Add(UTF8_TO_TCHAR(Word.c_str()));
				}
				for (const sd::fight::CharacterData::Skin& S : Character.skins)
				{
					FSDSkinInfo Skin;
					Skin.Name = UTF8_TO_TCHAR(S.name.c_str());
					Skin.MeshPath = UTF8_TO_TCHAR(S.mesh.c_str());
					for (const std::string& Word : S.hideMaterials)
					{
						Skin.HideMaterials.Add(UTF8_TO_TCHAR(Word.c_str()));
					}
					Skin.Props = FSDPropInfo::Of(Character, Info.Skins.Num() + 1);
					Info.Skins.Add(Skin);
				}
				Info.Props = FSDPropInfo::Of(Character);
				Roster.Add(Info);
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
