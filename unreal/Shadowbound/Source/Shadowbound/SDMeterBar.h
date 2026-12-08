#pragma once

#include "CoreMinimal.h"
#include "SDHudPart.h"
#include "SDMeterBar.generated.h"

struct FSDFighterStatus;

// a puff of the smoke rising off a full meter (in the meter's pixels)
struct FSDMeterPuff
{
	FVector2D At = FVector2D::ZeroVector;
	FVector2D Speed = FVector2D::ZeroVector;
	float Age = 0.f;
	float Life = 1.f;
	float Size = 10.f;
};

// One fighter's super meter, at the bottom corner on its side: a row of white bars (two), each filling
// in turn. A full bar swells and glows; with every bar full, smoke rises off the meter. While the fatal
// blow can be used, "FATAL BLOW" flashes above it.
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
	float Glow[4] = {0.f, 0.f, 0.f, 0.f};   // 0..1 per bar: flares up the moment it fills
	float Swell[4] = {0.f, 0.f, 0.f, 0.f};  // 0..1 per bar: how far a full bar has grown thicker and glowing
	bool bFatalBlow = false;
	float Time = 0.f;

	// the smoke off a full meter: puffs that rise, spread and fade
	TArray<FSDMeterPuff> Puffs;
	float PuffDue = 0.f;   // seconds until the next puff
	FRandomStream Random{1234};
};
