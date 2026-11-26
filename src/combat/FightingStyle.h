#pragma once

#include <string>

#include "combat/Controls.h"
#include "combat/Locomotion.h"

namespace sd {

// A fighting style (boxing/MMA, capoeira, ...): how a character stands and walks, and which move
// each button does in each direction. Characters pick a style; styles share the move library.
class FightingStyle {
public:
    FightingStyle(std::string id, std::string name, LocomotionData locomotion, ControlScheme controls);

    const std::string& id() const { return id_; }
    const std::string& name() const { return name_; }
    const LocomotionData& locomotion() const { return locomotion_; }
    const ControlScheme& controls() const { return controls_; }

private:
    std::string id_;
    std::string name_;
    LocomotionData locomotion_;
    ControlScheme controls_;
};

}  // namespace sd
