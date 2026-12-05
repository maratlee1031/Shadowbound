#pragma once

#include "CoreMinimal.h"
#include "SDGameInstance.h"
#include "SDMenuGameMode.h"
#include "SDTitleGameMode.generated.h"

class ASceneCapture2D;
class ASDShowcaseFighter;
class USDTitleWidget;

// The title screen (map /Game/SD/Maps/Title): only the stage, the camera drifting slowly round it, with
// the menu over it. Behind the camera, out of its sight, a second small stage for the character page: the
// chosen character doing its moves one after another (or How to Play's demonstrations), filmed into the
// left half of the screen.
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
	// How to Play: a demonstration on the same stage ("attacks", "specials": one fighter; "block",
	// "throw", "fatal_blow", "fatality": two); empty stops it
	void ShowDemo(const FString& Demo);

protected:
	virtual USDScreenWidget* CreateScreen() override;

private:
	void BuildScene();
	void BuildStoryStage();
	void RunDemoStep();
	void UpdateCamera();

	float Time = 0.f;
	TArray<FSDCharacterInfo> Playable;   // the cards' characters, in order
	int32 StoryShown = -1;
	float StoryMoveLeft = 0.f;           // seconds until its next move
	FString Demo;                        // the How to Play demonstration playing (empty: none)
	FSDCharacterInfo DemoCharacter;      // who shows the rules: the first character with every paired move
	float DemoLeft = 0.f;
	int32 DemoCount = 0;

	UPROPERTY(Transient)
	TObjectPtr<ASDShowcaseFighter> StoryFighter;
	UPROPERTY(Transient)
	TObjectPtr<ASDShowcaseFighter> DemoPartner;   // the other fighter of a two-fighter demonstration
	UPROPERTY(Transient)
	TObjectPtr<ASceneCapture2D> StoryView;

	UPROPERTY(Transient)
	TObjectPtr<USDTitleWidget> TitleScreen;
};
