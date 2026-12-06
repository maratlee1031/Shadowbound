#pragma once

#include "CoreMinimal.h"
#include "SDHudPart.h"
#include "SDMeterBar.generated.h"

struct FSDFighterStatus;

// One fighter's super meter, at the bottom corner on its side: a row of bars (two), each filling in
// turn; a full bar lights up. While the fatal blow can be used, "FATAL BLOW" flashes above it.
UCLASS()
class USDMeterBar : public USDHudPart
{
	GENERATED_BODY()

public:
	void Show(const FSDFighterStatus& Fighter);
	virtual void Advance(float DeltaSeconds) override;

protected:
	virtual void Draw(const FSDHudCanvas& Canvas) const override;

private:
	int32 Bars = 2;
	float Filled = 0.f;     // 0..Bars: how many bars are full, and how far the next one is
	float Shown = 0.f;      // Filled, eased (the bar grows smoothly)
	float Glow[4] = {0.f, 0.f, 0.f, 0.f};   // 0..1 per bar: lights up when it fills
	bool bFatalBlow = false;
	float Time = 0.f;
};
