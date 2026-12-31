#include "SDPreload.h"

#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/StreamableManager.h"
#include "Engine/Texture.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "PipelineStateCache.h"

int32 FSDPreload::Loading = 0;

namespace
{
	FStreamableManager& Streamer()
	{
		static FStreamableManager Manager;
		return Manager;
	}

	// what a model is drawn in
	TArray<UMaterialInterface*> MaterialsOf(const UObject* Asset)
	{
		TArray<UMaterialInterface*> Out;
		if (const USkeletalMesh* Body = Cast<USkeletalMesh>(Asset))
		{
			for (const FSkeletalMaterial& M : Body->GetMaterials()) Out.Add(M.MaterialInterface);
		}
		else if (const UStaticMesh* Prop = Cast<UStaticMesh>(Asset))
		{
			for (const FStaticMaterial& M : Prop->GetStaticMaterials()) Out.Add(M.MaterialInterface);
		}
		return Out;
	}
}

FSDPreload::~FSDPreload()
{
	if (Step != EStep::Collecting && Step != EStep::Ready)
	{
		--Loading;
	}
	if (Handle)
	{
		Handle->ReleaseHandle();
	}
	for (const TWeakObjectPtr<UTexture>& T : Textures)
	{
		if (UTexture* Texture = T.Get())
		{
			Texture->SetForceMipLevelsToBeResident(0.f);
		}
	}
}

void FSDPreload::Want(const FString& Path)
{
	FString Package = Path, Name;
	if (!Path.Split(TEXT("."), &Package, &Name))
	{
		Name = FPackageName::GetShortName(Path);
	}
	if (!Path.IsEmpty() && FPackageName::DoesPackageExist(Package))
	{
		Paths.Add(FSoftObjectPath(Package + TEXT(".") + Name));
	}
}

void FSDPreload::Go(EStep Next)
{
	Step = Next;
	Since = FPlatformTime::Seconds();
	Frames = 0;
	if (Step == EStep::Ready)
	{
		--Loading;
		UE_LOG(LogTemp, Display, TEXT("[SD] %d things ready after %.1f s (%d textures)"), Paths.Num(), Since - Began, Textures.Num());
	}
}

void FSDPreload::Start(TFunction<void()> InShow, TFunction<void()> InPutAway)
{
	if (Step != EStep::Collecting)
	{
		return;
	}
	Show = MoveTemp(InShow);
	PutAway = MoveTemp(InPutAway);
	++Loading;
	Began = FPlatformTime::Seconds();
	Go(EStep::Reading);
	Handle = Streamer().RequestAsyncLoad(Paths.Array(), FStreamableDelegate(), FStreamableManager::AsyncLoadHighPriority);
	// a filmed run has no black to wait behind, and must be the same each time: all of it at once, nothing drawn ahead
	if (FParse::Param(FCommandLine::Get(), TEXT("sdnoloading")))
	{
		if (Handle)
		{
			Handle->WaitUntilComplete();
		}
		Sharpen();
		Go(EStep::Ready);
	}
}

void FSDPreload::Advance()
{
	++Frames;
	switch (Step)
	{
	case EStep::Reading:
		if (!Handle || Handle->HasLoadCompletedOrStalled() || Handle->WasCanceled())
		{
			Sharpen();
			Go(EStep::Sharpening);
		}
		break;
	case EStep::Sharpening:
		if (IsSharp() || FPlatformTime::Seconds() - Since > kSharpenFor)
		{
			if (Show)
			{
				Show();
			}
			Go(Show ? EStep::Showing : EStep::Ready);
		}
		break;
	case EStep::Showing:
		// (its shaders are made in the background: what was drawn is only ready once none is still being made)
		if (Frames >= kShownFrames && (PipelineStateCache::NumActivePrecacheRequests() == 0 || FPlatformTime::Seconds() - Since > kShadersFor))
		{
			if (PutAway)
			{
				PutAway();
			}
			Go(EStep::Ready);
		}
		break;
	default: break;
	}
}

void FSDPreload::Sharpen()
{
	TArray<UObject*> Loaded;
	if (Handle)
	{
		Handle->GetLoadedAssets(Loaded);
	}
	for (const UObject* Asset : Loaded)
	{
		for (const UMaterialInterface* Look : MaterialsOf(Asset))
		{
			TArray<UTexture*> Used;
			if (Look)
			{
				Look->GetUsedTextures(Used);
			}
			for (UTexture* T : Used)
			{
				if (T && T->IsStreamable() && !Textures.Contains(T))
				{
					T->SetForceMipLevelsToBeResident(kKeepSharp);
					Textures.Add(T);
				}
			}
		}
	}
}

bool FSDPreload::IsSharp() const
{
	for (const TWeakObjectPtr<UTexture>& T : Textures)
	{
		UTexture* Texture = T.Get();
		if (Texture && !Texture->IsFullyStreamedIn())
		{
			return false;
		}
	}
	return true;
}
