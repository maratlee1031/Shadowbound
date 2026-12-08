#pragma once
#include <string>
#include <vector>

#include "fight/Fighter.h"

namespace sd::fight {

// What a fighter is doing (the State pattern). Fighter calls enter() once, then update() every
// frame; a state hands over by calling Fighter::setState. The queries tell Fight how the fighter
// can be hit and whether it is free to act.
class FighterState {
public:
    virtual ~FighterState() = default;
    virtual const char* name() const = 0;
    virtual void enter(Fighter&) {}
    virtual void update(Fighter& f) = 0;
    virtual bool canAct() const { return false; }
    virtual bool airborne() const { return false; }
    virtual bool crouching() const { return false; }
    virtual bool lying() const { return false; }
    virtual bool blocking() const { return false; }
    virtual bool inCombo() const { return false; }
    virtual bool armored() const { return false; }
    virtual bool invulnerable() const { return false; }
    virtual bool hidden() const { return false; }   // vanished (a teleport): not shown, not touchable
    virtual bool juggled() const { return false; }        // knocked up and flying (JuggleState)
    virtual bool pairedVictim() const { return false; }   // the one thrown or killed in a paired move
    virtual double bodyHeight(const Fighter& f) const { return 90.0 + f.y(); }
    // how high the hips will get before they come down (a launched body still rising)
    virtual double apex(const Fighter& f) const { return bodyHeight(f); }
    virtual const AttackData* liveAttack() const { return nullptr; }
    virtual const HitInfo* liveHit() const { const AttackData* a = liveAttack(); return a ? &a->hit : nullptr; }
    virtual int attackPhase() const { return 0; }   // 1 wind-up, 2 blow, 3 recovery (a counter / a punish)
    virtual const AttackData* currentAttack() const { return nullptr; }   // the attack being done, from wind-up to recovery
    virtual void connected(bool landed, bool inAir) { (void)landed; (void)inAir; }
    // hit while in this state; returns false when the state doesn't handle it (Fighter then picks
    // the usual reaction)
    virtual bool takeHit(Fighter&, const HitInfo&) { return false; }
    virtual void hitWall(Fighter&) {}   // stopped by a wall
};

// Standing, walking or crouching, free to act: attacks, specials, throws, the fatal blow, dashes,
// jumps and blocking all start from here
class NeutralState : public FighterState {
public:
    const char* name() const override { return "neutral"; }
    void enter(Fighter& f) override;
    void update(Fighter& f) override;
    bool canAct() const override { return true; }
    bool crouching() const override { return mode_ == Mode::Crouch; }
private:
    enum class Mode { None, Idle, WalkForward, WalkBack, Crouch };
    void show(Fighter& f, Mode mode, const AnimRef& anim, int blend = 6);
    Mode mode_ = Mode::None;
    double time_ = 0.0;
    double upperTime_ = 0.0;
};

// Out of health, back on its feet: dazed, swaying, waiting to be finished (a fatality, or any blow
// for a knockout). Collapses by itself if nothing comes.
class FinishHimState : public FighterState {
public:
    const char* name() const override { return "dazed"; }
    void enter(Fighter& f) override;
    void update(Fighter& f) override;
    static constexpr int kWaitFrames = 420;   // 7 s
private:
    int frame_ = 0;
    bool looping_ = false;
    double time_ = 0.0;
};

// Holding 擋 (standing, or crouching with the stick down)
class BlockState : public FighterState {
public:
    const char* name() const override { return "block"; }
    void enter(Fighter& f) override;
    void update(Fighter& f) override;
    bool canAct() const override { return true; }
    bool blocking() const override { return true; }
    bool crouching() const override { return crouch_; }
private:
    bool crouch_ = false;
    int frame_ = 0;
};

// An attack on the ground, played frame by frame with its frame data. Inputs of a kombo string
// pressed during it are remembered and the string's next attack takes over at the step's cancel
// point; a normal that connected can be cancelled into a special; a special can be enhanced by
// pressing 擋 during its wind-up (one bar of meter).
class AttackState : public FighterState {
public:
    // `strings`: the strings this attack is step `step` of; `start` the clip time it starts at
    // `chase`: cm to close during the wind-up (the next blow of a string follows the body its last
    // blow drove back)
    AttackState(const AttackData& attack, std::vector<const KomboString*> strings, std::size_t step,
                double start, int blend, double chase = 0.0);
    const char* name() const override { return "attack"; }
    void enter(Fighter& f) override;
    void update(Fighter& f) override;
    const AttackData* liveAttack() const override;
    const HitInfo* liveHit() const override;
    int attackPhase() const override;
    const AttackData* currentAttack() const override { return attack_; }
    bool invulnerable() const override { return hidden() || (attack_->invulnStartup && frame_ < attack_->startupFrom(start_)); }
    bool hidden() const override { return attack_->vanishFrom >= 0 && frame_ >= attack_->vanishFrom && frame_ < attack_->vanishTo; }
    void connected(bool landed, bool inAir) override {
        connected_ = true;
        landed_ = landed;
        airHit_ = landed && inAir;
        if (hitIndex_ >= 0) moreDone_ |= 1u << hitIndex_;
    }
    // starts an attack, with the strings it begins
    static void start(Fighter& f, const AttackData& attack, int blend);
    static constexpr int kMinStringWait = 1;   // frames after the blow before the next step
    static constexpr int kMaxStringWait = 4;   // frames after the blow
    static constexpr int kEnhanceWindow = 8;
    static constexpr double kMaxChase = 130.0;
    static constexpr double kChaseStep = 9.0;   // cm a frame at most
    static constexpr int kImpactFrames = 8;       // frames a landed blow lingers (MK1: the limb stays out ~12 frames, the hit stop included) ...
    static constexpr double kImpactRate = 0.25;   // ... played at this speed ...
    static constexpr double kImpactRepay = 0.7;   // ... then the clip runs this much faster till it caught up
    static constexpr int kLaunchJumpCancel = 4;   // MK1: a launcher that landed jump-cancels this many frames into its recovery
    static constexpr int kJuggleCancel = 8;   // frames after a blow that landed in the air: free to go on   // cm an attack steps in after a body in a kombo   // frames of a special's wind-up in which 擋 enhances it
private:
    const AttackData* attack_;
    std::vector<const KomboString*> strings_;
    std::size_t step_;
    double start_;
    int blend_;
    double chase_;
    double chased_ = 0.0;
    int shownConnects_ = 0;   // blows that connected and got their impact
    int impact_ = 0;          // frames of the impact slowdown left
    double debt_ = 0.0;       // clip seconds the shown pose is behind the attack's own time
    int frame_ = 0;
    double clipTime_ = 0.0;
    bool connected_ = false;
    bool landed_ = false;
    bool airHit_ = false;   // landed on a body in the air: the kombo can go on with any attack
    int hitIndex_ = -1;     // the multi-hit blow live now (an index into more), -1 the first one
    unsigned moreDone_ = 0; // the further blows that connected
    const KomboString* queued_ = nullptr;   // the string whose next input was pressed
    int jumpWanted_ = -2;   // up pressed after a launcher landed: the jump's way (-1, 0, 1), -2 none
    // how far the next attack follows: most of what this blow drove the other fighter back
    double followed() const { return !connected_ ? 0.0 : 0.85 * (landed_ ? attack_->hit.pushHit : attack_->hit.pushBlock); }
};

// A body flying through the air: its hips' height off the floor and its speed (cm, cm/s; vx is
// along the way the fighter faces). The height is physics; the clip being played gives only the
// pose, and the root is placed so the clip's hips are at this height.
// MK's float at the top of an arc: within kApexBand cm/s of the apex gravity eases to kApexSoft of itself
constexpr double kApexBand = 280.0;
constexpr double kApexSoft = 0.4;
double apexGravity(double g, double vy);
double riseHeight(double vy, double g);   // how high a body flying up at vy still goes
double speedToRise(double d, double g);
int airFrames(double vy, double g);       // frames in the air of a jump from the floor at vy

struct Flight {
    double h = 90.0;
    double vy = 0.0;
    double vx = 0.0;
};

// A jump (U, UF, UB): a few frames crouching down, then the body flies up at jumpSpeed, pulled
// down by jumpGravity, across at a steady speed; the jump clip's pose follows the climb and the
// fall. Jump attacks and air specials come out of it; it lands into LandingState.
class JumpState : public FighterState {
public:
    explicit JumpState(int direction) : dir_(direction) {}
    // already in the air (after a jump attack): `attacks` jump attacks done in this jump
    JumpState(int direction, const Flight& flight, int attacks)
        : dir_(direction), air_(true), fl_(flight), attacks_(attacks) {}
    const char* name() const override { return "jump"; }
    void enter(Fighter& f) override;
    void update(Fighter& f) override;
    bool airborne() const override { return air_; }
    double bodyHeight(const Fighter& f) const override;
private:
    int dir_;
    bool air_ = false;
    Flight fl_;
    int attacks_ = 0;
    double time_ = 0.0;
};

// A jump attack: the body keeps flying while it plays. One that connects holds the body up a
// moment (so an air kombo can go on: up to kMaxAirChain attacks a jump) and can be cancelled into
// an air special; a diving special flies down at its `dive` speed and bounces off what it hits.
class AirAttackState : public FighterState {
public:
    AirAttackState(const AttackData& attack, int direction, const Flight& flight, int attacks)
        : attack_(attack), dir_(direction), fl_(flight), attacks_(attacks) {}
    const char* name() const override { return "air_attack"; }
    void enter(Fighter& f) override;
    void update(Fighter& f) override;
    bool airborne() const override { return true; }
    double bodyHeight(const Fighter&) const override { return fl_.h; }
    const AttackData* liveAttack() const override;
    const AttackData* currentAttack() const override { return &attack_; }
    // hitting a body in the air (an air kombo) holds the attacker up; a dive bounces off anything
    void connected(bool, bool inAir) override { connected_ = true; airHit_ = inAir; bounce_ = inAir || attack_.dive > 0.0; }
    static constexpr int kMaxAirChain = 7;
    static constexpr int kHangFrames = 28;
    static constexpr int kAirChainDelay = 4;   // frames after the blow before the next air attack comes out   // after an air hit both bodies float a moment (half gravity)
private:
    const AttackData& attack_;
    int dir_;
    Flight fl_;
    int attacks_;
    int frame_ = 0;
    double time_ = 0.0;
    bool connected_ = false;
    bool airHit_ = false;   // it connected with a body in the air: an air kombo can go on
    int hang_ = 0;          // frames of floating left
    bool bounce_ = false;   // connected this frame: the hover (or a dive's bounce) starts next update
};

// Back on the floor after a jump: the end of the jump clip, then free
class LandingState : public FighterState {
public:
    LandingState(const AnimRef& anim, int frames) : anim_(anim), frames_(frames) {}
    const char* name() const override { return "landing"; }
    int attackPhase() const override { return 3; }   // landing from a jump: open to a punish
    void enter(Fighter& f) override;
    void update(Fighter& f) override;
private:
    AnimRef anim_;
    int frames_;
    int frame_ = 0;
};

// A dash (F,F) or back dash (B,B): covers the clip's distance quickly; an attack or 擋 cuts it short
class DashState : public FighterState {
public:
    explicit DashState(bool forward) : forward_(forward) {}
    const char* name() const override { return forward_ ? "dash" : "backdash"; }
    void enter(Fighter& f) override;
    void update(Fighter& f) override;
private:
    bool forward_;
    int frame_ = 0;
    double time_ = 0.0;
};

// Blocked a blow: stuck in guard for the blockstun, sliding back
class BlockstunState : public FighterState {
public:
    BlockstunState(int frames, double push, bool crouch) : frames_(frames), push_(push), crouch_(crouch) {}
    const char* name() const override { return "blockstun"; }
    void enter(Fighter& f) override;
    void update(Fighter& f) override;
    bool blocking() const override { return true; }
    bool crouching() const override { return crouch_; }
private:
    int frames_;
    double push_;
    bool crouch_;
    int frame_ = 0;
};

// Hit, the way MK1 has it (counted frame by frame off 60 fps match footage):
// - snap: on the contact frame the body is already in the blow's pose, shoved back with it;
// - hold: it stays there about 5 frames (the hit stop included) while the blow sinks in;
// - jolt: then it is thrown through the rest of the reaction to its deepest pose in 4 frames,
//   the rest of the shove and the reaction's own steps back with it;
// - settle: it stays near that pose, drifting a little, till the hitstun is over.
// The feet move only in the snap and the jolt; the hitstun and its frame data stay as they are.
class HitstunState : public FighterState {
public:
    // `hitstop`: frames the fight is frozen on this blow (the snap pose shows through them);
    // `counter`: a Kounter, held a frame longer
    HitstunState(const AnimRef& reaction, int frames, double push, int hitstop = 0, bool counter = false)
        : reaction_(reaction), frames_(frames), push_(push), hitstop_(hitstop), counter_(counter) {}
    const char* name() const override { return "hitstun"; }
    void enter(Fighter& f) override;
    void update(Fighter& f) override;
    bool inCombo() const override { return true; }
    static constexpr int kHold = 5;             // frames in the snap pose, the hit stop included
    static constexpr int kJolt = 4;             // frames of the jolt to the deepest pose
    static constexpr double kSnapAt = 0.45;     // the snap pose: this far from the start to the deepest pose
    static constexpr double kHoldCreep = 0.08;  // how much of the way to the deepest pose it creeps while held
    static constexpr double kSettle = 0.2;      // how far it drifts on past the deepest pose (of what is left of the clip)
    static constexpr double kSnapShove = 0.35;  // the share of the shove taken in the snap ...
    static constexpr double kMaxSnapShove = 20.0;   // ... at most this many cm; the rest goes with the jolt
private:
    double clipAt(int frame) const;   // the clip time shown `frame` frames after the snap
    AnimRef reaction_;
    int frames_;
    double push_;
    int hitstop_;
    bool counter_;
    int hold_ = kHold;
    int jolt_ = kJolt;
    double snap_ = 0.0, deep_ = 0.0, end_ = 0.0;   // clip times: the snap pose, the deepest, where it settles
    double shoveLeft_ = 0.0;   // cm of the shove left for the jolt
    int frame_ = 0;
    double time_ = 0.0;
};

// Launched (浮空): the body is knocked up first (folding over the blow: the launch clip), then
// drifts back and falls under gravity. Its hips' height is physics (the clips only give the pose),
// so a blow lands only when it is at the body's height. Each blow in the air plays one of the
// air reactions (an arch, a flat jolt, a spin...) and bumps the body up a little, less each time,
// while gravity grows, so a juggle always ends; once the reaction is over and the body falls, it
// turns into the fall pose. Lands into KnockdownState.
class JuggleState : public FighterState {
public:
    // `startHeight` < 0: launched off the ground (the launch clip); otherwise knocked out of the
    // air at that height, reeling with the air reaction `reaction` ("" = the first one)
    JuggleState(double upSpeed, double startHeight, std::string reaction)
        : vy_(upSpeed), startHeight_(startHeight), reaction_(std::move(reaction)) {}
    const char* name() const override { return "juggle"; }
    void enter(Fighter& f) override;
    void update(Fighter& f) override;
    bool airborne() const override { return true; }
    bool juggled() const override { return true; }
    bool inCombo() const override { return true; }
    double bodyHeight(const Fighter&) const override { return h_; }
    double apex(const Fighter&) const override { return h_ + riseHeight(vy_, gravity_); }
    bool takeHit(Fighter& f, const HitInfo& hit) override;
    void hitWall(Fighter& f) override;   // flying back into the wall: bounces off it (once a kombo)
    static constexpr double kFromFloor = -2.0;     // startHeight: bouncing up off the floor
    static constexpr double kBounceSpeed = 760.0;  // cm/s up off the floor (a ground bounce)
    static constexpr int kSplatFrames = 12;        // stuck to the wall before bouncing off
private:
    enum class Phase { Launch, Reaction, Fall, Float };
    void show(Fighter& f, const TimedAnim& anim, Phase phase, int blend);
    const TimedAnim& reaction(const Fighter& f, const std::string& id) const;
    double pelvis(const Fighter& f, double t) const;   // of the clip being played
    void place(Fighter& f) const;
    double vy_;
    double startHeight_;
    std::string reaction_;
    const TimedAnim* anim_ = nullptr;
    Phase phase_ = Phase::Launch;
    double t_ = 0.0;
    int animFrame_ = 0;
    double h_ = 90.0;
    double peak_ = 0.0;           // the launch's highest point: blows in the air never lift it above
    double gravity_ = 2000.0;
    double vx_ = 0.0;
    int hits_ = 0;
    int frame_ = 0;
    int hang_ = 0;   // frames of floating left after an air kombo's hit
    int relaunches_ = 0;
    bool slam_ = false;              // slammed down: bounces when it lands
    const TimedAnim* flinch_ = nullptr;   // the flinch blended over the float pose, and its frame
    int flinchFrame_ = 0;
    static constexpr double kFlinchWeight = 0.45;
    static constexpr int kFlinchFrames = 22;
    int splat_ = 0;                  // frames left stuck to the wall before it bounces off
    std::string lastReaction_;       // each hit in the air shows a different reaction than the last
};

// On the floor: falls (or lands from a juggle), lies there, gets up. Blows pass over it.
class KnockdownState : public FighterState {
public:
    KnockdownState(const AnimRef& fall, int fallFrames, const AnimRef& rise, int riseFrames, int lieFrames)
        : fall_(fall), rise_(rise), fallFrames_(fallFrames), riseFrames_(riseFrames), lieFrames_(lieFrames) {}
    const char* name() const override { return "knockdown"; }
    void enter(Fighter& f) override;
    void update(Fighter& f) override;
    bool lying() const override { return true; }
    void hitWall(Fighter& f) override;   // knocked into the wall while falling: bounces off it
private:
    AnimRef fall_, rise_;
    int fallFrames_, riseFrames_, lieFrames_;
    int frame_ = 0;
    double clipTime_ = 0.0;
};

// The start of a throw or of the fatal blow: the attacker's clip plays until the grab (or the first
// blow); then Fight looks whether the other fighter is in range
class PairedStartState : public FighterState {
public:
    PairedStartState(const Paired& p, PairedKind kind) : p_(p), kind_(kind) {}
    const char* name() const override {
        return kind_ == PairedKind::FatalBlow ? "fatal_blow" : kind_ == PairedKind::Fatality ? "fatality" : "throw";
    }
    void enter(Fighter& f) override;
    void update(Fighter& f) override;
    bool armored() const override { return kind_ == PairedKind::FatalBlow; }
private:
    const Paired& p_;
    PairedKind kind_;
    int frame_ = 0;
    double time_ = 0.0;
};

// Both fighters in a throw or the fatal blow, each playing its side of the recording in step
class PairedState : public FighterState {
public:
    PairedState(const Paired& p, bool attacker, double from) : p_(p), attacker_(attacker), time_(from) {}
    const char* name() const override { return attacker_ ? "paired" : "paired_victim"; }
    void enter(Fighter& f) override;
    void update(Fighter& f) override;
    bool invulnerable() const override { return true; }
    bool lying() const override { return !attacker_; }
    bool hidden() const override { return attacker_ && frame_ < p_.vanish; }
    bool pairedVictim() const override { return !attacker_; }
private:
    const Paired& p_;
    bool attacker_;
    double time_;
    int frame_ = 0;
};

// A grab or a fatal blow that found nobody: plays the miss, open to punishment
class WhiffState : public FighterState {
public:
    WhiffState(const AnimRef& anim, int frames) : anim_(anim), frames_(frames) {}
    const char* name() const override { return "whiff"; }
    int attackPhase() const override { return 3; }
    void enter(Fighter& f) override;
    void update(Fighter& f) override;
private:
    AnimRef anim_;
    int frames_;
    int frame_ = 0;
};

}  // namespace sd::fight
