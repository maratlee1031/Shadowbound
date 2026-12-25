#pragma once

#include "CoreMinimal.h"
#include "SDFightInterfaces.h"
#include "SDHudPart.h"
#include "SDPowerMarks.generated.h"

// A fighter's powers under its name: each one's name, and under it a line that fills till it can be used again
// (thunder: with each blow; a blink: with time). Full, it is red.
UCLASS()
class USDPowerMarks : public USDHudPart
{
	GENERATED_BODY()

public:
	void Show(const FSDFighterStatus& Fighter) { Powers = Fighter.Powers; }

protected:
	virtual void Draw(const FSDHudCanvas& Canvas) const override;

private:
	TArray<FSDPowerStatus> Powers;
};
