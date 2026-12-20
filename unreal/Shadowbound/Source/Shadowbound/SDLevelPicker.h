#pragma once

#include "CoreMinimal.h"
#include "SDSelectStrip.h"
#include "SDLevelPicker.generated.h"

// How well the computer plays (FSDMatchSetup::CpuLevel): three words in a row and nothing else. They stay
// where they are; the chosen one lights up, and a thin red line slides under it.
UCLASS()
class USDLevelPicker : public USDSelectStrip
{
	GENERATED_BODY()

public:
	static constexpr int32 kLevels = 3;   // easy, normal, hard (sd::fight::CpuProfile::forLevel)

protected:
	virtual int32 Count() const override { return kLevels; }
	virtual FString Title() const override { return TEXT("DIFFICULTY"); }
	virtual FString Confirms() const override { return TEXT("CONFIRM"); }
	virtual float BandHeight() const override { return 270.f; }
	virtual void DrawChoices(const FSDHudCanvas& Canvas) const override;
};
