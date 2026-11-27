#pragma once

#include <string>
#include <utility>
#include <vector>

#include "combat/Controls.h"
#include "combat/Locomotion.h"

namespace sd {

// A fighting style (boxing/MMA, capoeira, great sword, ...): how a character stands and walks, which
// weapons it carries, and which move each button does in each direction. Characters pick a style;
// styles share the move library.
class FightingStyle {
public:
    FightingStyle(std::string id, std::string name, LocomotionData locomotion, ControlScheme controls,
                  std::vector<std::string> weapons = {});

    const std::string& id() const { return id_; }
    const std::string& name() const { return name_; }
    const LocomotionData& locomotion() const { return locomotion_; }
    const ControlScheme& controls() const { return controls_; }
    // WeaponData ids held all the time (empty: bare hands)
    const std::vector<std::string>& weapons() const { return weapons_; }
    // The super this style can throw from the floor (the super button while knocked down; empty:
    // none). It waits until the get-up has lifted the body as high as the move's first frame (a
    // kneeling shot comes in at the get-up's crouch), then takes over from there.
    const std::string& wakeUp() const { return wakeUp_; }
    bool hasWakeUp() const { return !wakeUp_.empty(); }
    void setWakeUp(std::string moveId) { wakeUp_ = std::move(moveId); }

private:
    std::string id_;
    std::string name_;
    LocomotionData locomotion_;
    ControlScheme controls_;
    std::vector<std::string> weapons_;
    std::string wakeUp_;
};

}  // namespace sd
