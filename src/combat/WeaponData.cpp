#include "combat/WeaponData.h"

#include <cmath>
#include <stdexcept>
#include <utility>

namespace sd {

WeaponKind parseWeaponKind(const std::string& s) {
    if (s == "blade") return WeaponKind::Blade;
    if (s == "shield") return WeaponKind::Shield;
    if (s == "gun") return WeaponKind::Gun;
    throw std::invalid_argument("unknown weapon kind \"" + s + "\" (expected blade, shield or gun)");
}

const char* toString(WeaponKind k) {
    switch (k) {
        case WeaponKind::Blade: return "blade";
        case WeaponKind::Shield: return "shield";
        case WeaponKind::Gun: return "gun";
    }
    return "?";
}

WeaponData::WeaponData(std::string id, std::string name, WeaponKind kind, std::string hand, WeaponShape shape)
    : id_(std::move(id)), name_(std::move(name)), kind_(kind), hand_(std::move(hand)), shape_(shape) {}

double WeaponData::tipDistance() const {
    const double c = std::fabs(shape_.curve);
    // a blade bent into an arc of length `blade`: its tip lies at the chord, 2 R sin(c / 2), R = blade / c
    const double chord = c < 1e-6 ? shape_.blade : 2.0 * (shape_.blade / c) * std::sin(c / 2.0);
    return shape_.guardAt + chord;
}

}  // namespace sd
