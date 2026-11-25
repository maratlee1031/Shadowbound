#include "combat/GuardData.h"

#include <utility>

namespace sd {

GuardData::GuardData(std::string id, std::string name, ClipRange clip, double holdFrom, double holdTo,
                     std::set<AttackLevel> blocks)
    : id_(std::move(id)),
      name_(std::move(name)),
      clip_(std::move(clip)),
      holdFrom_(holdFrom),
      holdTo_(holdTo),
      blocks_(std::move(blocks)) {}

}  // namespace sd
