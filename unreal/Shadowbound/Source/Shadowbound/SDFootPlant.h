#pragma once

#include "CoreMinimal.h"

struct FPoseContext;

// Where a fighter's body is when its pose is drawn.
struct FSDStance
{
	float X = 0.f;           // along the fight line (cm)
	float Height = 0.f;      // off the floor (cm)
	float Facing = 1.f;      // 1 or -1
	float Scale = 1.f;       // the model drawn this much bigger or smaller
	bool bOnFeet = false;    // standing on the floor: not in the air, not down, not in a throw's hold
	bool bReeling = false;   // thrown back by a blow: not master of its feet, it takes no steps
	bool bAtEase = false;    // standing, walking or guarding, out of any move: its feet are its own
	bool bGuarding = false;  // in its guard (pushed back too): moved, its feet slide along with it, never stepping
};

// Keeps a fighter's feet from sliding. The fight moves a body as the fight needs it (thrown back by a
// blow, stepping in after it), seldom just as far as the clip's own steps go, and a foot standing on the
// floor would be dragged along. Here a foot that comes down stays on its spot while the body moves over
// it: the leg reaches for it, the heel coming up when it gets long. Once the body is too far away the foot
// is lifted and set down where the clip has it: a step, as a person would take (MK1). A foot the clip itself is
// moving, however low, is not held either, except when the body stands still out of a move: there the clip
// only slides it along the floor (going from one stance to another, the feet changing places), and it is
// stepped over instead, one foot after the other. A body thrown back by
// a blow takes no steps: its feet stay behind and follow slowly along the floor, as MK1's do.
// A foot that is where the clip has it leaves the leg exactly as the clip has it, and the knee turns only as
// much as the leg's own line does: nothing jumps when a foot is planted or let go.
class FSDFootPlant
{
public:
	// `Now`: fight frames shown so far. `Speed`: cm a frame the clip itself moves each foot (left, right).
	// Changes the legs of `Pose` (its root already in place).
	void Apply(FPoseContext& Pose, const FSDStance& Stance, float Now, const float (&Speed)[2]);

private:
	enum class EFoot : uint8
	{
		Free,       // in the air, or wherever the clip has it
		Planted,    // stands on Spot
		Stepping,   // being lifted over to where the clip has it
	};
	struct FLeg
	{
		EFoot State = EFoot::Free;
		FVector2D Spot = FVector2D::ZeroVector;      // on the floor: (across, along the fight line)
		FVector2D Offset = FVector2D::ZeroVector;    // from where the clip has the foot to where it is shown
		FVector2D From = FVector2D::ZeroVector;      // the offset it was let go with
		float Step = 0.f;                            // how far through the step, or back to the clip's way (0..1)
		float Frames = 1.f;                          // fight frames that takes
		float Lift = 0.f;                            // cm off the floor on top of the clip's
		float Heel = 0.f;                            // how far the heel is up, the foot turned over its ball (degrees)
		float Settled = 0.f;                         // fight frames it has stood there with the body still
	};
	static void Advance(FLeg& Leg, const FLeg& Other, const FVector2D& Clip, float Height, float Speed, const FSDStance& Stance, bool bStill, float Dt);

	FLeg Legs[2];
	float At = -1.f;
	float LastX = 0.f;
	float LastFacing = 0.f;
};
