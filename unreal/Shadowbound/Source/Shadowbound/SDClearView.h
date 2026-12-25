#pragma once

#include "CoreMinimal.h"
#include "UObject/WeakObjectPtr.h"
#include "UObject/WeakObjectPtrTemplates.h"

class USceneComponent;
class UStaticMeshComponent;
class UWorld;

// What of a place stands between a film's camera and the fighters, taken out of the picture for as long as a shot
// lasts. The places are built for one camera (FSDPlace::Camera); an execution's goes all round the two, and in the
// dungeon it ended up behind a pillar or in a cage.
class FSDClearView
{
public:
	// the place there is now: every solid piece of it that could be in the way of a film of the two at Middle
	void Begin(UWorld* World, const FVector& Middle);
	// a new shot: all that was taken out is back
	void Cut();
	// the camera at Eye looks at Aim, seeing Tan (the tangent of half its lens) to each side
	void Look(const FVector& Eye, const FRotator& Way, const FVector& Aim, double Tan);
	void End();

private:
	struct FPiece
	{
		TWeakObjectPtr<UStaticMeshComponent> Mesh;
		FBox Box;
		bool HangsAsLamp() const;
	};
	void Take(const FPiece& Piece);
	TArray<FPiece> Pieces;
	TArray<TWeakObjectPtr<UStaticMeshComponent>> Out;
	TArray<TWeakObjectPtr<USceneComponent>> Dark;   // the lamps over them and their lights, out for the whole film
};
