#include "fight/FighterStates.h"

#include <algorithm>
#include <cmath>
#include <memory>

namespace sd::fight {

namespace {

constexpr double kArched = 0.6;   // a blow that takes the body off its feet: how far back it leans on contact
constexpr int kLiftBlend = 8;     // frames from there into the flight
constexpr int kSnapBlend = 3;     // frames back into the arch from a blow in the air

// slides `push` cm back over the first 8 frames, fastest at first
void slideBack(Fighter& f, int frame, double push) {
    constexpr int kSlide = 8;   // frames; the weights 8, 7, ... 1 add up to 36
    if (frame >= 1 && frame <= kSlide) f.moveForward(-push * (kSlide + 1 - frame) / 36.0);
}

// cm the body goes with the clip from `from` to `to`: `travel` of the clip's own steps, and only `back` of
// those that go back
double clipStep(const Fighter& f, const AnimRef& a, double from, double to, double travel, double back) {
    const double step = f.lib().clipTravel(a, from, to) * travel;
    return step < 0.0 ? step * back : step;
}
// ... over many frames: each one's step counts by itself
double clipSteps(const Fighter& f, const AnimRef& a, double from, double travel, double back) {
    double sum = 0.0;
    for (double t = from; t < a.to; t += kFrameTime) sum += clipStep(f, a, t, std::min(a.to, t + kFrameTime), travel, back);
    return sum;
}

constexpr double kMeetAbove = 15.0;   // cm a falling body's hips are above the limb that meets it
constexpr int kMaxBodyWait = 24;      // frames an attack waits for it at most

std::unique_ptr<FighterState> freeState(const Fighter& f) {
    if (f.holding(kBlock)) return std::make_unique<BlockState>();
    return std::make_unique<NeutralState>();
}

// free again, the move's clip still on its way back to the stance: it plays out
std::unique_ptr<FighterState> freeState(const Fighter& f, const NeutralState::Tail& tail) {
    if (f.holding(kBlock)) return std::make_unique<BlockState>();
    return std::make_unique<NeutralState>(tail);
}

double wrap(double t, const AnimRef& a) {
    double len = a.to - a.from;
    if (len <= 0.0) return a.from;
    return a.from + std::fmod(std::max(0.0, t - a.from), len);
}

const JumpClip& jumpClip(const Fighter& f, int dir) {
    const Movement& m = f.data().move;
    return dir > 0 ? m.jumpForward : dir < 0 ? m.jumpBack : m.jumpUp;
}

double pelvisHeight(const Fighter& f, const std::string& clip, double t, double fallback) {
    if (!f.lib().hasClip(clip)) return fallback;
    double h = f.lib().clip(clip).heightAt("pelvis", t);
    return h < 0.0 ? fallback : h;
}

// ... and of a flip: as far through it as the body is through its flight
double flipPoseTime(const Fighter& f, const JumpClip& jump, const Flight& fl) {
    const double g = std::max(1.0, f.data().move.jumpGravity);
    const double floor = pelvisHeight(f, jump.clip, jump.landAt, 90.0);
    double h = pelvisHeight(f, jump.clip, jump.takeoff, 90.0), vy = f.data().move.jumpSpeed;
    int all = 0, gone = 0;
    for (; all < 600 && (vy > 0.0 || h > floor); ++all) {
        if (vy > fl.vy) ++gone;
        vy -= apexGravity(g, vy) * kFrameTime;
        h += vy * kFrameTime;
    }
    return jump.takeoff + (jump.landAt - jump.takeoff) * std::min(1.0, static_cast<double>(gone) / std::max(1, all));
}

// clip time of a jump's pose for a body at `fl`: the clip's own climb (or fall) at the moment its
// hips are as far up their arc as the body's are up its own, so the recorded jump plays as the
// body actually flies (however high the jump is tuned)
double jumpPoseTime(const Fighter& f, int dir, const Flight& fl) {
    const Movement& m = f.data().move;
    const JumpClip& jump = jumpClip(f, dir);
    const std::string& clip = jump.clip;
    if (jump.flip) return flipPoseTime(f, jump, fl);
    double peak = jump.takeoff, top = -1.0;
    for (double t = jump.takeoff; t <= jump.landAt; t += kFrameTime) {
        double p = pelvisHeight(f, clip, t, 0.0);
        if (p > top) { top = p; peak = t; }
    }
    double h0 = pelvisHeight(f, clip, jump.takeoff, 90.0);
    double rise = riseHeight(m.jumpSpeed, std::max(1.0, m.jumpGravity));
    double s = std::clamp((fl.h - h0) / std::max(1.0, rise), 0.0, 1.0);
    double want = h0 + s * (top - h0);
    if (fl.vy > 0.0) {
        for (double t = jump.takeoff; t < peak; t += kFrameTime)
            if (pelvisHeight(f, clip, t, 0.0) >= want) return t;
        return peak;
    }
    for (double t = peak; t < jump.landAt; t += kFrameTime)
        if (pelvisHeight(f, clip, t, 0.0) <= want) return t;
    return jump.landAt;
}

// the hips' height at which a falling body is back on its feet
double landingHeight(const Fighter& f, int dir) {
    return pelvisHeight(f, jumpClip(f, dir).clip, jumpClip(f, dir).landAt, 90.0);
}

}  // namespace

// MK's float at the top of an arc: near the apex (slow up or down) gravity pulls softer, so a
// jump or a launched body hangs there a moment before it drops
double apexGravity(double g, double vy) {
    double a = std::abs(vy);
    if (a >= kApexBand) return g;
    return g * (kApexSoft + (1.0 - kApexSoft) * a / kApexBand);
}

// how far a body flying up at `vy` still rises, frame by frame as the fight steps it
double riseHeight(double vy, double g) {
    double h = 0.0;
    for (int i = 0; i < 600 && vy > 0.0; ++i) {
        vy -= apexGravity(g, vy) * kFrameTime;
        h += vy * kFrameTime;
    }
    return std::max(0.0, h);
}

// the speed up that rises `d` cm
double speedToRise(double d, double g) {
    if (d <= 0.0) return 0.0;
    double lo = 0.0, hi = 4000.0;
    for (int i = 0; i < 30; ++i) {
        double mid = 0.5 * (lo + hi);
        (riseHeight(mid, g) < d ? lo : hi) = mid;
    }
    return hi;
}

// the speed up that takes `frames` to come back down to where it started
double speedToStayUp(int frames, double g) {
    double lo = 0.0, hi = 4000.0;
    for (int i = 0; i < 30; ++i) {
        double mid = 0.5 * (lo + hi);
        (airFrames(mid, g) < frames ? lo : hi) = mid;
    }
    return frames > 0 ? hi : 0.0;
}

// frames from leaving the floor at `vy` to coming back down to it
int airFrames(double vy, double g) {
    double h = 0.0;
    int n = 0;
    do {
        vy -= apexGravity(g, vy) * kFrameTime;
        h += vy * kFrameTime;
        ++n;
    } while (h > 0.0 && n < 600);
    return n;
}

namespace {

// one frame of flight: gravity, then the move
void fly(Fighter& f, Flight& fl, double gravity) {
    fl.vy -= apexGravity(gravity, fl.vy) * kFrameTime;
    fl.h += fl.vy * kFrameTime;
    f.moveForward(fl.vx * kFrameTime);
}

// a jump attack or air special pressed in the air, if one was
const AttackData* airAttackPress(Fighter& f, bool normals) {
    const CharacterData& d = f.data();
    const auto& table = d.airButtons;
    auto key = [&](const Fighter::Press& p) {
        return table.count(p.input) ? p.input : p.input.substr(p.input.size() - 1);
    };
    auto press = f.takePressIf([&](const Fighter::Press& p) {
        return p.airSpecial || (normals && table.count(key(p)) != 0);
    });
    if (!press) return nullptr;
    if (press->airSpecial) return press->airSpecial;
    return d.attack(table.at(key(*press)));
}

// the attack a buffered press gives: its special when the stick made one, otherwise the button's
const AttackData* attackFor(const Fighter& f, const Fighter::Press& p) {
    return p.special ? p.special : f.data().attackFor(p.input);
}

}  // namespace

// ---------------------------------------------------------------- NeutralState

void NeutralState::enter(Fighter& f) {
    const AnimRef& a = tail_.anim;
    if (!a.clip.empty() && a.to - tail_.time > 2 * kFrameTime) {
        mode_ = Mode::Tail;   // the clip already shown goes on: nothing to play
        tailRate_ = std::clamp((a.to - tail_.time) / (kTailFrames * kFrameTime), kTailRate, kMaxTailRate);
        return;
    }
    show(f, Mode::Idle, f.data().idle, 8);
}

bool NeutralState::playTail(Fighter& f) {
    const AnimRef& a = tail_.anim;
    if (tail_.time >= a.to) return false;
    double t = std::min(a.to, tail_.time + kFrameTime * tailRate_);
    f.moveForward(clipStep(f, a, tail_.time, t, tail_.travel, tail_.back));
    tail_.time = t;
    f.pose(t);
    if (!a.upper.empty()) f.poseUpper(a.upper, t);
    return true;
}

double NeutralState::travelAhead(const Fighter& f) const {
    return mode_ == Mode::Tail ? clipSteps(f, tail_.anim, tail_.time, tail_.travel, tail_.back) : 0.0;
}

void NeutralState::show(Fighter& f, Mode mode, const AnimRef& anim, int blend) {
    if (mode == mode_) return;
    mode_ = mode;
    time_ = anim.from;
    f.play(anim.clip, time_, blend, mode == Mode::Idle ? kTurnToStance : kTurnToMove);
}

void NeutralState::update(Fighter& f) {
    const CharacterData& d = f.data();
    // EXECUTION: nothing but its button, and only once the wait is over (presses before it are dropped)
    if (f.opponent() && f.opponent()->dazed()) {
        if (f.opponent()->executionOpen() && f.pressed(Fighter::kExecutionButton)) {
            f.setState(std::make_unique<PairedStartState>(*f.pairedMove(PairedKind::Fatality), PairedKind::Fatality));
            return;
        }
        f.dropPresses();
        show(f, Mode::Idle, d.idle);
        time_ = wrap(time_ + kFrameTime * d.idle.rate, d.idle);
        f.pose(time_);
        return;
    }
    if (f.pressed(kSuper)) f.startBoost();   // (it takes no time: the fighter goes on)
    if (f.pressed(kThrow)) {
        PairedKind k = f.stickForward() < 0 ? PairedKind::ThrowBack : PairedKind::ThrowForward;
        if (const Paired* p = f.pairedMove(k)) {
            f.setState(std::make_unique<PairedStartState>(*p, k));
            return;
        }
    }
    if (auto press = f.takePress()) {
        if (const AttackData* a = attackFor(f, *press)) {
            if (a->special) f.addMeter(3);
            AttackState::start(f, *a, 3);
            return;
        }
    }
    if (f.dashTap() != 0 && !(f.dashTap() > 0 ? d.move.dash : d.move.backdash).clip.empty()) {
        if (f.dashTap() > 0 && f.blinks()) f.setState(std::make_unique<BlinkState>());
        else f.setState(std::make_unique<DashState>(f.dashTap() > 0));
        return;
    }
    if (f.holding(kBlock)) {
        f.setState(std::make_unique<BlockState>());
        return;
    }
    if (f.stickUp() > 0 && !jumpClip(f, f.stickForward()).clip.empty()) {
        f.setState(std::make_unique<JumpState>(f.stickForward()));
        return;
    }
    if (f.stickUp() < 0) {
        show(f, Mode::Crouch, d.crouch);
        time_ = std::min(d.crouch.to, time_ + kFrameTime * d.crouch.rate);
        f.pose(time_);
        return;
    }
    if (f.stickForward() != 0) {
        bool fwd = f.stickForward() > 0;
        const AnimRef& walk = fwd ? d.walkF : d.walkB;
        double cm = (fwd ? d.walkForward : d.walkBack) * kFrameTime;
        f.moveForward(fwd ? cm : -cm);
        show(f, fwd ? Mode::WalkForward : Mode::WalkBack, walk);
        // the clip plays as fast as the feet must move to cover the ground, so they don't slide
        // (a walk recorded on the spot plays at its rate instead)
        double clipSpeed = std::abs(f.lib().clipTravel(walk, walk.from, walk.to)) / std::max(0.01, walk.to - walk.from);
        time_ = wrap(time_ + (clipSpeed > 1.0 ? cm / clipSpeed : kFrameTime * walk.rate), walk);
        f.pose(time_);
        if (!walk.upper.empty()) {   // the guard stays up while the legs walk
            upperTime_ = wrap(upperTime_ + kFrameTime * d.idle.rate, d.idle);
            f.poseUpper(walk.upper, upperTime_);
        }
        return;
    }
    if (mode_ == Mode::Tail && playTail(f)) return;
    show(f, Mode::Idle, d.idle);
    time_ = wrap(time_ + kFrameTime * d.idle.rate, d.idle);
    f.pose(time_);
}

// ---------------------------------------------------------------- FinishHimState

void ShockState::enter(Fighter& f) {
    const AnimRef& a = f.data().dazeLoop.clip.empty() ? f.data().dazeStart.anim : f.data().dazeLoop;
    time_ = a.from;
    f.play(a.clip, time_, 5);
}

void ShockState::update(Fighter& f) {
    const AnimRef& a = f.data().dazeLoop.clip.empty() ? f.data().dazeStart.anim : f.data().dazeLoop;
    time_ = wrap(time_ + kFrameTime * a.rate, a);
    f.pose(time_);
    if (--frames_ <= 0) f.setState(std::make_unique<NeutralState>());
}

void FinishHimState::enter(Fighter& f) {
    const CharacterData& d = f.data();
    looping_ = d.dazeStart.anim.clip.empty();   // (nothing to get into it with: swaying at once)
    const AnimRef& a = looping_ ? d.dazeLoop : d.dazeStart.anim;
    time_ = a.from;
    f.play(a.clip, time_, 10);
}

void FinishHimState::update(Fighter& f) {
    const CharacterData& d = f.data();
    ++frame_;
    if (frame_ >= (f.terms().mercy ? kMercyFrames : kWaitFrames)) {   // nobody finished it: it collapses
        f.collapse();
        return;
    }
    if (!looping_) {
        const TimedAnim& s = d.dazeStart;
        double u = std::min(1.0, static_cast<double>(frame_) / std::max(1, s.frames));
        f.pose(s.anim.from + (s.anim.to - s.anim.from) * u);
        if (u >= 1.0 && !d.dazeLoop.clip.empty()) {
            looping_ = true;
            time_ = d.dazeLoop.from;
            f.play(d.dazeLoop.clip, time_, 8);
        }
        return;
    }
    time_ = wrap(time_ + kFrameTime * d.dazeLoop.rate, d.dazeLoop);
    f.pose(time_);
}

// ---------------------------------------------------------------- BlockState

void BlockState::enter(Fighter& f) {
    crouch_ = f.stickUp() < 0;
    frame_ = 0;
    const AnimRef& a = crouch_ ? f.data().crouchBlock : f.data().block;
    f.play(a.clip, a.from, 3, kTurnToBlock);
}

void BlockState::update(Fighter& f) {
    if (!f.holding(kBlock)) {
        f.setState(std::make_unique<NeutralState>());
        return;
    }
    bool crouch = f.stickUp() < 0;
    const AnimRef& a = crouch ? f.data().crouchBlock : f.data().block;
    if (crouch != crouch_) {
        crouch_ = crouch;
        frame_ = 0;
        f.play(a.clip, a.from, 3);
    }
    ++frame_;
    f.pose(std::min(a.to, a.from + frame_ * kFrameTime * a.rate));
}

// ---------------------------------------------------------------- AttackState

// A body coming down out of the air is hit where the limb meets it (MK1): the attack waits in its wind-up
// this many frames for it, so a press a little early still lands.
int waitForBody(const Fighter& f, const AttackData& attack, double start) {
    const Fighter* o = f.opponent();
    if (!o || !o->juggled() || o->untouchable()) return 0;
    const double meets = (attack.hit.z >= 0.0 ? attack.hit.z : 120.0) + kMeetAbove;
    return std::clamp(o->framesToFall(meets) - attack.startupFrom(start), 0, kMaxBodyWait);
}

AttackState::AttackState(const AttackData& attack, std::vector<const KomboString*> strings, std::size_t step,
                         double start, int blend, double chase, bool linked, int coil)
    : attack_(&attack), strings_(std::move(strings)), step_(step), start_(start), blend_(blend), chase_(chase), linked_(linked), coil_(coil) {
    // the wait is not a still picture: the limb is drawn back into the wind-up all through it (MK1)
    if (coil_ > 0) blend_ = std::max(blend_, coil_ + kDrawSpare);
}

void AttackState::start(Fighter& f, const AttackData& attack, int blend) {
    std::vector<const KomboString*> strings;
    if (!attack.special)
        for (const KomboString& s : f.data().strings)
            if (!s.steps.empty() && s.steps[0].attack == attack.id) strings.push_back(&s);
    f.setState(std::make_unique<AttackState>(attack, std::move(strings), 0, -1.0, blend, 0.0, false, waitForBody(f, attack, -1.0)));
}

int AttackState::shownFrame() const {
    if (stiff_ <= 0) return frame_;
    const int end = attack_->startupFrom(start_) + attack_->active + attack_->recovery;
    const int slow = std::min(attack_->recovery, 12);
    const int over = frame_ - (end - slow);
    return over <= 0 ? frame_ : end - slow + over * slow / (slow + stiff_);
}

void AttackState::enter(Fighter& f) {
    if (!attack_->special && f.startNormal() >= 3) stiff_ = f.lib().rules().stiffAfterThree;
    clipTime_ = std::max(attack_->anim.from, attack_->clipTimeAt(0, start_) - coil_ * kCoilRate * kFrameTime);
    // (from another stance it takes the whole wind-up: the feet can't change places in three frames)
    f.play(attack_->anim.clip, clipTime_, blend_, coil_ + attack_->startupFrom(start_) - 1);
    // the other fighter reels in a kombo (knocked back, or up in the air): step in after it during
    // the wind-up, so a new string picks the kombo up where the last one left it
    const Fighter* o = f.opponent();
    if (o) foeX_ = o->x();
    goesOn_ = step_ > 0 || linked_ || chase_ > 0.0 || (o && o->juggled());
    if (o && o->inCombo() && goesOn_) {
        double gap = (o->x() - f.x()) * f.facing();
        double want = attack_->hit.reach + o->data().hurt - 15.0;
        if (gap > want) chase_ = std::max(chase_, std::min(gap - want, kMaxChase));
    }
}

const AttackData* AttackState::liveAttack() const { return liveHit() ? attack_ : nullptr; }

int AttackState::framesToBlow() const {
    const int windup = std::max(1, attack_->startupFrom(start_));
    return frame_ < windup ? std::max(0, coil_) + windup - frame_ : -1;
}

const HitInfo* AttackState::liveHit() const {
    int s = attack_->startupFrom(start_);
    if (!connected_ && frame_ >= s && frame_ < s + attack_->active) return &attack_->hit;
    // a multi-hit move's further blows: each live for a few frames from its clip time
    for (std::size_t i = 0; i < attack_->more.size() && i < 32; ++i) {
        const HitInfo& h = attack_->more[i];
        if (moreDone_ & (1u << i)) continue;
        if (clipTime_ >= h.time && clipTime_ < h.time + 4 * kFrameTime) return &h;
    }
    return nullptr;
}

int AttackState::framesToFree() const {
    return std::max(0, attack_->startupFrom(start_) + attack_->active + attack_->recovery - frame_);
}

int AttackState::attackPhase() const {
    int s = attack_->startupFrom(start_);
    return frame_ < s ? 1 : frame_ < s + attack_->active ? 2 : 3;
}

double AttackState::gapToClose(const Fighter& f) const {
    const Fighter* o = f.opponent();
    return o && goesOn_ && o->inCombo() ? spotAhead(f) : 0.0;
}

double AttackState::spotAhead(const Fighter& f) const {
    const Fighter* o = f.opponent();
    if (!o) return 0.0;
    const double gap = (o->x() - f.x()) * f.facing();
    return std::max(0.0, gap - (attack_->hit.reach + o->data().hurt - 15.0));
}

// MK11: every attack comes forward, whether it lands or not. The steps get shorter from the first frame on, so it
// shoots off like a dash and is on its feet when the blow lands
double AttackState::lungeStep(const Fighter& f, int windup) const {
    if (attack_->vanishTo > 0 || attack_->air) return 0.0;
    if (!goesOn_ && f.opponent() && f.opponent()->sinceStruck() < f.lib().rules().lungeAgain) return 0.0;
    const double share = 2.0 * (windup + 1 - frame_) / (static_cast<double>(windup) * (windup + 1));
    // (no further than the spot it hits from, what the clip itself still covers till the blow counted in)
    const double own = std::max(0.0, f.lib().hasClip(attack_->anim.clip)
        ? f.lib().clipTravel(attack_->anim, clipTime_, attack_->hit.time) * attack_->travelScale : 0.0);
    return std::min(f.data().lunge * share, std::max(0.0, spotAhead(f) + kLungeDeep - own));
}

double AttackState::followed(const Fighter& f) const {
    if (!connected_) return 0.0;
    return kFollow * (landed_ ? f.lib().rules().knocked(attack_->hit) : attack_->hit.pushBlock);
}

const KomboString* AttackState::fullString() const {
    if (step_ == 0 || !whole_) return nullptr;
    for (const KomboString* s : strings_)
        if (s->steps.size() == step_ + 1) return s;
    return nullptr;
}

// Waiting in the wind-up for the kombo's beat (MK1): the pose is there and only drifts. If the body
// has stepped back further than the strike can lunge, this is where it steps in after it.
void AttackState::coil(Fighter& f) {
    double t = std::min(attack_->clipTimeAt(0, start_), clipTime_ + kCoilRate * kFrameTime);
    clipTime_ = t;
    f.pose(t);
    // the steps in are spread over the wait, the body's way back till its end counted in
    double in = 0.0;
    if (const Fighter* o = f.opponent()) {
        const double away = std::clamp((o->x() - foeX_) * f.facing(), 0.0, kReelStep);   // (not the jolt: that is soon over)
        const double gap = gapToClose(f);
        if (gap > 0.0) in = (gap + away * (coil_ - 1) - kLungeStep * attack_->startupFrom(start_)) / coil_;
        foeX_ = o->x();
    }
    if (in > 0.0 && chased_ < kMaxChase) {
        in = std::min({in, kChaseStep, kMaxChase - chased_});
        f.moveForward(in);
        chased_ += in;
    }
    --coil_;
    listen(f);
}

// a kombo string's next input, pressed any time during this attack, waits for its turn
void AttackState::listen(Fighter& f) {
    if (queued_ || special_ || strings_.empty()) return;
    f.takePressIf([this](const Fighter::Press& p) {
        if (p.special) return false;
        for (const KomboString* s : strings_) {
            if (s->steps.size() > step_ + 1 && s->steps[step_ + 1].input == p.input) {
                queued_ = s;
                return true;
            }
        }
        return false;
    });
}

int AttackState::waitBefore(const Fighter& f, const AttackData& next, double start, int full) const {
    const int wait = nextCoil(f.lib().rules(), full);
    const Fighter* o = f.opponent();
    const bool falling = o && o->juggled() && !o->untouchable();
    return wait >= 0 && falling ? waitForBody(f, next, start) : wait;
}

int AttackState::nextCoil(const FightRules& rules, int full) const {
    // a blow that hit nothing is not held: its live frames, and on
    int after = connected_ ? attack_->hit.hitstop + sinceHit_ - rules.stringHold
                           : frame_ - attack_->startupFrom(start_) - attack_->active;
    return after < 0 ? -1 : std::max(0, full - after);
}

// Having knocked the other off its feet it stands its ground (MK): the body lies in front of it, not a
// walk away. The clip's own steps back would add to the flight.
double AttackState::backShare(const Fighter& f) const {
    if (attack_->forwardOnly) return 0.0;
    return landed_ && f.opponent() && f.opponent()->juggled() ? kHoldGround : 1.0;
}

double AttackState::connected(Fighter& f, bool landed) {
    const HitInfo* blow = liveHit();
    connected_ = true;
    landed_ = landed;
    if (hitIndex_ >= 0) moreDone_ |= 1u << hitIndex_;
    if (!landed || !blow) return -1.0;
    // it struck home: the limb goes on at once from where it touched the body to its full reach (the body
    // gives way as far, HitstunState::keepContact), and the hit stop freezes the two of them in contact
    const double before = f.anim().time;
    debt_ -= touched_;
    touched_ = 0.0;
    f.pose(clipTime_ - debt_ - lag_);
    const std::string& clip = attack_->anim.clip;
    if (!f.lib().hasClip(clip) || !f.lib().clip(clip).measures(blow->limb)) return -1.0;
    const ClipInfo& c = f.lib().clip(clip);
    return std::max(0.0, c.aheadAt(blow->limb, f.anim().time) - c.aheadAt(blow->limb, before));
}

int AttackState::framesToNextBlow() const {
    for (const HitInfo& h : attack_->more) {
        if (h.time <= clipTime_ + 2 * kFrameTime) continue;   // (the one that just landed)
        for (int n = 1; n < 120; ++n)
            if (attack_->clipTimeAt(frame_ + n, start_) >= h.time) return n;
    }
    return 0;
}

double AttackState::travelAhead(const Fighter& f) const {
    const unsigned all = attack_->more.empty() ? 0u : (1u << std::min<std::size_t>(attack_->more.size(), 31)) - 1u;
    if (attack_->stopOnHit && landed_ && moreDone_ == all) return 0.0;
    return clipSteps(f, attack_->anim, clipTime_, attack_->travelScale, backShare(f));
}

void AttackState::update(Fighter& f) {
    if (coil_ > 0) {
        coil(f);
        return;
    }
    ++frame_;
    if (connected_) ++sinceHit_;
    if (frame_ == attack_->vanishTo && f.opponent()) {   // back from a teleport
        const Fighter& o = *f.opponent();
        if (attack_->reappear == "above") {
            f.setX(o.x() - f.facing() * 25.0);
        } else {   // on its other side, turned round to it
            f.setX(o.x() + f.facing() * (o.data().width + f.data().width + 25.0));
            f.setFacing(-f.facing());
        }
    }
    if (!attack_->special) f.inNormal();
    double t = attack_->clipTimeAt(shownFrame(), start_);
    // which multi-hit blow is live (for connected())
    hitIndex_ = -1;
    for (std::size_t i = 0; i < attack_->more.size() && i < 32; ++i)
        if (t >= attack_->more[i].time && t < attack_->more[i].time + 4 * kFrameTime) hitIndex_ = static_cast<int>(i);
    double step = clipStep(f, attack_->anim, clipTime_, t, attack_->travelScale, backShare(f));
    bool allLanded = connected_ && moreDone_ == (attack_->more.empty() ? 0u : (1u << std::min<std::size_t>(attack_->more.size(), 31)) - 1u);
    if (attack_->stopOnHit && allLanded) step = 0.0;
    // a multi-hit move that has landed stays on the reeling body, so the rest of it lands too (not once
    // the body is knocked away where nothing can touch it)
    if (!attack_->more.empty() && landed_ && !allLanded && f.opponent() && f.opponent()->inCombo()
        && !f.opponent()->untouchable()) {
        double gap = (f.opponent()->x() - f.x()) * f.facing() - step;
        if (gap > 95.0) step += std::min(gap - 95.0, 6.0);
    }
    f.moveForward(step);
    int windup = std::max(1, attack_->startupFrom(start_));
    // stepping in after a body that is still walking back from the last blow, through the wind-up
    const Fighter* o = f.opponent();
    if (frame_ <= windup && o && goesOn_ && o->inCombo() && chased_ < kMaxChase) {
        const double far = gapToClose(f);
        // the gap is closed evenly over the rest of the wind-up (a lunge with the strike), not in a
        // few frames at full speed and then a stop
        double even = 1.35 * far / std::max(1, windup - frame_ + 1);
        double in = std::min({far, std::max(even, 1.0), kChaseStep, kMaxChase - chased_});
        if (in > 0.0) {
            f.moveForward(in);
            chased_ += in;
        }
    } else if (chase_ > 0.0 && frame_ <= windup) {
        f.moveForward(chase_ / windup);
    } else if (frame_ <= windup) {
        f.moveForward(lungeStep(f, windup));
    }
    // MK: where a blow lands the strike lingers a few frames (played slow), then catches up, so it
    // reads heavy while the timing stays as it is
    int connects = (connected_ ? 1 : 0);
    for (unsigned m = moreDone_; m; m &= m - 1) ++connects;
    if (connects > shownConnects_) {
        shownConnects_ = connects;
        impact_ = landed_ ? kImpactFrames : kImpactFrames / 2;
    }
    double advance = t - clipTime_;
    if (impact_ > 0) {
        --impact_;
        debt_ += advance * (1.0 - kImpactRate);
    } else if (debt_ > 0.0) {
        debt_ = std::max(0.0, debt_ - advance * kImpactRepay);
    }
    touched_ = std::min(touched_, debt_);
    clipTime_ = t;
    // the blow is shown landing where the limb touches the body (MK1: where the hitbox meets it): a body that
    // stands nearer than its full reach is touched earlier in the clip. The wind-up eases into that pose; after
    // the blow the clip catches up, as after a blow that lingered
    if (frame_ <= windup) {
        const Fighter* o = f.opponent();
        const bool standing = o && !o->airborne() && !f.airborne() && !o->lying();
        const double lead = standing ? attack_->touchLead(std::abs(o->x() - f.x())) : 0.0;
        const double from = attack_->clipTimeAt(0, start_);
        const double share = attack_->hit.time > from ? std::clamp((t - from) / (attack_->hit.time - from), 0.0, 1.0) : 1.0;
        // (eased: the pose keeps going forward, at half speed at least, whatever the distance does)
        const double most = 0.5 * std::max(advance, 0.0);
        lag_ = std::clamp(lead * share, lag_ - 2.0 * most, lag_ + most);
        if (frame_ == windup) {
            debt_ += lag_;
            touched_ = lag_;
            lag_ = 0.0;
        }
    }
    f.pose(t - debt_ - lag_);
    int recoveryStart = attack_->startupFrom(start_) + attack_->active;

    // a normal that connected (hit or blocked) cancels into a special
    if (!attack_->special && connected_) {
        if (!special_) {
            if (auto press = f.takePressIf([](const Fighter::Press& p) { return p.special != nullptr; })) special_ = press->special;
        }
        int wait = special_ ? waitBefore(f, *special_, -1.0, f.lib().rules().specialCoil) : -1;
        if (wait >= 0) {
            f.addMeter(3);
            f.setState(std::make_unique<AttackState>(*special_, std::vector<const KomboString*>{}, 0, -1.0, 4, followed(f), landed_, wait));
            return;
        }
    }
    listen(f);
    // the string goes on once the blow has been held out (not after a body that was knocked away from it)
    const Fighter* body = f.opponent();
    const bool away = landed_ && body && body->untouchable();
    if (queued_ && !special_ && !away) {
        const StringStep& next = queued_->steps[step_ + 1];
        const AttackData* a = f.data().attack(next.attack);
        const int wait = a ? waitBefore(f, *a, next.start, f.lib().rules().stringCoil) : -1;
        if (wait >= 0) {
            std::vector<const KomboString*> still;
            for (const KomboString* s : strings_)
                if (s->steps.size() > step_ + 1 && s->steps[step_ + 1].input == next.input && s->steps[step_ + 1].attack == next.attack)
                    still.push_back(s);
            auto blow = std::make_unique<AttackState>(*a, std::move(still), step_ + 1, next.start, kSwingBlend, followed(f), landed_, wait);
            blow->whole_ = whole_ && landed_;
            f.setState(std::move(blow));
            return;
        }
    }
    // a launcher that opened a juggle, or a blow that landed in one: any attack goes on from it, pressed any time
    // after it landed (its wind-up waits for the body to come down)
    if (landed_ && !away && body && body->juggled()) {
        if (!after_) after_ = f.takePress();
        if (after_ && frame_ >= recoveryStart + kLaunchCancel) {
            const AttackData* a = attackFor(f, *after_);
            after_.reset();
            if (a) {
                AttackState::start(f, *a, 3);
                return;
            }
        }
    }
    if (frame_ >= recoveryStart + attack_->recovery + stiff_)
        f.setState(freeState(f, {attack_->anim, t - debt_, attack_->travelScale, backShare(f)}));
}

// ---------------------------------------------------------------- JumpState

void JumpState::enter(Fighter& f) {
    const JumpClip& a = jumpClip(f, dir_);
    if (air_) {   // back from a jump attack: the jump's pose for the way the body is going
        time_ = jumpPoseTime(f, dir_, fl_);
        f.play(a.clip, time_, 6);
        return;
    }
    time_ = a.from;
    f.play(a.clip, time_, 3);
}

void JumpState::update(Fighter& f) {
    const Movement& m = f.data().move;
    const JumpClip& a = jumpClip(f, dir_);
    if (!air_) {
        // (up a moment before forward is a jump forward as well: the stick seldom comes to the corner at once)
        if (dir_ == 0 && f.stickForward() != 0 && !jumpClip(f, f.stickForward()).clip.empty()) {
            f.setState(std::make_unique<JumpState>(f.stickForward()));
            return;
        }
        // crouching down for the jump, quicker than the clip
        time_ = std::min(a.takeoff, time_ + 2.0 * kFrameTime);
        f.pose(time_);
        if (time_ < a.takeoff) return;
        air_ = true;
        fl_.h = pelvisHeight(f, a.clip, a.takeoff, 90.0);
        fl_.vy = m.jumpSpeed;
        double airtime = airFrames(m.jumpSpeed, std::max(1.0, m.jumpGravity)) * kFrameTime;
        fl_.vx = dir_ * m.jumpDistance / airtime;
        return;
    }
    fly(f, fl_, m.jumpGravity);
    time_ = jumpPoseTime(f, dir_, fl_);
    f.pose(time_);
    if (fl_.vy < 0.0 && fl_.h <= landingHeight(f, dir_)) {
        f.setY(0.0);
        f.setState(std::make_unique<LandingState>(AnimRef{a.clip, a.landAt, a.to, 1.0, {}}, m.landFrames));
        return;
    }
    f.setY(fl_.h - pelvisHeight(f, a.clip, time_, fl_.h));
    if (const AttackData* at = airAttackPress(f, attacks_ == 0)) {
        f.setState(std::make_unique<AirAttackState>(*at, dir_, fl_, attacks_ + 1));
    }
}

double JumpState::bodyHeight(const Fighter& f) const {
    return air_ ? fl_.h : pelvisHeight(f, jumpClip(f, dir_).clip, time_, 90.0);
}

// ---------------------------------------------------------------- AirAttackState

void AirAttackState::enter(Fighter& f) {
    // the blow comes out `startup` frames from now, wherever in the jump it was pressed
    time_ = std::max(attack_.anim.from, attack_.hit.time - attack_.startup * kFrameTime);
    f.play(attack_.anim.clip, time_, 2);
    if (attack_.dive > 0.0) {   // down and forward, at the dive's speed
        fl_.vy = -attack_.dive;
        fl_.vx = 0.7 * attack_.dive;
    }
}

void AirAttackState::update(Fighter& f) {
    const Movement& m = f.data().move;
    ++frame_;
    if (bounce_) {   // a dive bounces back off what it hit
        bounce_ = false;
        fl_.vy = 450.0;
        fl_.vx = -150.0;
    }
    const bool diving = attack_.dive > 0.0 && !connected_;
    fly(f, fl_, diving ? 0.0 : m.jumpGravity);
    time_ = std::min(attack_.anim.to, time_ + kFrameTime);
    if (diving) time_ = std::min(time_, attack_.hit.time);   // a dive holds its blow out all the way down
    const double shown = attack_.paced(time_, attack_.windupStart(), attack_.startup);
    f.pose(shown);
    if (fl_.vy < 0.0 && fl_.h <= landingHeight(f, dir_)) {
        // landing: a whiffed jump attack lands a little slower
        const JumpClip& j = jumpClip(f, dir_);
        f.setY(0.0);
        f.setState(std::make_unique<LandingState>(AnimRef{j.clip, j.landAt, j.to, 1.0, {}},
                                                  m.landFrames + (connected_ ? 0 : 4)));
        return;
    }
    f.setY(fl_.h - pelvisHeight(f, attack_.anim.clip, shown, fl_.h));
    const int blowEnd = attack_.startup + attack_.active;
    if (frame_ >= blowEnd + std::min(attack_.recovery, 10)) f.setState(std::make_unique<JumpState>(dir_, fl_, attacks_));
}

const AttackData* AirAttackState::liveAttack() const {
    if (connected_ || frame_ < attack_.startup || frame_ >= attack_.startup + attack_.active) return nullptr;
    return &attack_;
}

// ---------------------------------------------------------------- LandingState

void LandingState::enter(Fighter& f) { f.play(anim_.clip, anim_.from, 3); }

void LandingState::update(Fighter& f) {
    ++frame_;
    double u = std::min(1.0, static_cast<double>(frame_) / std::max(1, frames_));
    f.pose(anim_.from + (anim_.to - anim_.from) * u);
    if (frame_ >= frames_) f.setState(freeState(f));
}

// ---------------------------------------------------------------- DashState

void DashState::enter(Fighter& f) {
    const AnimRef& a = forward_ ? f.data().move.dash : f.data().move.backdash;
    time_ = a.from;
    f.play(a.clip, time_, 2);
}

void DashState::update(Fighter& f) {
    const Movement& m = f.data().move;
    const AnimRef& a = forward_ ? m.dash : m.backdash;
    int frames = forward_ ? m.dashFrames : m.backdashFrames;
    ++frame_;
    double t = a.from + (a.to - a.from) * std::min(1.0, static_cast<double>(frame_) / std::max(1, frames));
    f.moveForward(f.lib().clipTravel(a, time_, t));
    time_ = t;
    f.pose(t);
    if (frame_ >= 6) {   // a dash can be cut short by an attack or a block
        if (auto press = f.takePress()) {
            // a kick out of a forward dash: the running attack
            const AttackData* run = forward_ && !press->special && (press->input.back() == '3' || press->input.back() == '4')
                                        ? f.data().attack(f.data().dashAttack) : nullptr;
            if (run) {
                AttackState::start(f, *run, 2);
                return;
            }
            if (const AttackData* at = attackFor(f, *press)) {
                AttackState::start(f, *at, 3);
                return;
            }
        }
        if (f.holding(kBlock)) {
            f.setState(std::make_unique<BlockState>());
            return;
        }
    }
    if (frame_ >= frames) f.setState(std::make_unique<NeutralState>());
}

// ---------------------------------------------------------------- BlinkState

void BlinkState::enter(Fighter& f) {
    f.blinked();
    const AnimRef& a = f.data().move.dash;
    f.play(a.clip, a.from, 2);
}

void BlinkState::update(Fighter& f) {
    const AnimRef& a = f.data().move.dash;
    ++frame_;
    f.pose(a.from + (a.to - a.from) * std::min(1.0, static_cast<double>(frame_) / kFree));
    if (frame_ == kBack) f.comesBack();
    if (frame_ >= kFree) f.setState(std::make_unique<NeutralState>());
}

// ---------------------------------------------------------------- BlockstunState

void BlockstunState::enter(Fighter& f) {
    const AnimRef& a = crouch_ ? f.data().crouchBlock : f.data().block;
    f.play(a.clip, a.to, 2);
}

void BlockstunState::update(Fighter& f) {
    ++frame_;
    slideBack(f, frame_, push_);
    if (frame_ >= frames_) f.setState(freeState(f));
}

// the guard held up, knocked back by the blow on it (MK1): it gives at once, stays given a moment, and comes
// back up over the rest of the blockstun; harder the further the blow pushes
double BlockstunState::guardKnock() const {
    const double strength = std::clamp(push_ / kUsualPush, 0.0, 1.4);
    const auto ease = [](double u) { u = std::clamp(u, 0.0, 1.0); return u * u * (3.0 - 2.0 * u); };
    if (frame_ <= kKnockRise) return strength * ease(static_cast<double>(frame_) / kKnockRise);
    const int back = frame_ - kKnockRise - kKnockHold;
    const int left = std::max(1, frames_ - kKnockRise - kKnockHold);
    return back <= 0 ? strength : strength * (1.0 - ease(static_cast<double>(back) / left));
}

// ---------------------------------------------------------------- HitstunState

namespace {

// the deepest moment of a hit reaction: where the blow has thrown the head furthest down from where
// it started, looked for at the start of the clip (the rest is the way back up). A clip that hardly
// moves the head: a moment in.
double deepestPose(const Fighter& f, const AnimRef& r) {
    double len = r.to - r.from;
    double fallback = r.from + std::min(0.3 * len, 0.13);
    if (len <= 0.0 || !f.lib().hasClip(r.clip)) return fallback;
    const ClipInfo& c = f.lib().clip(r.clip);
    double h0 = c.heightAt("head", r.from);
    if (h0 < 0.0) return fallback;
    double best = r.from, low = 0.0;
    for (double t = r.from + kFrameTime; t <= r.from + std::min(0.6 * len, HitstunState::kDeepest) + 1e-9; t += kFrameTime) {
        double d = c.heightAt("head", t) - h0;
        if (d < low - 1.0) {   // (a pose that only sinks on slowly has been reached already)
            low = d;
            best = t;
        }
    }
    if (low > -4.0) return fallback;
    return std::max(best, r.from + 3 * kFrameTime);
}

// the first moment after `deep` both feet are on the floor (a step back lifts one), or `deep` itself
double feetDown(const Fighter& f, const AnimRef& r, double deep) {
    if (!f.lib().hasClip(r.clip)) return deep;
    const ClipInfo& c = f.lib().clip(r.clip);
    const double l0 = c.heightAt("foot_l", r.from), r0 = c.heightAt("foot_r", r.from);
    if (l0 < 0.0 || r0 < 0.0) return deep;
    for (double t = deep; t <= std::min(r.to, deep + HitstunState::kSettle) + 1e-9; t += kFrameTime)
        if (c.heightAt("foot_l", t) < l0 + 1.0 && c.heightAt("foot_r", t) < r0 + 1.0) return t;
    return deep;
}

// how far the clip can play on from `settled` with the body still bent over: till a foot lifts for the
// next step back, or the head has come up kMaxRise from its lowest, or to where it stands
double swayEnd(const Fighter& f, const AnimRef& r, double settled) {
    if (!f.lib().hasClip(r.clip)) return settled;
    const ClipInfo& c = f.lib().clip(r.clip);
    const double l0 = c.heightAt("foot_l", settled), r0 = c.heightAt("foot_r", settled);
    const double stand = c.heightAt("head", r.from);
    double low = c.heightAt("head", settled), end = settled;
    if (l0 < 0.0 || r0 < 0.0 || low < 0.0) return settled;
    for (double t = settled + kFrameTime; t <= r.to + 1e-9; t += kFrameTime) {
        const double head = c.heightAt("head", t);
        low = std::min(low, head);
        if (head > std::min(low + HitstunState::kMaxRise, stand)) break;
        if (c.heightAt("foot_l", t) > l0 + 1.0 || c.heightAt("foot_r", t) > r0 + 1.0) break;
        end = t;
    }
    return end;
}

// the clip time after the deepest pose where the body is upright again, or nearly: its head back within
// kUpright cm of where it was at the start, up and forward (the clip's end if it never is)
double uprightAgain(const Fighter& f, const AnimRef& r, double deep) {
    if (!f.lib().hasClip(r.clip)) return deep;
    const ClipInfo& c = f.lib().clip(r.clip);
    const double h0 = c.heightAt("head", r.from);
    if (h0 < 0.0) return deep;
    const bool lean = c.measures("head");
    const double a0 = lean ? c.aheadAt("head", r.from) : 0.0;
    for (double t = deep; t <= r.to + 1e-9; t += kFrameTime)
        if (c.heightAt("head", t) >= h0 - HitstunState::kUpright && (!lean || c.aheadAt("head", t) >= a0 - HitstunState::kUpright))
            return t;
    return r.to;
}

// the clip time, on the way from its start to `deep`, where the head has fallen `share` of its way
// down (the recordings drop most of it in a single frame, so clip time itself says little). A clip that
// hardly moves the head: that share of the time.
double timeAtDrop(const Fighter& f, const AnimRef& r, double deep, double share) {
    const double even = r.from + share * (deep - r.from);
    if (!f.lib().hasClip(r.clip)) return even;
    const ClipInfo& c = f.lib().clip(r.clip);
    const double top = c.heightAt("head", r.from), drop = top - c.heightAt("head", deep);
    if (top < 0.0 || drop < 10.0) return even;
    if (share >= 1.0) return deep;
    const double want = top - share * drop;
    constexpr double kStep = 0.1 * kFrameTime;
    for (double t = r.from; t < deep; t += kStep)
        if (c.heightAt("head", t) <= want) return t;
    return deep;
}

// the other way round: the share of its way down the head has fallen by clip time `t`
double dropAt(const Fighter& f, const AnimRef& r, double deep, double t) {
    if (deep <= r.from) return 1.0;
    const double even = std::clamp((t - r.from) / (deep - r.from), 0.0, 1.0);
    if (!f.lib().hasClip(r.clip)) return even;
    const ClipInfo& c = f.lib().clip(r.clip);
    const double top = c.heightAt("head", r.from), drop = top - c.heightAt("head", deep);
    if (top < 0.0 || drop < 10.0) return even;
    return std::clamp((top - c.heightAt("head", t)) / drop, 0.0, 1.0);
}

// the share of the way down the body is snapped to by a blow: less from a body already bent over (or
// crouched, or still in this very reaction), so it is seen to come up and fold again
double snapShare(const Fighter& f, const AnimRef& r) {
    const AnimFrame& now = f.anim();
    if (now.clip == r.clip) return HitstunState::kSnapBent;
    if (!f.lib().hasClip(r.clip) || !f.lib().hasClip(now.clip)) return HitstunState::kSnapAt;
    const double stand = f.lib().clip(r.clip).heightAt("head", r.from), head = f.lib().clip(now.clip).heightAt("head", now.time);
    return head >= 0.0 && head < stand - 12.0 ? HitstunState::kSnapBent : HitstunState::kSnapAt;
}

// A blow that takes the body off its feet: first it is snapped upright, leaning back from it, or, when it
// will fly face down, folded over it, and held there like any other (MK1). Returns the frames to wait once
// the hit stop is over.
int contactPose(Fighter& f, int hitstop, bool faceDown) {
    auto it = f.data().reactions.find(faceDown ? "body" : "head");
    if (it == f.data().reactions.end()) return 0;
    const AnimRef& r = it->second;
    f.play(r.clip, timeAtDrop(f, r, deepestPose(f, r), f.anim().clip == r.clip ? HitstunState::kSnapBent : kArched), 1);
    return std::max(1, HitstunState::kHold - hitstop);
}

}  // namespace

// the body is snapped back no further than the limb that struck it went on into it (and kContactGive more), so
// the two are seen touching through the hit stop: the snap pose comes earlier in the clip (it flinches, the
// pose taking most of the room) and less of the shove goes with it. The rest of the way goes with the jolt.
void HitstunState::keepContact(const Fighter& f, double& snap, double& shove) const {
    const AnimRef& r = reaction_;
    if (drive_ < 0.0 || !f.lib().hasClip(r.clip) || !f.lib().clip(r.clip).measures("head")) return;
    const ClipInfo& c = f.lib().clip(r.clip);
    // where the head shows now, ahead of the fighter's position (each clip's pose is shifted back by its anchor)
    const AnimFrame& now = f.anim();
    const bool known = f.lib().hasClip(now.clip) && f.lib().clip(now.clip).measures("head");
    const double head = known ? f.lib().clip(now.clip).aheadAt("head", now.time) - f.lib().clip(now.clip).anchor()
                              : c.aheadAt("head", r.from) - c.anchor();
    auto back = [&](double t) { return head - (c.aheadAt("head", t) - c.anchor()) - kTravelShare * f.lib().clipTravel(r, r.from, t); };
    const double room = drive_ + kContactGive;
    if (back(snap) + shove <= room) return;
    while (snap > r.from && back(snap) > kContactPose * room) snap = std::max(r.from, snap - 0.1 * kFrameTime);
    shove = std::clamp(room - back(snap), 0.0, shove);
}

void HitstunState::enter(Fighter& f) {
    const AnimRef& r = reaction_;
    deep_ = deepestPose(f, r);
    share_ = reeling_ ? kSnapBent : snapShare(f, r);
    double snap = timeAtDrop(f, r, deep_, share_);
    double shove = std::min(push_ * kSnapShove, kMaxSnapShove);
    const double wanted = snap;
    keepContact(f, snap, shove);
    const bool kept = snap < wanted;   // held back for the limb: it jolts as soon as the hit stop is over
    if (kept) share_ = std::min(share_, dropAt(f, r, deep_, snap));
    // the hold counts the hit stop the fight freezes on the snap pose; a Kounter or a heavy blow
    // (a long hit stop) holds a frame more
    int want = kHold + (counter_ || hitstop_ >= 5 ? 1 : 0);
    hold_ = kept ? 1 : std::clamp(want - hitstop_, 1, want);
    // a short hitstun: the hold and the jolt squeeze into it, a couple of frames left to settle
    int room = std::max(2, frames_ - 2);
    jolt_ = std::min(kJolt, std::max(1, room - 1));
    hold_ = std::min(hold_, std::max(1, room - jolt_));
    settled_ = feetDown(f, r, deep_);
    swayed_ = swayEnd(f, r, settled_);
    up_ = uprightAgain(f, r, deep_);
    // the way back: at the clip's own speed, or slower so that a short clip lasts as long as the hitstun
    double left = std::max(1.0, frames_ - hold_ - jolt_ - 0.5 * (1.0 - kLingerRate) * kLinger);
    rate_ = std::min(1.0, (r.to - deep_) / (left * kFrameTime));
    // the snap: into the pose at once (a one-frame blend, the blur MK shows) and shoved back with it,
    // the reaction's own steps up to that pose included
    time_ = snap;
    f.play(r.clip, time_, 1);
    showUpper(f);
    f.moveForward(kTravelShare * f.lib().clipTravel(r, r.from, snap));
    f.moveForward(-shove);
    // what is left of it goes with the jolt, the clip's own steps down to the deepest pose included
    // (and more, when both together would leave it bent over right in front of the other)
    const double all = std::max(least_, push_ - kTravelShare * f.lib().clipTravel(r, r.from, deep_));
    shoveLeft_ = all - shove + kTravelShare * f.lib().clipTravel(r, r.from, snap);
}

double HitstunState::clipNext(const Fighter& f) {
    const double sunk = share_ + kHoldCreep;
    auto at = [this, &f](double share) { return std::max(time_, timeAtDrop(f, reaction_, deep_, share)); };
    if (frame_ <= hold_) return at(share_ + kHoldCreep * frame_ / hold_);   // the blow sinks in, barely moving
    if (frame_ <= hold_ + jolt_) {   // the jolt: it gives way, folds fast, and slows into the deepest pose
        const double s = static_cast<double>(frame_ - hold_) / jolt_;
        return at(sunk + (1.0 - sunk) * s * s * (3.0 - 2.0 * s));
    }
    // the kombo's next blow on its way: the body comes back up to meet it, upright (or nearly) when it
    // lands, to be bent anew (MK1: every blow takes the body from about upright to bent; one that stayed
    // bent away would be out of the blow's reach)
    if (blowIn_ > 0 && blowIn_ <= kRise && time_ < up_) {
        rising_ = true;
        const double step = (up_ - time_) / blowIn_;
        return std::min(up_, time_ + std::clamp(step, kHeldRate * kFrameTime, kRiseRate * kFrameTime));
    }
    // the kombo goes on: the feet set down, then bent over there, swaying
    if (held_) {
        const double least = kHeldRate * kFrameTime, most = kSwayRate * kFrameTime;
        if (time_ < settled_) return time_ + std::max(0.25 * (settled_ - time_), most);
        return std::min(reaction_.to, time_ + std::clamp(kSwayEase * (swayed_ - time_), least, most));
    }
    // recovering: slowly at first, up to the clip's own speed over kLinger frames
    double speed = kLingerRate + (1.0 - kLingerRate) * std::min(1.0, (recovered_ + 0.5) / kLinger);
    ++recovered_;
    return std::min(reaction_.to, time_ + speed * rate_ * kFrameTime);
}

void HitstunState::keepReeling() {
    held_ = true;
    if (kept_ < kMaxKept && frame_ + 1 >= frames_) {
        ++frames_;
        ++kept_;
    }
}

double HitstunState::travelAhead(const Fighter&) const {
    const int n = jolt_ + kSkid, done = std::clamp(frame_ - hold_, 0, n);
    return -shoveLeft_ * (n - done) * (n - done + 1) / static_cast<double>(n * (n + 1));
}

void HitstunState::showUpper(Fighter& f) {
    if (!reaction_.upper.empty()) f.poseUpper(reaction_.upper, time_);
}

void HitstunState::update(Fighter& f) {
    ++frame_;
    blowIn_ = f.opponent() ? f.opponent()->framesToBlow() : -1;
    rising_ = false;
    double t = clipNext(f);
    // the reaction's own steps, once it has folded; while the kombo goes on it mostly stands its ground,
    // swaying over its feet (MK1: the body is not carried along by the sway), and coming up to meet the
    // next blow it does not step away from it
    const double share = held_ && time_ >= settled_ ? kHeldStep : 1.0;
    held_ = false;   // (asked for again every frame)
    if (t > deep_) {
        const double step = share * kTravelShare * f.lib().clipTravel(reaction_, std::max(time_, deep_), t);
        f.moveForward(rising_ ? std::max(0.0, step) : step);
    }
    time_ = t;
    f.pose(t);
    showUpper(f);
    // thrown back as it folds: fastest at first, skidding to a stop a little after (weights n, n-1, ... 1)
    const int j = frame_ - hold_, n = jolt_ + kSkid;
    if (j >= 1 && j <= n) f.moveForward(-shoveLeft_ * (n + 1 - j) / (n * (n + 1) / 2.0));
    if (frame_ >= frames_) f.setState(freeState(f, {reaction_, time_}));
}

// ---------------------------------------------------------------- JuggleState

const BodyFlight& JuggleState::flight(const Fighter& f) const { return f.data().juggle.flight(faceDown_); }

double JuggleState::pelvis(const Fighter& f, double t) const { return pelvisHeight(f, clip_, t, h_); }

double JuggleState::landingHeight(const Fighter& f) const {
    const BodyFlight& way = flight(f);
    return pelvisHeight(f, way.clip, way.land, 40.0);
}

int JuggleState::framesLeft(const Fighter& f) const {
    const double floor = landingHeight(f);
    double h = h_, vy = vy_;
    for (int n = 1; n < 600; ++n) {
        vy -= apexGravity(gravity_, vy) * kFrameTime;
        h += vy * kFrameTime;
        if (vy < 0.0 && h <= floor) return n;
    }
    return 600;
}

// the pose's hips at the body's height, but nothing of it below the floor
void JuggleState::place(Fighter& f) const {
    double y = h_ - pelvis(f, t_);
    if (f.lib().hasClip(clip_)) {
        const ClipInfo& c = f.lib().clip(clip_);
        double lowest = 1e9;
        for (const char* part : {"pelvis", "head", "hand_l", "hand_r", "foot_l", "foot_r"}) {
            double z = c.heightAt(part, t_);
            if (z >= 0.0) lowest = std::min(lowest, z);
        }
        if (lowest < 1e9) y = std::max(y, kBodyRoom - lowest);
    }
    f.setY(y);
}

void JuggleState::showFlight(Fighter& f, int blend) {
    const BodyFlight& way = flight(f);
    clip_ = way.clip;
    // as much of it as there is time to fly: a low flight (a swept body), or what is left of one, comes in later
    t_ = std::max(way.from, way.land - framesLeft(f) * kFrameTime);
    f.play(clip_, t_, blend);
}

void JuggleState::enter(Fighter& f) {
    gravity_ = f.data().juggle.gravity;
    if (startHeight_ < 0.0) {   // off the ground: knocked up from where its hips are now
        contact_ = contactPose(f, hitstop_, faceDown_);
        lifting_ = true;
        h_ = pelvisHeight(f, f.anim().clip, f.anim().time, kStandingHips) + f.y();
    } else {                    // out of the air
        h_ = startHeight_;
        // it goes no higher than the same blow sends a standing body (or a small pop, if it is up there already)
        const double top = kStandingHips + riseHeight(vy_, gravity_);
        vy_ = std::min(vy_, speedToRise(std::max(kLeastPop, top - h_), gravity_));
        vx_ = speedAway(f);
    }
    if (contact_ == 0) {
        showFlight(f, kLiftBlend);
        place(f);
    }
    peak_ = h_ + riseHeight(vy_, gravity_);   // as the frames step it
}

void JuggleState::update(Fighter& f) {
    if (contact_ > 0) {   // upright on the blow; then it lifts
        if (--contact_ > 0) return;
        showFlight(f, kLiftBlend);
        place(f);
    }
    if (lifting_) vx_ = speedAway(f);   // (now that the attacker's follow-through is known)
    lifting_ = false;
    t_ += std::max(0.0, flight(f).land - t_) / framesLeft(f);
    f.pose(t_);
    vy_ -= apexGravity(gravity_, vy_) * kFrameTime;
    h_ += vy_ * kFrameTime;
    f.moveForward(-vx_ * kFrameTime);
    if (vy_ < 0.0 && h_ <= landingHeight(f)) {
        f.setY(0.0);
        const BodyFlight& way = flight(f);
        f.setState(std::make_unique<KnockdownState>(way.landing, way.landFrames, way.rise, way.riseFrames,
                                                    f.data().knockdown.lieFrames, vx_));
        return;
    }
    place(f);
}

// closed, or as many attacks landed on it as may: then only the last of them still has blows to come
bool JuggleState::untouchable(const Fighter& f) const {
    if (!open_) return true;
    const Fighter* o = f.opponent();
    return follows_ >= f.lib().rules().juggleHits && !(o && o->anim().serial == swing_);
}

int JuggleState::framesToFall(const Fighter&, double height) const {
    double h = h_, vy = vy_;
    for (int n = 0; n < 600; ++n) {
        if (vy <= 0.0 && h <= height) return n + contact_;
        vy -= apexGravity(gravity_, vy) * kFrameTime;
        h += vy * kFrameTime;
    }
    return 600;
}

// MK1: wherever it was in its fall, the body snaps back into the arch, hips up and limbs hanging, and
// falls into the U again. It is carried till the next attack is due; the last one that may land knocks it away.
bool JuggleState::takeHit(Fighter& f, const HitInfo& hit) {
    const FightRules& r = f.lib().rules();
    contact_ = 0;
    if (hit.swing != swing_) {
        swing_ = hit.swing;
        ++follows_;
    }
    const bool more = hit.nextIn > 0;   // the same attack hits it again
    open_ = hit.reaction != "knockdown" && (more || follows_ < r.juggleHits);
    away_ = !open_;
    faceDown_ = hit.faceDown;
    gravity_ = f.data().juggle.gravity;
    if (open_ && more) {   // it floats just long enough, and no higher blow by blow
        const double rise = std::clamp(kFloatTo + kFloatRise - h_, kFloatLeast, kFloatRise);
        double lo = 300.0, hi = gravity_;
        for (int i = 0; i < 20; ++i) {
            gravity_ = 0.5 * (lo + hi);
            vy_ = speedToRise(rise, gravity_);
            (framesToFall(f, kFloatTo) < hit.nextIn ? hi : lo) = gravity_;
        }
    } else if (open_) {
        const int carry = r.juggleBeat + (hit.launch > 0.0 ? kRelaunch : 0);
        vy_ = std::min(speedToStayUp(carry, gravity_), speedToRise(std::max(kLeastPop, peak_ - h_), gravity_));
    } else {
        vy_ = kKnockAwaySpeed;
    }
    showFlight(f, kSnapBlend);
    vx_ = speedAway(f);
    place(f);
    return true;
}

// The place it comes down is what counts, not its speed: the attacker's follow-through may still carry it a
// good step after the body (or back from it), and the body slides on a little once it is down.
double JuggleState::speedAway(const Fighter& f) const {
    const Juggle& j = f.data().juggle;
    const Fighter* o = f.opponent();
    if (!o) return j.knockAway;
    const FightRules& r = f.lib().rules();
    const double apart = (o->x() - f.x()) * f.facing();
    // (juggled, it stays by the attacker: MK1's next blow needs no step in)
    const bool juggled = follows_ > 0 && open_;
    const double land = away_ ? r.knockApart : r.landApart - (juggled ? kJuggleNearer : 0.0);
    const double far = std::max(juggled ? 0.0 : r.leastFlight, land + o->travelAhead() - apart);
    const double time = kFrameTime * (framesLeft(f) + 1.0 / (1.0 - KnockdownState::kSlideKeep));
    return std::min(j.knockAway, far / time);
}

// ---------------------------------------------------------------- KnockdownState

void KnockdownState::enter(Fighter& f) {
    clipTime_ = fall_.from;
    // (a body down from a flight in another clip: its legs take a moment to come down after its shoulders)
    f.play(fall_.clip, clipTime_, slide_ > 0.0 && f.anim().clip != fall_.clip ? kSlapBlend : 3);
}

void KnockdownState::update(Fighter& f) {
    ++frame_;
    // the fall carries the body away as the clip does; the get-up stays where the body lies (some
    // get-ups crawl forward, which would carry it through the other fighter)
    auto playOn = [&](const AnimRef& a, int frame, int frames, bool travel) {
        double t = a.from + (a.to - a.from) * std::min(1.0, static_cast<double>(frame) / std::max(1, frames));
        if (travel) f.moveForward(f.lib().clipTravel(a, clipTime_, t));
        clipTime_ = t;
        f.pose(t);
    };
    if (slide_ > 1.0) {
        f.moveForward(-slide_ * kFrameTime);
        slide_ *= kSlideKeep;
    }
    if (frame_ <= fallFrames_) {
        playOn(fall_, frame_, fallFrames_, true);
        return;
    }
    if (f.outCold()) f.setFinished();
    int lieEnd = fallFrames_ + lieFrames_;
    // a wake-up attack (MK's getup reversal): 3 / 4 kicks up mid, down + 3 / 4 sweeps low
    if (frame_ > fallFrames_ && !f.finished() && f.health() > 0) {
        const CharacterData& d = f.data();
        auto press = f.takePressIf([](const Fighter::Press& p) { return p.input.back() == '3' || p.input.back() == '4'; });
        if (press) {
            const AttackData* w = d.attack(press->input[0] == 'D' ? d.wakeupLow : d.wakeupMid);
            if (w) {
                f.setState(std::make_unique<AttackState>(*w, std::vector<const KomboString*>{}, 0, -1.0, 2));
                return;
            }
        }
    }
    if (frame_ <= lieEnd || f.finished()) return;   // lying still (for good when the fight is over)
    int r = frame_ - lieEnd;
    if (r == 1) {
        clipTime_ = rise_.from;
        f.play(rise_.clip, clipTime_, 4);
    }
    playOn(rise_, r, riseFrames_, false);
    if (r >= riseFrames_) f.setState(std::make_unique<NeutralState>());
}

// ---------------------------------------------------------------- PairedStartState

void PairedStartState::enter(Fighter& f) {
    time_ = p_.reach.clip.empty() ? p_.start : p_.reach.from;
    f.play(p_.reach.clip.empty() ? p_.attacker.clip : p_.reach.clip, time_, 3);
}

void PairedStartState::update(Fighter& f) {
    ++frame_;
    const AnimRef& own = p_.reach.clip.empty() ? p_.attacker : p_.reach;
    double t = (p_.reach.clip.empty() ? p_.start : p_.reach.from) + frame_ * kFrameTime;
    f.moveForward(f.lib().clipTravel(own, time_, t));
    time_ = t;
    f.pose(t);
    if (frame_ == p_.startup) f.requestPaired(kind_);   // Fight looks for the other fighter
    else if (frame_ > p_.startup + 1) f.pairedWhiff(p_);
}

// ---------------------------------------------------------------- PairedState

void PairedState::enter(Fighter& f) {
    f.play(attacker_ ? p_.attacker.clip : p_.victim.clip, time_, std::max(2, settle_));
    if (settle_ <= 0) f.setX(f.x() + off_);
}

void PairedState::update(Fighter& f) {
    ++frame_;
    const AnimRef& a = attacker_ ? p_.attacker : p_.victim;
    double t = time_ + kFrameTime;
    f.moveForward(f.lib().clipTravel(a, time_, t) * (attacker_ ? 1.0 : p_.flung(time_)));
    if (frame_ <= settle_) f.setX(f.x() + off_ / settle_);
    if (drift_ != 0.0 && !p_.hits.empty() && p_.hits.back().first > driftFrom_) {
        auto gone = [this](double at) {
            const double u = std::clamp((at - driftFrom_) / (p_.hits.back().first - driftFrom_), 0.0, 1.0);
            return u * u * (3.0 - 2.0 * u);
        };
        f.setX(f.x() + drift_ * (gone(t) - gone(time_)));
    }
    if (attacker_)
        for (std::size_t i = 0; i < p_.hits.size(); ++i) {
            const auto& [at, damage] = p_.hits[i];
            if (time_ < at && t >= at)
                f.outgoingBlows().push_back({damage, i + 1 < p_.hits.size() && p_.hits[i + 1].first - at < kFlurry,
                                             i + 1 == p_.hits.size(), i < p_.cuts.size() && p_.cuts[i]});
        }
    if (!attacker_)
        for (const auto& [at, frames] : p_.whips)
            if (time_ < at && t >= at) f.play(a.clip, t, frames);
    time_ = t;
    f.pose(t);
    if (time_ < a.to) return;
    if (attacker_) {
        f.setState(std::make_unique<NeutralState>());
    } else {   // the recording leaves the victim on the floor: it gets up
        const Knockdown& k = f.data().knockdown;
        AnimRef lie{a.clip, a.to, a.to, 1.0, {}};
        f.setState(std::make_unique<KnockdownState>(lie, 1, k.rise, k.riseFrames, k.lieFrames));
    }
}

// ---------------------------------------------------------------- ThrowBreakState

void ThrowBreakState::enter(Fighter& f) {
    time_ = anim_.from;
    f.play(anim_.clip, time_, 3);
    // the clip's own steps back count; what is missing is shoved
    push_ = std::max(0.0, push_ + f.lib().clipTravel(anim_, anim_.from, anim_.to));
}

void ThrowBreakState::update(Fighter& f) {
    ++frame_;
    const double t = anim_.from + (anim_.to - anim_.from) * std::min(1.0, static_cast<double>(frame_) / std::max(1, frames_));
    f.moveForward(f.lib().clipTravel(anim_, time_, t));
    time_ = t;
    f.pose(t);
    slideBack(f, frame_, push_);
    if (frame_ >= frames_) f.setState(freeState(f));
}

// ---------------------------------------------------------------- WhiffState

void WhiffState::enter(Fighter& f) { f.play(anim_.clip, anim_.from, 3); }

void WhiffState::update(Fighter& f) {
    ++frame_;
    double u = std::min(1.0, static_cast<double>(frame_) / std::max(1, frames_));
    f.pose(anim_.from + (anim_.to - anim_.from) * u);
    if (frame_ >= frames_) f.setState(std::make_unique<NeutralState>());
}

}  // namespace sd::fight
