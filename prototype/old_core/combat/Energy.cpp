#include "combat/Energy.h"

#include <algorithm>
#include <utility>

#include "combat/MoveData.h"

namespace sd {

EnergyMeter::EnergyMeter(EnergyRules rules) : rules_(std::move(rules)) {}

void EnergyMeter::add(double amount) { value_ = std::clamp(value_ + amount, 0.0, rules_.max); }

void EnergyMeter::hitLanded(const HitData& hit, const MoveData& move) {
    if (move.isSuper()) return;
    add(hit.damage * rules_.perDamage);
}

void EnergyMeter::blocked() { add(rules_.block); }

void EnergyMeter::guardWhiffed() { add(-rules_.whiffedGuard); }

bool EnergyMeter::canAfford(const MoveData& move) const { return value_ + 1e-9 >= move.cost(); }

bool EnergyMeter::spend(const MoveData& move) {
    if (!canAfford(move)) return false;
    add(-move.cost());
    return true;
}

}  // namespace sd
