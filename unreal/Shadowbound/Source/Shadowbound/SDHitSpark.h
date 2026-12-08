#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SDHitSpark.generated.h"

class UMaterialInstanceDynamic;
class UStaticMeshComponent;

// The flash where a blow lands (MK1's hit spark): a small soft white core for the first frames, a see-through
// burst of pale mist with a crumpled edge, a few faint streaks and a ring of bent air after it (M_HitSpark,
// unlit and translucent), drawn on a square that always faces the camera, a little in front of the spot. Plays once over Life seconds, then goes away (or starts again, with bLoop,
// for looking at it in a test map).
UCLASS()
class ASDHitSpark : public AActor
{
	GENERATED_BODY()

public:
	ASDHitSpark();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual bool ShouldTickIfViewportsOnly() const override { return true; }

	// one at At: Size cm across (the mist and the bent air reach about its edge), Tint for the mist and streaks
	static ASDHitSpark* Spawn(UWorld* World, const FVector& At, float Size, const FLinearColor& Tint, float Life = 0.2f);
	// loads the flash's material ahead of the first blow (its shaders get ready during the round's opening),
	// so the first hit of a fight has its spark too
	static void Preload();

	UPROPERTY(EditAnywhere, Category = "HitSpark")
	float Size = 80.f;
	UPROPERTY(EditAnywhere, Category = "HitSpark")
	float Life = 0.2f;
	UPROPERTY(EditAnywhere, Category = "HitSpark")
	FLinearColor Tint = FLinearColor(0.92f, 0.96f, 1.f);
	UPROPERTY(EditAnywhere, Category = "HitSpark")
	float Intensity = 1.f;
	// how many spikes
	UPROPERTY(EditAnywhere, Category = "HitSpark")
	float Rays = 9.f;
	// starts again when done instead of going away (test maps)
	UPROPERTY(EditAnywhere, Category = "HitSpark")
	bool bLoop = false;
	// seconds of nothing between two loops
	UPROPERTY(EditAnywhere, Category = "HitSpark")
	float LoopGap = 0.5f;
	// cm it stands out of the spot towards the camera (in front of the body that was hit, not inside it)
	UPROPERTY(EditAnywhere, Category = "HitSpark")
	float TowardView = 45.f;

private:
	void Show(float T);

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Quad;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Mid;
	float Age = 0.f;
	float Seed = 0.f;
	FVector Origin = FVector::ZeroVector;   // the spot itself
	bool bHaveOrigin = false;
};
