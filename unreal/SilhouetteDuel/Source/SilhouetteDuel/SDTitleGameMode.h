#pragma once

#include "CoreMinimal.h"
#include "SDMenuGameMode.h"
#include "SDTitleGameMode.generated.h"

class ASceneCapture2D;
class ASDShowcaseFighter;
class USDTitleWidget;

// The title screen (map /Game/SD/Maps/Title): only the stage, the camera drifting slowly round it, with
// the menu over it. Behind the camera, out of its sight, a second small stage for the character page: the
// chosen character doing its moves one after another, filmed into the left half of the screen.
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
	// the character page: shows the playable character `Index` (in roster order) moving; -1 when it closes
	void ShowStory(int32 Index);

protected:
	virtual USDScreenWidget* CreateScreen() override;

private:
	void BuildScene();
	void BuildStoryStage();
	void UpdateCamera();

	float Time = 0.f;
	TArray<FSDCharacterInfo> Playable;   // the cards' characters, in order
	int32 StoryShown = -1;
	float StoryMoveLeft = 0.f;           // seconds until its next move

	UPROPERTY(Transient)
	TObjectPtr<ASDShowcaseFighter> StoryFighter;
	UPROPERTY(Transient)
	TObjectPtr<ASceneCapture2D> StoryView;

	UPROPERTY(Transient)
	TObjectPtr<USDTitleWidget> TitleScreen;
};
