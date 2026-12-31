#pragma once
#include <array>
#include <cstdint>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "fight/Fighter.h"
#include "fight/Trial.h"

namespace sd::fight {

// Something that happened between the fighters this frame, for whoever shows the fight
// (sparks, sounds, the combo counter).
struct FightEvent {
    enum class Type { Hit, Block, Launch, Knockdown, Throw, ThrowEscape, FinishHim, Fatality, KO };
    Type type = Type::Hit;
    int attacker = 0;         // 0 or 1 (ThrowEscape: the one whose throw was broken off)
    std::string attack;       // attack id
    bool counter = false;     // it hit the other fighter in its wind-up (a Kounter)
    bool punish = false;      // ... in its recovery or a miss (a Punish)
    bool perfect = false;     // Block: pressed just before the blow (a perfect block)
    Height height = Height::Mid;
    int damage = 0;
    int combo = 0;            // hits in the attacker's combo so far, this one included
    double x = 0.0;           // where the blow landed: along the floor ...
    double z = 0.0;           // ... and how high (cm)
    int hitstop = 0;
    bool closeup = false;     // the camera closes in on this blow a moment (a whole string landed, an enhanced special)
    bool heavy = false;       // a heavy blow (HitInfo::heavy): the fight stands still on it longer
    bool paired = false;      // a blow of a move for two (a throw, an ender, a fatality)
    bool last = false;        // ... and the last one of it
    std::string stopped;      // Block: not by the guard but by a power ("shield": a Trial's, "ward": a Power's)
    bool shrugged = false;    // Hit: it did harm but did not move the body (Trial::shrugs)
    bool cut = false;         // ... dealt with a blade, the data says so (false: not known)
    std::vector<PowerUse> powers;   // the attacker's powers that came with it
    int frames = 0;           // Throw, Fatality: how long the two will be in it
};

// Observer: told about every FightEvent as it happens
class FightListener {
public:
    virtual ~FightListener() = default;
    virtual void onFightEvent(const FightEvent& e) = 0;
};

// A throw begins (Type::Throw) also when a string goes on into its ender: `attack` is the string's name then.

// The fight between two fighters, stepped one frame (1/60 s) at a time with both players' controls.
// Each frame: the controls are read, each fighter's state moves it on, the two are kept apart and
// inside the stage, they turn to face each other, and a live blow that reaches the other lands
// (or is blocked). A blow that lands freezes both fighters for a few frames (hit stop).
class Fight {
public:
    Fight(const KombatLibrary& lib, const std::string& left, const std::string& right, double distance = 200.0);

    void step(const FrameInput& left, const FrameInput& right);
    // a new round of the same match: the meters go on, and whoever executed the other has its next execution ready
    void continueFrom(const Fight& lastRound);

    const Fighter& fighter(int i) const { return *fighters_[static_cast<std::size_t>(i)]; }
    Fighter& fighter(int i) { return *fighters_[static_cast<std::size_t>(i)]; }   // training mode: set health, meter
    int combo(int i) const { return combo_[static_cast<std::size_t>(i)]; }       // hits of fighter i's current combo
    int comboDamage(int i) const { return comboDamage_[static_cast<std::size_t>(i)]; }
    int frame() const { return frame_; }
    int hitstop() const { return hitstop_; }
    const std::vector<FightEvent>& events() const { return events_; }   // this frame's
    // a rival's own rule for this fight (nullptr: none)
    void setTrial(int who, std::unique_ptr<Trial> trial) { trials_[static_cast<std::size_t>(who)] = std::move(trial); }
    Trial* trial(int who) const { return trials_[static_cast<std::size_t>(who)].get(); }
    void addListener(FightListener* l) { listeners_.push_back(l); }
    double stageHalfWidth() const { return stageHalf_; }
    void setStageHalfWidth(double half);   // a narrower (or wider) place to fight in; both fighters are kept inside it
    std::uint32_t checksum() const;   // a number of how the fight stands: two copies of the same fight have the same
    // whoever is ready for it (Fighter::wakes) has its execution in its hands: the next attack pressed is it, from
    // wherever they stand; not pressed for kPatience frames, it comes by itself. Both are back on their feet, apart, and
    // the other one only stands there
    void awaken(int who);
    // the ground throws the other one down, guard or not (false: it did not stand on it just then)
    bool quake(int attacker, int damage);
    int winner() const;   // the fighter who finished the other (0 / 1), or -1 while the fight goes on

    static constexpr double kComboScaling = 0.08;   // each hit after the first deals 8% less ...
    static constexpr double kMinScaling = 0.5;      // ... down to half
    static constexpr double kAirReach = 95.0;       // cm between a limb and the hips of a body in the air that it still hits
    static constexpr int kPerfectStop = 8;          // frames both freeze on a perfect block
    static constexpr int kCloseupStop = 10;         // ... on a blow filmed close, at least ...
    static constexpr int kHeavyStop = 7;            // ... and on a heavy one (a jab: its own 2 or 3)
    static constexpr int kHeavyDamage = 60;         // a blow this hard is heavy wherever it comes
    static constexpr double kOverHead = 185.0;      // hips this high in a jump pass over the other's head
    static constexpr double kJuggleRoom = 30.0;    // cm more than standing that an attacker keeps from a body in the air
    static constexpr double kPartStep = 12.0;       // one come down on the other: they part this much a frame (cm)
    static constexpr double kStepOff = 3.0;         // one over a body on the floor steps off it this much a frame (cm)
    static constexpr int kEnderAfter = 5;           // frames a string's last blow shows before its ender goes on from it
    static constexpr int kEnderSettle = 8;          // frames the two take into the ender's first pose ...
    static constexpr int kWallPush = 30;           // frames after a blow that a wall sends its knockback the other way
    static constexpr int kThrowSettle = 4;          // ... and into a throw's
    static constexpr double kBlinkApart = 30.0;    // cm between the two bodies when one is back from a blink
    static constexpr int kPatience = 300;
    static constexpr double kAwakeApart = 300.0;   // cm
    static constexpr double kMaxApart = 480.0;      // the picture's edges are walls too: they never part further than it shows (cm)

private:
    void keepApart();
    void keepOffFloored(const Fighter& body, Fighter& other, double wasApart);
    void keepInPicture();
    void resolvePaired();
    void resolveEnders();
    void resolveBlinks();
    void resolveLandings();
    void resolveDoom();
    void execute(int attacker, const Paired& p);
    double roomFor(const Paired& p, double t, double last, double origin, int facing, double width, bool centred = false, double stand = 0.0) const;
    void takeHold(int attacker, const Paired& p, PairedKind kind, double t, const std::string& name);
    void resolveEscapes();
    void breakThrow(int attacker);
    void dealPairedDamage();
    void checkHits();
    bool inReach(const Fighter& a, const HitInfo& hit, const Fighter& d) const;
    void emit(const FightEvent& e);
    Fighter& at(int i) { return *fighters_[static_cast<std::size_t>(i)]; }

    const KombatLibrary& lib_;
    std::array<std::unique_ptr<Fighter>, 2> fighters_;
    std::array<std::unique_ptr<Trial>, 2> trials_;
    std::array<int, 2> combo_{0, 0};
    std::array<int, 2> comboDamage_{0, 0};
    std::array<std::set<std::string>, 2> shown_;   // the strings and attacks that had their close-up or ender this round
    struct NextEnder { const KomboString* string = nullptr; int in = 0; };
    std::array<NextEnder, 2> ender_;               // a string landed whole: its ender goes on from it in so many frames
    std::vector<FightEvent> events_;
    std::vector<FightListener*> listeners_;
    std::array<bool, 2> up_{false, false};         // in a jump of its own a frame ago
    int frame_ = 0;
    int hitstop_ = 0;
    std::array<int, 2> awake_{-1, -1};          // frames since it awakened (< 0: it has not)
    double stageHalf_ = 750.0;                  // the walls
    std::array<double, 2> lastX_{0.0, 0.0};   // where they stood a frame ago
    std::array<Finish, 2> lastFinish_{Finish::Alive, Finish::Alive};
};

}  // namespace sd::fight
