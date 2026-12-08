#pragma once

namespace sd {

class MoveData;
struct HitData;

// How energy (for supers, 大招) is earned and lost; data ("energy" in data/moves.json).
struct EnergyRules {
    double max = 100.0;
    double perDamage = 1.0;     // landing a blow earns its damage times this
    double block = 10.0;        // stopping a blow with a guard or a dodge
    double whiffedGuard = 5.0;  // lost when a guard or dodge ends without stopping anything
};

// One fighter's energy bar. Fighting earns it: landing blows and stopping them. Guarding at
// nothing costs a little, so mashing the guard button doesn't pay. Supers spend it.
class EnergyMeter {
public:
    explicit EnergyMeter(EnergyRules rules = {});

    double value() const { return value_; }
    double fraction() const { return rules_.max > 0.0 ? value_ / rules_.max : 0.0; }
    const EnergyRules& rules() const { return rules_; }

    // A blow of `move` landed. Blows of supers earn nothing (a super can't pay for the next one).
    void hitLanded(const HitData& hit, const MoveData& move);
    void blocked();         // this fighter's guard or dodge stopped a blow
    void guardWhiffed();    // this fighter's guard or dodge ended without stopping anything

    bool canAfford(const MoveData& move) const;
    // Pays for a super; false (and nothing spent) when there isn't enough energy.
    bool spend(const MoveData& move);

private:
    void add(double amount);

    EnergyRules rules_;
    double value_ = 0.0;
};

}  // namespace sd
