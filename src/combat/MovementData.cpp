#include "combat/MovementData.h"

#include <utility>

namespace sd {

MovementData::MovementData(std::string id, std::string name, ClipRange clip, double rate)
    : id_(std::move(id)), name_(std::move(name)), clip_(std::move(clip)), rate_(rate) {}

}  // namespace sd
