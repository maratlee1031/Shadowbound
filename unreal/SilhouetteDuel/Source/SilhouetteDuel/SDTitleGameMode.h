#pragma once

#include "CoreMinimal.h"
#include "SDMenuGameMode.h"
#include "SDTitleGameMode.generated.h"

class USDTitleWidget;

// The title screen (map /Game/SD/Maps/Title): only the stage, the camera drifting slowly round it, with
// the menu over it.
UCLASS()
class ASDTitleGameMode : public ASDMenuGameMode
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	// the menu's choices: the select screen (against the computer, a second player, or a training dummy), or quit
	void StartSelect(bool bVersusCpu, bool bPractice = false);
	void QuitGame();

protected:
	virtual USDScreenWidget* CreateScreen() override;

private:
	void BuildScene();
	void UpdateCamera();

	float Time = 0.f;

	UPROPERTY(Transient)
	TObjectPtr<USDTitleWidget> TitleScreen;
};
