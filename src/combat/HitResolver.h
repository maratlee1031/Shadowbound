#pragma once

#include "combat/CombatTypes.h"

namespace sd {

class MoveLibrary;
class GuardData;
class ReactionData;
struct HitData;

// What happens to a defender when a hit connects.
struct HitOutcome {
    enum class Result {
        Hit,      // the defender plays `reaction` and loses `damage`
        Blocked,  // stopped by a guard: blockstun and pushback, no damage
        Evaded    // dodged: nothing happens
    };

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

    // guard: the defender's guard if its active window is on right now, or nullptr
    HitOutcome resolve(const HitData& hit, const GuardData* guard) const;

    // Same, given the guard the defender is performing and how far into its clip it is:
    // a guard raised too early or too late does not count.
    HitOutcome resolve(const HitData& hit, const GuardData* guard, double guardClipTime) const;

    // Whether the hit reaches a defender whose hips are `distance` body heights in front of the
    // attacker's hips at the moment of the hit. Throws only grab a defender standing near `reach`;
    // a shot reaches anyone in front up to its `range`.
    static bool inRange(const HitData& hit, double distance);

    // A fighter lying on the floor can only be hit by moves made for it (stomps); everything else
    // passes over it. Fighters on their feet (or in the air) can be hit by anything.
    static bool canHit(const HitData& hit, Pose defenderPose);

    // Spacing: when an attack starts with the defender closer than `connectDistance` (where the
    // move's first hit lands), the defender is shoved back by the returned amount (body heights)
    // during the wind-up, so a strike thrown at close range still lands instead of passing behind
    // the body. A defender farther away is not pulled in: that is a real miss. 0 = no push.
    static double pushIntoRange(double distance, double connectDistance);

    static constexpr double kReachTolerance = 0.08;  // body heights
    static constexpr double kSpacingSlack = 0.03;    // body heights
    static constexpr double kGrabTolerance = 0.3;    // body heights

private:
    const MoveLibrary& library_;
};

}  // namespace sd
