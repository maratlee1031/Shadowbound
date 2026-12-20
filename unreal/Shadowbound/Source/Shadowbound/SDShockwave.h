#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SDShockwave.generated.h"

class FSDPreload;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;

// The air bending where a blow lands: a ring (M_Shockwave, no colour, only refraction) on a square that
// always faces the camera. The ring grows from the middle to the edge and its push fades out over Life
// seconds, then the actor goes away (or starts again, with bLoop, for looking at it in a test map).
UCLASS()
class ASDShockwave : public AActor
{
	GENERATED_BODY()

public:
	ASDShockwave();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual bool ShouldTickIfViewportsOnly() const override { return true; }

	// its material, to be had ready before the first blow
	static void WantAll(FSDPreload& Preload);
	// one at At: Size cm across at its widest, Strength how far it pushes (M_Shockwave's Strength)
	static ASDShockwave* Spawn(UWorld* World, const FVector& At, float Size, float Strength, float Life = 0.28f);

	UPROPERTY(EditAnywhere, Category = "Shockwave")
	float Size = 120.f;
	UPROPERTY(EditAnywhere, Category = "Shockwave")
	float Strength = 0.04f;
	UPROPERTY(EditAnywhere, Category = "Shockwave")
	float Life = 0.28f;
	// starts again when done instead of going away (test maps)
	UPROPERTY(EditAnywhere, Category = "Shockwave")
	bool bLoop = false;
	// seconds of nothing between two loops
	UPROPERTY(EditAnywhere, Category = "Shockwave")
	float LoopGap = 0.6f;
	// cm it stands out of the spot towards the camera (in front of the body that was hit, not inside it)
	UPROPERTY(EditAnywhere, Category = "Shockwave")
	float TowardView = 45.f;

private:
	void Show(float T);

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Quad;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Mid;
	float Age = 0.f;
	FVector Origin = FVector::ZeroVector;   // the spot itself
	bool bHaveOrigin = false;
};
