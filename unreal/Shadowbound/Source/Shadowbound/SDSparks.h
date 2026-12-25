#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SDSparks.generated.h"

class UStaticMeshComponent;

// Sparks where two blades meet: thin bits of glowing steel thrown out all round, drawn out along their way, falling and
// cooling; then the actor goes away. Pace slows them (the picture standing still on the blow).
UCLASS()
class ASDSparks : public AActor
{
	GENERATED_BODY()

public:
	ASDSparks();
	virtual void Tick(float DeltaSeconds) override;
	static ASDSparks* Spawn(UWorld* World, const FVector& At, int32 Count, float Speed);

	float Pace = 1.f;

private:
	struct FBit
	{
		FVector At;
		FVector Speed;
		float Life;
		float Thick;
	};
	TArray<FBit> Bits;
	float Age = 0.f;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Steel;   // one a bit
};
