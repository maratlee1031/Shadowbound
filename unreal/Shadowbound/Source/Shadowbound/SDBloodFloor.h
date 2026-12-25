#pragma once

#include "CoreMinimal.h"
#include "Components/StaticMeshComponent.h"
#include "SDBloodFloor.generated.h"

class FSDPreload;
class UMaterialInstanceDynamic;
class UTexture2D;

// The blood that lies on the floor, as one liquid: how thick it stands in every small square of the stage. What lands is
// poured on top; where it stands thicker than the floor holds it, it runs outwards, slower the thinner it gets, and over
// a floor that is wet already it runs on by itself. So a pool grows as long as it is fed, and two that touch become one.
// Drawn by one flat sheet over the stage (M_BloodFloor), which shows only where there is enough of it.
UCLASS()
class USDBloodFloor : public UStaticMeshComponent
{
	GENERATED_BODY()

public:
	USDBloodFloor();
	static void WantAll(FSDPreload& Preload);

	// so much (cm3) on a patch half as long as Long and half as wide as Wide (cm), turned by Yaw
	void Pour(const FVector& At, double Volume, double Long, double Wide, double Yaw = 0.0);
	// for some seconds, from under what lies there: in the end a pool about this wide (cm, half of it)
	void Seep(const FVector& At, double Radius, double Seconds);
	// it shows there
	bool IsWet(const FVector& At) const;
	bool IsMoving() const { return bMoving; }
	void Advance(double Seconds);
	void Clear();

	static constexpr double kHeight = 0.3;   // cm: the sheet over the floor

private:
	static constexpr int32 kTile = 32;
	static constexpr int32 kWide = 40 * kTile, kDeep = 9 * kTile;
	static constexpr double kCell = 1.25;    // cm

	struct FSeep
	{
		FVector At;
		double Radius, Left, All;
	};
	int32 CellX(double X) const { return FMath::FloorToInt32(X / kCell) + kWide / 2; }
	int32 CellY(double Y) const { return FMath::FloorToInt32(Y / kCell) + kDeep / 2; }
	void Touch(int32 X, int32 Y) { Live[(Y / kTile) * (kWide / kTile) + X / kTile] = true; }
	void Flow(float Seconds);
	void Upload();
	void MakeSheet();

	TArray<float> Thick, Next;   // cm
	TArray<float> Holds;         // cm the floor holds without its running on: no two places alike
	TArray<bool> Live;           // tiles where it moves
	TArray<bool> Changed;        // ... or was changed since the sheet was drawn
	TArray<FSeep> Seeps;
	bool bMoving = false;
	bool bAny = false;
	double Slowest = 0.0;        // ms, the slowest step so far (logged)

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> Sheet;
};
