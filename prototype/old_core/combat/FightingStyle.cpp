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

std::vector<const KomboString*> FightingStyle::stringsStartingWith(const std::vector<Input>& inputs) const {
    std::vector<const KomboString*> out;
    for (const KomboString& s : strings_) {
        if (s.steps.size() < inputs.size()) continue;
        bool same = true;
        for (std::size_t i = 0; i < inputs.size() && same; ++i) {
            same = s.steps[i].input.button == inputs[i].button && s.steps[i].input.direction == inputs[i].direction;
        }
        if (same) out.push_back(&s);
    }
    return out;
}

}  // namespace sd
