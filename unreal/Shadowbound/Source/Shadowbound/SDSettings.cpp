#include "SDSettings.h"

#include "GameFramework/GameUserSettings.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Parse.h"
#include "Scalability.h"
#include "SDControls.h"
#include "SDCoreIncludes.h"

namespace
{
	const TCHAR* kSection = TEXT("Shadowbound.Game");
	const TCHAR* kQualities[] = {TEXT("Low"), TEXT("Medium"), TEXT("High"), TEXT("Epic")};
	const float kFrameRates[] = {30.f, 60.f, 120.f, 144.f, 0.f};   // (0: no limit)
	constexpr float kUsualFrameRate = 60.f;                        // the fight itself goes on 60 times a second
	constexpr int32 kFilmed = 2;                                   // the quality of a filmed run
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

	// What stands before and behind a close shot is out of focus at every quality (the engine's two lower ones leave that
	// out). A fight's own view has no such focus: there it costs nothing
	void KeepFocus()
	{
		const TPair<const TCHAR*, float> Lens[] = {
			{TEXT("r.DepthOfFieldQuality"), 2.f}, {TEXT("r.DOF.Gather.ResolutionDivisor"), 2.f}, {TEXT("r.DOF.Gather.AccumulatorQuality"), 1.f},
			{TEXT("r.DOF.Gather.PostfilterMethod"), 1.f}, {TEXT("r.DOF.Gather.RingCount"), 4.f}, {TEXT("r.DOF.Scatter.ForegroundCompositing"), 1.f},
			{TEXT("r.DOF.Scatter.BackgroundCompositing"), 2.f}, {TEXT("r.DOF.Recombine.Quality"), 1.f}, {TEXT("r.DOF.TemporalAAQuality"), 1.f},
			{TEXT("r.DOF.Kernel.MaxForegroundRadius"), 0.025f}, {TEXT("r.DOF.Kernel.MaxBackgroundRadius"), 0.025f}};
		for (const auto& One : Lens)
		{
			if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(One.Key))
			{
				Var->Set(One.Value, ECVF_SetByCode);
			}
		}
	}

	int32 Around(int32 Value, int32 Step, int32 Count) { return ((Value + Step) % Count + Count) % Count; }
}

FSDSettings& FSDSettings::Get()
{
	static FSDSettings Instance;
	return Instance;
}

bool FSDSettings::IsFilmed()
{
	// (-sdfilmed: one with its sound, which the engine leaves out of its own benchmark mode)
	static const bool bFilmed = FApp::IsBenchmarking() || FParse::Param(FCommandLine::Get(), TEXT("sdfilmed"));
	return bFilmed;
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
		GConfig->GetInt(kSection, TEXT("Music"), Music, GGameUserSettingsIni);
		GConfig->GetInt(kSection, TEXT("Sound"), Sound, GGameUserSettingsIni);
		GConfig->GetString(kSection, TEXT("Name1"), Name, GGameUserSettingsIni);
	}
	FParse::Value(FCommandLine::Get(), TEXT("sdname="), Name, false);   // (testing)
	Name = UTF8_TO_TCHAR(sd::net::tidyName(TCHAR_TO_UTF8(*Name)).c_str());
	KeepFocus();
	const bool bFilmed = IsFilmed();
	if (bFilmed || FParse::Param(FCommandLine::Get(), TEXT("sdnosave")))
	{
		// a filmed run or a test leaves the player's settings file as it is (the engine writes the picture's levels by itself)
		if (FConfigFile* File = GConfig ? GConfig->FindConfigFile(GGameUserSettingsIni) : nullptr)
		{
			File->NoSave = true;
		}
	}
	if (bFilmed && Engine())
	{
		UseQuality(Engine(), kFilmed);
	}
	// (a filmed run keeps its own size, pace and full quality)
	if (Version > 0 || IsFilmed() || !Engine())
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
		TEXT("Vertical sync"), TEXT("Controller vibration"), TEXT("Music volume"), TEXT("Sound volume")};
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
	case ERow::Music: return Music > 0 ? FString::FromInt(Music) : FString(TEXT("Off"));
	case ERow::Sound: return Sound > 0 ? FString::FromInt(Sound) : FString(TEXT("Off"));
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
	case ERow::Music:
	case ERow::Sound:
	{
		int32& Volume = Row == ERow::Music ? Music : Sound;
		Volume = FMath::Clamp(Volume + Step, 0, kLoudest);
		Save();
		return;   // (nothing of the picture's)
	}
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
		Music = Sound = kUsualVolume;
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

void FSDSettings::SetPlayerName(const FString& NewName)
{
	Name = UTF8_TO_TCHAR(sd::net::tidyName(TCHAR_TO_UTF8(*NewName)).c_str());
	Save();
}

FString FSDSettings::Called(int32 Side) const
{
	if (Side != kMe && Side != FSDControls::Get().HomeSide())
	{
		return TEXT("GUEST");
	}
	return Name.IsEmpty() ? FString(TEXT("PLAYER")) : Name.ToUpper();
}

void FSDSettings::Save() const
{
	if (!GConfig || IsFilmed())
	{
		return;
	}
	GConfig->SetInt(kSection, TEXT("Version"), 1, GGameUserSettingsIni);
	GConfig->SetBool(kSection, TEXT("Rumble"), bRumble, GGameUserSettingsIni);
	GConfig->SetBool(kSection, TEXT("TutorialOffered"), bTutorialOffered, GGameUserSettingsIni);
	GConfig->SetInt(kSection, TEXT("CpuLevel"), LastCpuLevel, GGameUserSettingsIni);
	GConfig->SetInt(kSection, TEXT("Music"), Music, GGameUserSettingsIni);
	GConfig->SetInt(kSection, TEXT("Sound"), Sound, GGameUserSettingsIni);
	GConfig->SetString(kSection, TEXT("Name1"), *Name, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}
