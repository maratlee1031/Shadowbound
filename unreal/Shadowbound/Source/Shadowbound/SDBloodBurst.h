#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SDBloodBurst.generated.h"

class FSDPreload;
class UGeometryCache;
class UGeometryCacheComponent;

// An execution's liquid blood (the BloodFX_Alembic pack's simulated blood, played as a geometry cache); the blows of
// the fight have the spray of USDFightFx. The clips burst evenly to all sides, so the burst itself is thrown: it flies
// on the way the blow went, drawn out along it, and falls through the floor. The last blow's stays where it is, its
// clip's own floor on ours: it comes down and lies there.
UCLASS()
class ASDBloodBurst : public AActor
{
	GENERATED_BODY()

public:
	ASDBloodBurst();

	// its clips, to be had ready before the first blow
	static void WantAll(FSDPreload& Preload);
	// bursts at At, thrown towards Facing (+1 or -1 along the stage); bLast: the execution's last blow.
	// Null when the pack isn't in Content (it is not in git)
	static ASDBloodBurst* Spawn(UWorld* World, bool bLast, const FVector& At, double Facing);

	virtual void Tick(float DeltaSeconds) override;

private:
	// one kind's numbers
	struct FKind
	{
		TArray<const TCHAR*> Clips;
		float Scale;
		float Speed;       // how fast the clip plays
		float Life;        // seconds
		double Out, Up;    // cm/s: how it is thrown
		float Start;       // seconds into the clip: already open when it is first seen
		float Long;        // drawn out this much along its way
	};
	static const FKind& Of(bool bLast);
	static FString PathOf(const TCHAR* Name);
	static UGeometryCache* Load(const TCHAR* Name);
	void Show();   // its size and turn now

	UPROPERTY(VisibleAnywhere, Category = "Blood")
	TObjectPtr<UGeometryCacheComponent> Liquid;
	FVector Velocity = FVector::ZeroVector;
	float Scale = 1.f;
	float Long = 1.f;
	float Roll = 0.f;                          // about its way, so no two look alike
	float Life = 1.f;
	float Age = 0.f;
	bool bLies = false;                        // it stays (the last blow's)
	static constexpr double kMiddle = 125.0;   // cm the middle of the clips' burst is above their floor
	static constexpr double kGravity = 980.0;
};
