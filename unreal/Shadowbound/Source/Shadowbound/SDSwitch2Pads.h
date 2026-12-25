#pragma once

#include "CoreMinimal.h"
#include "SDPadDevices.h"

// The wireless Switch 2 controllers (sd::blue::Radio) as pads like all others. A left and a right Joy-Con 2 are one pad
// together; one by itself is none (it has one stick only, and half the buttons)
class FSDSwitch2Pads
{
public:
	static FSDSwitch2Pads& Get();

	// the pads there are now, by their ids; and one of them
	TArray<FString> Ids() const;
	TUniquePtr<FSDPadDevice> Make(const FString& Id) const;

	// a Joy-Con that still waits for its other half
	enum class EHalf : uint8 { None, Left, Right };
	EHalf Lonely() const;

	// checks the bytes against known reports; false: OutWrong says which (-sdswitch2test)
	static bool SelfTest(FString& OutWrong);

private:
	FSDSwitch2Pads() = default;
};
