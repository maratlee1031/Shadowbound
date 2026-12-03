#pragma once

#include "CoreMinimal.h"
#include "SDMenuGameMode.h"
#include "SDTitleGameMode.generated.h"

class ASDShowcaseFighter;

// The title screen (map /Game/SD/Maps/Title): two fighters face each other as black silhouettes
// against a glowing backdrop, the camera drifts slowly; the menu picks the kind of match.
UCLASS()
class ASDTitleGameMode : public ASDMenuGameMode
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	// the menu's choices
	void StartSelect(bool bVersusCpu);
	void QuitGame();

protected:
	virtual USDScreenWidget* CreateScreen() override;

private:
	void BuildScene();

	UPROPERTY(Transient)
	TArray<TObjectPtr<ASDShowcaseFighter>> Fighters;
	float Time = 0.f;
};
