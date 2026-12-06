#pragma once

#include "CoreMinimal.h"
#include "SDGameInstance.h"
#include "SDMenuGameMode.h"
#include "SDTitleGameMode.generated.h"

class ULightComponent;
class ASDShowcaseFighter;
class USDTitleWidget;

// The title screen (map /Game/SD/Maps/Title): only the stage, the camera drifting slowly round it, with
// the menu over it. While a page is open (Controls, How to Play, a character's page) the stage behind is
// blurred (the camera's depth of field); on the character page and How to Play a fighter (or two) stands
// in the middle of the stage, in focus in the left half of the screen, doing its moves in slow motion.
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
	// a page over the menu: the stage behind it blurs (and clears again when it closes)
	void SetPageOpen(bool bOpen) { bPageOpen = bOpen; }

protected:
	virtual USDScreenWidget* CreateScreen() override;

private:
	void BuildScene();
	// the backdrop (the ASIAN_Cave pack), if it is there; false: none
	bool LoadCave();
	void BuildStoryStage();
	void RunDemoStep();
	void UpdateCamera(float DeltaSeconds);
	// where the camera stands to frame the page's fighter(s) in the left half, and its field of view
	void PageView(FVector& Pos, FRotator& Rot, float& Fov, double& Focus) const;

	float Time = 0.f;
	FVector Centre = FVector::ZeroVector;   // the middle of the stage, on its floor
	// the drifting menu camera: its distance from the middle, its height, the height it looks at, its view angle
	double DriftOrbit = 430.0;
	double DriftHeight = 140.0;
	double DriftLook = 115.0;
	float DriftFov = 50.f;
	TArray<FSDCharacterInfo> Playable;   // the cards' characters, in order
	int32 StoryShown = -1;
	float StoryMoveLeft = 0.f;           // seconds until its next move
	FString Demo;                        // the How to Play demonstration playing (empty: none)
	FSDCharacterInfo DemoCharacter;      // who shows the rules: the first character with every paired move
	float DemoLeft = 0.f;
	int32 DemoCount = 0;
	bool bPair = false;                  // the demonstration needs two fighters
	bool bPageOpen = false;
	float Blur = 0.f;                    // 0..1: how far the background has blurred
	float Framed = 0.f;                  // 0..1: how far the camera has gone from its drift to the page's fighters
	FVector PageAim = FVector::ZeroVector;   // the point the page camera keeps in the left half (smoothed)

	// the page fighters' lights (SpawnFighterLights), and each one's full strength
	UPROPERTY(Transient)
	TArray<TObjectPtr<ULightComponent>> PageLights;
	TArray<float> PageLightStrength;

	UPROPERTY(Transient)
	TObjectPtr<ASDShowcaseFighter> StoryFighter;
	UPROPERTY(Transient)
	TObjectPtr<ASDShowcaseFighter> DemoPartner;   // the other fighter of a two-fighter demonstration

	UPROPERTY(Transient)
	TObjectPtr<USDTitleWidget> TitleScreen;
};
