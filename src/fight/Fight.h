#pragma once
#include <array>
#include <memory>
#include <string>
#include <vector>

#include "fight/Fighter.h"

namespace sd::fight {

// Something that happened between the fighters this frame, for whoever shows the fight
// (sparks, sounds, the combo counter).
struct FightEvent {
    enum class Type { Hit, Block, Launch, Knockdown, Throw, FatalBlow, Armor, FinishHim, Fatality, KO };
    Type type = Type::Hit;
    int attacker = 0;         // 0 or 1
    std::string attack;       // attack id
    bool counter = false;     // it hit the other fighter in its wind-up (a Kounter)
    bool punish = false;      // ... in its recovery or a miss (a Punish)
    Height height = Height::Mid;
    int damage = 0;
    int combo = 0;            // hits in the attacker's combo so far, this one included
    double x = 0.0;           // where the blow landed: along the floor ...
    double z = 0.0;           // ... and how high (cm)
    int hitstop = 0;
    bool closeup = false;     // the camera closes in on this blow a moment (the move's condition was met)
    bool paired = false;      // a blow of a throw, the fatal blow or a fatality
};

// Observer: told about every FightEvent as it happens
class FightListener {
public:
    virtual ~FightListener() = default;
    virtual void onFightEvent(const FightEvent& e) = 0;
};

// The fight between two fighters, stepped one frame (1/60 s) at a time with both players' controls.
// Each frame: the controls are read, each fighter's state moves it on, the two are kept apart and
// inside the stage, they turn to face each other, and a live blow that reaches the other lands
// (or is blocked). A blow that lands freezes both fighters for a few frames (hit stop).
class Fight {
public:
    Fight(const KombatLibrary& lib, const std::string& left, const std::string& right, double distance = 200.0);

    void step(const FrameInput& left, const FrameInput& right);

    const Fighter& fighter(int i) const { return *fighters_[static_cast<std::size_t>(i)]; }
    Fighter& fighter(int i) { return *fighters_[static_cast<std::size_t>(i)]; }   // training mode: set health, meter
    int combo(int i) const { return combo_[static_cast<std::size_t>(i)]; }       // hits of fighter i's current combo
    int comboDamage(int i) const { return comboDamage_[static_cast<std::size_t>(i)]; }
    int frame() const { return frame_; }
    int hitstop() const { return hitstop_; }
    const std::vector<FightEvent>& events() const { return events_; }   // this frame's
    void addListener(FightListener* l) { listeners_.push_back(l); }
    double stageHalfWidth() const { return stageHalf_; }
    int winner() const;   // the fighter who finished the other (0 / 1), or -1 while the fight goes on

    static constexpr double kComboScaling = 0.08;   // each hit after the first deals 8% less ...
    static constexpr double kMinScaling = 0.5;      // ... down to half
    static constexpr double kAirReach = 95.0;
    static constexpr int kCloseupCombo = 6;         // a close-up's "combo": the kombo has this many hits before it
    static constexpr double kCornerRoom = 60.0;
    static constexpr double kOverHead = 185.0;      // hips this high in a jump pass over the other's head     // ... "corner": the other fighter this near the wall (cm)

private:
    void keepApart();
    void resolvePaired();
    void dealPairedDamage();
    void checkHits();
    bool inReach(const Fighter& a, const HitInfo& hit, const Fighter& d) const;
    void emit(const FightEvent& e);
    Fighter& at(int i) { return *fighters_[static_cast<std::size_t>(i)]; }

    const KombatLibrary& lib_;
    std::array<std::unique_ptr<Fighter>, 2> fighters_;
    std::array<int, 2> combo_{0, 0};
    std::array<int, 2> comboDamage_{0, 0};
    std::array<bool, 2> closeupShown_{false, false};   // one conditional close-up a kombo
    std::vector<FightEvent> events_;
    std::vector<FightListener*> listeners_;
    int frame_ = 0;
    int hitstop_ = 0;
    double stageHalf_ = 750.0;
    std::array<Finish, 2> lastFinish_{Finish::Alive, Finish::Alive};   // the walls: a 10 m arena
};

}  // namespace sd::fight
