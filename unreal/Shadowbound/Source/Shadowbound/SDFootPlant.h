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
	bool bReeling = false;   // thrown back by a blow: it steps back to keep its feet under it
	float Thrown = 0.f;      // ... and is still to go this far (cm, along the way it faces: back is negative)
	bool bAtEase = false;    // standing, walking or guarding, out of any move: its feet are its own
	bool bGuarding = false;  // in its guard (pushed back too): moved, its feet slide along with it, never stepping
	bool bChoreo = false;    // doing a two-person move: its feet are its clip's own, never held (only lifted off the floor when swung along it)
	float Aim = 0.f;         // degrees the upper body is turned up about the waist (a blade aimed at the body)
};

// Keeps a fighter's feet from sliding. The fight moves a body as the fight needs it (thrown back by a
// blow, stepping in after it), seldom just as far as the clip's own steps go, and a foot standing on the
// floor would be dragged along. Here a foot that comes down stays on its spot while the body moves over
// it: the leg reaches for it, the heel coming up when it gets long. Once the body is too far away the foot
// is lifted and set down where the clip has it: a step, as a person would take (MK1). Walking, a foot the
// clip itself is moving, however low, is not held. But in a move, or with the body standing still, a foot on
// the floor stays put whatever the clip does with it on the floor (a boxer's bounce, a stance shifting, one clip
// blending into the next: all of it reads as the feet twitching): it is stepped over, once, only when the clip
// has it far off, and let go only when the clip lifts it high (a kick). A body thrown back by a blow staggers (MK11):
// one foot is off the floor at once and comes down where the body is going to be, then the other follows; each
// stands still from where it landed.
// And a foot near the floor never jumps: one the clip moves faster than a foot goes (a swing played fast) gets
// there over two or three frames.
// A foot that is where the clip has it leaves the leg exactly as the clip has it, and the knee turns only as
// much as the leg's own line does: nothing jumps when a foot is planted or let go.
// A body standing still with its feet wide apart hangs a little lower instead, when a leg is too short for it: the
// heel of SHURA's front foot came up and went down again with every breath.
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
		Staggering, // the same, thrown back by a blow: to where the clip will have it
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
		float Flat = 0.f;                            // how far a heel the clip leaves a little up is put down (degrees)
		float Down = 0.f;                            // ... and how far the whole foot is, to stand as low as the other (cm)
		FVector2D Late = FVector2D::ZeroVector;      // how far it is shown behind the clip's quick move (fading)
		FVector2D LastRel = FVector2D::ZeroVector;   // where it was shown last, from the body
		bool bSeen = false;
	};
	// `Moved`: how far the body went along the fight line since
	static void Advance(FLeg& Leg, const FLeg& Other, const FVector2D& Clip, float Height, float Speed, const FSDStance& Stance, bool bStill,
		float Moved, float Dt);
	// a foot on its way back under a body a blow throws back
	static void Stagger(FLeg& Leg, const FVector2D& Clip, const FSDStance& Stance, float Dt);

	FLeg Legs[2];
	float Sunk = 0.f;     // how much lower the hips are than the clip has them (cm) ...
	float SinkTo = 0.f;   // ... and are going to be
	float At = -1.f;
	float LastX = 0.f;
	float LastFacing = 0.f;
};
