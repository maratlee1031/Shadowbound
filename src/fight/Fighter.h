#pragma once
#include <deque>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "fight/FightTypes.h"
#include "fight/KombatData.h"

namespace sd::fight {

class FighterState;

// A move that takes hold of the other fighter: both play recorded clips in step
enum class PairedKind { None, ThrowForward, ThrowBack, FatalBlow, Fatality };

// How a fight ends for a fighter: still fighting, dazed at no health ("Finish him"), finished
enum class Finish { Alive, Dazed, Done };

// One fighter in a fight: where it stands, which way it faces, its health and meter, its controls
// this frame and what it is doing (its FighterState: the State pattern; each state decides what the
// fighter does each frame and which state comes next). Fight moves the fighters frame by frame and
// settles what happens between them (spacing, hits, throws).
class Fighter {
public:
    Fighter(const CharacterData& data, const KombatLibrary& lib, double x, int facing);
    ~Fighter();
    Fighter(const Fighter&) = delete;
    Fighter& operator=(const Fighter&) = delete;

    // ---- what a presenter reads
    const CharacterData& data() const { return data_; }
    double x() const { return x_; }
    double y() const { return y_; }                // height of the root off the floor, cm
    int facing() const { return facing_; }          // +1 faces +x, -1 faces -x
    int health() const { return health_; }
    int meter() const { return meter_; }            // 0 .. kMeterMax (kBar a bar)
    bool fatalBlowReady() const;                    // low on health and the fatal blow not used yet
    const AnimFrame& anim() const { return anim_; }
    const char* stateName() const;

    // ---- what Fight asks
    bool canAct() const;          // free: walking, standing, crouching or blocking
    bool airborne() const;
    bool juggled() const;         // flying from a launch or an air hit
    bool pairedVictim() const;    // the victim's side of a throw or the fatal blow
    bool crouching() const;
    bool lying() const;           // down on the floor or getting up: blows pass over it
    bool inCombo() const;         // reeling from a hit: the next hit adds to the combo
    bool armored() const;         // blows hurt it but don't stop what it is doing
    bool invulnerable() const;    // in a throw or the fatal blow: nothing touches it
    bool hidden() const;          // vanished in a teleport: not to be drawn
    double bodyHeight() const;    // cm off the floor of its hips while in the air
    double apex() const;          // ... the highest they will get, still rising
    bool blocks(Height h) const;  // this blow would be blocked now
    bool blocking() const;        // holding 擋 (or stuck in guard by a blocked blow)
    const AttackData* liveAttack() const;   // an attack whose blow is live this frame and hasn't connected
    const HitInfo* liveHit() const;         // that blow (a multi-hit move's current one)
    int attackPhase() const;                // 1 winding up, 2 striking, 3 recovering (or a whiff), 0 not attacking
    const AttackData* currentAttack() const;   // the attack it is doing (wind-up to recovery), or nullptr
    void connected(bool landed, bool inAir);   // that blow just hit (landed) or was blocked; inAir: a body in the air
    void readInput(const FrameInput& in, bool ageBuffer);
    void update();                          // one frame of the current state
    void takeHit(const HitInfo& hit);       // decides how this fighter reels (hitstun, knockdown, juggle)
    void takeBlock(const HitInfo& hit);
    void takeDamage(int damage);            // health only (a blow through armour, a throw's hit)
    void hitWall();                         // stopped by a wall this frame
    // a wall bounce and a ground bounce happen once a kombo each
    bool wallBounced() const { return wallBounced_; }
    bool groundBounced() const { return groundBounced_; }
    void setWallBounced() { wallBounced_ = true; }
    void setGroundBounced() { groundBounced_ = true; }
    void faceTowards(double otherX);

    // ---- paired moves (throws, the fatal blow)
    PairedKind pairedRequest() const { return pairedRequest_; }   // asked for this frame
    void requestPaired(PairedKind k) { pairedRequest_ = k; }
    void clearPairedRequest() { pairedRequest_ = PairedKind::None; }
    const Paired* pairedMove(PairedKind k) const;
    void startPairedAttacker(const Paired& p);
    void startPairedVictim(const Paired& p, int attackerFacing);
    void pairedWhiff(const Paired& p);
    std::vector<int>& outgoingDamage() { return outgoing_; }   // a paired move's hits, for Fight to deal
    bool fatalUsed() const { return fatalUsed_; }
    Finish finish() const { return finish_; }
    bool dazed() const { return finish_ == Finish::Dazed; }
    // EXECUTION: a dazed fighter that can be executed (the round decides the match for the other) is
    // not hit by blows any more; the other fighter executes it with the fatality's button alone, from
    // anywhere, once it has been dazed kExecutionDelay frames
    static constexpr int kExecutionDelay = 90;   // 1.5 s
    bool executable() const { return executable_; }
    void setExecutable(bool on) { executable_ = on; }
    bool awaitingExecution() const { return dazed() && executable_; }
    bool executionOpen() const { return awaitingExecution() && dazedFrames_ >= kExecutionDelay; }
    int dazedFrames() const { return dazedFrames_; }
    void dropPresses() { presses_.clear(); }
    bool finished() const { return finish_ == Finish::Done; }
    void setFinished() { finish_ = Finish::Done; }
    void setFatalUsed() { fatalUsed_ = true; }

    // ---- meter (2 bars): fills on hits, blocks and damage taken; a bar enhances a special
    static constexpr int kBar = 100;
    static constexpr int kMeterMax = 200;
    void addMeter(int amount);
    bool spendMeter(int amount);

    // ---- the context the states work with
    const KombatLibrary& lib() const { return lib_; }
    // the other fighter (set by Fight): an attack on a body reeling in a kombo steps in after it
    const Fighter* opponent() const { return opponent_; }
    void setOpponent(const Fighter* o) { opponent_ = o; }
    void setState(std::unique_ptr<FighterState> next);
    void play(const std::string& clip, double time, int blend);   // a new action: the presenter blends into it
    void pose(double time) { anim_.time = time; }                  // the same action, at a new clip time
    void poseUpper(const std::string& clip, double time) { anim_.upper = clip; anim_.upperTime = time; }
    void poseLayer(const std::string& clip, double time, double weight) {
        anim_.layer = clip; anim_.layerTime = time; anim_.layerWeight = weight;
    }
    void moveForward(double cm) { x_ += facing_ * cm; }
    void setX(double x) { x_ = x; }
    void setY(double y) { y_ = y; }
    void setFacing(int f) { facing_ = f >= 0 ? 1 : -1; }
    int stickForward() const { return stickX_ * facing_; }        // -1 back, 0, +1 forward
    int stickUp() const { return stickY_; }
    // up held in the last `frames` frames (hit stop included): the way of it (-1 back, 0, +1 forward), or -2
    int recentUp(int frames) const;
    bool holding(std::uint8_t button) const { return (held_ & button) != 0; }
    bool pressed(std::uint8_t button) const { return (pressedNow_ & button) != 0; }   // went down this frame
    int dashTap() const { return dashTap_; }                       // +1 F,F / -1 B,B completed this frame

    // buffered attack presses, oldest first: the input ("1", "B1": the stick at the moment of the
    // press) and, when the stick made a special's motion just before, that special
    struct Press {
        std::string input;
        const AttackData* special = nullptr;
        const AttackData* airSpecial = nullptr;   // the motion of a special done in the air
        bool fatality = false;                    // the fatality's button
        int age = 0;
    };
    static constexpr int kBufferFrames = 10;
    static constexpr int kMotionFrames = 20;   // a special's motion must be made within this many frames
    std::optional<Press> takePress();
    std::optional<Press> takePressIf(const std::function<bool(const Press&)>& wanted);

private:
    void applyNext();
    bool motionDone(const std::vector<int>& motion) const;

    const CharacterData& data_;
    const KombatLibrary& lib_;
    const Fighter* opponent_ = nullptr;
    double x_;
    double y_ = 0.0;
    int facing_;
    int health_;
    int meter_ = 0;
    bool fatalUsed_ = false;
    Finish finish_ = Finish::Alive;
    bool executable_ = true;
    int dazedFrames_ = 0;
    bool wallBounced_ = false;
    bool groundBounced_ = false;
    AnimFrame anim_;
    std::unique_ptr<FighterState> state_;
    std::unique_ptr<FighterState> next_;   // set during an update, swapped in after it
    int stickX_ = 0, stickY_ = 0;
    std::uint8_t held_ = 0;
    std::uint8_t pressedNow_ = 0;
    int clock_ = 0;
    std::deque<std::pair<int, int>> dirs_;   // (frame, numpad direction) each time the stick changed
    int dashTap_ = 0;
    std::deque<Press> presses_;
    PairedKind pairedRequest_ = PairedKind::None;
    std::vector<int> outgoing_;
};

}  // namespace sd::fight
