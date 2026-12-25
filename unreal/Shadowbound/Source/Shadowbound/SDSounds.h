#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "SDScreenWidget.h"
#include "SDSounds.generated.h"

class FSDPreload;
class UAudioComponent;
class USoundBase;
namespace sd::sound { class SoundBook; class TakePicker; struct Sound; }

// Everything that is heard: the sounds by their names and the music, all as data/sounds.json has
// them (the core's src/sound chooses the take). Whoever shows something says what is to be heard with it, from anywhere;
// the music goes on from one map to the next. How loud: the Settings page's two rows.
UCLASS()
class USDSounds : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	USDSounds();
	virtual ~USDSounds() override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	static USDSounds* Get(const UObject* WorldContext);

	// a sound ("hit_light"), Delay seconds from now
	static void Play(const UObject* From, const TCHAR* Name, float Volume = 1.f, float Pitch = 1.f, float Delay = 0.f);
	// a line of the story, recorded (its file: VoiceLine), instead of the one before; nullptr: whoever speaks stops
	void Say(const TCHAR* File);
	// what somebody in the fight is saying right now, in words (empty: nobody speaks), and how much of it shows (0 .. 1)
	FString Spoken(float& Shown) const;
	// a menu button that did something
	static void Menu(const UObject* From, ESDMenuInput Input);

	// the music of a place ("menu", "fight" ...), over from the one before; the same place again: it just goes on, unless
	// it is to be another song. Empty: silence
	void Music(const FString& Place, bool bAnother = false);
	// what a place sounds like under everything else (wind, water), so loud; empty: nothing
	void Air(const FString& Place, float Volume = 1.f);
	// the music steps back behind what goes on (1: as it is), over so many seconds
	void Duck(float To, float Seconds = 0.6f);
	// ... and behind a menu over a stopped fight, whatever else goes on
	void Behind(float Share);
	// a fight's sound heard in a menu, while the fight itself may stand still
	static void Sample(const UObject* From, const TCHAR* Name);
	// the Settings page changed how loud
	void Loudness();
	// a fight between these two: what it may play, read from the disk before it begins
	void WantAll(FSDPreload& Preload) const;
	// testing (-sdsoundlog=<file>): what was played and when, with the filmed pictures between
	void NotePicture(int32 Frame);
	// testing (-sdrecord=<name>): all that is heard, from the first filmed picture on, into Saved/BouncedWavFiles
	void EndRecording();

private:
	static constexpr float kCross = 1.2f;    // seconds one song goes over into the next
	static constexpr float kBehindLine = 0.7f;   // how loud the blows are that are begun during a killer's line
	static constexpr double kWordsStay = 0.7;    // seconds a line's words stay after its voice
	static constexpr int32 kUsual = 8;       // the Settings page's number that is as loud as it was made to be

	struct FLater
	{
		double At;
		const sd::sound::Sound* What;
		float Volume, Pitch;
		bool bMenu;
	};
	void Hear(const sd::sound::Sound* What, float Volume, float Pitch, float Delay, bool bMenu = false);
	bool Tick(float DeltaSeconds);
	USoundBase* Sound(const FString& Package);
	static float Gain(int32 Setting);
	void Note(const FString& Line);
	// many loud ones at once are pressed together instead of breaking up (once, for the whole game)
	void HoldPeaks();

	TUniquePtr<sd::sound::SoundBook> Book;
	TUniquePtr<sd::sound::TakePicker> Picker;
	UPROPERTY(Transient)
	TMap<FString, TObjectPtr<USoundBase>> Loaded;   // (nullptr: there is none)
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> Song;
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> Speaker;
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> Around;
	FString AirOf;
	float AirVolume = 0.f;
	UPROPERTY(Transient)
	TObjectPtr<class USubmixEffectDynamicsProcessorPreset> Limiter;
	TArray<FLater> Later;
	FTSTicker::FDelegateHandle Ticker;
	double Clock = 0.0;
	double LineUntil = 0.0;   // a killer's line is being spoken until then
	FString LineWords;           // ... its words, which stay a little longer than the voice
	double LineFrom = 0.0;
	FString Playing;             // whose music it is ...
	int32 SongIndex = -1;        // ... which of its songs ...
	float SongVolume = 1.f;      // ... and how loud that one is
	FString Wanted;              // (a song still being read from the disk)
	float DuckFrom = 1.f, DuckTo = 1.f, DuckNow = 1.f, DuckTime = 0.f, DuckFor = 0.f;
	float MenuShare = 1.f;
	FString LogFile, RecordAs, Lines;
	bool bRecording = false;
};
