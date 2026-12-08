#pragma once

#include <string>
#include <string_view>

namespace sd {

// Height band an attack lands in. Guards declare which bands they stop; throws cannot be guarded.
enum class AttackLevel { High, Mid, Low, Throw };

// Body pose at the start or end of an animation step. Consecutive steps must agree
// (e.g. a fall that ends lying face up must be followed by a get-up that starts face up).
enum class Pose { Stand, Air, LieFaceUp, LieFaceDown, Kneel };

// Where an attack is at a given moment of its clip.
enum class MovePhase { Startup, Active, Recovery, Finished };

// Parsing from the JSON spelling ("high", "lie_up", ...). Throws std::invalid_argument.
AttackLevel parseAttackLevel(std::string_view text);
Pose parsePose(std::string_view text);

const char* toString(AttackLevel level);
const char* toString(Pose pose);
const char* toString(MovePhase phase);

// A time window [from, to] of an animation clip, in clip seconds.
struct ClipRange {
    std::string clip;   // clip id in MoveLibrary::clips()
    double from = 0.0;
    double to = 0.0;

    double length() const { return to - from; }
    bool contains(double t) const { return t >= from && t <= to; }
};

// A stretch [from, to] of a clip whose travel along the ground is changed: the clip's own travel is
// multiplied by `scale` (a dash or a leap that carries the body too far, or slides it along the
// floor), and the body is also moved `shift` body heights along its facing, eased in and out
// (negative = backward: a backflip recorded on the spot made to land a little behind).
// Presentation and spacing: where the body ends up, not when anything happens.
struct RootMotionSpan {
    double from = 0.0;
    double to = 0.0;
    double scale = 1.0;
    double shift = 0.0;
};

}  // namespace sd
