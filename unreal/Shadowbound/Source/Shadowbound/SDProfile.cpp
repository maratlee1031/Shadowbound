#include "SDProfile.h"

#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "ImageUtils.h"
#include "Misc/Paths.h"
#include "SDEmblemColumn.h"
#include "SDFiles.h"
#include "SDPhoto.h"

using sd::story::PlayerRecord;

namespace
{
	const TCHAR* kFile = TEXT("Profile");
	const TCHAR* kPhotoFile = TEXT("Photo.png");
	const TCHAR* kUsual = TEXT("oni");   // nothing chosen and nothing played yet
}

USDProfile* USDProfile::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<USDProfile>() : nullptr;
}

void USDProfile::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	FSDFiles::Load(kFile, [this](const std::string& Text) { Mine = PlayerRecord::parse(Text); });
	const FString File = FSDFiles::Saved(kPhotoFile);
	if (FPaths::FileExists(File))
	{
		OwnPhoto = FImageUtils::ImportFileAsTexture2D(File);
	}
}

void USDProfile::Save() const
{
	FSDFiles::Keep(kFile, Mine.toJson());
}

FString USDProfile::Picture() const
{
	if (HasPhoto())
	{
		return FString(UTF8_TO_TCHAR(PlayerRecord::kPhoto));
	}
	// (its photo was thrown away: as if none had been chosen)
	const std::string Fighter = Mine.picture.empty() || Mine.picture == PlayerRecord::kPhoto ? Mine.favourite() : Mine.picture;
	return Fighter.empty() ? FString(kUsual) : FString(UTF8_TO_TCHAR(Fighter.c_str()));
}

void USDProfile::SetPicture(const FString& Fighter)
{
	Mine.picture = TCHAR_TO_UTF8(*Fighter);
	Save();
}

UTexture2D* USDProfile::Face()
{
	if (HasPhoto())
	{
		return OwnPhoto;
	}
	if (const FString Whose = Picture(); Whose != FaceOf)
	{
		FaceOf = Whose;
		FighterFace = USDEmblemColumn::PictureOf(Whose);
	}
	return FighterFace;
}

void USDProfile::SetPhoto(const TArray<FColor>& Pixels)
{
	OwnPhoto = FSDPhoto::Texture(Pixels, FIntPoint(FSDPhoto::kSquare, FSDPhoto::kSquare));
	if (FSDFiles::MayKeep())
	{
		FImageUtils::SaveImageByExtension(*FSDFiles::Saved(kPhotoFile), FImageView(Pixels.GetData(), FSDPhoto::kSquare, FSDPhoto::kSquare));
	}
	SetPicture(FString(UTF8_TO_TCHAR(PlayerRecord::kPhoto)));
}

void USDProfile::EndMatch(int32 Side, const FString& Fighter, const FString& Foe, const TCHAR* Against, bool bWon, int32 Run)
{
	sd::story::MatchDeeds Match = Deeds.of(Side);
	Match.fighter = TCHAR_TO_UTF8(*Fighter);
	Match.foe = TCHAR_TO_UTF8(*Foe);
	Match.against = TCHAR_TO_UTF8(Against);
	Match.won = bWon;
	Match.run = Run;
	Match.hour = FDateTime::Now().GetHour();
	const PlayerRecord Before = Mine;
	Mine.add(Match);
	New = sd::story::newTrophies(Before, Mine);
	Save();
}
