#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SDGoreBits.generated.h"

class FSDPreload;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;

// What is torn off a body in an execution: pieces of flesh and splinters of bone. They fly, turn over, come down as
// things fall, leave blood where they land, roll a little and stay. The film moves them on, so slow motion slows them too.
// It also has the look of a body's inside, for whatever shows it (Face).
UCLASS()
class ASDGoreBits : public AActor
{
	GENERATED_BODY()

public:
	// what the material M_Flesh shows
	enum class ELook : uint8 { Piece, Neck, Waist, Bone };

	ASDGoreBits();
	static void WantAll(FSDPreload& Preload);
	// Count pieces out of At, most of them Way (its length: cm/s), Wide: how far they spread round it (1: to all sides)
	void Burst(const FVector& At, const FVector& Way, double Wide, int32 Count, double Biggest);
	void Advance(double Seconds);
	// a piece of the inside, held by Of: the engine's sphere, 1 m across at a scale of 1
	static UStaticMeshComponent* Face(AActor& Of, ELook Look, float Lumps);

private:
	struct FPiece
	{
		TWeakObjectPtr<UStaticMeshComponent> Mesh;
		FVector P, V, Spin, Size;   // (cm, half its size)
		FQuat Turned;
		bool bLies = false;
	};
	TArray<FPiece> Pieces;
};
