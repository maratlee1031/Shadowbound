#pragma once

#include "CoreMinimal.h"

class UGameUserSettings;

// The player's settings: the picture's (kept by the engine's own UGameUserSettings), the pads' shaking, how loud it is, and what the
// game remembers from one time to the next. All in the settings file of the player's own folder
class FSDSettings
{
public:
	// what the Settings page shows a row for, in this order
	enum class ERow : uint8 { Quality, Resolution, Window, FrameRate, VSync, Rumble, Music, Sound, Count };

	static FSDSettings& Get();
	// a filmed test run: at its own size, pace and quality, and the player's settings are left alone
	static bool IsFilmed();

	// as the game starts. The first time ever: a quality this computer can keep up with, and 60 pictures a second
	void Begin();

	static const TCHAR* NameOf(ERow Row);
	FString ValueOf(ERow Row) const;
	// the next (+1) or the last (-1) of the row's values, in use at once and kept
	void Change(ERow Row, int32 Step);
	void ResetToDefault();

	bool Rumbles() const { return bRumble; }
	// 0 (off) .. 10
	int32 MusicVolume() const { return Music; }
	int32 SoundVolume() const { return Sound; }
	// it has asked whether to teach the basics
	bool HasOfferedTutorial() const { return bTutorialOffered; }
	void SetTutorialOffered();
	int32 CpuLevel() const { return LastCpuLevel; }
	void SetCpuLevel(int32 Level);
	// what the one player this computer has calls themself (empty: nothing yet)
	const FString& PlayerName() const { return Name; }
	void SetPlayerName(const FString& NewName);
	// how the game speaks of who holds a side: by that name, or as the guest who plays against them here (FSDControls knows
	// which is which). kMe: the player, wherever they sit
	static constexpr int32 kMe = -1;
	FString Called(int32 Side) const;

private:
	static UGameUserSettings* Engine();
	void PickQuality();
	void Save() const;
	TArray<FIntPoint> Resolutions() const;

	static constexpr int32 kLoudest = 10, kUsualVolume = 8;
	bool bRumble = true;
	int32 Music = kUsualVolume;
	int32 Sound = kUsualVolume;
	bool bTutorialOffered = false;
	int32 LastCpuLevel = 1;
	FString Name;
};
