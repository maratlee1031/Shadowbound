#pragma once

#include "CoreMinimal.h"
#include "SDCameraFlight.h"
#include "SDGameInstance.h"
#include "SDMenuGameMode.h"
#include "SDTitleGameMode.generated.h"

class ULightComponent;
class ASDShowcaseFighter;
class USDTitleWidget;

// The title screen (map /Game/SD/Maps/Title): the menu over the cave, the camera flying straight up the valley
// towards the temple and stopping there (FSDCameraFlight; round a stand-in stage, drifting, when the cave is not
// there). The first time, PRESS ANY BUTTON comes first: Gideon (the host) alone in the dark, his back
// to the camera; a press sends the camera rushing in at him as the screen goes black, then cuts to the menu. While a page is open (Controls, How to Play, a character's page) the stage behind is
// blurred (the camera's depth of field); on the character page and How to Play a fighter (or two) stands
// in the middle of the stage, in focus in the left half of the screen, doing its moves in slow motion (far from
// where the flight ends: the camera cuts to them, and back, through black, FSDBlackCut).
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
	// "throw", "fatal_blow", "executions": two); empty stops it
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
	void BuildHost();
	// off the press screen: its words go, the camera rushes in at the host, black, the cut to the menu
	void LeavePress();
	// the press screen's camera: behind the host, closing in very slowly
	void PressView(FVector& Pos, FRotator& Rot, float& Fov) const;
	void RunDemoStep();
	void UpdateCamera(float DeltaSeconds);
	// where the camera stands to frame the page's fighter(s) in the left half, and its field of view
	void PageView(FVector& Pos, FRotator& Rot, float& Fov, double& Focus) const;
	// the menu's own shot: the flight up the valley, or the drift round the stand-in stage
	void MenuView(FVector& Pos, FRotator& Rot, float& Fov) const;

	float Time = 0.f;
	FVector Centre = FVector::ZeroVector;   // the middle of the stage, on its floor
	// the menu's flight (the cave there), from when the menu's shot comes up
	FSDCameraFlight MenuFlight;
	bool bFlight = false;
	// to a page's fighters and back
	FSDBlackCut PageCut;
	bool bCutDark = false;               // the cut's black was on last frame
	// (no cave) the drifting menu camera: its distance from the middle, its height, the height it looks at, its view angle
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
	bool bOnPress = false;               // PRESS ANY BUTTON is up
	float PressClock = 0.f;              // seconds on the press screen
	float LeaveAt = -1.f;                // -sdleaveat=N (testing): leaves the press screen by itself after N seconds
	float PushTime = -1.f;               // seconds since the press screen was left (-1: it never showed)

	// the page fighters' lights (SpawnFighterLights), and each one's full strength
	UPROPERTY(Transient)
	TArray<TObjectPtr<ULightComponent>> PageLights;
	TArray<float> PageLightStrength;
	// the host's edge lights (gone with it at the cut)
	UPROPERTY(Transient)
	TArray<TObjectPtr<AActor>> HostLights;

	UPROPERTY(Transient)
	TObjectPtr<ASDShowcaseFighter> Host;

	UPROPERTY(Transient)
	TObjectPtr<ASDShowcaseFighter> StoryFighter;
	UPROPERTY(Transient)
	TObjectPtr<ASDShowcaseFighter> DemoPartner;   // the other fighter of a two-fighter demonstration

	UPROPERTY(Transient)
	TObjectPtr<USDTitleWidget> TitleScreen;
};
