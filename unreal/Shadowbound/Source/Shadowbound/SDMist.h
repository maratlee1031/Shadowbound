#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SDMist.generated.h"

class FSDPreload;
class UInstancedStaticMeshComponent;

enum class ESDMist : uint8 { Poison, Dust, Steam, Ember, Count };

// What hangs in the air or is thrown up in a fight: poison, dust, steam, glowing embers. All of a kind are soft balls
// drawn at once (M_Mist, M_Ember), each with its own way, its own size and a short life. It moves only when it is told
// to (Advance), so it goes as slowly as the fight does, and stands still with it.
UCLASS()
class ASDMist : public AActor
{
	GENERATED_BODY()

public:
	ASDMist();
	static void WantAll(FSDPreload& Preload);
	// the world's own, made when it is first asked for
	static ASDMist* Of(UWorld* World);

	struct FPuff
	{
		FVector At = FVector::ZeroVector, Speed = FVector::ZeroVector;   // cm, cm/s
		float Life = 1.f;                 // s
		float Size = 20.f, Grown = 40.f;  // cm across: at first, at last
		float Thick = 0.5f;               // (an ember: how bright)
		float Slows = 1.5f, Falls = 0.f;  // the air holds it back so much; cm/s2 downwards
		float Age = 0.f;
	};
	void Puff(ESDMist Kind, const FPuff& P);
	// Seconds: of the fight
	void Advance(float Seconds, bool bShown);
	void Clear();

private:
	static constexpr int32 kKinds = int32(ESDMist::Count);
	struct FCloud
	{
		TArray<FPuff> Puffs;   // (Age past Life: free)
		int32 Next = 0;
		bool bDrawn = false;
	};
	FCloud Clouds[kKinds];
	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> Balls[kKinds];
};
