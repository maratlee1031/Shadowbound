#include "SDSettings.h"

#include "GameFramework/GameUserSettings.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/App.h"
#include "Misc/ConfigCacheIni.h"
#include "Scalability.h"

namespace
{
	const TCHAR* kSection = TEXT("Shadowbound.Game");
	const TCHAR* kQualities[] = {TEXT("Low"), TEXT("Medium"), TEXT("High"), TEXT("Epic")};
	const float kFrameRates[] = {30.f, 60.f, 120.f, 144.f, 0.f};   // (0: no limit)
	constexpr float kUsualFrameRate = 60.f;                        // the fight itself goes on 60 times a second
	const EWindowMode::Type kWindows[] = {EWindowMode::WindowedFullscreen, EWindowMode::Fullscreen, EWindowMode::Windowed};
	const TCHAR* kWindowNames[] = {TEXT("Borderless"), TEXT("Fullscreen"), TEXT("Window")};

	// one level for the whole picture. ApplySettings alone leaves the picture as it was here: the levels have to be put
	// through by hand
	void UseQuality(UGameUserSettings* E, int32 Level)
	{
		E->SetOverallScalabilityLevel(Level);
		Scalability::FQualityLevels Levels = Scalability::GetQualityLevels();
		Levels.SetFromSingleQualityLevel(Level);
		Scalability::SetQualityLevels(Levels, true);
	}

	int32 Around(int32 Value, int32 Step, int32 Count) { return ((Value + Step) % Count + Count) % Count; }
}

FSDSettings& FSDSettings::Get()
{
	static FSDSettings Instance;
	return Instance;
}

UGameUserSettings* FSDSettings::Engine() { return UGameUserSettings::GetGameUserSettings(); }

void FSDSettings::Begin()
{
	int32 Version = 0;
	if (GConfig)
	{
		GConfig->GetInt(kSection, TEXT("Version"), Version, GGameUserSettingsIni);
		GConfig->GetBool(kSection, TEXT("Rumble"), bRumble, GGameUserSettingsIni);
		GConfig->GetBool(kSection, TEXT("TutorialOffered"), bTutorialOffered, GGameUserSettingsIni);
		GConfig->GetInt(kSection, TEXT("CpuLevel"), LastCpuLevel, GGameUserSettingsIni);
	}
	// (a filmed run keeps its own size, pace and full quality)
	if (Version > 0 || FApp::IsBenchmarking() || !Engine())
	{
		return;
	}
	PickQuality();
}

void FSDSettings::PickQuality()
{
	UGameUserSettings* E = Engine();
	E->RunHardwareBenchmark();
	E->ApplyHardwareBenchmarkResults();
	// one level for everything (the benchmark gives each part of the picture its own): the lowest of the main ones
	// ... and never the highest: it costs a lot more for little to see, and keeps the graphics card at full load. Whoever
	// wants it picks it on the Settings page
	const int32 Level = FMath::Clamp(FMath::Min3(E->GetGlobalIlluminationQuality(), E->GetShadowQuality(), E->GetPostProcessingQuality()), 0, 2);
	UseQuality(E, Level);
	E->SetFrameRateLimit(kUsualFrameRate);
	E->SetVSyncEnabled(false);
	E->ApplySettings(false);
	UE_LOG(LogTemp, Log, TEXT("[SD] the first start: quality %s for this computer (CPU %.0f, GPU %.0f)"), kQualities[Level],
		E->GetLastCPUBenchmarkResult(), E->GetLastGPUBenchmarkResult());
	Save();
}

const TCHAR* FSDSettings::NameOf(ERow Row)
{
	static const TCHAR* const Names[] = {TEXT("Picture quality"), TEXT("Resolution"), TEXT("Display"), TEXT("Frame rate limit"),
		TEXT("Vertical sync"), TEXT("Controller vibration")};
	return Names[int32(Row)];
}

TArray<FIntPoint> FSDSettings::Resolutions() const
{
	TArray<FIntPoint> All;
	UKismetSystemLibrary::GetSupportedFullscreenResolutions(All);
	All.RemoveAll([](const FIntPoint& R) { return R.Y < 720; });
	All.AddUnique(Engine()->GetScreenResolution());
	All.Sort([](const FIntPoint& A, const FIntPoint& B) { return A.X != B.X ? A.X < B.X : A.Y < B.Y; });
	return All;
}

FString FSDSettings::ValueOf(ERow Row) const
{
	const UGameUserSettings* E = Engine();
	if (!E)
	{
		return FString();
	}
	switch (Row)
	{
	case ERow::Quality:
	{
		const int32 Level = E->GetOverallScalabilityLevel();
		return Level >= 0 && Level < 4 ? kQualities[Level] : TEXT("Custom");
	}
	case ERow::Resolution:
	{
		const FIntPoint R = E->GetFullscreenMode() == EWindowMode::WindowedFullscreen ? E->GetDesktopResolution() : E->GetScreenResolution();
		return FString::Printf(TEXT("%d x %d"), R.X, R.Y);
	}
	case ERow::Window:
		for (int32 i = 0; i < UE_ARRAY_COUNT(kWindows); ++i)
			if (kWindows[i] == E->GetFullscreenMode()) return kWindowNames[i];
		return FString();
	case ERow::FrameRate: return E->GetFrameRateLimit() > 0.f ? FString::FromInt(FMath::RoundToInt(E->GetFrameRateLimit())) : FString(TEXT("No limit"));
	case ERow::VSync: return E->IsVSyncEnabled() ? TEXT("On") : TEXT("Off");
	case ERow::Rumble: return bRumble ? TEXT("On") : TEXT("Off");
	default: return FString();
	}
}

void FSDSettings::Change(ERow Row, int32 Step)
{
	UGameUserSettings* E = Engine();
	if (!E)
	{
		return;
	}
	switch (Row)
	{
	case ERow::Quality:
		UseQuality(E, Around(FMath::Clamp(E->GetOverallScalabilityLevel(), 0, 3), Step, 4));
		break;
	case ERow::Resolution:
	{
		if (E->GetFullscreenMode() == EWindowMode::WindowedFullscreen)
		{
			return;   // (borderless is always the desktop's)
		}
		const TArray<FIntPoint> All = Resolutions();
		E->SetScreenResolution(All[Around(All.IndexOfByKey(E->GetScreenResolution()), Step, All.Num())]);
		break;
	}
	case ERow::Window:
	{
		int32 Now = 0;
		for (int32 i = 0; i < UE_ARRAY_COUNT(kWindows); ++i)
			if (kWindows[i] == E->GetFullscreenMode()) Now = i;
		E->SetFullscreenMode(kWindows[Around(Now, Step, UE_ARRAY_COUNT(kWindows))]);
		if (E->GetFullscreenMode() != EWindowMode::Windowed)
		{
			E->SetScreenResolution(E->GetDesktopResolution());
		}
		else if (E->GetScreenResolution() == E->GetDesktopResolution())
		{
			E->SetScreenResolution(FIntPoint(1280, 720));   // (a window as big as the desktop would not fit on it)
		}
		break;
	}
	case ERow::FrameRate:
	{
		int32 Now = 1;
		for (int32 i = 0; i < UE_ARRAY_COUNT(kFrameRates); ++i)
			if (FMath::IsNearlyEqual(kFrameRates[i], E->GetFrameRateLimit(), 0.5f)) Now = i;
		E->SetFrameRateLimit(kFrameRates[Around(Now, Step, UE_ARRAY_COUNT(kFrameRates))]);
		break;
	}
	case ERow::VSync: E->SetVSyncEnabled(!E->IsVSyncEnabled()); break;
	case ERow::Rumble: bRumble = !bRumble; break;
	default: return;
	}
	E->ApplySettings(false);
	Save();
}

void FSDSettings::ResetToDefault()
{
	if (Engine())
	{
		Engine()->SetFullscreenMode(EWindowMode::WindowedFullscreen);
		Engine()->SetScreenResolution(Engine()->GetDesktopResolution());
		bRumble = true;
		PickQuality();
	}
}

void FSDSettings::SetTutorialOffered()
{
	bTutorialOffered = true;
	Save();
}

void FSDSettings::SetCpuLevel(int32 Level)
{
	LastCpuLevel = Level;
	Save();
}

void FSDSettings::Save() const
{
	if (!GConfig || FApp::IsBenchmarking())
	{
		return;
	}
	GConfig->SetInt(kSection, TEXT("Version"), 1, GGameUserSettingsIni);
	GConfig->SetBool(kSection, TEXT("Rumble"), bRumble, GGameUserSettingsIni);
	GConfig->SetBool(kSection, TEXT("TutorialOffered"), bTutorialOffered, GGameUserSettingsIni);
	GConfig->SetInt(kSection, TEXT("CpuLevel"), LastCpuLevel, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}
