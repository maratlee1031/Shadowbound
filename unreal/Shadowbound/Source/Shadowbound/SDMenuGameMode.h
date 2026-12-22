#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "SDPlaceStage.h"
#include "SDScreenWidget.h"
#include "SDMenuGameMode.generated.h"

class ACameraActor;
class ASceneCapture2D;
class ASDShowcaseFighter;
class UTexture;
struct FSDCharacterInfo;
class ADirectionalLight;
class APointLight;
class ULightComponent;
class AStaticMeshActor;
class UMaterialInstanceDynamic;

// The base of every menu screen's GameMode (title, select). It reads both players' pads and
// the keyboard each frame and hands the menu buttons to the screen, and has the helpers a screen
// needs to build its 3D backdrop (blocks, lights, a camera).
UCLASS(Abstract)
class ASDMenuGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ASDMenuGameMode();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

protected:
	// the screen's widget (a subclass makes its own); shown over the whole window
	virtual USDScreenWidget* CreateScreen() { return nullptr; }
	// a menu button from player 0 or 1; by default it goes to the screen
	virtual void OnMenuInput(int32 Player, ESDMenuInput Input);

	// -sdpress=down,ok,back (testing): those menu buttons one after another, a picture (Saved/Shots) after each, then it quits
	void PressForTest();
	int32 TestFrames = 0;
	// any key or button at all (not a stick's or the mouse's movement) went down this frame, by anybody
	bool AnyKeyJustPressed() const;
	// the screen opens black (its words hidden, no input) until what it shows is loaded in full: false till then
	bool IsWarmedUp() const { return bWarm; }

	AStaticMeshActor* SpawnShape(const TCHAR* Shape, const FVector& At, const FVector& Scale, const FLinearColor& Color);
	ADirectionalLight* SpawnLight(const FRotator& Direction, float Intensity, const FLinearColor& Color, bool bShadows, int32 Priority = 0);
	APointLight* SpawnPointLight(const FVector& At, float Candelas, const FLinearColor& Color, float Radius);
	// the screen's look: exposure, muted colours (Saturation 1 = as they are), a dark vignette, bloom, film grain
	void SpawnLook(float ExposureBias, float Saturation);
	// a thin haze that thickens with distance
	void SpawnFog(const FLinearColor& Color, float Density);
	// the menus' backdrop: the place the fights are in (FSDPlace::Main). Centre: the middle of its stage, on the
	// floor. False when its pack is not there (or -sdnoplace): the screen builds a stand-in
	bool LoadBackdrop(FVector& Centre);
	// the blur behind a menu's fighter: a real camera's (a full-frame sensor, a fast lens). Much more blur
	// (a bigger sensor, a wider aperture) makes people look like toys: that is how a close-up of a model looks.
	// -sdlens=SensorWidth,Fstop (testing) overrides the screen's own
	static void Lens(float& SensorWidth, float& Fstop);
	// the backdrop's exposure follows the camera's lens: what to multiply the picture by (SceneColorTint) for a lens of
	// Fstop to leave it as bright as its place's own does (1 on a stand-in stage)
	float LensShade(float Fstop) const;
	// a menu fighter's own lights (FSDPlaceMap::SpawnFighterLights; its feet at Feet). In the backdrop, which has
	// lamps of its own, they are faint and fall on lighting channel 1 only (ASDShowcaseFighter::SetLitBy)
	TArray<ULightComponent*> SpawnFighterLights(const FVector& Feet);
	ACameraActor* SpawnCamera(const FVector& At, const FRotator& Rotation, float Fov);
	// both players look through the camera
	void ViewFrom(ACameraActor* Cam);

	UPROPERTY(Transient)
	TObjectPtr<USDScreenWidget> Screen;
	UPROPERTY(Transient)
	TObjectPtr<ACameraActor> Camera;
	// the backdrop, once LoadBackdrop has loaded it
	FSDPlaceMap Backdrop;

private:
	void ReadPlayer(int32 Player);
	void UpdateWarmUp(float DeltaSeconds);

	bool bWarm = false;
	float WarmTime = 0.f;    // seconds since the screen opened
	float WarmShown = 0.f;   // seconds since it warmed up (its words fading in)
};
