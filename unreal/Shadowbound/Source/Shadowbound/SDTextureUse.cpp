#include "SDTextureUse.h"

#include "Containers/Ticker.h"
#include "ContentStreaming.h"
#include "Engine/Texture2D.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "UObject/Package.h"
#include "UObject/UObjectIterator.h"

void FSDTextureUse::Start()
{
	static FSDTextureUse Use;
	if (!FParse::Value(FCommandLine::Get(), TEXT("sdtextures="), Use.File))
	{
		return;
	}
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([](float)
	{
		static int32 Frame = 0;
		if (++Frame % 4 == 0)
		{
			Use.Look();
		}
		if (Frame % 60 == 0)
		{
			Use.Write();
		}
		return true;
	}));
}

void FSDTextureUse::Look()
{
	IRenderAssetStreamingManager& Manager = IStreamingManager::Get().GetRenderAssetStreamingManager();
	MostNeeded = FMath::Max(MostNeeded, Manager.GetRequiredPoolSize());
	Pool = Manager.GetPoolSize();
	for (TObjectIterator<UTexture2D> It; It; ++It)
	{
		const FStreamableRenderResourceState& State = It->GetStreamableResourceState();
		FUse& Use = Uses.FindOrAdd(It->GetPackage()->GetFName());
		const int32 Full = FMath::Max(It->GetSizeX(), It->GetSizeY());
		const bool bStreams = It->IsStreamable() && State.IsValid();
		Use.Full = FMath::Max(Use.Full, Full);
		Use.bStreams |= bStreams;
		Use.Asked = FMath::Max(Use.Asked, bStreams ? Full >> State.LODCountToFirstLODIdx(State.NumRequestedLODs) : Full);
	}
}

void FSDTextureUse::Write() const
{
	FString Lines = FString::Printf(TEXT("# needed %lld pool %lld\n"), MostNeeded, Pool);
	for (const TPair<FName, FUse>& Each : Uses)
	{
		Lines += FString::Printf(TEXT("%s\t%d\t%d\t%d\n"), *Each.Key.ToString(), Each.Value.Full, Each.Value.Asked, Each.Value.bStreams ? 1 : 0);
	}
	FFileHelper::SaveStringToFile(Lines, *File);
}
