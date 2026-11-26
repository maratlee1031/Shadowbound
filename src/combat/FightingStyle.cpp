#include "combat/FightingStyle.h"

#include <utility>

namespace sd {

FightingStyle::FightingStyle(std::string id, std::string name, LocomotionData locomotion, ControlScheme controls)
    : id_(std::move(id)), name_(std::move(name)), locomotion_(std::move(locomotion)), controls_(std::move(controls)) {}

}  // namespace sd
