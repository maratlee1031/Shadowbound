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

	AStaticMeshActor* SpawnShape(const TCHAR* Shape, const FVector& At, const FVector& Scale, const FLinearColor& Color);
	ADirectionalLight* SpawnLight(const FRotator& Direction, float Intensity, const FLinearColor& Color, bool bShadows, int32 Priority = 0);
	APointLight* SpawnPointLight(const FVector& At, float Candelas, const FLinearColor& Color, float Radius);
	// the screen's look: exposure, muted colours (Saturation 1 = as they are), a dark vignette, bloom, film grain
	void SpawnLook(float ExposureBias, float Saturation);
	// a thin haze that thickens with distance
	void SpawnFog(const FLinearColor& Color, float Density);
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

	UPROPERTY(Transient)
	TArray<TObjectPtr<ASDShowcaseFighter>> PortraitSitters;
	UPROPERTY(Transient)
	TArray<TObjectPtr<ASceneCapture2D>> PortraitCameras;
	TArray<double> PortraitDistances;
};
