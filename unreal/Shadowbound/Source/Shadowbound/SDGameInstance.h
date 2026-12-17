#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "SDGameInstance.generated.h"

namespace sd::fight { class CharacterData; }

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
	FString Characters[2] = {TEXT("murdock"), TEXT("murdock")};   // character ids in data/kombat.json
	int32 Skins[2] = {0, 0};   // each one's look (FSDCharacterInfo::WithSkin; 0: its own)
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

	// the ones in data/kombat.json, and what the character wears in look `Skin` (0: its own, 1, 2, ...: its skins)
	static TArray<FSDPropInfo> Of(const sd::fight::CharacterData& Character, int32 Skin = 0);
};

// Another look of a character: another model on the same skeleton
struct FSDSkinInfo
{
	FString Name;          // "Crypt Goddess"
	FString MeshPath;
	TArray<FString> HideMaterials;   // more parts left out, on top of the character's own
	TArray<FSDPropInfo> Props;       // all it carries and wears in this look
};

// A character the select screen can offer, and what the menus need to show it
struct FSDCharacterInfo
{
	FString Id;           // "murdock"
	FString Name;         // the name in data/kombat.json (menus show DisplayName())
	FString MeshPath;     // its model (empty: not playable in Unreal yet)
	FString AnimFolder;   // where its clips are
	FString IdleClip;     // its fighting stance
	float Scale = 1.f;    // its model drawn this much bigger or smaller (a giant hero brought to fighting size)
	TArray<FSDPropInfo> Props;
	TArray<FString> HideMaterials;   // parts of its model left out (its own weapon): material name words
	TArray<FSDSkinInfo> Skins;       // its other looks (data/kombat.json "skins")

	bool IsPlayable() const { return !MeshPath.IsEmpty(); }
	// the name the menus show: the id in capitals ("MURDOCK"); the game shows no Chinese
	FString DisplayName() const { return Id.ToUpper(); }
	// how many looks it has: its own (0) and its skins (1, 2, ...)
	int32 SkinCount() const { return Skins.Num() + 1; }
	// the name of a look, in capitals ("CLASSIC" for its own)
	FString SkinName(int32 Skin) const { return Skins.IsValidIndex(Skin - 1) ? Skins[Skin - 1].Name.ToUpper() : FString(TEXT("CLASSIC")); }
	// the character in look `Skin`: that model, and its parts left out
	FSDCharacterInfo WithSkin(int32 Skin) const
	{
		FSDCharacterInfo Out = *this;
		if (Skins.IsValidIndex(Skin - 1))
		{
			Out.MeshPath = Skins[Skin - 1].MeshPath;
			Out.HideMaterials.Append(Skins[Skin - 1].HideMaterials);
			Out.Props = Skins[Skin - 1].Props;
		}
		return Out;
	}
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

	// the title's "press any button" has been passed (it shows only when the game starts, not on coming back)
	bool bPastPressScreen = false;

	// written by the fight (ISDFightHost::EndMatch), read by the result screen
	void SetMatchResult(const FSDMatchResult& InResult) { Result = InResult; }
	const FSDMatchResult& GetMatchResult() const { return Result; }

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
	FSDMatchResult Result;
	TArray<FSDCharacterInfo> Roster;
};
