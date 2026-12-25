#pragma once
#include <cstdint>
#include <deque>
#include <map>
#include <random>
#include <string>
#include <vector>

#include "fight/InputSource.h"
#include "fight/KombatData.h"

namespace sd::fight {

class Fighter;

// How well a computer opponent plays. Easy, normal and hard are three of these: the same behaviours,
// with slower or quicker reactions and the right answer chosen less or more often.
struct CpuProfile {
    std::string name = "normal";
    int reactFrames = 16;          // it sees what the other fighter does this many frames late
    int thinkFrames = 16;          // with nothing to answer, it picks something new to do this often
    double blockChance = 0.5;      // blocks a blow it sees coming
    double readLowChance = 0.5;    // ... crouching for a low one
    double perfectChance = 0.1;    // ... waiting till the last moment for a perfect block, when it sees the blow early enough
    double punishChance = 0.5;     // hits back when the other's attack misses or is blocked
    double antiAirChance = 0.4;    // meets a jump-in with an attack
    double stringChance = 0.5;     // goes on with the string it started
    double specialChance = 0.15;   // picks a special when it attacks
    double throwChance = 0.3;      // throws a fighter that blocks up close
    double escapeChance = 0.3;     // breaks off a throw that took hold of it
    double wakeupChance = 0.2;     // gets up with a wake-up attack
    double fatalityChance = 0.5;   // executes at once (asked again every few frames)
    double aggression = 0.5;       // attacks when in reach (0 never .. 1 always); keeps away the less it is
    double guessChance = 0.3;      // guards on a guess when the other one is close enough to strike
    double coverChance = 0.6;      // guards at once as it comes out of a combo, and against the rest of a string it blocked
    double learns = 0.0;           // hit again and again by the same opening blow, it guards against it (0 never .. 1 at once)

    static CpuProfile easy();
    static CpuProfile normal();
    static CpuProfile hard();
    static CpuProfile forLevel(int level);   // 0 easy, 1 normal, 2 hard (others are clamped)
    static CpuProfile master();              // better than hard
    // anything between them, for the story: 0 easy, 0.5 normal, 1 hard, 1.5 master. These learn
    static CpuProfile forSkill(double skill);
};

// What the computer sees of the fight in one frame. It knows its own fighter at once; the other
// fighter's actions it acts on CpuProfile::reactFrames late, like a player.
struct CpuView {
    // the two of them
    double distance = 0.0;      // cm between the fighters' centres
    int toward = 1;             // screen x towards the other fighter (+1 / -1)
    double roomBehind = 0.0;    // cm between this fighter and the wall behind it
    // this fighter
    bool free = false;          // standing, walking, crouching or blocking: it can act
    // the other fighter
    std::uint32_t action = 0;   // changes whenever it starts something new
    const AttackData* attack = nullptr;   // the attack it is doing, or nullptr
    int phase = 0;              // 1 wind-up, 2 blow, 3 recovery: after an attack, a miss or a landing (0 none)
    bool juggled = false;       // flying from a launch or an air hit
    bool airborne = false;
    bool blocking = false;
    bool lying = false;
    bool dazed = false;         // "Finish him"
    bool reeling = false;       // in hitstun or a juggle
    double closing = 0.0;       // cm a frame it comes nearer (> 0: coming in)
};

// A computer opponent. It is an InputSource, so the fight takes it like a player's pad: each frame
// it returns a stick and buttons.
//
// Each frame it looks at the fight (CpuView). When it is free and has nothing planned, it decides
// what to do: block a blow it sees coming, punish a miss, meet a jump-in, throw a blocker, or walk in
// and attack. The moves come from the fighter's own data (its buttons, strings and specials, with
// their reach and speed), so it plays any character and keeps up when the move list changes. A
// decision becomes a few frames of controls (the plan), played out one frame at a time.
class CpuController : public InputSource {
public:
    explicit CpuController(CpuProfile profile, std::uint32_t seed = 1);

    FrameInput nextInput(const Fight& fight, int self) override;
    void reset() override;

    const CpuProfile& profile() const { return profile_; }
    // what it decided last ("block", "punish", "approach", ...): for tests and a debug display
    const std::string& doing() const { return doing_; }

    // a move the computer can do from standing: how it is input, how fast it is, how far it reaches
    struct Option {
        std::string input;                        // "1", "D2", ... (empty for a special)
        const Special* special = nullptr;         // the special's motion and button
        const AttackData* attack = nullptr;
        std::vector<const KomboString*> strings;  // the strings it starts
        double reach = 0.0;                       // cm from its centre to the blow's furthest point
    };
    static std::vector<Option> optionsFor(const Fighter& self);

private:
    CpuView look(const Fight& fight, int self);
    void decide(const Fight& fight, int self, const CpuView& v);
    void learn(const Fight& fight, int self);
    void footwork(const Fight& fight, int self, const CpuView& v);   // between two decisions: never just stands there
    bool answer(const Fight& fight, int self, const CpuView& v);   // block, punish, anti-air: true when it did
    void play(const Fight& fight, int self, const CpuView& v);     // free with nothing to answer

    // filling the plan
    void press(const std::string& input, int facing);   // "D2": the stick, then the button with it
    void motion(const std::vector<int>& numpad, const std::string& button, int facing);
    void hold(const FrameInput& in, int frames);
    void attackWith(const Option& o, int facing, const char* why);

    std::vector<const Option*> inReach(double distance, double otherHurt) const;
    const Option* fastest(const std::vector<const Option*>& from) const;
    const Option* any(const std::vector<const Option*>& from);
    bool roll(double chance);

    CpuProfile profile_;
    std::mt19937 rng_;
    std::vector<Option> options_;
    std::string optionsOf_;               // the character the options were made for
    std::deque<CpuView> seen_;            // the views of the last reactFrames frames
    double lastDistance_ = -1.0;
    std::deque<FrameInput> plan_;
    bool soft_ = false;                   // the plan is walking or waiting: something to answer cuts it short
    std::vector<std::string> follow_;     // the rest of the string being done, pressed as each blow comes out
    int lastPhase_ = 0;
    std::uint32_t answered_ = 0;          // the other's action it last decided about (one roll per action)
    int wait_ = 0;                        // frames till it picks something new
    int knockdownFrames_ = -1;            // frames lying (or -1 when standing)
    bool wakeup_ = false;                 // it chose to get up with an attack
    bool grabbed_ = false;                // in a throw it could still break off
    int escapeIn_ = -1;                   // ... and frames till it does (-1: it doesn't)
    std::string doing_;
    // the blows that opened a combo on it, how often each has; and whether it guards the moment it is free again
    std::map<std::string, int> openedBy_;
    bool expects_ = false;
    bool expectsLow_ = false;
    int lastStruck_ = 1000;
    bool reeling_ = false;                // it was being hit a frame ago
    bool guarded_ = false;                // it has just blocked a blow: its turn
};

}  // namespace sd::fight
