#include "combat/GuardData.h"

#include <utility>

namespace sd {

GuardData::GuardData(std::string id, std::string name, ClipRange clip, double activeFrom, double activeTo,
                     std::set<AttackLevel> blocks, GuardKind kind)
    : id_(std::move(id)),
      name_(std::move(name)),
      clip_(std::move(clip)),
      activeFrom_(activeFrom),
      activeTo_(activeTo),
      blocks_(std::move(blocks)),
      kind_(kind) {}

}  // namespace sd
