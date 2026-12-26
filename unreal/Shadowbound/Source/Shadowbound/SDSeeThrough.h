#pragma once

#include "CoreMinimal.h"
#include "UObject/WeakObjectPtr.h"

class AActor;
class ASceneCapture2D;

// What the camera would see if somebody were not standing there: drawn into RT_Behind, which M_Hole shows where a hole goes
// right through that body. Only while such a hole is looked at: it is the whole stage drawn a second time.
class FSDSeeThrough
{
public:
	// (the same eye as the camera's, in the same picture)
	void Look(const AActor& Body, const FVector& Loc, const FRotator& Rot, float Fov);
	void End();

private:
	TWeakObjectPtr<ASceneCapture2D> Eye;
};
