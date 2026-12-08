#pragma once

#include <vector>

#include "combat/CombatTypes.h"

namespace sd {

// Standing and walking. `forward` and `backward` are each one seamless walk cycle.
struct LocomotionData {
    std::vector<ClipRange> idles;   // idle variations; one is picked at random each time an idle ends
    ClipRange forward;
    ClipRange backward;
    double forwardRate = 1.0;       // playback speed of the walk cycles
    double backwardRate = 1.0;
    double forwardSpeed = 0.3;      // resulting walk speed in body heights per second
    double backwardSpeed = 0.25;
};

}  // namespace sd
