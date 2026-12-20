#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "SDHUD.generated.h"

class USDFightHUDWidget;
class USDMoveCoach;
class USDPortraitStudio;
class USDRoundManager;

// The fight's HUD actor (the fight GameMode's HUDClass). It puts the fight HUD widget on the screen and
// runs the match's rounds with a round manager, except in training and in the scripted / preview runs,
// which have no rounds. Over that it draws the developer's lines (what the controls read, the controls).
UCLASS()
class ASDHUD : public AHUD
{
	GENERATED_BODY()

public:
	ASDHUD();
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void DrawHUD() override;

private:
	// on the first tick, once the fight GameMode has set itself up
	void Start();

	UPROPERTY(Transient)
	TObjectPtr<USDFightHUDWidget> Widget;
	UPROPERTY(Transient)
	TObjectPtr<USDRoundManager> Rounds;
	UPROPERTY(Transient)
	TObjectPtr<USDPortraitStudio> Studio;   // films the faces for the portraits
	UPROPERTY(Transient)
	TObjectPtr<USDMoveCoach> Coach;         // the move lessons, in training with them
	bool bStarted = false;
};
