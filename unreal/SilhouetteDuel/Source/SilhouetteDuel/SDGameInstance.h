#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "SDGameInstance.generated.h"

// The screens of the game, in the order a player meets them. Each is its own map with its own GameMode.
enum class ESDScreen : uint8
{
	Title,    // /Game/SD/Maps/Title   press any button
	Select,   // /Game/SD/Maps/Select  pick the two characters
	Fight,    // /Game/SD/Maps/Arena   the fight
	Result,   // /Game/SD/Maps/Result  who won; fight again or back to select
};

enum class ESDInputDevice : uint8 { Pad, Keyboard, Phone };

// How the finishing round ended
enum class ESDFinishKind : uint8 { KO, Fatality, TimeOver };

// What the select screen hands the fight
struct FSDMatchSetup
{
	FString Characters[2] = {TEXT("frank"), TEXT("frank")};   // character ids in data/kombat.json
	FString Stage = TEXT("arena");
	bool bVersusCpu = true;    // the right side is played by the computer
	bool bPractice = false;    // training: the right side is a dummy that never runs out of health
	int32 CpuLevel = 1;        // 0 easy, 1 normal, 2 hard
	int32 RoundsToWin = 2;     // best of three
	int32 RoundSeconds = 90;
	ESDInputDevice Devices[2] = {ESDInputDevice::Pad, ESDInputDevice::Pad};
};

// What the fight hands the result screen
struct FSDMatchResult
{
	int32 Winner = -1;               // 0 left, 1 right
	int32 RoundsWon[2] = {0, 0};
	ESDFinishKind Finish = ESDFinishKind::KO;
	int32 MaxCombo[2] = {0, 0};      // most hits in one combo, over the match
	float Seconds = 0.f;             // how long the match took
};

// A model attached to a character (a sword in each hand)
struct FSDPropInfo
{
	FString MeshPath;
	FName Socket;
	FVector Location = FVector::ZeroVector;
	FRotator Rotation = FRotator::ZeroRotator;
	float Scale = 1.f;
};

// A character the select screen can offer, and what the menus need to show it
struct FSDCharacterInfo
{
	FString Id;           // "frank"
	FString Name;         // the name in data/kombat.json (menus show DisplayName())
	FString MeshPath;     // its model (empty: not playable in Unreal yet)
	FString AnimFolder;   // where its clips are
	FString IdleClip;     // its fighting stance
	TArray<FSDPropInfo> Props;

	bool IsPlayable() const { return !MeshPath.IsEmpty(); }
	// the name the menus show: the id in capitals ("FRANK"); the game shows no Chinese
	FString DisplayName() const { return Id.ToUpper(); }
};

// Lives for the whole run of the game, across map changes, so the screens hand each other data
// through it: select -> fight (the match setup), fight -> result (the match result).
UCLASS()
class USDGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:
	// written by the select screen, read by the fight
	void SetMatchSetup(const FSDMatchSetup& InSetup);
	const FSDMatchSetup& GetMatchSetup() const { return Setup; }
	// false when the fight map was opened straight from the editor: the fight then uses its defaults
	bool HasMatchSetup() const { return bHasSetup; }

	// written by the fight (ISDFightHost::EndMatch), read by the result screen
	void SetMatchResult(const FSDMatchResult& InResult) { Result = InResult; }
	const FSDMatchResult& GetMatchResult() const { return Result; }

	// every character in data/kombat.json, in id order (read once, then kept)
	const TArray<FSDCharacterInfo>& GetRoster();

	// goes to a screen (opens its map)
	void OpenScreen(ESDScreen Screen);
	static const TCHAR* MapOf(ESDScreen Screen);

	// the game instance of the world this object is in (nullptr if the project isn't set to use it)
	static USDGameInstance* Get(const UObject* WorldContext);

private:
	FSDMatchSetup Setup;
	bool bHasSetup = false;
	FSDMatchResult Result;
	TArray<FSDCharacterInfo> Roster;
};
