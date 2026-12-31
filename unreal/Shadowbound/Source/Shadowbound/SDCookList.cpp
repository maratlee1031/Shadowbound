#include "SDCookList.h"

#if WITH_EDITOR
#include "Animation/AnimSequence.h"
#include "AssetRegistry/AssetData.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "HAL/FileManager.h"
#include "Internationalization/Regex.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "SDBlood.h"
#include "SDGoreBits.h"
#include "SDInkFilm.h"
#include "SDFilmFx.h"
#include "SDCutscene.h"
#include "SDFiles.h"
#include "SDGameInstance.h"
#include "SDPreload.h"
#include "UObject/ICookInfo.h"

void FSDCookList::Register()
{
	UE::Cook::FDelegates::ModifyCook.AddLambda([](UE::Cook::ICookInfo&, TArray<UE::Cook::FPackageCookRule>& Rules)
	{
		const FSDCookList List;
		for (const FName& Package : List.Packages())
		{
			Rules.Add({Package, TEXT("SDCookList"), UE::Cook::EPackageCookRule::AddToCook});
		}
		UE_LOG(LogTemp, Display, TEXT("[SD] the package brings %d things the game loads by name"), List.Packages().Num());
	});
}

FSDCookList::FSDCookList()
{
	AddCharacters();
	AddFromSource();
	for (const std::string& File : sd::sound::SoundBook::parse(FSDFiles::Text(TEXT("sounds.json"))).allFiles())
	{
		Add(UTF8_TO_TCHAR(File.c_str()));
	}
	for (const FString& Voice : USDInkFilm::Voices())
	{
		Add(Voice);
	}
	FSDPreload Shown;
	ASDBlood::WantAll(Shown);
	ASDGoreBits::WantAll(Shown);
	FSDFilmFx::WantAll(Shown);
	for (const FString& Film : ASDCutscene::Names())
	{
		ASDCutscene::WantAll(Shown, Film, GetMutableDefault<USDGameInstance>()->GetRoster());
	}
	for (const FSoftObjectPath& Path : Shown.AllWanted())
	{
		Add(Path.ToString());
	}
}

void FSDCookList::Add(const FString& Path)
{
	// the places of the story, which is not in the menu any more, stay on this computer: 1.2 GB
	static const TCHAR* const kLeftOut[] = {TEXT("/Game/ASIAN_Cave/MAPS/"), TEXT("/Game/ForestSet/")};
	for (const TCHAR* Folder : kLeftOut)
	{
		if (Path.StartsWith(Folder))
		{
			return;
		}
	}
	const FString Package = FPackageName::ObjectPathToPackageName(Path);
	if (!Package.IsEmpty() && FPackageName::DoesPackageExist(Package))
	{
		Wanted.Add(FName(*Package));
	}
}

TMap<FString, FString> FSDCookList::ClipsIn(FString Folder)
{
	Folder.RemoveFromEnd(TEXT("/"));
	IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
	Registry.ScanPathsSynchronous({Folder}, false);
	TArray<FAssetData> Assets;
	Registry.GetAssetsByPath(FName(*Folder), Assets, true);
	TMap<FString, FString> Places;
	for (const FAssetData& A : Assets)
	{
		if (A.AssetClassPath == UAnimSequence::StaticClass()->GetClassPathName() && !Places.Contains(A.AssetName.ToString()))
		{
			Places.Add(A.AssetName.ToString(), A.PackageName.ToString());
		}
	}
	return Places;
}

void FSDCookList::AddCharacters()
{
	const sd::fight::KombatLibrary Library = FSDFiles::Library();
	// every clip there is, by name, for each folder the characters have theirs in
	TMap<FString, TMap<FString, FString>> Folders;
	for (const auto& [Id, Character] : Library.characters())
	{
		const FString Folder = UTF8_TO_TCHAR(Character.animFolder.c_str());
		if (Character.selectable && !Folders.Contains(Folder))
		{
			Folders.Add(Folder, ClipsIn(Folder));
		}
	}
	for (const auto& [Id, Character] : Library.characters())
	{
		if (!Character.selectable)
		{
			continue;
		}
		for (const std::string& Path : {Character.mesh, Character.model, Character.retargeter})
		{
			Add(UTF8_TO_TCHAR(Path.c_str()));
		}
		for (const std::string& Path : Character.wear)
		{
			Add(UTF8_TO_TCHAR(Path.c_str()));
		}
		for (const sd::fight::CharacterData::Prop& Prop : Character.props)
		{
			Add(UTF8_TO_TCHAR(Prop.mesh.c_str()));
			for (const std::string& Path : Prop.material)
			{
				Add(UTF8_TO_TCHAR(Path.c_str()));
			}
		}
		// its clips: by name, in its own folder or else in another's (as ASDFighterActor finds them), or with their whole path
		for (const std::string& Clip : Character.clips())
		{
			const FString Name = UTF8_TO_TCHAR(Clip.c_str());
			const FString* Place = Folders[UTF8_TO_TCHAR(Character.animFolder.c_str())].Find(Name);
			for (auto It = Folders.CreateConstIterator(); It && !Place; ++It)
			{
				Place = It->Value.Find(Name);
			}
			if (!Place && !Name.StartsWith(TEXT("/")))
			{
				UE_LOG(LogTemp, Warning, TEXT("[SD] clip %s of %s is nowhere to be packed"), *Name, UTF8_TO_TCHAR(Id.c_str()));
			}
			Add(Place ? *Place : Name);
		}
	}
	// the screens' stances (data/showcase.json) are clips of the same folders
	FString Showcase;
	FFileHelper::LoadFileToString(Showcase, *FSDFiles::At(TEXT("showcase.json")));
	FRegexMatcher Words(FRegexPattern(TEXT("\"([A-Za-z0-9_/]+)\"")), Showcase);
	while (Words.FindNext())
	{
		for (const TPair<FString, TMap<FString, FString>>& Folder : Folders)
		{
			if (const FString* Place = Folder.Value.Find(Words.GetCaptureGroup(1)))
			{
				Add(*Place);
				break;
			}
		}
	}
}

void FSDCookList::AddFromSource()
{
	const FString Dir = FPaths::GameSourceDir() / TEXT("Shadowbound");
	TArray<FString> Files;
	IFileManager::Get().FindFiles(Files, *(Dir / TEXT("*.cpp")), true, false);
	for (const FString& File : Files)
	{
		FString Text;
		FFileHelper::LoadFileToString(Text, *(Dir / File));
		FRegexMatcher Paths(FRegexPattern(TEXT("\"(/(?:Game|Engine)/[A-Za-z0-9_/.]*[A-Za-z0-9_])\"")), Text);
		while (Paths.FindNext())
		{
			Add(Paths.GetCaptureGroup(1));
		}
	}
}
#endif
