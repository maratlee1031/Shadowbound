#pragma once

#include "CoreMinimal.h"
#include "SDHudPart.h"
#include "SDHealthBar.generated.h"

struct FSDFighterStatus;

// One fighter's health in a thin bar along the top of the screen, its name and points under it. The bar empties towards the
// screen's edge (the left fighter's from the right end, the right fighter's from the left end). A blow
// leaves a red stretch where the health was; it holds a moment, then drains away to the new health.
UCLASS()
class USDHealthBar : public USDHudPart
{
	GENERATED_BODY()

public:
	// the fighter as it is now (called every frame)
	void Show(const FSDFighterStatus& Fighter);
	virtual void Advance(float DeltaSeconds) override;
	// room left at the outer end, under the bar, for the portrait: the name starts after it
	void SetNameInset(float Pixels) { NameInset = Pixels; }

protected:
	virtual void Draw(const FSDHudCanvas& Canvas) const override;

private:
	FString Name;
	FString Player;         // who plays it, after the name
	float Health = 1.f;     // 0..1
	float Trail = 1.f;      // 0..1: where the red stretch ends (>= Health)
	float TrailWait = 0.f;  // seconds before the red stretch starts draining
	float Before = 1.f;     // health won back (the leech): what is new is bright from here on ...
	float Won = 0.f;        // ... 0..1, for a moment
	float Flash = 0.f;      // 0..1: the bar flashes white for a moment when hit
	float Time = 0.f;
	bool bDazed = false;
	int32 Points = 0;       // health points, for the numbers under the bar
	int32 MaxPoints = 1;
	float Shake = 0.f;      // 0..1: a big blow shakes the bar for a moment
	float NameInset = 0.f;
	bool bShown = false;     // false until the first Show: then the bar starts where the fighter is
};
