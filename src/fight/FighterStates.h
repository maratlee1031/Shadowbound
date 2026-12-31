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
    virtual double guardKnock() const { return 0.0; }   // how hard a blocked blow is knocking the guard back now (0 none, 1 a usual one)
    virtual bool inCombo() const { return false; }
    virtual bool shielded() const { return false; }   // attacking from behind a shield held out (AttackData::guardStartup)
    virtual bool invulnerable() const { return false; }
    virtual bool hidden() const { return false; }   // vanished (a teleport): not shown, not touchable
    virtual int framesToBlow() const { return -1; } // in an attack's wind-up: frames till its blow lands (else -1)
    virtual bool juggled() const { return false; }        // knocked up and flying (JuggleState)
    virtual bool untouchable(const Fighter&) const { return false; }   // ... where no blow may follow it
    virtual int framesToFall(const Fighter&, double) const { return 0; }   // till its hips come down to that height (cm)
    virtual bool pairedVictim() const { return false; }   // the one thrown or killed in a paired move
    virtual double bodyHeight(const Fighter& f) const { return 90.0 + f.y(); }
    virtual const AttackData* liveAttack() const { return nullptr; }
    virtual const HitInfo* liveHit() const { const AttackData* a = liveAttack(); return a ? &a->hit : nullptr; }
    virtual int framesToFree() const { return 0; }   // till an attack is over
    virtual bool onFloor() const { return false; }  // knocked down and landed: a wake-up attack may come
    virtual int attackPhase() const { return 0; }   // 1 wind-up, 2 blow, 3 recovery (a counter / a punish)
    virtual const Paired* paired() const { return nullptr; }   // the move for two it is in, on either side of it
    virtual const AttackData* currentAttack() const { return nullptr; }   // the attack being done, from wind-up to recovery
    // its blow just hit (landed) or was blocked: returns how far (cm) the limb went on into the body as it
    // struck home (< 0: not known)
    virtual double connected(Fighter& f, bool landed) { (void)f; (void)landed; return -1.0; }
    virtual bool opensJuggle() const { return false; }   // an attack whose launcher lets others follow the body up
    virtual const KomboString* fullString() const { return nullptr; }   // the string this attack ends, all of it landed so far
    virtual bool grabbing() const { return false; }      // reaching for a throw
    // grabbed in a throw that can still be broken off: frames since the grab (-1: no)
    virtual int framesGrabbed(const Fighter&) const { return -1; }
    virtual bool linking() const { return false; }   // an attack that goes on from a landed blow, its own still to come
    virtual void keepReeling() {}                     // ... the body it landed on reels on meanwhile
    virtual int framesToNextBlow() const { return 0; }   // of a multi-hit attack
    // cm the clip being played still carries the fighter forward, to its end (an attack's follow-through)
    virtual double travelAhead(const Fighter&) const { return 0.0; }
    // hit while in this state; returns false when the state doesn't handle it (Fighter then picks
    // the usual reaction)
    virtual bool takeHit(Fighter&, const HitInfo&) { return false; }
};

// Standing, walking or crouching, free to act: attacks, specials, throws, dashes,
// jumps and blocking all start from here
class NeutralState : public FighterState {
public:
    // the end of the move before it: a clip still on its way back to the stance. It plays out while
    // the fighter stands still, free to act (the first input cuts it), so a move ends with its own
    // motion and not with a fade from a pose frozen half way.
    struct Tail {
        AnimRef anim;          // empty clip: none
        double time = 0.0;     // where it is now
        double travel = 1.0;   // how much of the clip's own steps the body takes ...
        double back = 1.0;     // ... and of those that go back, this share
    };
    NeutralState() = default;
    explicit NeutralState(const Tail& tail) : tail_(tail) {}
    const char* name() const override { return "neutral"; }
    void enter(Fighter& f) override;
    void update(Fighter& f) override;
    bool canAct() const override { return true; }
    bool crouching() const override { return mode_ == Mode::Crouch; }
    double travelAhead(const Fighter& f) const override;
private:
    enum class Mode { None, Tail, Idle, WalkForward, WalkBack, Crouch };
    static constexpr double kTailRate = 1.2;    // the tail plays this fast ...
    static constexpr int kTailFrames = 36;      // ... or faster, to be over in this many frames ...
    static constexpr double kMaxTailRate = 1.6; // ... at most this fast
    // frames to come round to the stance from a move that ended turned away from it, and to a walk or a crouch
    static constexpr int kTurnToStance = 26;
    static constexpr int kTurnToMove = 14;
    void show(Fighter& f, Mode mode, const AnimRef& anim, int blend = 6);
    bool playTail(Fighter& f);   // false once it is over
    Tail tail_;
    double tailRate_ = 1.0;
    Mode mode_ = Mode::None;
    double time_ = 0.0;
    double upperTime_ = 0.0;
};

// Out of health, back on its feet: dazed, swaying, waiting for its execution. Collapses by itself if
// nothing comes.
class FinishHimState : public FighterState {
public:
    const char* name() const override { return "dazed"; }
    void enter(Fighter& f) override;
    void update(Fighter& f) override;
    static constexpr int kWaitFrames = 420;   // 7 s
    static constexpr int kMercyFrames = 300;  // ... of one that is not to be executed (FightTerms::mercy)
private:
    int frame_ = 0;
    bool looping_ = false;
    double time_ = 0.0;
};

// Thunder went into it, or it has spent itself (`name`: "shocked", "spent"): it stands there swaying and can do nothing,
// till it is over or a blow strikes it
class ShockState : public FighterState {
public:
    explicit ShockState(int frames, const char* name = "shocked") : frames_(frames), name_(name) {}
    const char* name() const override { return name_; }
    void enter(Fighter& f) override;
    void update(Fighter& f) override;
    bool inCombo() const override { return true; }
private:
    int frames_;
    const char* name_;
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
    static constexpr int kTurnToBlock = 9;   // frames to come round to the guard at most
    bool crouch_ = false;
    int frame_ = 0;
};

// An attack on the ground, played frame by frame with its frame data. Inputs of a kombo string
// pressed during it are remembered and the string's next attack takes over FightRules::stringHold
// frames after the blow, as a special does that a normal which connected is cancelled into. It first
// waits coiled in its wind-up if the body it is for is still falling to it. A special can be enhanced by
// pressing 擋 during its wind-up (one bar of meter).
class AttackState : public FighterState {
public:
    // `strings`: the strings this attack is step `step` of; `start` the clip time it starts at
    // `chase`: cm to close during the wind-up (the next blow of a string follows the body its last
    // blow drove back); `linked`: it goes on from a blow that landed; `coil`: frames it waits in its
    // wind-up pose before it comes out
    AttackState(const AttackData& attack, std::vector<const KomboString*> strings, std::size_t step,
                double start, int blend, double chase = 0.0, bool linked = false, int coil = 0);
    const char* name() const override { return "attack"; }
    void enter(Fighter& f) override;
    void update(Fighter& f) override;
    const AttackData* liveAttack() const override;
    const HitInfo* liveHit() const override;
    int framesToBlow() const override;
    int framesToFree() const override;
    int attackPhase() const override;
    bool linking() const override { return linked_ && !connected_ && attackPhase() < 3; }
    const AttackData* currentAttack() const override { return attack_; }
    double travelAhead(const Fighter& f) const override;
    int framesToNextBlow() const override;
    bool invulnerable() const override { return hidden() || (attack_->invulnStartup && frame_ < attack_->startupFrom(start_)); }
    bool shielded() const override { return attack_->guardStartup && frame_ < attack_->startupFrom(start_); }
    bool hidden() const override { return attack_->vanishFrom >= 0 && frame_ >= attack_->vanishFrom && frame_ < attack_->vanishTo; }
    double connected(Fighter& f, bool landed) override;
    // (MK11: a launcher to go on from has its price. A button's own, the uppercut, only sends the body flying)
    bool opensJuggle() const override { return step_ > 0 || enhanced_; }
    const KomboString* fullString() const override;
    // starts an attack, with the strings it begins
    static void start(Fighter& f, const AttackData& attack, int blend);
    static constexpr int kDrawSpare = 2;        // the limb is still being drawn back this far into the strike's wind-up
    static constexpr double kCoilRate = 0.2;    // the coiled pose drifts on at this speed
    static constexpr double kReelStep = 2.5;    // cm a frame a reeling body is expected to go on stepping back
    static constexpr double kLungeStep = 6.0;   // cm a frame left for the strike itself to close; the coil steps in for the rest
    static constexpr double kMaxChase = 130.0;  // cm an attack steps in after a body in a kombo
    static constexpr double kChaseStep = 9.0;   // cm a frame at most (spread over what is left of the wind-up)
    static constexpr double kLungeDeep = 20.0;  // cm past the spot a blow just reaches from that an attack may lunge: it goes into the body
    static constexpr double kFollow = 1.0;      // the share of the way it drove the body back that the string's next attack comes after it
    static constexpr double kHoldGround = 0.25; // the share of its steps back an attack takes once it has knocked the body away
    static constexpr int kImpactFrames = 8;       // frames a landed blow lingers (MK1: the limb stays out ~12 frames, the hit stop included) ...
    static constexpr double kImpactRate = 0.25;   // ... played at this speed ...
    static constexpr double kImpactRepay = 0.7;   // ... then the clip runs this much faster till it caught up
    static constexpr int kSwingBlend = 8;         // frames a string's next blow takes over the body in, out of the held strike
    static constexpr int kLaunchCancel = 4;       // frames into the recovery of a blow that landed in a juggle, or opened one: free to go on
private:
    double backShare(const Fighter& f) const;   // of the clip's steps back it takes
    const AttackData* attack_;
    std::vector<const KomboString*> strings_;
    std::size_t step_;
    double start_;
    int blend_;
    double chase_;
    double chased_ = 0.0;
    bool goesOn_ = false;     // from a blow before it (a string, a special out of one, a juggle): it steps in after the body
    int shownConnects_ = 0;   // blows that connected and got their impact
    int impact_ = 0;          // frames of the impact slowdown left
    double debt_ = 0.0;       // clip seconds the shown pose is behind the attack's own time
    double lag_ = 0.0;        // ... and, in the wind-up, how far it eases back towards where the limb touches the body
    double touched_ = 0.0;    // ... of the debt, what the touch left: made good at once if the blow lands
    int frame_ = 0;
    double clipTime_ = 0.0;
    bool connected_ = false;
    bool landed_ = false;
    bool enhanced_ = false; // it became its enhanced form
    bool whole_ = true;     // a string's: every blow before this one landed
    int hitIndex_ = -1;     // the multi-hit blow live now (an index into more), -1 the first one
    unsigned moreDone_ = 0; // the further blows that connected
    const KomboString* queued_ = nullptr;   // the string whose next input was pressed
    const AttackData* special_ = nullptr;   // the special pressed after the blow connected
    bool linked_;           // goes on from a blow that landed: the body reels till this one is due
    int coil_;              // frames left coiled
    double foeX_ = 0.0;     // where the other fighter was last frame: how fast it is reeling away
    int sinceHit_ = 0;      // frames since it connected
    int stiff_ = 0;         // frames its recovery takes longer: the third in a row (FightRules::stiffAfterThree)
    int shownFrame() const; // ... which its last steps are played slower for
    void coil(Fighter& f);
    void listen(Fighter& f);    // keeps the string's next input
    double gapToClose(const Fighter& f) const;   // cm to the spot it hits best from (0: near enough, or nobody reeling)
    double spotAhead(const Fighter& f) const;    // ... whatever the other is doing
    double lungeStep(const Fighter& f, int windup) const;   // cm it comes forward this frame of the wind-up, the clip's own steps apart
    // how long the next attack of the kombo waits coiled, or -1: the blow is still held out. A late
    // input waits less, so the beat stays
    int nextCoil(const FightRules& rules, int full) const;
    // ... after a body in the air the wait is for it to come down to the blow
    int waitBefore(const Fighter& f, const AttackData& next, double start, int full) const;
    std::optional<Fighter::Press> after_;   // pressed once a blow has landed on a body in the air: it goes on with this
    // how far the next attack follows: most of what this blow drove the other fighter back
    double followed(const Fighter& f) const;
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
double speedToStayUp(int frames, double g);   // the speed up for that many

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

// A jump attack, one a jump: the body keeps flying while it plays. A dive flies down at its `dive`
// speed and bounces off what it hits.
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
    double connected(Fighter&, bool) override { connected_ = true; bounce_ = attack_.dive > 0.0; return -1.0; }
private:
    const AttackData& attack_;
    int dir_;
    Flight fl_;
    int attacks_;
    int frame_ = 0;
    double time_ = 0.0;
    bool connected_ = false;
    bool bounce_ = false;   // a dive that connected this frame: it bounces off next update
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

// A dash forward with the power of it (BlinkPower): a step, gone (nothing touches it), and back on its feet behind the
// other one, turned round to it
class BlinkState : public FighterState {
public:
    const char* name() const override { return "blink"; }
    void enter(Fighter& f) override;
    void update(Fighter& f) override;
    bool hidden() const override { return frame_ >= kGone && frame_ < kBack; }
    bool invulnerable() const override { return hidden(); }

    static constexpr int kGone = 4, kBack = 13, kFree = 17;   // frames
private:
    int frame_ = 0;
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
    double guardKnock() const override;
    static constexpr int kKnockRise = 3;       // frames the guard takes to give under the blow (MK1: it jolts back at once)
    static constexpr int kKnockHold = 3;       // ... stays given
    static constexpr double kUsualPush = 30.0; // cm a usual blocked blow pushes back: a knock of 1
private:
    int frames_;
    double push_;
    bool crouch_;
    int frame_ = 0;
};

// Hit, the way MK1 has it (counted frame by frame off 60 fps match footage):
// - snap: on the contact frame the body is snapped well into the pose the blow gives it, from however bent
//   over (or crouched) it was, and shoved back. So every blow of a string is seen to land, even on a
//   body that the last one had already folded;
// - hold: it stays there only as long as the hit stop lasts;
// - jolt: then it folds all the way to its deepest pose in 3 frames (MK11: it is there 5-7 frames after the
//   contact) and skids back, fast at first, for a third of a second;
// - held: while the kombo goes on it stays bent over till the next blow, its feet set down, but never
//   still: head, arms and back sway on, slowing down (MK1: 1-3 cm a frame, and nobody straightens up
//   inside a string);
// - recover: else the reaction plays on from there, slowly at first (the pose still reads), then at its
//   own speed, stepping back to the stance. When the hitstun is over the fighter is free, and what
//   is left of the clip plays out as NeutralState's tail.
// The hitstun and its frame data stay as they are.
class HitstunState : public FighterState {
public:
    // reels from `hit` (as dealt by Fight: its hit stop, a Kounter, how far its limb went on into the body)
    // in `reaction`; a low blow takes the legs, it is not thrown back kLeastBack at least
    HitstunState(const AnimRef& reaction, const HitInfo& hit)
        : reaction_(reaction), frames_(hit.hitstun), push_(hit.pushHit), least_(hit.height == Height::Low ? 0.0 : kLeastBack),
          drive_(hit.drive), hitstop_(hit.hitstop), counter_(hit.counter) {}
    const char* name() const override { return "hitstun"; }
    void enter(Fighter& f) override;
    void update(Fighter& f) override;
    bool inCombo() const override { return true; }
    void keepReeling() override;
    double travelAhead(const Fighter&) const override;   // what is left of the way the blow throws it back
    // it was reeling from the last blow of the kombo (and came up to meet this one): it snaps from near the top
    void fromReeling() { reeling_ = true; }
    static constexpr int kMaxKept = 10;         // frames it can be kept reeling for the next blow of a kombo
    static constexpr int kHold = 2;             // frames in the snap pose, the hit stop included
    static constexpr int kJolt = 3;             // frames of the jolt to the deepest pose
    static constexpr int kSkid = 13;            // frames it still skids back after the jolt
    static constexpr double kSnapAt = 0.65;     // the snap pose: the head has fallen this share of its way down ...
    static constexpr double kSnapBent = 0.35;   // ... and from a bent body, which has to be seen to come up first
    static constexpr double kHoldCreep = 0.06;  // the share it sinks on while held
    static constexpr double kDeepest = 0.25;    // the deepest pose is looked for this far into the clip (s)
    static constexpr double kSettle = 0.12;     // the feet are down again at most this long after the deepest pose (s)
    static constexpr double kSwayRate = 0.55;   // bent over, it sways on this fast ...
    static constexpr double kSwayEase = 0.14;   // ... slowing down over the last of it ...
    static constexpr double kHeldRate = 0.12;   // ... to no less than this
    static constexpr double kMaxRise = 16.0;    // cm the head may come up again while it sways
    static constexpr double kHeldStep = 0.35;   // the share of the clip's own travel it makes meanwhile
    static constexpr double kLingerRate = 0.3;  // after the jolt the clip plays on this fast ...
    static constexpr int kLinger = 9;           // ... reaching its own speed over this many frames
    static constexpr double kTravelShare = 0.35;  // the share of a reaction clip's own steps back the body takes
                                                  // (how far it goes is the blow's push: FightRules::knocked)
    static constexpr double kLeastBack = 15.0;  // cm: some reactions only bend over on the spot, right into the attacker
    static constexpr double kSnapShove = 0.35;  // the share of the shove taken in the snap ...
    static constexpr double kMaxSnapShove = 20.0;   // ... at most this many cm; the rest goes with the jolt and the skid
    static constexpr int kRise = 10;            // the kombo's next blow this many frames off: the body comes up to meet it ...
    static constexpr double kRiseRate = 3.0;    // ... playing its way back up at most this fast ...
    static constexpr double kUpright = 8.0;     // ... to where its head is back within this many cm of where it started
    static constexpr double kContactGive = 16.0;    // cm the head may give way beyond the limb that struck it, on the contact frame ...
    static constexpr double kContactPose = 0.6; // ... the pose taking this share of that room first, the shove the rest
private:
    double clipNext(const Fighter& f);                // the clip time of the next frame
    void keepContact(const Fighter& f, double& snap, double& shove) const;   // the snap no further than the blow went on
    void showUpper(Fighter& f);       // the upper body's own clip, when the reaction has one
    AnimRef reaction_;
    int frames_;
    double push_, least_;
    double drive_;             // cm the blow's limb went on into the body as it struck home (< 0: not known)
    int hitstop_;
    bool counter_;
    int hold_ = kHold;
    int jolt_ = kJolt;
    double share_ = kSnapAt;           // the snap pose: how much of the way down the head has fallen
    double deep_ = 0.0;                // clip time of the deepest pose
    double rate_ = 1.0;                // how fast it recovers (slower when the clip is shorter than the hitstun)
    double shoveLeft_ = 0.0;   // cm of the shove left for the jolt
    double settled_ = 0.0;     // clip time: both feet back on the floor, the body still bent
    double swayed_ = 0.0;      // clip time: the end of the sway (a foot about to lift, or the head too high)
    bool held_ = false;        // the kombo goes on: bent over this frame, not recovering
    double up_ = 0.0;          // clip time: upright again after the deepest pose (or nearly)
    int blowIn_ = -1;          // frames till the other fighter's next blow lands (-1: none on its way)
    bool reeling_ = false;     // hit while reeling from the last blow
    bool rising_ = false;      // this frame it comes up to meet the next blow
    int recovered_ = 0;        // frames spent recovering
    int kept_ = 0;
    int frame_ = 0;
    double time_ = 0.0;
};

// Knocked off its feet (浮空): after the blow's contact pose the body flies off in an arc, away from the
// blow, high from a launcher, low from any other knockdown, and lands on its back in KnockdownState. Its
// hips' height is physics (the clip only gives the pose). It flies in one clip (see Juggle) that ends in
// the clip's landing pose just as it touches the floor, FightRules::landApart from the attacker (knockApart if no blow can follow).
// Blows can follow a body that was launched open (HitInfo::opens), at its height and from the ground:
// each arches it and carries it again, till FightRules::juggleHits attacks have landed or one knocks it away.
class JuggleState : public FighterState {
public:
    // `upSpeed`: cm/s; `startHeight` < 0: off the ground; otherwise knocked out of the air, its hips that high;
    // `by`: the blow that did it
    JuggleState(double upSpeed, double startHeight, const HitInfo& by)
        : vy_(upSpeed), startHeight_(startHeight), faceDown_(by.faceDown), hitstop_(by.hitstop), open_(by.opens), away_(flungBy(by)), swing_(by.swing) {}
    const char* name() const override { return "juggle"; }
    void enter(Fighter& f) override;
    void update(Fighter& f) override;
    bool airborne() const override { return true; }
    bool juggled() const override { return true; }
    bool untouchable(const Fighter& f) const override;
    int framesToFall(const Fighter& f, double height) const override;
    bool inCombo() const override { return true; }
    double bodyHeight(const Fighter&) const override { return h_; }
    bool takeHit(Fighter& f, const HitInfo& hit) override;
    static constexpr double kTripSpeed = 250.0;        // cm/s up from a low blow that knocks down: the legs taken away, a hop onto the back
    static constexpr double kOutOfAirSpeed = 150.0;    // ... from one that meets a jump, at least
    static constexpr double kKnockAwaySpeed = 600.0;   // ... from the one that ends a juggle
    static constexpr double kStandingHips = 90.0;      // cm
    static constexpr double kLeastPop = 30.0;          // cm a body knocked out of the air is lifted at least
    static constexpr double kFloatRise = 40.0;         // cm a multi-hit attack's blow lifts it: it floats till the next one ...
    static constexpr double kFloatLeast = 4.0;         // ... less when it is up there already, but this much ...
    static constexpr double kFloatTo = 135.0;          // ... which meets it with its hips this high
    static constexpr double kJuggleNearer = 20.0;      // cm a juggled body comes down nearer than one just knocked off its feet
    static constexpr int kRelaunch = 6;                // frames more a launcher carries it
    static constexpr double kBodyRoom = 8.0;           // cm from a joint to the skin round it: the closest one comes to the floor
private:
    // a blow that nothing follows, not a sweep
    static bool flungBy(const HitInfo& hit) { return !hit.opens && hit.nextIn <= 0 && hit.height != Height::Low; }
    void showFlight(Fighter& f, int blend);                    // the flight's clip, from where it fits the arc left
    int framesLeft(const Fighter& f) const;                    // till it lands
    double speedAway(const Fighter& f) const;                  // cm/s back that brings it down in the right place
    double landingHeight(const Fighter& f) const;              // of the hips as it touches the floor
    const BodyFlight& flight(const Fighter& f) const;          // the one its last blow gave it
    double pelvis(const Fighter& f, double t) const;           // of the clip being shown
    void place(Fighter& f) const;
    double vy_;
    double startHeight_;
    bool faceDown_;
    int hitstop_;
    bool open_;                   // blows can still follow it
    bool away_;                   // knocked right away (FightRules::knockApart)
    std::uint32_t swing_;         // the attack that hit it last
    int follows_ = 0;             // attacks that landed on it since it was launched
    int contact_ = 0;             // frames left upright, on the ground, before the launch lifts it
    bool lifting_ = false;        // ... and off it goes
    std::string clip_;            // being shown
    double t_ = 0.0;
    double h_ = 90.0;
    double peak_ = 0.0;           // the launch's highest point: no later blow lifts it above
    double gravity_ = 2000.0;
    double vx_ = 0.0;
};

// On the floor: lands from a flight (or sinks down by itself), lies there, gets up. Blows pass over it.
class KnockdownState : public FighterState {
public:
    // `slide`: cm/s back it comes down with; it slides on over the floor and stops
    KnockdownState(const AnimRef& fall, int fallFrames, const AnimRef& rise, int riseFrames, int lieFrames,
                   double slide = 0.0)
        : fall_(fall), rise_(rise), fallFrames_(fallFrames), riseFrames_(riseFrames), lieFrames_(lieFrames), slide_(slide) {}
    const char* name() const override { return "knockdown"; }
    void enter(Fighter& f) override;
    void update(Fighter& f) override;
    bool lying() const override { return true; }
    bool onFloor() const override { return frame_ > fallFrames_; }
    static constexpr double kSlideKeep = 0.78;   // of the slide's speed, each frame
private:
    AnimRef fall_, rise_;
    int fallFrames_, riseFrames_, lieFrames_;
    double slide_;
    static constexpr int kSlapBlend = 7;         // frames (MK's legs slap down 2 to 8 after the shoulders)
    int frame_ = 0;
    double clipTime_ = 0.0;
};

// The start of a throw or of an execution: the attacker's clip plays until the grab (or the first
// blow); then Fight looks whether the other fighter is in range
class PairedStartState : public FighterState {
public:
    PairedStartState(const Paired& p, PairedKind kind) : p_(p), kind_(kind) {}
    const char* name() const override {
        return kind_ == PairedKind::Fatality ? "fatality" : "throw";
    }
    void enter(Fighter& f) override;
    void update(Fighter& f) override;
    bool grabbing() const override { return isThrow(kind_); }
private:
    const Paired& p_;
    PairedKind kind_;
    int frame_ = 0;
    double time_ = 0.0;
};

// Both fighters in a throw, an ender or an execution, each playing its side of the recording in step
class PairedState : public FighterState {
public:
    PairedState(const Paired& p, PairedKind kind, bool attacker, double from, double off, int settle, double drift)
        : p_(p), kind_(kind), attacker_(attacker), time_(from), off_(off), settle_(settle), drift_(drift), driftFrom_(from) {}
    const char* name() const override { return attacker_ ? "paired" : "paired_victim"; }
    void enter(Fighter& f) override;
    void update(Fighter& f) override;
    bool invulnerable() const override { return true; }
    bool lying() const override { return !attacker_; }
    bool hidden() const override { return attacker_ && frame_ < p_.vanish; }
    const Paired* paired() const override { return &p_; }
    bool pairedVictim() const override { return !attacker_; }
    bool inCombo() const override { return !attacker_ && kind_ == PairedKind::Ender; }   // (the string's count goes on)
    int framesGrabbed(const Fighter& f) const override {
        return !attacker_ && isThrow(kind_) && frame_ <= f.lib().rules().throwEscape ? frame_ : -1;
    }
private:
    static constexpr double kFlurry = 0.3;   // s: a blow followed by another this soon is one of a flurry
    const Paired& p_;
    PairedKind kind_;
    bool attacker_;
    double time_;
    double off_;     // cm along the stage to where the recording has it ...
    int settle_;     // ... and the frames it takes to get there
    double drift_;   // cm both go along the stage until the last blow, away from a wall there is no room at
    double driftFrom_;
    int frame_ = 0;
};

// A throw broken off: both let go and stagger back, and neither has the first move
class ThrowBreakState : public FighterState {
public:
    ThrowBreakState(const AnimRef& anim, int frames, double push) : anim_(anim), frames_(frames), push_(push) {}
    const char* name() const override { return "throw_break"; }
    void enter(Fighter& f) override;
    void update(Fighter& f) override;
    bool invulnerable() const override { return true; }
private:
    AnimRef anim_;
    int frames_;
    double push_;
    int frame_ = 0;
    double time_ = 0.0;
};

// A grab that found nobody: plays the miss, open to punishment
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
