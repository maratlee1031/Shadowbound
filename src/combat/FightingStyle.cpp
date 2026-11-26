#include "combat/FightingStyle.h"

#include <utility>

namespace sd {

FightingStyle::FightingStyle(std::string id, std::string name, LocomotionData locomotion, ControlScheme controls,
                             std::vector<std::string> weapons)
    : id_(std::move(id)),
      name_(std::move(name)),
      locomotion_(std::move(locomotion)),
      controls_(std::move(controls)),
      weapons_(std::move(weapons)) {}

}  // namespace sd
