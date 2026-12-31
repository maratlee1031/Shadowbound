#pragma once

#include "CoreMinimal.h"

// A pad's buttons by where they are, whatever is printed on them
enum class ESDPadButton : uint8
{
	Up, Down, Left, Right,           // the d-pad
	South, East, West, North,        // Xbox: A, B, X, Y
	LB, RB, LT, RT,
	View, Menu,
	LS, RS,                          // the sticks, clicked
	RightUp, RightDown,              // the right stick, leaning
	Count
};

// Whose pad it is: what its buttons are called on the screen
enum class ESDPadKind : uint8 { Xbox, PlayStation, Switch, Other };

// What a pad reads right now
struct FSDPadState
{
	uint32 Buttons = 0;                         // a bit for each ESDPadButton
	FVector2f Stick = FVector2f::ZeroVector;    // the left stick, -1 .. 1, up is +Y
	bool Has(ESDPadButton B) const { return (Buttons & (1u << uint32(B))) != 0; }
	void Set(ESDPadButton B, bool bDown) { if (bDown) Buttons |= 1u << uint32(B); }
};

// One pad. Where its readings come from differs (XInput, DirectInput, our own Bluetooth); whoever uses it doesn't know
class FSDPadDevice
{
public:
	virtual ~FSDPadDevice() = default;
	virtual ESDPadKind Kind() const = 0;
	virtual FString Name() const = 0;
	// how it is connected, as far as one can tell
	enum class EVia : uint8 { Unknown, Cable, Bluetooth, Phone };
	virtual EVia Via() const { return EVia::Unknown; }
	// false: it is not there any more
	virtual bool Read(FSDPadState& Out) = 0;
	// Strength 0 .. 1 (a pad that can't shake does nothing)
	virtual void Rumble(float Strength) {}
	// a phone (FSDPhonePads): ms its word takes there and back; and it says whose it is (1, 2; 0: nobody's)
	virtual int32 TripMs() const { return 0; }
	virtual void Tell(int32 Player) {}
	// the same pad as one found before
	virtual bool IsSame(const FString& Id) const = 0;
};

// The pads that are connected, in the order they came: Xbox pads through XInput, every other one (PlayStation,
// Switch, arcade sticks, older pads) through DirectInput, the wireless ones of the Switch 2 through FSDSwitch2Pads
class FSDPadDevices
{
public:
	FSDPadDevices();
	~FSDPadDevices();
	// looks for new pads. Looking takes a moment, so not while a fight runs
	void Scan();
	// ... and for phones, which takes none
	void ScanPhones();
	const TArray<TUniquePtr<FSDPadDevice>>& All() const { return Pads; }
	void Remove(int32 Index) { Pads.RemoveAt(Index); }
	// testing: made-up pads instead of the real ones (-sdpads=)
	bool IsTest() const { return bTest; }
#if !UE_BUILD_SHIPPING
	static double TestTime();   // seconds since they were first asked
#endif

private:
	struct FLibraries;
	TUniquePtr<FLibraries> Libraries;
	TArray<TUniquePtr<FSDPadDevice>> Pads;
	bool bTest = false;
	bool ScanTest();
	TSet<FString> Ignored;   // DirectInput devices that are Xbox pads or can't be read
};
