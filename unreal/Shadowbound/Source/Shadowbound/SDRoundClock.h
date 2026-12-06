#pragma once

#include "CoreMinimal.h"
#include "SDHudPart.h"
#include "SDRoundClock.generated.h"

// Between the two health bars: the round's clock, and under it each side's round wins (one mark per
// round needed to win, lit for each round won). Without a round manager (training) it shows "--".
UCLASS()
class USDRoundClock : public USDHudPart
{
	GENERATED_BODY()

public:
	// whole seconds left, or -1 for no clock
	void SetSeconds(int32 InSeconds) { Seconds = InSeconds; }
	void SetRounds(int32 Won0, int32 Won1, int32 InToWin);
	virtual void Advance(float DeltaSeconds) override { Time += DeltaSeconds; }

protected:
	virtual void Draw(const FSDHudCanvas& Canvas) const override;

private:
	int32 Seconds = -1;
	int32 Won[2] = {0, 0};
	int32 ToWin = 0;   // 0: no rounds (no marks)
	float Time = 0.f;
};
