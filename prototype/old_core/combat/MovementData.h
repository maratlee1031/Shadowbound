#pragma once

#include <string>
#include <utility>
#include <vector>

#include "combat/CombatTypes.h"

namespace sd {

// A roll, flip or jump that carries the body somewhere (button 動). Unlike a dodge it gives no
// protection: a blow that reaches the body still lands and cuts it short. While it plays, the
// body passes through the opponent's (rolling under it, vaulting over it); if it ends on the far
// side, the two turn round to face each other again.
class MovementData {
public:
    MovementData(std::string id, std::string name, ClipRange clip, double rate = 1.0);

    const std::string& id() const { return id_; }
    const std::string& name() const { return name_; }
    const ClipRange& clip() const { return clip_; }
    double rate() const { return rate_; }       // playback speed, as for moves
    void scaleSpeed(double factor) { rate_ *= factor; }   // Tempo
    double time() const { return clip_.length() / rate_; }   // real seconds it takes

    // How far it carries the body, changed along stretches of the clip (a dive that slides too far
    // along the floor, a backflip made to land a little behind).
    const std::vector<RootMotionSpan>& rootMotion() const { return rootMotion_; }
    void setRootMotion(std::vector<RootMotionSpan> spans) { rootMotion_ = std::move(spans); }

private:
    std::string id_;
    std::string name_;
    ClipRange clip_;
    double rate_;
    std::vector<RootMotionSpan> rootMotion_;
};

}  // namespace sd
