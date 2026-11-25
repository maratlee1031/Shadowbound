#pragma once

#include <string>
#include <vector>

#include "combat/CombatTypes.h"

namespace sd {

// One moment in an attack where it can connect.
struct HitData {
    double time = 0.0;        // clip time of contact
    double window = 0.06;     // seconds the hit stays active, centred on `time`
    std::string limb;         // canonical bone that strikes (e.g. "RightFoot"), for effects and debugging
    AttackLevel level = AttackLevel::Mid;
    int damage = 0;
    double reach = 0.0;       // body heights from where the attacker stood when the move started
                              // (includes the move's own forward motion); for throws, where the
                              // defender must stand to be grabbed
    std::string onHit;        // reaction id the defender plays when this hit lands
    double blockstun = 0.2;   // seconds the defender is stuck in guard when this hit is blocked
    double pushback = 0.05;   // body heights the defender slides back when blocking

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
    double distance = 0.0;    // body heights, for Mode::Offset
};

// An attack: which part of which clip it plays, and when and how it hits.
// Pure data plus timing queries; it knows nothing about input, characters or rendering.
class MoveData {
public:
    MoveData(std::string id, std::string name, std::string kind, ClipRange clip, std::vector<HitData> hits,
             Pairing pairing = {}, double blendIn = 0.1, double blendOut = 0.15);

    const std::string& id() const { return id_; }
    const std::string& name() const { return name_; }
    const std::string& kind() const { return kind_; }   // "punch", "kick", "throw", ... (free-form, for menus)
    const ClipRange& clip() const { return clip_; }
    const std::vector<HitData>& hits() const { return hits_; }   // sorted by time
    const Pairing& pairing() const { return pairing_; }
    double blendIn() const { return blendIn_; }
    double blendOut() const { return blendOut_; }

    bool isThrow() const;

    // Timing, all in seconds of play time (clip time minus clip().from)
    double totalTime() const { return clip_.length(); }
    double startupTime() const;    // until the first hit becomes active
    double recoveryTime() const;   // after the last hit stops being active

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
};

}  // namespace sd
