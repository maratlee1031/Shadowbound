#pragma once

#include "CoreMinimal.h"
#include "SDHudPart.h"
#include "SDComboCounter.generated.h"

// The attacker's combo on its side of the screen: "5 HITS" and the damage the combo has done. Each new
// hit makes the number jump; the counter fades out a moment after the combo ends. Above it, for a
// moment, a call about the blow ("KOUNTER", "PUNISH").
UCLASS()
class USDComboCounter : public USDHudPart
{
	GENERATED_BODY()

public:
	// a hit of the combo: Hits so far, and the damage the combo has done (health points)
	void Hit(int32 Hits, int32 ComboDamage);
	void Call(const FString& Word);
	void Clear();
	virtual void Advance(float DeltaSeconds) override;

protected:
	virtual void Draw(const FSDHudCanvas& Canvas) const override;

private:
	int32 Hits = 0;
	int32 Damage = 0;
	float Left = 0.f;      // seconds it stays fully shown
	float Fade = 0.f;      // 0..1 how much of it shows
	float Pop = 0.f;       // 0..1 the jump of a new hit
	float Slide = 1.f;     // 0..1: slides in from the fighter's side when a combo starts
	float ShownDamage = 0.f;   // the damage as shown: it counts up to Damage
	FString CallWord;
	float CallLeft = 0.f;
};
