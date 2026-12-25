#include "SDGameInstance.h"
#include "SDFiles.h"
#include "SDLoadingScreen.h"
#include "SDSettings.h"

#include "Containers/Ticker.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "SDCoreIncludes.h"
#include "Materials/MaterialParameterCollection.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/UObjectIterator.h"

TArray<FSDPropInfo> FSDPropInfo::Of(const sd::fight::CharacterData& Character)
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
		Prop.Pommel = FVector(P.pommel[0], P.pommel[1], P.pommel[2]);
		Prop.Guard = FVector(P.guard[0], P.guard[1], P.guard[2]);
		Prop.Down = P.down;
		Prop.Below = P.below;
		Prop.Hold = UTF8_TO_TCHAR(P.hold.c_str());
		for (const std::string& Word : P.material)
		{
			Prop.Material.Add(UTF8_TO_TCHAR(Word.c_str()));
		}
		Out.Add(Prop);
	}
	for (const std::string& Model : Character.wear)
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
			const sd::fight::KombatLibrary Library = FSDFiles::Library();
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
				Info.ModelPath = UTF8_TO_TCHAR(Character.model.c_str());
				Info.RetargeterPath = UTF8_TO_TCHAR(Character.retargeter.c_str());
				Info.AnimFolder = UTF8_TO_TCHAR(Character.animFolder.c_str());
				Info.IdleClip = UTF8_TO_TCHAR(Character.idle.clip.c_str());
				Info.Scale = float(Character.meshScale);
				Info.bCloth = Character.cloth;
				for (const std::string& Word : Character.hideMaterials)
				{
					Info.HideMaterials.Add(UTF8_TO_TCHAR(Word.c_str()));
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
	}
	return TEXT("/Game/SD/Maps/Arena");
}

void USDGameInstance::OpenScreen(ESDScreen Screen)
{
	UGameplayStatics::OpenLevel(this, FName(MapOf(Screen)));
}

void USDGameInstance::Init()
{
	FSDSettings::Get().Begin();   // (before the parts of the game that Init makes: they ask it)
	Super::Init();
	Setup.CpuLevel = FSDSettings::Get().CpuLevel();
	Loading = MakeShared<FSDLoadingScreen>();
	Loading->Start(this);
	BeforeCleaning = FCoreUObjectDelegates::GetPreGarbageCollectDelegate().AddUObject(this, &USDGameInstance::KeepSharedLooks);
#if !UE_BUILD_SHIPPING
	// (testing, whatever screen it is on: -sdquitafter=S closes the game properly after S seconds, so no run is ever left
	// waiting; -sdagain=S goes back to the select screen every S seconds, as leaving a match does)
	float QuitAfter = 0.f, Again = 0.f;
	FParse::Value(FCommandLine::Get(), TEXT("sdquitafter="), QuitAfter);
	FParse::Value(FCommandLine::Get(), TEXT("sdagain="), Again);
	if (QuitAfter > 0.f)
	{
		TestTickers.Add(FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([](float)
		{
			FPlatformMisc::RequestExit(false, TEXT("SD time is up"));
			return false;
		}), QuitAfter));
	}
	if (Again > 0.f)
	{
		TestTickers.Add(FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this](float)
		{
			OpenScreen(ESDScreen::Select);
			return true;
		}), Again));
	}
#endif
}

void USDGameInstance::KeepSharedLooks()
{
#if !UE_BUILD_SHIPPING
	static const bool bOff = FParse::Param(FCommandLine::Get(), TEXT("sdloselooks"));   // (testing: as it was before)
	if (bOff)
	{
		return;
	}
#endif
	for (TObjectIterator<UMaterialParameterCollection> It; It; ++It)
	{
		if (!It->IsTemplate() && !SharedLooks.Contains(*It))
		{
			SharedLooks.Add(*It);
			UE_LOG(LogTemp, Log, TEXT("[SD] kept: %s (id %s)"), *It->GetPathName(), *It->StateId.ToString());
		}
	}
}

void USDGameInstance::Shutdown()
{
	FCoreUObjectDelegates::GetPreGarbageCollectDelegate().Remove(BeforeCleaning);
	for (const FTSTicker::FDelegateHandle& Ticker : TestTickers)
	{
		FTSTicker::RemoveTicker(Ticker);
	}
	TestTickers.Reset();
	if (Loading)
	{
		Loading->Stop();
	}
	Super::Shutdown();
}

USDGameInstance* USDGameInstance::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? Cast<USDGameInstance>(World->GetGameInstance()) : nullptr;
}
