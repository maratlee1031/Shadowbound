#include "combat/HitResolver.h"

#include <cmath>

#include "combat/MoveLibrary.h"

namespace sd {

bool HitResolver::inRange(const HitData& hit, double distance) {
    if (distance < 0.0) return false;   // defender is behind the attacker
    if (hit.isShot()) return distance <= hit.range;
    if (hit.level == AttackLevel::Throw) return std::fabs(distance - hit.reach) <= kGrabTolerance;
    return distance <= hit.reach + kReachTolerance;
}

bool HitResolver::canHit(const HitData& hit, Pose defenderPose) {
    const bool down = defenderPose == Pose::LieFaceUp || defenderPose == Pose::LieFaceDown;
    return !down || hit.hitsDowned;
}

HitOutcome HitResolver::resolve(const HitData& hit, const GuardData* guard, double guardClipTime) const {
    return resolve(hit, guard && guard->isActiveAt(guardClipTime) ? guard : nullptr);
}

HitOutcome HitResolver::resolve(const HitData& hit, const GuardData* guard) const {
    HitOutcome out;
    if (guard && guard->blocks(hit.level)) {
        if (guard->isDodge()) {
            out.result = HitOutcome::Result::Evaded;
            return out;
        }
        out.result = HitOutcome::Result::Blocked;
        out.blockstun = hit.blockstun;
        out.pushback = hit.pushback;
        return out;
    }
    out.result = HitOutcome::Result::Hit;
    out.reaction = library_.reaction(hit.onHit);
    out.damage = hit.damage;
    return out;
}

double HitResolver::pushIntoRange(double distance, double connectDistance) {
    return distance < connectDistance - kSpacingSlack ? connectDistance - distance : 0.0;
}

}  // namespace sd
