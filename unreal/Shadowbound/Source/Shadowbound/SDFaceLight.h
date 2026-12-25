#pragma once

#include "CoreMinimal.h"
#include "UObject/WeakObjectPtr.h"

class AActor;
class USpotLightComponent;

// One hard light on a face, from its side: half of the face lit, the other half in the dark, and only a thin edge of the
// fighter's own colour (data/showcase.json "glow") round the dark half. The select screen, its tiles' pictures and the
// match's opening shots are all lit so.
// Lights belong to the actor they are made on; they light one lighting channel only (1 or 2: the
// fighters, not the stage, nor the other one's fighter).
class FSDFaceLight
{
public:
	void Make(AActor* Owner, int32 Channel = 1);
	// round a head that looks along FaceYaw; Side: which side of the face is lit (+1: its yaw and more, -1: and less)
	void Aim(const FVector& Head, double FaceYaw, double Side);
	// whose face it is: the edge's colour, and how high the light must come from (showcase.json "faceLight": low, under a
	// hat's brim)
	void SetFighter(const FString& CharacterId);
	void SetStrength(float KeyCandelas, float EdgeCandelas);
	// this actor is reached by the lights of this channel too (0: by the stage's alone, as in the fight)
	// (bAlone: by nothing else, the stage's lamps not either)
	static void Reach(AActor& Lit, int32 Channel, bool bAlone = false);

	static constexpr double kAway = 150.0;     // cm from the head

private:
	double KeyUp = 0.0;
	TWeakObjectPtr<USpotLightComponent> Key;
	TWeakObjectPtr<USpotLightComponent> Edge;
};
