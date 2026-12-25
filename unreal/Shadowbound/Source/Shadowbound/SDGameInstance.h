#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Engine/GameInstance.h"
#include "SDGameInstance.generated.h"

namespace sd::fight { class CharacterData; }

// The screens of the game, in the order a player meets them. Each is its own map with its own GameMode.
enum class ESDScreen : uint8
{
	Title,    // /Game/SD/Maps/Title   press any button
	Select,   // /Game/SD/Maps/Select  pick the two characters
	Fight,    // /Game/SD/Maps/Arena   the fight
};

enum class ESDInputDevice : uint8 { Pad, Keyboard, Phone };

// How the finishing round ended
enum class ESDFinishKind : uint8 { KO, Fatality, TimeOver };

// What the select screen hands the fight
struct FSDMatchSetup
{
	FString Characters[2] = {TEXT("murdock"), TEXT("murdock")};   // character ids in data/kombat.json
	FString Stage = TEXT("dojo");   // the place (FSDPlace::Main)
	bool bVersusCpu = true;    // the right side is played by the computer
	bool bPractice = false;    // lessons: the right side is a dummy that never runs out of health (a list of the moves, a pad showing how to do each)
	bool bTutorial = false;    // ... the beginners' course instead of the list
	bool bSolo = false;        // a story fight (USDStoryMode has the rest)
	bool bGauntlet = false;    // a fight of the gauntlet (USDGauntlet has the rest)
	bool bOnline = false;      // against someone on another computer (USDOnline has the rest)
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

// A model attached to a character (a sword in each hand, a shield)
struct FSDPropInfo
{
	FString MeshPath;
	FName Socket;
	FVector Location = FVector::ZeroVector;
	FRotator Rotation = FRotator::ZeroRotator;
	float Scale = 1.f;
	TArray<FString> Material;   // drawn in the wearer's own material whose name contains one of these, or in the one at this path
	bool bWorn = false;         // on the whole body, moving with its bones (hair, a hat), not at a socket
	FVector Pommel = FVector::ZeroVector;   // a weapon for both hands: its grip's two ends (CharacterData::Prop)
	FVector Guard = FVector::ZeroVector;
	double Down = 0.0;          // for one hand, but held in both by some clips (CharacterData::Prop::down, below)
	double Below = 0.0;
	FString Hold;               // "fist" or "forearm": held as the model's own hand shows (CharacterData::Prop::hold)

	// the ones in data/kombat.json, and what the character wears
	static TArray<FSDPropInfo> Of(const sd::fight::CharacterData& Character);
};

// A character the select screen can offer, and what the menus need to show it
struct FSDCharacterInfo
{
	FString Id;           // "murdock"
	FString Name;         // its name in data/kombat.json (the screens show DisplayName())
	FString MeshPath;     // its model (empty: not playable in Unreal yet)
	// a model on other bones shown in its place, posed through an IK retargeter (data/kombat.json "model")
	FString ModelPath;
	FString RetargeterPath;
	FString AnimFolder;   // where its clips are
	FString IdleClip;     // its fighting stance
	float Scale = 1.f;    // its model drawn this much bigger or smaller (a giant hero brought to fighting size)
	bool bCloth = false;  // its loose cloth (a coat) swings by itself
	TArray<FSDPropInfo> Props;
	TArray<FString> HideMaterials;   // parts of its model left out (its own weapon): material name words

	bool IsPlayable() const { return !MeshPath.IsEmpty(); }
	// the name the screens show: its name in capitals ("GAUNTLET"). The id ("murdock") is for the code and the files only
	FString DisplayName() const { return Name.ToUpper(); }
};

// Lives for the whole run of the game, across map changes, so the screens hand each other data
// through it: select -> fight (the match setup), fight -> result (the match result).
class FSDLoadingScreen;

UCLASS()
class USDGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:
	virtual void Init() override;
	virtual void Shutdown() override;

	// written by the select screen, read by the fight
	void SetMatchSetup(const FSDMatchSetup& InSetup);
	const FSDMatchSetup& GetMatchSetup() const { return Setup; }
	// false when the fight map was opened straight from the editor: the fight then uses its defaults
	bool HasMatchSetup() const { return bHasSetup; }

	// the title's "press any button" has been passed (it shows only when the game starts, not on coming back)
	bool bPastPressScreen = false;
	// the title's page to open on coming back to it ("story"; empty: the menu)
	FString TitlePage;

	// every character in data/kombat.json the player can pick, in id order (read once, then kept)
	const TArray<FSDCharacterInfo>& GetRoster();

	// goes to a screen (opens its map)
	void OpenScreen(ESDScreen Screen);
	static const TCHAR* MapOf(ESDScreen Screen);

	// the game instance of the world this object is in (nullptr if the project isn't set to use it)
	static USDGameInstance* Get(const UObject* WorldContext);

private:
	FSDMatchSetup Setup;
	bool bHasSetup = false;
	TSharedPtr<FSDLoadingScreen> Loading;   // the black screen over a change of map
	TArray<FSDCharacterInfo> Roster;
	TArray<FTSTicker::FDelegateHandle> TestTickers;

	// Every character pack brings its own copy of one small file of numbers its materials read (the light round a
	// body's edge, the flash of a hit), and all the copies carry the same id. The engine finds them by that id: when
	// the copy of a fighter who isn't in the match is thrown away, the ones still in use lose their numbers with it,
	// the clothes change colour and flash, and the game crashes. So a copy once read is never thrown away.
	void KeepSharedLooks();
	UPROPERTY(Transient)
	TArray<TObjectPtr<class UMaterialParameterCollection>> SharedLooks;
	FDelegateHandle BeforeCleaning;
};
