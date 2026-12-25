#pragma once

#include "CoreMinimal.h"
#include "SDGameInstance.h"
#include "SDMenuGameMode.h"
#include "SDTitleGameMode.generated.h"

class ASDCutscene;
class ULightComponent;
class ASDShowcaseFighter;
class USDTitleWidget;

// The title screen (map /Game/SD/Maps/Title): the menu over the DOJO, the camera swinging slowly round its great
// golden statue (a stand-in stage when its pack is not there). The first time, PRESS ANY BUTTON comes first: Oni
// (the host) alone in the dark, his back to the camera; a press sends the camera rushing in at him as the screen goes
// black, then cuts to the menu. While a page is open (Controls) the stage behind is blurred (the camera's depth of field).
UCLASS()
class ASDTitleGameMode : public ASDMenuGameMode
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	// the menu's choices: the select screen (against the computer, a second player, or a training dummy), or quit
	void StartSelect(bool bVersusCpu, bool bLessons = false);
	// the beginners' course, straight away: nobody has to choose a fighter first
	void StartTutorial();
	void QuitGame();
	// a page over the menu: the stage behind it blurs (and clears again when it closes)
	void SetPageOpen(bool bOpen) { bPageOpen = bOpen; }
	// one of the story's films (ASDCutscene) on the stage behind the menu, which goes away while it plays
	void PlayFilm(const FString& Name);

protected:
	virtual USDScreenWidget* CreateScreen() override;
	virtual void OnMenuInput(int32 Player, ESDMenuInput Input) override;

private:
	void BuildScene();
	// -sdview=Orbit,Height,Look,Fov (testing): another drifting camera on the stand-in stage
	void ReadDrift();
	void BuildHost();
	// off the press screen: its words go, the camera rushes in at the host, black, the cut to the menu
	void LeavePress();
	// the press screen's camera: behind the host, closing in very slowly
	void PressView(FVector& Pos, FRotator& Rot, float& Fov) const;
	void UpdateCamera(float DeltaSeconds);
	// the menu's own shot: the swing round the statue, or the drift round the stand-in stage
	void MenuView(FVector& Pos, FRotator& Rot, float& Fov) const;

	float Time = 0.f;
	FVector Centre = FVector::ZeroVector;   // the middle of the stage, on its floor
	// (the stand-in stage) the drifting menu camera: its distance from the middle, its height, the height it looks at, its view angle
	double DriftOrbit = 430.0;
	double DriftHeight = 140.0;
	double DriftLook = 115.0;
	float DriftFov = 50.f;
	TArray<FSDCharacterInfo> Playable;   // the roster's playable characters, in order
	bool bPageOpen = false;
	float Blur = 0.f;                    // 0..1: how far the background has blurred
	bool bOnPress = false;               // PRESS ANY BUTTON is up
	float PressClock = 0.f;              // seconds on the press screen
	float LeaveAt = -1.f;                // -sdleaveat=N (testing): leaves the press screen by itself after N seconds
	float PushTime = -1.f;               // seconds since the press screen was left (-1: it never showed)

	// the host's edge lights (gone with it at the cut)
	UPROPERTY(Transient)
	TArray<TObjectPtr<AActor>> HostLights;

	UPROPERTY(Transient)
	TObjectPtr<ASDShowcaseFighter> Host;

	UPROPERTY(Transient)
	TObjectPtr<USDTitleWidget> TitleScreen;
	UPROPERTY(Transient)
	TObjectPtr<ASDCutscene> Film;
};
