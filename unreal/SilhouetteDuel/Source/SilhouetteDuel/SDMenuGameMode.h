#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "SDScreenWidget.h"
#include "SDMenuGameMode.generated.h"

class ACameraActor;
class ADirectionalLight;
class AStaticMeshActor;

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
	void SpawnExposure(float Bias);
	ACameraActor* SpawnCamera(const FVector& At, const FRotator& Rotation, float Fov);
	// both players look through the camera
	void ViewFrom(ACameraActor* Cam);

	UPROPERTY(Transient)
	TObjectPtr<USDScreenWidget> Screen;
	UPROPERTY(Transient)
	TObjectPtr<ACameraActor> Camera;

private:
	void ReadPlayer(int32 Player);
};
