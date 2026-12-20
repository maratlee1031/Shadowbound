#include "SDStageWarmup.h"

#include "ContentStreaming.h"
#include "ShaderCompiler.h"
#if WITH_EDITOR
#include "AssetCompilingManager.h"
#endif

void FSDStageWarmup::Start()
{
	Drawn = 0.f;
	bSaid = false;
}

void FSDStageWarmup::Advance(float DeltaSeconds)
{
	if (Drawn >= 0.f)
	{
		Drawn += DeltaSeconds;
	}
}

int32 FSDStageWarmup::StillLoading()
{
	int32 Count = IStreamingManager::Get().GetNumWantingResources();
	if (GShaderCompilingManager)
	{
		Count += GShaderCompilingManager->GetNumRemainingJobs();
	}
#if WITH_EDITOR
	Count += FAssetCompilingManager::Get().GetNumRemainingAssets();
#endif
	return Count;
}

bool FSDStageWarmup::IsReady() const
{
	if (Drawn < 0.f)
	{
		return true;
	}
	if (Drawn < kSettle)
	{
		return false;
	}
	const int32 Loading = StillLoading();
	const bool bReady = Loading == 0 || Drawn >= kMaxWait;
	if (bReady && !bSaid)
	{
		bSaid = true;
		UE_LOG(LogTemp, Log, TEXT("[SD] stage ready after %.1f s behind the black (%d parts still loading)"), Drawn, Loading);
	}
	return bReady;
}
