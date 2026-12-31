#pragma once
#include <algorithm>
#include <deque>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "fight/FightTerms.h"
#include "fight/FightTypes.h"
#include "fight/KombatData.h"
#include "fight/Power.h"

namespace sd::fight {

class FighterState;

// A move that takes hold of the other fighter: both play recorded clips in step
enum class PairedKind { None, ThrowForward, ThrowBack, Ender, Fatality };

struct PairedBlow {
    int damage = 0;
    bool quick = false;   // one of a flurry: the next blow follows at once
    bool last = false;    // the move's last blow
    bool cut = false;     // a blade's (Paired::cuts)
};
constexpr bool isThrow(PairedKind k) { return k == PairedKind::ThrowForward || k == PairedKind::ThrowBack; }

// How a round ends for a fighter: still fighting, dazed at no health (waiting to be executed), finished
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
    int maxHealth() const { return maxHealth_; }     // (FightTerms::health)
    int meter() const { return meter_; }            // 0 .. kMeterMax (kBar a bar)
    bool hasMeter() const { return terms_.boosts; }
    const AnimFrame& anim() const { return anim_; }
    const char* stateName() const;

    // ---- what Fight asks
    bool canAct() const;          // free: walking, standing, crouching or blocking
    bool airborne() const;
    bool juggled() const;         // flying from a launch or an air hit
    bool untouchable() const;     // knocked away through the air: no blow reaches it till it is up again
    int framesToFall(double height) const;   // till its hips come down to `height` cm (0: they are, or it isn't flying)
    int framesToNextBlow() const;   // of a multi-hit attack; 0: it has none to come
    double travelAhead() const;   // cm the move being done still carries it forward (back: negative)
    bool pairedVictim() const;    // the victim's side of a throw, an ender or an execution
    bool crouching() const;
    bool linking() const;         // an attack that goes on from a landed blow, its own blow still to come
    void keepReeling();           // the other one is linking: in hitstun a little longer
    bool lying() const;           // down on the floor or getting up: blows pass over it
    bool onFloor() const;         // ... its fall over: it can get up with an attack
    bool inCombo() const;         // reeling from a hit: the next hit adds to the combo
    bool invulnerable() const;    // in a throw, an ender or an execution: nothing touches it
    bool hidden() const;          // vanished in a teleport: not to be drawn
    int framesToBlow() const;     // in an attack's wind-up: frames till its blow lands (else -1)
    double bodyHeight() const;    // cm off the floor of its hips while in the air
    bool blocks(Height h) const;  // this blow would be blocked now
    bool catches(Height h) const; // this blow would stop on the shield its attack holds out (AttackData::guardStartup)
    bool blocking() const;        // holding 擋 (or stuck in guard by a blocked blow)
    double guardKnock() const;    // how hard a blocked blow is knocking its guard back now (0 none, 1 a usual blow)
    bool perfectBlock() const;    // ... pressed only just now (FightRules::perfectBlock)
    int sincePerfect() const { return sincePerfect_; }   // frames since it last made one
    bool opensJuggle() const;     // the launcher it is doing lets other attacks follow the body
    const KomboString* fullString() const;   // the string its attack is the last of, every blow before it landed
    const AttackData* liveAttack() const;   // an attack whose blow is live this frame and hasn't connected
    const HitInfo* liveHit() const;         // that blow (a multi-hit move's current one)
    int framesToFree() const;               // of the attack it is in, till it can act again (0: not attacking)
    int sinceStruck() const { return sinceStruck_; }   // frames since a blow last landed on it or on its guard
    int startNormal();                      // a button's attack begins: how many that makes in a row (FightRules::inARow)
    void inNormal() { sinceNormal_ = 0; }   // ... and is still going on
    int attackPhase() const;                // 1 winding up, 2 striking, 3 recovering (or a whiff), 0 not attacking
    const Paired* paired() const;   // the move for two it is in (a throw, an ender, an execution), or nullptr
    const AttackData* currentAttack() const;   // the attack it is doing (wind-up to recovery), or nullptr
    double connected(bool landed);          // that blow just hit (landed) or was blocked: cm its limb went on into the body
    void readInput(const FrameInput& in, bool ageBuffer);
    void update();                          // one frame of the current state
    void takeHit(const HitInfo& hit);       // decides how this fighter reels (hitstun, knockdown, juggle)
    void takeBlock(const HitInfo& hit, bool perfect);
    void takeDamage(int damage);            // health only (a blow through armour, a throw's hit)
    void heal(int amount);
    void shock(int frames);                 // paralysed for so long (on its feet only; ShockState)
    void stagger(int frames);               // the same, only spent: off its balance, out of breath
    void poison(int frames) { poison_ = std::max(poison_, frames); }   // health runs out for so long (never the last of it)
    int poisoned() const { return poison_; }
    void takeChip(int damage);              // through its guard: never its last health
    // this fight's own terms for it, given before the first frame: its health and meter start by them
    void setTerms(const FightTerms& terms);
    const FightTerms& terms() const { return terms_; }
    // its powers in this round, new ones in place of those it had
    void setPowers(std::vector<std::unique_ptr<Power>> powers) { powers_ = std::move(powers); }
    const std::vector<std::unique_ptr<Power>>& powers() const { return powers_; }
    bool wards();                           // one of them takes the blow that is about to land on it
    void strengthen(Strike& blow) { for (auto& p : powers_) p->strike(blow); }   // a blow of its own is about to land
    bool blinks() const;                    // its dash forward would be a blink now
    void blinked();
    void comesBack() { back_ = true; }      // from a blink, this frame: Fight puts it behind the other one
    bool takeComeback() { return std::exchange(back_, false); }
    double power() const;                   // what the damage of all its blows is multiplied by: the boost, its terms
    void faceTowards(double otherX);

    // ---- paired moves (throws, enders, executions)
    PairedKind pairedRequest() const { return pairedRequest_; }   // asked for this frame
    void requestPaired(PairedKind k) { pairedRequest_ = k; }
    void clearPairedRequest() { pairedRequest_ = PairedKind::None; }
    const Paired* pairedMove(PairedKind k) const;
    // one side of the move from clip time t on. The recording has it `off` cm (along the stage) from where it
    // stands: it gets there over the first `settle` frames, while its pose comes over from the one before
    void startPairedAttacker(const Paired& p, PairedKind kind, double t, double off, int settle, double drift);
    void startPairedVictim(const Paired& p, PairedKind kind, double t, double off, int settle, int attackerFacing, double drift);
    void pairedWhiff(const Paired& p);
    bool grabbing() const;        // reaching for a throw
    bool canEscape() const;       // grabbed, and it can still break the throw off (FightRules::throwEscape)
    bool escapes() const;         // ... and does: throw pressed since the grab, or just before it
    void breakThrow(bool attacker);
    std::vector<PairedBlow>& outgoingBlows() { return outgoing_; }   // a paired move's hits, for Fight to deal
    Finish finish() const { return finish_; }
    bool dazed() const { return finish_ == Finish::Dazed; }
    // EXECUTION: a dazed fighter is not hit by blows any more; the other one executes it with a button, from
    // anywhere, once it has been dazed kExecutionDelay frames
    static constexpr int kExecutionDelay = 90;                     // 1.5 s
    static constexpr std::uint8_t kExecutionButton = kButton3;
    bool executionOpen() const { return dazed() && dazedFrames_ >= kExecutionDelay; }
    bool outCold() const;         // no health left, and no execution for it (it is spared, or the other one has none): it stays down
    int executionsDone() const { return executionsDone_; }         // in this match: the next one is another
    void setExecutionsDone(int n) { executionsDone_ = n; }
    int dazedFrames() const { return dazedFrames_; }
    void riseAgain();            // dazed, struck down, and soon up again with all of its health (FightTerms::mercy)
    bool wakes() const;          // it is as good as beaten: time to awaken (FightTerms::awakens)
    void awaken(double x);       // on its feet at x, its boost going for as long as it takes; its next attack is its execution
    void standReady(double x);   // on its feet there, whatever it was in the middle of
    bool awake() const { return awake_; }
    int fought() const { return fought_; }
    void dropPresses() { presses_.clear(); }
    bool finished() const { return finish_ == Finish::Done; }
    void setFinished() { finish_ = Finish::Done; }
    void collapse();              // knocked out where it stands

    // ---- meter (2 bars): fills on hits, blocks and damage taken; a bar enhances a special
    static constexpr int kBar = 100;
    static constexpr int kMeterMax = 200;
    void addMeter(int amount);
    bool spendMeter(int amount);

    // ---- boost: a bar of meter (kSuper, standing still) makes the fighter stronger for a while; a second bar
    // on top of the first doubles it and starts the time again
    static constexpr int kMaxBoost = 2;
    bool startBoost();
    int boostStacks() const { return boost_; }
    int boostLeft() const { return boostLeft_; }   // frames
    int boostCount() const { return boostCount_; } // how many were started this round (a picture shows each once)
    double boostPower() const;                     // what the damage it deals is multiplied by

    // ---- the context the states work with
    const KombatLibrary& lib() const { return lib_; }
    // the other fighter (set by Fight): an attack on a body reeling in a kombo steps in after it
    const Fighter* opponent() const { return opponent_; }
    void setOpponent(const Fighter* o) { opponent_ = o; }
    void setState(std::unique_ptr<FighterState> next);
    // a new action: the presenter blends into it over `blend` frames, up to `most` when the pose before it stands
    // turned far away from it
    void play(const std::string& clip, double time, int blend, int most = 0);
    void pose(double time) { anim_.time = time; }                  // the same action, at a new clip time
    void poseUpper(const std::string& clip, double time) { anim_.upper = clip; anim_.upperTime = time; }
    void moveForward(double cm) { x_ += facing_ * cm; }
    void setX(double x) { x_ = x; }
    void setY(double y) { y_ = y; }
    void setFacing(int f) { facing_ = f >= 0 ? 1 : -1; }
    int stickForward() const { return stickX_ * facing_; }        // -1 back, 0, +1 forward
    int stickUp() const { return stickY_; }
    bool holding(std::uint8_t button) const { return (held_ & button) != 0; }
    bool pressed(std::uint8_t button) const { return (pressedNow_ & button) != 0; }   // went down this frame
    int dashTap() const { return dashTap_; }                       // +1 F,F / -1 B,B completed this frame

    // buffered attack presses, oldest first: the input ("1", "B1": the stick at the moment of the
    // press) and, when the stick made a special's motion just before, that special
    struct Press {
        std::string input;
        const AttackData* special = nullptr;
        const AttackData* airSpecial = nullptr;   // the motion of a special done in the air
        int age = 0;
    };
    static constexpr int kBufferFrames = 10;
    static constexpr int kMotionFrames = 20;   // a special's motion must be made within this many frames
    static constexpr int kBlockMash = 20;      // 擋 pressed again sooner than this is mashing: no perfect block
    static constexpr int kPerfectStun = 4;     // frames a perfect block holds the one who made it
    static constexpr int kPoisonEvery = 3;     // frames for a point of health
    static constexpr int kEscapeEarly = 6;     // throw pressed this long before the grab still breaks it off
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
    int maxHealth_;
    FightTerms terms_;
    std::vector<std::unique_ptr<Power>> powers_;
    int fought_ = 0;         // frames both have fought (FightTerms::grows)
    bool felled_ = false;    // out of health, but it will get up again (FightTerms::rises)
    bool back_ = false;      // (comesBack)
    bool awake_ = false;     // its next blow is its execution (Fight::awaken)
    double healing_ = 0.0;   // parts of a health point won back (or lost, below 0) so far
    int sinceStruck_ = 1000;
    int poison_ = 0;
    int normals_ = 0, sinceNormal_ = 1000;   // the attacks in a row, and the frames since the last one was over
    int meter_ = 0;
    int boost_ = 0;
    int boostLeft_ = 0;
    int boostCount_ = 0;
    Finish finish_ = Finish::Alive;
    int executionsDone_ = 0;
    int dazedFrames_ = 0;
    AnimFrame anim_;
    std::unique_ptr<FighterState> state_;
    std::unique_ptr<FighterState> next_;   // set during an update, swapped in after it
    int stickX_ = 0, stickY_ = 0;
    std::uint8_t held_ = 0;
    std::uint8_t pressedNow_ = 0;
    int sinceBlock_ = 1000, sinceThrow_ = 1000;   // frames since 擋 / 摔 went down (hit stop not counted)
    int sincePerfect_ = 1000;
    bool freshBlock_ = false;                     // 擋 wasn't mashed
    int clock_ = 0;
    std::deque<std::pair<int, int>> dirs_;   // (frame, numpad direction) each time the stick changed
    int dashTap_ = 0;
    std::deque<Press> presses_;
    PairedKind pairedRequest_ = PairedKind::None;
    std::vector<PairedBlow> outgoing_;
};

}  // namespace sd::fight
