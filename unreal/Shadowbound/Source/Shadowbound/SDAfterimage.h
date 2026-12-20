#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SDAfterimage.generated.h"

class FSDPreload;
class UMaterialInstanceDynamic;
class UPoseableMeshComponent;
class USkeletalMeshComponent;

// The blur a body leaves where it was a moment ago when it goes too fast to be seen (a blink behind the opponent):
// see-through copies of the body in the pose it had, strung out along the way it went, fading from the first to the
// last (M_Afterimage).
UCLASS()
class ASDAfterimage : public AActor
{
	GENERATED_BODY()

public:
	ASDAfterimage();
	virtual void Tick(float DeltaSeconds) override;

	// Body's pose now, its copies spread over the way By (cm, the world's axes)
	static ASDAfterimage* Spawn(UWorld* World, USkeletalMeshComponent* Body, const FVector& By, const FLinearColor& Color);
	// its material, to be had ready before the first blink
	static void WantAll(FSDPreload& Preload);

private:
	static constexpr int32 kCopies = 5;
	static constexpr float kLife = 0.22f;    // seconds a copy takes to fade ...
	static constexpr float kApart = 0.025f;  // ... each starting so much after the one before it

	float Age = 0.f;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UPoseableMeshComponent>> Copies;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> Materials;
};
