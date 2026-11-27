#pragma once

#include <optional>
#include <set>
#include <string>

#include "combat/CombatTypes.h"

namespace sd {

// How a defensive action stops an attack.
enum class GuardKind {
    Block,  // arms take the blow: no damage, but the defender is stuck briefly (blockstun)
    Dodge   // the body is out of the way (ducking under, jumping over): nothing happens at all
};

// A guard or dodge is a short, timed action, not a stance that can be held: it stops attacks of
// its levels only during its active window [activeFrom, activeTo] (clip time).
// Guarding or dodging too early or too late lets the hit through.
class GuardData {
public:
    GuardData(std::string id, std::string name, ClipRange clip, double activeFrom, double activeTo,
              std::set<AttackLevel> blocks, GuardKind kind = GuardKind::Block);

    const std::string& id() const { return id_; }
    const std::string& name() const { return name_; }
    const ClipRange& clip() const { return clip_; }
    double activeFrom() const { return activeFrom_; }
    double activeTo() const { return activeTo_; }
    const std::set<AttackLevel>& blockedLevels() const { return blocks_; }
    GuardKind kind() const { return kind_; }
    bool isDodge() const { return kind_ == GuardKind::Dodge; }

    // stops attacks of this level (by blocking or by being out of the way)
    bool blocks(AttackLevel level) const { return blocks_.count(level) > 0; }
    bool isActiveAt(double clipTime) const { return clipTime >= activeFrom_ && clipTime <= activeTo_; }

    // Seconds from pressing guard until it starts working, and how long it works.
    double startupTime() const { return activeFrom_ - clip_.from; }
    double activeTime() const { return activeTo_ - activeFrom_; }

    // Blocks only: what the defender plays when a blow lands on the guard (a shield taking the hit
    // and rocking back), stretched over the blockstun. Without one the guard pose is held still.
    const std::optional<ClipRange>& impact() const { return impact_; }
    void setImpact(ClipRange impact) { impact_ = std::move(impact); }

private:
    std::string id_;
    std::string name_;
    ClipRange clip_;
    double activeFrom_;
    double activeTo_;
    std::set<AttackLevel> blocks_;
    GuardKind kind_;
    std::optional<ClipRange> impact_;
};

}  // namespace sd
