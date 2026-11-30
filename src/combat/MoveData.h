#pragma once

#include <optional>
#include <string>
#include <vector>

#include "combat/CombatTypes.h"
#include "combat/Controls.h"

namespace sd {

// One moment in an attack where it can connect.
struct HitData {
    double time = 0.0;        // clip time of contact
    double window = 0.06;     // seconds the hit stays active, centred on `time`
    std::string limb;         // canonical bone that strikes (e.g. "RightFoot"), or "Weapon" for the
                              // blade of the move's weapon and the fist holding it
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
    double launch = 0.0;      // a launcher (浮空): the defender flies up at this speed (body heights a
                              // second) and can be juggled until it lands; its reaction starts in the
                              // air. 0 = stays on the ground.
    double range = 0.0;       // a shot (a gun): at `time` it lands on a defender standing anywhere in
                              // front, up to this far (body heights); `reach` is then only where the
                              // defender is put to try it. 0 = a blow, which has to touch.

    bool isShot() const { return range > 0.0; }

    double activeStart() const { return time - window * 0.5; }
    double activeEnd() const { return time + window * 0.5; }
    bool isActiveAt(double t) const { return t >= activeStart() && t <= activeEnd(); }
};

// How the defender is placed for moves that hold the opponent (throws).
struct Pairing {
    enum class Mode {
        None,         // ordinary strike: the defender stays where it is
        SharedSpace,  // both clips were exported in one space: play them in the same space
        Offset        // recorded together but exported as two clips, each around its own origin
                      // (Mixamo's and Unreal's paired animations): the victim's clip origin is put
                      // back where it stood in the recording, then both play rigidly together
    };
    Mode mode = Mode::None;
    double distance = 0.0;    // body heights from the attacker's clip origin to the victim's, along
                              // the way the attacker faced in the recording, for Mode::Offset
    double lateral = 0.0;     // body heights to the attacker's right, for Mode::Offset
    double yaw = 0.0;         // degrees the victim is turned away from facing the attacker, for
                              // Mode::Offset (180 = grabbed from behind)
};

// Staging: presentation data for a move whose clip doesn't fit the fight by itself (a jump that
// goes too high, a throw recorded alone). Hit timing doesn't depend on it; the animation side uses it.

// Moves the whole body up (+) or down (-) for a while, eased in and out: a rising slash that
// should only hop instead of leaping a body height. `to` may lie past the end of the move, which
// then ends with the lift still on.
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

// Played after the move instead of going straight back to idle, continuing from wherever the move
// left the body (a light cut's own recovery). A body left in the air (a rising cut) first falls to
// the floor under gravity, holding the clip's first frame, then plays it on (a landing).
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
    std::vector<RootMotionSpan> rootMotion;   // travel scaled or added along stretches of the clip
    // play the clip mirrored left <-> right: a left-handed recording thrown with the right hand
    // (a shot with the gun the style holds in its right hand). Hit limbs name the limbs as played.
    bool mirror = false;
};

// A stretch of the clip played at its own speed instead of the move's `rate`: a dash that crosses
// two body heights in a quarter of a second is slowed down, while the cut after it keeps its pace.
struct PaceSpan {
    double from = 0.0;   // clip time
    double to = 0.0;
    double rate = 1.0;
};

// A follow-up (連按接招): pressing `button` while this move's clip is between `from` and `to` goes on
// into move `into` at clip time `to`, skipping the rest of this one. A sword's cuts are strung
// together one press at a time this way, each cut a move of its own, and the fighter can stop after
// any of them.
struct ChainLink {
    Button button = Button::Punch;
    std::string into;
    double from = 0.0;   // clip time the press window opens
    double to = 0.0;     // ... and closes; the next move starts here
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
    // Stretches played at their own speed (sorted, not overlapping); outside them, rate().
    const std::vector<PaceSpan>& pace() const { return pace_; }
    void setPace(std::vector<PaceSpan> pace);
    // Follow-ups (see ChainLink)
    const std::vector<ChainLink>& chains() const { return chains_; }
    void setChains(std::vector<ChainLink> chains) { chains_ = std::move(chains); }
    // the follow-up for `button` pressed at clip time `clipTime`, or nullptr when there is none
    const ChainLink* chainFor(Button button, double clipTime) const;
    // Play the whole move `factor` times as fast (Tempo): its rate, its pace spans and its
    // recovery clip alike, so it keeps its own rhythm.
    void scaleSpeed(double factor);
    double rateAt(double clipTime) const;
    // Real seconds the clip takes to play from clip time a to b (a <= b), with rate() and pace().
    double secondsBetween(double a, double b) const;

    bool isThrow() const;

    // Energy the move costs (EnergyMeter). Moves that cost energy are supers (大招): throws and
    // showy moves, done with punch and kick pressed together. 0 for ordinary strikes.
    double cost() const { return cost_; }
    void setCost(double cost) { cost_ = cost; }
    bool isSuper() const { return cost_ > 0.0; }

    const MoveStaging& staging() const { return staging_; }
    void setStaging(MoveStaging staging) { staging_ = std::move(staging); }

    // The weapon (a WeaponData id) this move strikes with; its hits use the "Weapon" limb.
    // Empty for bare-handed moves.
    const std::string& weapon() const { return weapon_; }
    void setWeapon(std::string weapon) { weapon_ = std::move(weapon); }

    // Timing, all in real seconds (clip seconds played at rate() and pace())
    double totalTime() const { return secondsBetween(clip_.from, clip_.to); }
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
    std::vector<PaceSpan> pace_;
    double cost_ = 0.0;
    std::vector<ChainLink> chains_;
};

}  // namespace sd
