#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "SDPadDevices.h"

// What a player can do with a button. Walking, jumping and crouching are bound on the keyboard only (a pad has
// its stick and d-pad for them)
enum class ESDAction : uint8
{
	FrontPunch, BackPunch, FrontKick, BackKick, Block, Throw, Boost,
	Up, Down, Left, Right,
	Count
};
inline constexpr int32 kSDPadActions = int32(ESDAction::Up);   // the first of the list: the ones a pad's buttons do

// Which button or key does what: one table for pads and one for each player on the keyboard. The player changes them on
// the Controls page; they are kept in the game's settings file
class FSDBindings
{
public:
	static FSDBindings& Get();

	static const TCHAR* NameOf(ESDAction Action);
	// the core's bit of an action (sd::fight::Button; 0 for a direction)
	static uint8 BitOf(ESDAction Action);

	ESDPadButton Pad(ESDAction Action) const { return PadButtons[int32(Action)]; }
	const FKey& Key(int32 Set, ESDAction Action) const { return Keys[Set][int32(Action)]; }
	// whatever the new button did before takes over the old one: no button ever does two things
	void SetPad(ESDAction Action, ESDPadButton Button);
	void SetKey(int32 Set, ESDAction Action, const FKey& Key);
	void ResetPad();
	void ResetKeys(int32 Set);
	// a button or key that can be given to an action
	static bool CanBind(ESDPadButton Button);
	static bool CanBind(const FKey& Key);

	static constexpr int32 kKeySets = 2;   // the first player's keys (WASD) and the second one's (arrows and number pad)

private:
	FSDBindings();
	void Load();
	void Save() const;

	ESDPadButton PadButtons[kSDPadActions];
	FKey Keys[kKeySets][int32(ESDAction::Count)];
};

// What a button is called on the screen, and the colour it is drawn in
namespace SDPadLook
{
	FString NameOf(ESDPadButton Button, ESDPadKind Kind);
	FLinearColor ColourOf(ESDPadButton Button, ESDPadKind Kind);
	bool IsFace(ESDPadButton Button);
	FString NameOf(const FKey& Key);
}
