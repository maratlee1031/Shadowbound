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

}  // namespace sd
