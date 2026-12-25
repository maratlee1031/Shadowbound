#include "SDFiles.h"

#include "HAL/FileManager.h"
#include "HAL/PlatformProcess.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "SDSettings.h"
#include "util/Json.h"

const FString& FSDFiles::Root()
{
#if WITH_EDITOR
	static const FString Dir = FString(UTF8_TO_TCHAR(SD_REPO_DIR)) / TEXT("data");
#else
	static const FString Dir = FString(FPlatformProcess::BaseDir()) / TEXT("data");
#endif
	return Dir;
}

FString FSDFiles::At(const FString& Name)
{
	return Root() / Name;
}

std::string FSDFiles::Text(const FString& Name)
{
	TArray<uint8> Bytes;
	if (!FFileHelper::LoadFileToArray(Bytes, *At(Name)))
	{
		throw std::runtime_error("cannot open " + std::string(TCHAR_TO_UTF8(*At(Name))));
	}
	return std::string(reinterpret_cast<const char*>(Bytes.GetData()), size_t(Bytes.Num()));
}

static FString TestSave()
{
	FString Name;
	FParse::Value(FCommandLine::Get(), TEXT("sdstorysave="), Name);
	return FPaths::GetCleanFilename(Name);
}

FString FSDFiles::Saved(const TCHAR* Name)
{
	const FString Test = TestSave();
	const FString File = FPaths::GetExtension(Name).IsEmpty() ? FString(Name) + TEXT(".json") : FString(Name);
	return FPaths::ProjectSavedDir() / (Test.IsEmpty() ? File : Test + TEXT("_") + File);
}

void FSDFiles::Load(const TCHAR* Name, TFunctionRef<void(const std::string&)> Read)
{
	const FString Path = Saved(Name);
	FString Text;
	if (!FFileHelper::LoadFileToString(Text, *Path))
	{
		return;
	}
	try
	{
		Read(TCHAR_TO_UTF8(*Text));
	}
	catch (const std::exception& E)
	{
		UE_LOG(LogTemp, Warning, TEXT("[SD] saved %s: %s"), Name, UTF8_TO_TCHAR(E.what()));
		IFileManager::Get().Copy(*(Path + TEXT(".broken")), *Path);
	}
}

bool FSDFiles::MayKeep()
{
	return !FSDSettings::IsFilmed() || !TestSave().IsEmpty();
}

void FSDFiles::Keep(const TCHAR* Name, const std::string& Text)
{
	if (!MayKeep())
	{
		return;
	}
	// written beside it first: a game that stops half way through leaves the old one whole
	const FString Path = Saved(Name), New = Path + TEXT(".new");
	if (FFileHelper::SaveStringToFile(UTF8_TO_TCHAR(Text.c_str()), *New, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		IFileManager::Get().Move(*Path, *New, true, true);
	}
}

sd::fight::KombatLibrary FSDFiles::Library()
{
	using sd::JsonValue;
	return sd::fight::KombatLibrary::load(JsonValue::parse(Text(TEXT("kombat.json"))), JsonValue::parse(Text(TEXT("kombat_clips.json"))));
}
