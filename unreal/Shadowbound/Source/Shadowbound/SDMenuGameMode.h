#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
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

// The base of every menu screen's GameMode (title, select, result). It reads both players' pads and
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

	// a second local player, so a second pad can steer (the window is never split)
	void EnsureSecondPlayer();
	// any key or button at all (not a stick's or the mouse's movement) went down this frame, on either player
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
	// the menus' backdrop: the ASIAN_Cave pack (Fab; not in git) and its night lights, turned and moved so a
	// spot on its floor is the middle of the stage, with its own look (only the exposure fixed). Centre: that
	// spot, on the floor. False when the pack is not there (or -sdnocave): the screen builds a stand-in
	bool LoadCave(FVector& Centre);
	// the blur behind a menu's fighter: a real camera's (a full-frame sensor, a fast lens). Much more blur
	// (a bigger sensor, a wider aperture) makes people look like toys: that is how a close-up of a model looks.
	// -sdlens=SensorWidth,Fstop (testing) overrides the screen's own
	static void Lens(float& SensorWidth, float& Fstop);
	// a menu fighter's own lights, as the cave is dark: a cold key from the front, a red rim from behind, a
	// cold shaft from above (its feet at Feet)
	TArray<ULightComponent*> SpawnFighterLights(const FVector& Feet);
	// a live picture of a character from the shoulders up, Width x Height pixels: the character stands in
	// a booth of its own far below the stage, filmed by its own camera every frame
	// (Distance: how far the camera is from the head, in cm)
	UTexture* AddPortrait(const FSDCharacterInfo& Info, int32 Width, int32 Height, float Fov, double Distance = 120.0);
	// where a showcase model's head is (its first bone with "head" in its name), or a guess at it
	static FVector HeadOf(const ASDShowcaseFighter* F);

	ACameraActor* SpawnCamera(const FVector& At, const FRotator& Rotation, float Fov);
	// both players look through the camera
	void ViewFrom(ACameraActor* Cam);

	UPROPERTY(Transient)
	TObjectPtr<USDScreenWidget> Screen;
	UPROPERTY(Transient)
	TObjectPtr<ACameraActor> Camera;

private:
	void ReadPlayer(int32 Player);
	void UpdatePortraits();
	void UpdateWarmUp(float DeltaSeconds);

	bool bWarm = false;
	float WarmTime = 0.f;    // seconds since the screen opened
	float WarmShown = 0.f;   // seconds since it warmed up (its words fading in)

	UPROPERTY(Transient)
	TArray<TObjectPtr<ASDShowcaseFighter>> PortraitSitters;
	UPROPERTY(Transient)
	TArray<TObjectPtr<ASceneCapture2D>> PortraitCameras;
	TArray<double> PortraitDistances;
};
