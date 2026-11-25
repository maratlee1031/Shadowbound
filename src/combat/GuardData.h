#pragma once

#include <set>
#include <string>

#include "combat/CombatTypes.h"

namespace sd {

// A guard stance. Its clip has three parts: raise [from, holdFrom], hold [holdFrom, holdTo]
// (repeated while the guard is held), and lower [holdTo, to].
class GuardData {
public:
    GuardData(std::string id, std::string name, ClipRange clip, double holdFrom, double holdTo,
              std::set<AttackLevel> blocks);

    const std::string& id() const { return id_; }
    const std::string& name() const { return name_; }
    const ClipRange& clip() const { return clip_; }
    double holdFrom() const { return holdFrom_; }
    double holdTo() const { return holdTo_; }
    const std::set<AttackLevel>& blockedLevels() const { return blocks_; }

    bool blocks(AttackLevel level) const { return blocks_.count(level) > 0; }

private:
    std::string id_;
    std::string name_;
    ClipRange clip_;
    double holdFrom_;
    double holdTo_;
    std::set<AttackLevel> blocks_;
};

}  // namespace sd
