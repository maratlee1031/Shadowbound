#pragma once

#include <string>

namespace sd {

enum class WeaponKind {
    Blade,    // strikes: a sword, an axe; its hits use the "Weapon" limb
    Shield,   // carried on the forearm; it doesn't strike
    Gun       // held in the fist; its hits are shots (HitData::range), not blows
};

WeaponKind parseWeaponKind(const std::string& s);   // "blade", "shield" or "gun"; throws std::invalid_argument
const char* toString(WeaponKind k);

// How a weapon is drawn and where its blade is, in body heights. The clips only move the hands as
// if they held something, so the game builds the weapon itself and puts it in the fist.
struct WeaponShape {
    double blade = 0.0;     // blade length, from the guard to the tip
    double width = 0.03;    // blade width (also the radius of its hitbox)
    double guardAt = 0.04;  // the guard's distance from the centre of the fist
    double grip = 0.09;     // handle length below the fist
    double guard = 0.1;     // crossguard width
    double radius = 0.16;   // shields: radius
    bool twoHanded = false; // held in both fists, one below the other (a great sword)
    bool reverseGrip = false; // held point down, the blade out of the little-finger side of the
                              // fist (a dagger held like an ice pick)
    double curve = 0.0;     // radians the blade bends toward its edge, root to tip (a claw knife)
    bool ring = false;      // a finger ring at the end of the handle (a karambit)
    double barrel = 0.0;    // guns: barrel length, out over the index finger
};

// A weapon a fighter holds (data: "weapons"). Styles say which ones they carry; moves say which
// one they strike with.
class WeaponData {
public:
    WeaponData(std::string id, std::string name, WeaponKind kind, std::string hand, WeaponShape shape);

    const std::string& id() const { return id_; }
    const std::string& name() const { return name_; }
    WeaponKind kind() const { return kind_; }
    const std::string& hand() const { return hand_; }   // "RightHand" or "LeftHand"
    const WeaponShape& shape() const { return shape_; }

    bool strikes() const { return kind_ == WeaponKind::Blade; }
    // how far the blade's tip lies past the centre of the fist (body heights); a curved blade
    // reaches as far as its chord
    double tipDistance() const;

private:
    std::string id_;
    std::string name_;
    WeaponKind kind_;
    std::string hand_;
    WeaponShape shape_;
};

}  // namespace sd
