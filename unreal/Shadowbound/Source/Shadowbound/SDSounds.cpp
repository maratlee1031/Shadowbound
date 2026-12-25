#include "SDSounds.h"

#include "AudioMixerBlueprintLibrary.h"
#include "SubmixEffects/AudioMixerSubmixEffectDynamicsProcessor.h"
#include "Components/AudioComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "SDCoreIncludes.h"
#include "SDFiles.h"
#include "SDPreload.h"
#include "SDSettings.h"
#include "Sound/SoundBase.h"
#include "UObject/Package.h"

USDSounds::USDSounds() = default;
USDSounds::~USDSounds() = default;

void USDSounds::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	try
	{
		Book = MakeUnique<sd::sound::SoundBook>(sd::sound::SoundBook::parse(FSDFiles::Text(TEXT("sounds.json"))));
	}
	catch (const std::exception& Error)
	{
		// (a game without sounds is still a game)
		UE_LOG(LogTemp, Error, TEXT("[SD] data/sounds.json: %s"), UTF8_TO_TCHAR(Error.what()));
		Book = MakeUnique<sd::sound::SoundBook>();
	}
	Picker = MakeUnique<sd::sound::TakePicker>();
	FParse::Value(FCommandLine::Get(), TEXT("sdsoundlog="), LogFile);
	FParse::Value(FCommandLine::Get(), TEXT("sdrecord="), RecordAs);
	Ticker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &USDSounds::Tick));
}

void USDSounds::Deinitialize()
{
	EndRecording();
	FTSTicker::GetCoreTicker().RemoveTicker(Ticker);
	Super::Deinitialize();
}

USDSounds* USDSounds::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<USDSounds>() : nullptr;
}

void USDSounds::Play(const UObject* From, const TCHAR* Name, float Volume, float Pitch, float Delay)
{
	if (USDSounds* All = Get(From))
	{
		All->Hear(All->Book->sound(TCHAR_TO_UTF8(Name)), Volume, Pitch, Delay);
	}
}

void USDSounds::Say(const TCHAR* File)
{
	if (Speaker)
	{
		Speaker->FadeOut(0.15f, 0.f);
		Speaker = nullptr;
	}
	if (!File)
	{
		return;
	}
	const float Loud = Gain(FSDSettings::Get().SoundVolume());
	Note(FString::Printf(TEXT("%.4f sound %s %.3f 1.000"), Clock, File, Loud));
	if (USoundBase* Wave = Loud > 0.f ? Sound(File) : nullptr)
	{
		Speaker = UGameplayStatics::SpawnSound2D(GetGameInstance(), Wave, Loud);
	}
}

void USDSounds::Menu(const UObject* From, ESDMenuInput Input)
{
	if (USDSounds* All = Get(From))
	{
		const char* Name = Input == ESDMenuInput::Confirm ? "ui_confirm" : Input == ESDMenuInput::Back ? "ui_back"
			: Input == ESDMenuInput::PrevTab || Input == ESDMenuInput::NextTab ? "ui_tab" : "ui_move";
		All->Hear(All->Book->sound(Name), 1.f, 1.f, 0.f, true);
	}
}

void USDSounds::Sample(const UObject* From, const TCHAR* Name)
{
	if (USDSounds* All = Get(From))
	{
		All->Hear(All->Book->sound(TCHAR_TO_UTF8(Name)), 1.f, 1.f, 0.f, true);
	}
}

float USDSounds::Gain(int32 Setting)
{
	return FMath::Pow(FMath::Clamp(Setting, 0, 10) / float(kUsual), 1.7f);
}

USoundBase* USDSounds::Sound(const FString& Package)
{
	if (const TObjectPtr<USoundBase>* Known = Loaded.Find(Package))
	{
		return *Known;
	}
	USoundBase* Found = FPackageName::DoesPackageExist(Package)
		? LoadObject<USoundBase>(nullptr, *(Package + TEXT(".") + FPackageName::GetShortName(Package))) : nullptr;
	Loaded.Add(Package, Found);
	return Found;
}

void USDSounds::Hear(const sd::sound::Sound* What, float Volume, float Pitch, float Delay, bool bMenu)
{
	if (!What)
	{
		return;
	}
	if (Delay > 0.f)
	{
		Later.Add({Clock + Delay, What, Volume, Pitch, bMenu});
		return;
	}
	const std::optional<sd::sound::Take> Take = Picker->pick(*What, Clock, FMath::FRand(), FMath::FRand());
	if (!Take)
	{
		return;
	}
	const FString File = UTF8_TO_TCHAR(Take->file->c_str());
	// (a killer's line over an execution: the blows begun meanwhile step back for it)
	const bool bLine = !What->words.empty();
	const float Aside = !bLine && !bMenu && Clock < LineUntil ? kBehindLine : 1.f;
	const float Loud = float(Take->volume) * Volume * Aside * Gain(FSDSettings::Get().SoundVolume());
	const float High = float(Take->pitch) * Pitch;
	Note(FString::Printf(TEXT("%.4f sound %s %.3f %.3f"), Clock, *File, Loud, High));
	USoundBase* Wave = Sound(File);
	if (bLine)
	{
		// (its words show with the sound off too, or with its recording missing)
		LineWords = UTF8_TO_TCHAR(What->words.c_str());
		LineFrom = Clock;
		LineUntil = Clock + (Wave ? Wave->GetDuration() : 0.8f + 0.055f * LineWords.Len());
	}
	if (Wave && Loud > 0.f)
	{
		// (a paused fight is silent, its menu is not)
		UGameplayStatics::PlaySound2D(GetGameInstance(), Wave, Loud, High, 0.f, nullptr, nullptr, bMenu);
	}
}

FString USDSounds::Spoken(float& Shown) const
{
	constexpr double kIn = 0.12, kOut = 0.3;
	const double Until = LineUntil + kWordsStay;
	Shown = LineWords.IsEmpty() ? 0.f : float(FMath::Clamp(FMath::Min((Clock - LineFrom) / kIn, (Until - Clock) / kOut), 0.0, 1.0));
	return Shown > 0.f ? LineWords : FString();
}

void USDSounds::Music(const FString& Place, bool bAnother)
{
	const std::vector<sd::sound::Song>& Songs = Book->songs(TCHAR_TO_UTF8(*Place));
	if (Place == Playing && (!bAnother || Songs.size() < 2))
	{
		return;
	}
	Playing = Place;
	Wanted.Empty();
	if (Song)
	{
		Song->FadeOut(kCross, 0.f);
		Song = nullptr;
	}
	if (Songs.empty())
	{
		return;
	}
	// any of them but the one before
	const int32 Count = int32(Songs.size());
	const int32 Before = SongIndex;
	SongIndex = FMath::RandRange(0, Count - 1);
	if (Count > 1 && SongIndex == Before)
	{
		SongIndex = (SongIndex + 1) % Count;
	}
	SongVolume = float(Songs[SongIndex].volume);
	Wanted = UTF8_TO_TCHAR(Songs[SongIndex].file.c_str());
	if (!FPackageName::DoesPackageExist(Wanted))
	{
		Wanted.Empty();
		return;
	}
	// (read while the game goes on: a song is big)
	LoadPackageAsync(Wanted, FLoadPackageAsyncDelegate::CreateWeakLambda(this, [this](const FName& Name, UPackage* Package, EAsyncLoadingResult::Type)
	{
		if (Name.ToString() != Wanted || !Package)
		{
			return;   // (another one is wanted by now)
		}
		Note(FString::Printf(TEXT("%.4f music %s %.3f"), Clock, *Wanted, SongVolume * DuckNow * Gain(FSDSettings::Get().MusicVolume())));
		USoundBase* Wave = FindObject<USoundBase>(Package, *FPackageName::GetShortName(Wanted));
		Wanted.Empty();
		HoldPeaks();
		Song = Wave ? UGameplayStatics::CreateSound2D(GetGameInstance(), Wave, 1.f, 1.f, 0.f, nullptr, true, false) : nullptr;
		if (Song)
		{
			Song->bIsUISound = true;   // (it goes on while the fight is stopped)
			Loudness();
			Song->FadeIn(0.4f);
		}
	}));
}

void USDSounds::Air(const FString& Place, float Volume)
{
	const std::vector<sd::sound::Song>& Airs = Book->songs(TCHAR_TO_UTF8(*Place));
	if (Place != AirOf)
	{
		AirOf = Place;
		AirVolume = -1.f;
		if (Around)
		{
			Around->FadeOut(kCross, 0.f);
			Around = nullptr;
		}
		if (USoundBase* Wave = Airs.empty() ? nullptr : Sound(UTF8_TO_TCHAR(Airs[0].file.c_str())))
		{
			Around = UGameplayStatics::SpawnSound2D(GetGameInstance(), Wave, 0.0001f, 1.f, 0.f, nullptr, true, false);
		}
	}
	const float Loud = Airs.empty() ? 0.f : Volume * float(Airs[0].volume) * Gain(FSDSettings::Get().SoundVolume());
	if (!Airs.empty() && Loud != AirVolume)
	{
		AirVolume = Loud;
		Note(FString::Printf(TEXT("%.4f air %s %.3f"), Clock, UTF8_TO_TCHAR(Airs[0].file.c_str()), Loud));   // (a run without loudspeakers too)
		if (Around)
		{
			Around->AdjustVolume(kCross, FMath::Max(0.0001f, Loud));   // (0 would end it)
		}
	}
}

void USDSounds::Loudness()
{
	if (Song)
	{
		Song->SetVolumeMultiplier(FMath::Max(0.0001f, SongVolume * DuckNow * MenuShare * Gain(FSDSettings::Get().MusicVolume())));   // (0 would end it)
	}
}

void USDSounds::Behind(float Share)
{
	if (MenuShare != Share)
	{
		MenuShare = Share;
		Loudness();
	}
}

void USDSounds::Duck(float To, float Seconds)
{
	if (To != DuckTo)
	{
		DuckFrom = DuckNow;
		DuckTo = To;
		DuckTime = 0.f;
		DuckFor = FMath::Max(0.01f, Seconds);
		Note(FString::Printf(TEXT("%.4f duck %.3f %.3f"), Clock, To, DuckFor));
	}
}

bool USDSounds::Tick(float DeltaSeconds)
{
	Clock += DeltaSeconds;
	if (const UWorld* World = GetGameInstance()->GetWorld(); World && World->IsPaused())
	{
		// (the voice waits with the fight, and so do its words)
		LineFrom += DeltaSeconds;
		LineUntil += DeltaSeconds;
	}
	if (DuckNow != DuckTo)
	{
		DuckTime += DeltaSeconds;
		DuckNow = FMath::Lerp(DuckFrom, DuckTo, FMath::Min(1.f, DuckTime / DuckFor));
		Loudness();
	}
	for (int32 i = Later.Num() - 1; i >= 0; --i)
	{
		if (Later[i].At <= Clock)
		{
			const FLater Now = Later[i];
			Later.RemoveAt(i);
			Hear(Now.What, Now.Volume, Now.Pitch, 0.f, Now.bMenu);
		}
	}
	return true;
}

void USDSounds::HoldPeaks()
{
	if (Limiter)
	{
		return;
	}
	Limiter = NewObject<USubmixEffectDynamicsProcessorPreset>(this);
	FSubmixEffectDynamicsProcessorSettings S;
	S.DynamicsProcessorType = ESubmixEffectDynamicsProcessorType::Limiter;
	S.LinkMode = ESubmixEffectDynamicsChannelLinkMode::Peak;
	S.ThresholdDb = -1.f;
	S.KneeBandwidthDb = 1.f;
	S.AttackTimeMsec = 1.f;
	S.ReleaseTimeMsec = 60.f;
	Limiter->SetSettings(S);
	UAudioMixerBlueprintLibrary::AddMasterSubmixEffect(this, Limiter);
}

void USDSounds::WantAll(FSDPreload& Preload) const
{
	for (const std::string& File : Book->soundFiles())
	{
		Preload.Want(UTF8_TO_TCHAR(File.c_str()));
	}
}

void USDSounds::Note(const FString& Line)
{
	if (!LogFile.IsEmpty())
	{
		Lines += Line + LINE_TERMINATOR;
		FFileHelper::SaveStringToFile(Lines, *LogFile);
	}
}

void USDSounds::NotePicture(int32 Frame)
{
	if (!RecordAs.IsEmpty() && !bRecording)
	{
		bRecording = true;
		UAudioMixerBlueprintLibrary::StartRecordingOutput(GetGameInstance(), 120.f);
	}
	if (!LogFile.IsEmpty())
	{
		Note(FString::Printf(TEXT("%.4f picture %d"), Clock, Frame));
	}
}

void USDSounds::EndRecording()
{
	if (bRecording)
	{
		bRecording = false;
		UAudioMixerBlueprintLibrary::StopRecordingOutput(GetGameInstance(), EAudioRecordingExportType::WavFile, RecordAs, FString());
	}
}
