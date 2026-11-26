#include "combat/WeaponData.h"

#include <stdexcept>
#include <utility>

namespace sd {

WeaponKind parseWeaponKind(const std::string& s) {
    if (s == "blade") return WeaponKind::Blade;
    if (s == "shield") return WeaponKind::Shield;
    throw std::invalid_argument("unknown weapon kind \"" + s + "\" (expected blade or shield)");
}

const char* toString(WeaponKind k) {
    switch (k) {
        case WeaponKind::Blade: return "blade";
        case WeaponKind::Shield: return "shield";
    }
    return "?";
}

WeaponData::WeaponData(std::string id, std::string name, WeaponKind kind, std::string hand, WeaponShape shape)
    : id_(std::move(id)), name_(std::move(name)), kind_(kind), hand_(std::move(hand)), shape_(shape) {}

}  // namespace sd
