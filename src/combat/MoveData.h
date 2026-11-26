#pragma once

#include <optional>
#include <string>
#include <vector>

#include "combat/CombatTypes.h"

namespace sd {

// One moment in an attack where it can connect.
struct HitData {
    double time = 0.0;        // clip time of contact
    double window = 0.06;     // seconds the hit stays active, centred on `time`
    std::string limb;         // canonical bone that strikes (e.g. "RightFoot"), or "Weapon" for the
                              // blade of the move's weapon; for effects and debugging
    AttackLevel level = AttackLevel::Mid;
    int damage = 0;
    double reach = 0.0;       // body heights between the two fighters' hips at the moment of contact
                              // when the strike just touches the defender's body; for throws, where
                              // the defender must stand to be grabbed
    std::string onHit;        // reaction id the defender plays when this hit lands
    bool mirrorReaction = false;  // play the reaction mirrored (the blow comes from the other side)
    double knockback = 0.1;   // body heights the defender is driven back when hit
    double blockstun = 0.2;   // seconds the defender is stuck in guard when this hit is blocked
    double pushback = 0.05;   // body heights the defender slides back when blocking
    bool hitsDowned = false;  // can hit a defender lying on the floor (a stomp); others pass over it

    double activeStart() const { return time - window * 0.5; }
    double activeEnd() const { return time + window * 0.5; }
    bool isActiveAt(double t) const { return t >= activeStart() && t <= activeEnd(); }
};

// How the defender is placed for moves that hold the opponent (throws).
struct Pairing {
    enum class Mode {
        None,         // ordinary strike: the defender stays where it is
        SharedSpace,  // both clips were recorded together: play them in the same space
        Offset        // clips recorded separately: defender stands `distance` in front, facing back
    };
    Mode mode = Mode::None;
    double distance = 0.0;    // body heights in front of the attacker, for Mode::Offset
    double lateral = 0.0;     // body heights to the attacker's right, for Mode::Offset
                              // (a takedown goes in with the head beside the body, not through it)
    double yaw = 0.0;         // degrees the victim is turned away from facing the attacker, for Mode::Offset
};

// Staging: presentation data for a move whose clip doesn't fit the opponent's by itself (e.g. a
// flying throw recorded alone). Hit timing doesn't depend on it; the animation side uses it.

// Moves the whole body up (+) or down (-) for a while, eased in and out: a leap that should come
// down lower so the legs land around a neck.
struct Lift {
    double from = 0.0;     // clip time
    double to = 0.0;
    double height = 0.0;   // body heights
    double ramp = 0.3;     // seconds to ease in and to ease out
    bool active() const { return height != 0.0 && to > from; }
    double at(double clipTime) const;   // body heights at clipTime
};

// While the victim of a throw is held, its `victimBone` stays at the attacker's `attackerBones`
// (`offset` body heights in front of the attacker's chest; without one, wherever it was at `from`),
// so two clips recorded apart don't drift apart before the release.
struct Hold {
    enum class Mover {
        Victim,    // the victim is slid along the ground to the attacker
        Attacker   // the attacker is moved instead: it is in the air then (a leap onto the shoulders)
    };
    double from = 0.0;
    double to = 0.0;
    std::string victimBone;
    std::vector<std::string> attackerBones;
    std::optional<double> offset;
    bool vertical = false;         // also match the height (only an attacker in the air can move up and down)
    Mover mover = Mover::Victim;
    std::string squeeze;           // "legs" or "arms" close round the victim's bone from both sides; "" = none
};
Hold::Mover parseHoldMover(const std::string& s);   // "victim" or "attacker"; throws std::invalid_argument

// Played after the move instead of going straight back to idle (landing a flip on the feet
// instead of falling), continuing from wherever the move left the body.
struct Recovery {
    ClipRange clip;
    double blendIn = 0.2;
    double rate = 1.0;
    double time() const { return clip.length() / rate; }
};

struct MoveStaging {
    Lift lift;
    std::optional<Hold> hold;
    std::optional<Recovery> recover;
};

// An attack: which part of which clip it plays, and when and how it hits.
// Pure data plus timing queries; it knows nothing about input, characters or rendering.
class MoveData {
public:
    MoveData(std::string id, std::string name, std::string kind, ClipRange clip, std::vector<HitData> hits,
             Pairing pairing = {}, double blendIn = 0.1, double blendOut = 0.15, Pose startPose = Pose::Stand,
             double rate = 1.0, Pose endPose = Pose::Stand);

    const std::string& id() const { return id_; }
    const std::string& name() const { return name_; }
    const std::string& kind() const { return kind_; }   // "punch", "kick", "throw", ... (free-form, for menus)
    const ClipRange& clip() const { return clip_; }
    const std::vector<HitData>& hits() const { return hits_; }   // sorted by time
    const Pairing& pairing() const { return pairing_; }
    double blendIn() const { return blendIn_; }
    double blendOut() const { return blendOut_; }
    // The pose the fighter must be in to use this move: Stand for normal moves,
    // LieFaceUp for attacks made from the floor instead of getting up.
    Pose startPose() const { return startPose_; }
    // The pose the move ends in. Anything but Stand is followed by MoveLibrary::getup(endPose()).
    Pose endPose() const { return endPose_; }
    // Playback speed: 1.2 plays the clip 20% faster. Hit times stay in clip time.
    double rate() const { return rate_; }

    bool isThrow() const;

    const MoveStaging& staging() const { return staging_; }
    void setStaging(MoveStaging staging) { staging_ = std::move(staging); }

    // The weapon (a WeaponData id) this move strikes with; its hits use the "Weapon" limb.
    // Empty for bare-handed moves.
    const std::string& weapon() const { return weapon_; }
    void setWeapon(std::string weapon) { weapon_ = std::move(weapon); }

    // Timing, all in real seconds (clip seconds divided by rate())
    double totalTime() const { return clip_.length() / rate_; }
    double startupTime() const;    // until the first hit becomes active
    double recoveryTime() const;   // after the last hit stops being active
    double busyTime() const;       // totalTime() plus the staging's recovery clip, if any

    // Queries by clip time
    MovePhase phaseAt(double clipTime) const;
    const HitData* hitAt(double clipTime) const;   // the hit active at clipTime, or nullptr

private:
    std::string id_;
    std::string name_;
    std::string kind_;
    ClipRange clip_;
    std::vector<HitData> hits_;
    Pairing pairing_;
    double blendIn_;
    double blendOut_;
    Pose startPose_;
    double rate_;
    Pose endPose_;
    MoveStaging staging_;
    std::string weapon_;
};

}  // namespace sd
