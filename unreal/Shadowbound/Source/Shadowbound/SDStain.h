#pragma once

#include "CoreMinimal.h"

class USkeletalMeshComponent;

// The parts of a body that have turned black: what somebody did and will not own up to climbs up the arm that did it, one
// stretch after another. Laid over the model, whatever it wears, and measured on the model as it was made (its arms away from
// it): a hand that hangs beside the coat doesn't blacken the coat.
class FSDStain
{
public:
	// how many stretches of `Body` are black (0: none, and nothing is laid over it). 1: the right hand; kAll: every one there is,
	// from head to foot
	static constexpr int32 kAll = 9;
	static void Put(USkeletalMeshComponent* Body, int32 Parts);
};
