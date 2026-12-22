#pragma once

#include "CoreMinimal.h"

class UGameUserSettings;

// The player's settings: the picture's (kept by the engine's own UGameUserSettings), the pads' shaking, and what the
// game remembers from one time to the next. All in the settings file of the player's own folder
class FSDSettings
{
public:
	// what the Settings page shows a row for, in this order
	enum class ERow : uint8 { Quality, Resolution, Window, FrameRate, VSync, Rumble, Count };

	static FSDSettings& Get();

	// as the game starts. The first time ever: a quality this computer can keep up with, and 60 pictures a second
	void Begin();

	static const TCHAR* NameOf(ERow Row);
	FString ValueOf(ERow Row) const;
	// the next (+1) or the last (-1) of the row's values, in use at once and kept
	void Change(ERow Row, int32 Step);
	void ResetToDefault();

	bool Rumbles() const { return bRumble; }
	// it has asked whether to teach the basics
	bool HasOfferedTutorial() const { return bTutorialOffered; }
	void SetTutorialOffered();
	int32 CpuLevel() const { return LastCpuLevel; }
	void SetCpuLevel(int32 Level);

private:
	static UGameUserSettings* Engine();
	void PickQuality();
	void Save() const;
	TArray<FIntPoint> Resolutions() const;

	bool bRumble = true;
	bool bTutorialOffered = false;
	int32 LastCpuLevel = 1;
};
