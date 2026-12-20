#include "SDFiles.h"

#include "HAL/PlatformProcess.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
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

sd::fight::KombatLibrary FSDFiles::Library()
{
	using sd::JsonValue;
	return sd::fight::KombatLibrary::load(JsonValue::parse(Text(TEXT("kombat.json"))), JsonValue::parse(Text(TEXT("kombat_clips.json"))));
}
