#pragma once

#include "CoreMinimal.h"

struct FPoseContext;

// Closes the fingers of a hand round what it holds. A model that borrows its clips from another body keeps that
// body's hands only roughly: its fingers stand open and the weapon seems to float in them. Here each finger is laid
// round the grip joint by joint, whatever the clip had, and the thumb comes round the other side.
class FSDClosedFist
{
public:
	// Side: "_r" or "_l"
	explicit FSDClosedFist(const FString& InSide = FString()) : Side(InSide) {}

	void Apply(FPoseContext& Pose) const;

private:
	FString Side;
};
