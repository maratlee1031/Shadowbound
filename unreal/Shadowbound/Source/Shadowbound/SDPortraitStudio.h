#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "SDPortraitStudio.generated.h"

class APointLight;
class ASceneCapture2D;
class ASDShowcaseFighter;
class UTexture;
struct FSDCharacterInfo;

// Films the fighters' faces for the HUD's portraits. Far under the stage it stands a copy of each
// character in its stance, lit by two lights of its own, with a camera on its face that paints a small
// picture a few times a second. Nothing in the fight sees it.
UCLASS()
class USDPortraitStudio : public UObject
{
	GENERATED_BODY()

public:
	// a booth for side `Side`'s character; returns the picture it paints (null if the character is unknown)
	UTexture* Add(UWorld* World, const FSDCharacterInfo& Info, int32 Side);
	// follows the heads and paints the pictures
	void Tick(float DeltaSeconds);
	void End();

private:
	static FVector HeadOf(const ASDShowcaseFighter* F);

	UPROPERTY(Transient)
	TArray<TObjectPtr<ASDShowcaseFighter>> Sitters;
	UPROPERTY(Transient)
	TArray<TObjectPtr<ASceneCapture2D>> Cameras;
	UPROPERTY(Transient)
	TArray<TObjectPtr<AActor>> Lights;
	TArray<int32> Sides;
	float SinceCapture = 1.f;
};
