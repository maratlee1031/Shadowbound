#pragma once

#include "CoreMinimal.h"

class UMeshComponent;

// What a held weapon's shape says about it, whichever kind of mesh it is: a long one is a blade, and where its two
// ends are shows where its blows land (ASDFighterActor::BladeCrossing) and where its light goes (USDWeaponGlow).
class FSDBlade
{
public:
	// a long one (a round one, a shield, is not)
	static bool Is(const UMeshComponent* Prop);
	// its two ends along its longest side, in its own space: Tip the one further from the hand
	static void Ends(const UMeshComponent* Blade, FVector& Hilt, FVector& Tip);
	// where the hand holding it is, in its own space
	static FVector Hand(const UMeshComponent* Blade);

private:
	static FBox Box(const UMeshComponent* Prop);   // around the mesh, in its own space (not valid without one)
};
