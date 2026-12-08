#include "combat/CombatTypes.h"

#include <stdexcept>

namespace sd {

AttackLevel parseAttackLevel(std::string_view text) {
    if (text == "high") return AttackLevel::High;
    if (text == "mid") return AttackLevel::Mid;
    if (text == "low") return AttackLevel::Low;
    if (text == "throw") return AttackLevel::Throw;
    throw std::invalid_argument("unknown attack level \"" + std::string(text) + "\" (expected high, mid, low or throw)");
}

Pose parsePose(std::string_view text) {
    if (text == "stand") return Pose::Stand;
    if (text == "air") return Pose::Air;
    if (text == "lie_up") return Pose::LieFaceUp;
    if (text == "lie_down") return Pose::LieFaceDown;
    if (text == "kneel") return Pose::Kneel;
    throw std::invalid_argument("unknown pose \"" + std::string(text) + "\" (expected stand, air, lie_up, lie_down or kneel)");
}

const char* toString(AttackLevel level) {
    switch (level) {
        case AttackLevel::High: return "high";
        case AttackLevel::Mid: return "mid";
        case AttackLevel::Low: return "low";
        case AttackLevel::Throw: return "throw";
    }
    return "?";
}

const char* toString(Pose pose) {
    switch (pose) {
        case Pose::Stand: return "stand";
        case Pose::Air: return "air";
        case Pose::LieFaceUp: return "lie_up";
        case Pose::LieFaceDown: return "lie_down";
        case Pose::Kneel: return "kneel";
    }
    return "?";
}

const char* toString(MovePhase phase) {
    switch (phase) {
        case MovePhase::Startup: return "startup";
        case MovePhase::Active: return "active";
        case MovePhase::Recovery: return "recovery";
        case MovePhase::Finished: return "finished";
    }
    return "?";
}

}  // namespace sd
