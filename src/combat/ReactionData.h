#pragma once

#include <string>
#include <vector>

#include "combat/CombatTypes.h"

namespace sd {

// One clip segment of a reaction, e.g. "fall backwards" or "get up from lying face up".
struct ReactionStep {
    ClipRange range;
    Pose startPose = Pose::Stand;
    Pose endPose = Pose::Stand;
    double holdEnd = 0.0;           // seconds to stay on the last frame (lying on the floor)
    bool syncWithAttacker = false;  // paired throws: plays in lockstep with the attacker's clip
    double blendIn = -1.0;          // seconds to cross-fade into this step; negative = the default
                                    // (longer for a throw whose victim has to turn around)
    double rate = 1.0;              // playback speed (a get-up played faster); synced steps follow
                                    // the attacker's clip instead
    bool keepOnFloor = false;       // "ground": the body is held on the floor (a recording that
                                    // lifts the victim off it, like a choke from a distance)

    double length() const { return range.length() / rate + holdEnd; }   // real seconds
};

// What a defender plays after being hit: a chain of steps that ends back on its feet.
class ReactionData {
public:
    ReactionData(std::string id, std::string name, std::vector<ReactionStep> steps);

    const std::string& id() const { return id_; }
    const std::string& name() const { return name_; }
    const std::vector<ReactionStep>& steps() const { return steps_; }

    double duration() const;      // total seconds, including holds
    Pose startPose() const;
    Pose endPose() const;
    bool knocksDown() const;      // passes through a lying pose
    bool isPaired() const;        // first step is driven by the attacker (throws)

private:
    std::string id_;
    std::string name_;
    std::vector<ReactionStep> steps_;
};

}  // namespace sd
