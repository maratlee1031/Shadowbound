#pragma once

#include "CoreMinimal.h"
#include "SDGameInstance.h"
#include "SDMenuGameMode.h"
#include "SDResultGameMode.generated.h"

class ASDShowcaseFighter;
class USDResultWidget;

// The result screen (map /Game/SD/Maps/Result), after a match: the winner alone on the menus' stage (the
// cave), in the left of the picture, the camera slowly closing in while it taunts; on the right who won, how,
// the match in numbers, and what next: Rematch, Character Select or Main Menu.
UCLASS()
class ASDResultGameMode : public ASDMenuGameMode
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	// the choices
	void Rematch();
	void CharacterSelect();
	void MainMenu();

protected:
	virtual USDScreenWidget* CreateScreen() override;

private:
	// the match that ended: from the game instance, or (the map opened by itself, for testing) a made-up one
	void ReadMatch();
	void BuildScene();
	void UpdateCamera(float DeltaSeconds);
	// opens a screen once (a second press while the map loads does nothing)
	void Go(ESDScreen Screen);

	FSDMatchSetup Setup;
	FSDMatchResult Result;
	FSDCharacterInfo Winner;
	FSDCharacterInfo Loser;
	FVector Centre = FVector::ZeroVector;   // the middle of the stage, on its floor
	float Time = 0.f;
	float TauntLeft = 0.f;   // seconds until the winner taunts again
	bool bLeaving = false;

	UPROPERTY(Transient)
	TObjectPtr<ASDShowcaseFighter> WinnerFighter;
	UPROPERTY(Transient)
	TObjectPtr<USDResultWidget> ResultScreen;
};
