#include "SDTextureLimits.h"

#if WITH_EDITOR
#include "Dom/JsonObject.h"
#include "Engine/Texture.h"
#include "SDFiles.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/Package.h"
#include "UObject/UObjectGlobals.h"

FSDTextureLimits::FSDTextureLimits()
{
	FString Text;
	TSharedPtr<FJsonObject> Root;
	const TSharedPtr<FJsonObject>* Packs = nullptr;
	if (!FFileHelper::LoadFileToString(Text, *FSDFiles::At(TEXT("texture_limits.json")))
		|| !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) || !Root.IsValid()
		|| !Root->TryGetObjectField(TEXT("dropped"), Packs))
	{
		return;
	}
	for (const auto& Each : (*Packs)->Values)
	{
		Dropped.Add(FName(*FString(Each.Key)), int32(Each.Value->AsNumber()));
	}
}

void FSDTextureLimits::Limit(UObject* Loaded) const
{
	UTexture* Texture = Cast<UTexture>(Loaded);
	const int32* Layers = Texture ? Dropped.Find(Texture->GetPackage()->GetFName()) : nullptr;
	if (Layers && Texture->LODBias < *Layers)
	{
		Texture->LODBias = *Layers;
	}
}

void FSDTextureLimits::Register()
{
	static const FSDTextureLimits Limits;
	FCoreUObjectDelegates::OnAssetLoaded.AddLambda([](UObject* Loaded) { Limits.Limit(Loaded); });
	UE_LOG(LogTemp, Display, TEXT("[SD] %d textures are packed smaller"), Limits.Dropped.Num());
}
#endif
