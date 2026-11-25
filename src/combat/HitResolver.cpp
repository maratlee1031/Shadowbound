#include "combat/HitResolver.h"

#include <cmath>

#include "combat/MoveLibrary.h"

namespace sd {

bool HitResolver::inRange(const HitData& hit, double distance) {
    if (distance < 0.0) return false;   // defender is behind the attacker
    if (hit.level == AttackLevel::Throw) return std::fabs(distance - hit.reach) <= kGrabTolerance;
    return distance <= hit.reach + kBodyDepth;
}

HitOutcome HitResolver::resolve(const HitData& hit, const GuardData* guard) const {
    HitOutcome out;
    if (guard && guard->blocks(hit.level)) {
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

}  // namespace sd
