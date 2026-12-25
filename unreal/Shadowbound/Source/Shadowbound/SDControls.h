#pragma once

#include "CoreMinimal.h"
#include "SDBindings.h"
#include "SDCoreIncludes.h"
#include "SDPadDevices.h"
#include "SDScreenWidget.h"

class APlayerController;

// The controls of both players, whatever they hold. It reads every pad and the keyboard once a frame and decides whose they
// are, so the menus and the fight only ever ask "what does player 0 press?":
//   alone    everything is player 0's
//   two      as they chose on the Choose Sides page (USDSidesPage). Not chosen: the first pad is player 0's, the next
//            one, or else the keyboard, player 1's. Without a pad the keyboard is shared: WASD player 0, the arrows
//            and the number pad player 1
class FSDControls
{
public:
	static FSDControls& Get();

	// two people play (against each other)
	void SetTwoPlayers(bool bTwo);
	// reads the pads and keys of this frame; asked for again in the same frame it does nothing. bMayScan: new pads are
	// looked for (it takes a moment: not while a fight runs)
	void Update(const UObject* World, bool bMayScan);

	// ---- a fight
	sd::fight::FrameInput Fight(int32 Player) const;
	// ---- a menu: pressed just now
	bool Menu(int32 Player, ESDMenuInput Input) const { return (Players[Player].Menu & (1u << uint32(Input))) != 0; }
	bool Start(int32 Player) const { return Players[Player].bStart; }
	// anything a menu reacts to is still held (nothing of it may reach the fight)
	bool MenuHeld() const;
	// any button or key at all, just now, by anybody
	bool AnyPressed() const { return bAny; }
	bool PadPressed(int32 Player, ESDPadButton Button) const { return (Players[Player].Pressed & (1u << uint32(Button))) != 0; }
	bool PadDown(int32 Player, ESDPadButton Button) const { return (Players[Player].Down & (1u << uint32(Button))) != 0; }

	// ---- the Controls page: the button or key pressed just now, by anybody
	TOptional<ESDPadButton> NewButton() const;
	TOptional<FKey> NewKey() const { return KeyPressed; }

	// ---- what the player holds
	bool OnKeyboard(int32 Player) const { return Players[Player].bKeyboard; }
	ESDPadKind PadKind(int32 Player) const { return Players[Player].Kind; }
	// what an action's button is called on it ("RT", "R2", "L")
	FString Label(int32 Player, ESDAction Action) const;
	bool HasPad(int32 Player) const;
	// ... and what it is, in words, when two play ("XBOX CONTROLLER", "KEYBOARD: ARROWS")
	FString Holds(int32 Player) const;
	// the side of the player whose computer it is (alone: 0). Of two it is the first pad's, wherever that went on the Choose
	// Sides page; the other one is a guest
	int32 HomeSide() const { return bTwoPlayers ? Home : 0; }
	// the game starts: whoever has a pad plays with it, and the screens name its buttons, till a key is pressed
	void PreferPads();
	// a pad was unplugged, or the game's window left, since last asked: the fight should pause
	bool TakeLost();

	// ---- the Choose Sides page. The devices to choose with: every pad, then the keyboard (its two halves when there is
	// no pad)
	int32 DeviceCount() const { return Pads.Num() + (Pads.IsEmpty() ? 2 : 1); }
	bool IsKeys(int32 Device) const { return Device >= Pads.Num(); }
	ESDPadKind DeviceKind(int32 Device) const { return Devices.All()[Device]->Kind(); }   // (a pad's)
	FString DeviceName(int32 Device) const;
	int32 PadCount() const { return Pads.Num(); }
	const FSDPadDevice& Pad(int32 Device) const { return *Devices.All()[Device]; }   // (a pad's)
	bool PadHeldNow(int32 Device) const { return !IsKeys(Device) && (Pads[Device].Down != 0 || Pads[Device].Push != 0); }
	// whose it is: 0 or 1, or -1 for nobody's
	int32 SideOf(int32 Device) const;
	// it was pushed left or right just now (-1, 1; 0: neither)
	int32 PushOf(int32 Device) const;
	// one step to the left (-1) or right (1); whoever holds that side already makes room
	void MoveSide(int32 Device, int32 Way);
	bool SideTaken(int32 Side) const;
	// the page opens: a side nobody holds gets a device to begin with. ... and is left: that is how it stays
	void BeginSides();
	void KeepSides();

	// the player's pad shakes
	void Rumble(int32 Player, float Strength, float Seconds);

private:
	struct FPlayer
	{
		uint32 Down = 0;       // its pads' buttons
		uint32 Pressed = 0;
		FVector2f Stick = FVector2f::ZeroVector;
		uint32 Menu = 0;       // ESDMenuInput bits
		bool bStart = false;
		bool bKeyboard = false;   // what it used last
		ESDPadKind Kind = ESDPadKind::Xbox;
		float RumbleLeft = 0.f;
		float RumbleStrength = 0.f;
	};
	// a stick as a menu reads it: one step a push. Let go it swings back past its middle for a moment; that is no push
	struct FMenuStick
	{
		FIntPoint Way = FIntPoint::ZeroValue;     // the push it is in
		FIntPoint Last = FIntPoint::ZeroValue;    // ... and the one before
		float SinceLast = 10.f;                   // seconds since that was let go
		float Held = 0.f;                         // seconds the stick has leant the new way
		FIntPoint Leaning = FIntPoint::ZeroValue;
		FIntPoint Step(const FVector2f& Stick, float Seconds);   // the way of a new push, or 0, 0
	};
	struct FPad
	{
		uint32 Down = 0;
		FMenuStick Stick;
		int32 Side = kNobody;
		int32 Push = 0;          // left or right just now, as a menu reads it
	};
	static constexpr int32 kNobody = -1;
	int32& SideRef(int32 Device);
	void FindHome();
	void TakeUpPad(int32 Index);   // its player's screens name its buttons from now on
	void FillSides();
	int32 OwnerOfPad(int32 Index) const;
	int32 OwnerOfKeys(int32 Set) const;
	bool KeyDown(const FKey& Key) const;
	bool KeyJustPressed(const FKey& Key) const;
	void ReadMenuKeys();
	void PressKeysForTest();   // -sdpadkeys=k:3.5:D : the key D, 3.5 s in

	FSDPadDevices Devices;
	TArray<FPad> Pads;             // one for each of Devices.All()
	FPlayer Players[2];
	TWeakObjectPtr<APlayerController> Keyboard;   // the keyboard reaches the first player controller only
	TOptional<FKey> KeyPressed;
	uint64 Frame = 0;
	double LastTime = 0.0;
	double NextScan = 0.0;
	int32 KeysSide = kNobody;       // the keyboard's, while there is a pad
	int32 HalfSide[2] = {0, 1};     // ... and its halves', while there is none
	int32 KeysPush[2] = {0, 0};     // each half
	int32 Home = 0;                 // the player's side, of two ...
	int32 HomeDevice = 0;           // ... and what they hold
	bool bChosen = false;           // the players chose their sides
	bool bTwoPlayers = false;
	bool bAny = false;
	bool bLost = false;
	bool bWasInFront = true;
};
