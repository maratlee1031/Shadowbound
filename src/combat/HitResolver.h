#pragma once

namespace sd {

class MoveLibrary;
class GuardData;
class ReactionData;
struct HitData;

// What happens to a defender when a hit connects.
struct HitOutcome {
    enum class Result { Hit, Blocked };

    Result result = Result::Hit;
    const ReactionData* reaction = nullptr;   // the reaction to play when Result::Hit
    int damage = 0;
    double blockstun = 0.0;                   // seconds stuck in guard when Result::Blocked
    double pushback = 0.0;                    // body heights pushed back when Result::Blocked
};

// Decides hit or block from the attack level and the defender's current guard.
// Rules come from data: each guard lists the levels it stops (GuardData::blocks).
class HitResolver {
public:
    explicit HitResolver(const MoveLibrary& library) : library_(library) {}

    // guard: the defender's active guard, or nullptr when it isn't guarding
    HitOutcome resolve(const HitData& hit, const GuardData* guard) const;

    // Whether the hit reaches a defender `distance` body heights in front of where the attacker
    // started the move. Strikes reach up to `reach` plus the defender's body depth; throws only
    // grab a defender standing near `reach`.
    static bool inRange(const HitData& hit, double distance);

    static constexpr double kBodyDepth = 0.15;      // body heights
    static constexpr double kGrabTolerance = 0.3;   // body heights

private:
    const MoveLibrary& library_;
};

}  // namespace sd
