#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "SDFateStage.generated.h"

class USceneComponent;
class USkyLightComponent;
class USpotLightComponent;

// The black stage the announcer's calls are said on (ROUND, WINS, TIME, EXECUTION), darker than MK's
// "finish him": the whole stage goes black and a few lights pick out the fighters (a cold flickering lamp from above, a red edge from behind
// each, a faint fill from the front). For ROUND the fighters go too: only the word on black. For the faces
// before a round it has no lights of its own (the fight's camera brings one). Everything is put back by End.
// The stage is made dark by hiding everything that is not a fighter (or held by one), not a runtime
// effects holder (a plain AActor) and not tagged KeepTag. The word itself is on USDWordBoard.
UCLASS()
class USDFateStage : public UObject
{
	GENERATED_BODY()

public:
	// bFightersToo: the fighters are hidden as well
	// bLamps: its own lights on the fighters (else none: someone else lights them)
	// Strength: how much stronger they are on this stage (ISDFightHost::StageLamps)
	void Begin(UWorld* InWorld, bool bFightersToo = false, bool bLamps = true, float Strength = 1.f);
	void Tick(float DeltaSeconds);
	void End();
	bool IsOn() const { return bOn; }
	bool HidesFighters() const { return bOn && bFightersHidden; }
	bool HasLamps() const { return bOn && bLamps; }

	// actors with this tag stay as they are when the stage goes dark
	static const FName KeepTag;

private:
	// the lights, to where the fighters and the camera are now
	void Place();

	UPROPERTY(Transient)
	TObjectPtr<AActor> Holder;
	UPROPERTY(Transient)
	TObjectPtr<USpotLightComponent> Lamp;
	UPROPERTY(Transient)
	TObjectPtr<USpotLightComponent> Fill;
	UPROPERTY(Transient)
	TArray<TObjectPtr<USpotLightComponent>> Edges;

	TArray<TWeakObjectPtr<USceneComponent>> Darkened;   // what was hidden, to show again
	TArray<TPair<TWeakObjectPtr<USkyLightComponent>, float>> Dimmed;   // the sky's light, and how bright it was
	TArray<TWeakObjectPtr<AActor>> HiddenFighters;      // the fighters (and their swords) hidden, to show again
	bool bFightersHidden = false;
	bool bLamps = true;
	void LightWeapons(bool bOn) const;   // the fighters' weapons, by their own light
	TWeakObjectPtr<UWorld> World;
	bool bOn = false;
	float Time = 0.f;
	float Strength = 1.f;
};
