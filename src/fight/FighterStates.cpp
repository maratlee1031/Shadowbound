#include "fight/FighterStates.h"

#include <algorithm>
#include <cmath>
#include <memory>

namespace sd::fight {

namespace {

// slides `push` cm back over the first 8 frames, fastest at first
void slideBack(Fighter& f, int frame, double push) {
    constexpr int kSlide = 8;   // frames; the weights 8, 7, ... 1 add up to 36
    if (frame >= 1 && frame <= kSlide) f.moveForward(-push * (kSlide + 1 - frame) / 36.0);
}

std::unique_ptr<FighterState> freeState(const Fighter& f) {
    if (f.holding(kBlock)) return std::make_unique<BlockState>();
    return std::make_unique<NeutralState>();
}

double wrap(double t, const AnimRef& a) {
    double len = a.to - a.from;
    if (len <= 0.0) return a.from;
    return a.from + std::fmod(std::max(0.0, t - a.from), len);
}

// the fatal blow: 擋 and the stance button (RT + LT) pressed together
bool fatalInput(const Fighter& f) {
    return (f.pressed(kStance) && f.holding(kBlock)) || (f.pressed(kBlock) && f.holding(kStance));
}

const AnimRef& jumpClip(const Fighter& f, int dir) {
    const Movement& m = f.data().move;
    return dir > 0 ? m.jumpForward : dir < 0 ? m.jumpBack : m.jumpUp;
}

double pelvisHeight(const Fighter& f, const std::string& clip, double t, double fallback) {
    if (!f.lib().hasClip(clip)) return fallback;
    double h = f.lib().clip(clip).heightAt("pelvis", t);
    return h < 0.0 ? fallback : h;
}

// clip time of a jump's pose for a body at `fl`: the clip's own climb (or fall) at the moment its
// hips are as far up their arc as the body's are up its own, so the recorded jump plays as the
// body actually flies (however high the jump is tuned)
double jumpPoseTime(const Fighter& f, int dir, const Flight& fl) {
    const Movement& m = f.data().move;
    const std::string& clip = jumpClip(f, dir).clip;
    double peak = m.takeoff, top = -1.0;
    for (double t = m.takeoff; t <= m.landAt; t += kFrameTime) {
        double p = pelvisHeight(f, clip, t, 0.0);
        if (p > top) { top = p; peak = t; }
    }
    double h0 = pelvisHeight(f, clip, m.takeoff, 90.0);
    double rise = riseHeight(m.jumpSpeed, std::max(1.0, m.jumpGravity));
    double s = std::clamp((fl.h - h0) / std::max(1.0, rise), 0.0, 1.0);
    double want = h0 + s * (top - h0);
    if (fl.vy > 0.0) {
        for (double t = m.takeoff; t < peak; t += kFrameTime)
            if (pelvisHeight(f, clip, t, 0.0) >= want) return t;
        return peak;
    }
    for (double t = peak; t < m.landAt; t += kFrameTime)
        if (pelvisHeight(f, clip, t, 0.0) <= want) return t;
    return m.landAt;
}

// the hips' height at which a falling body is back on its feet
double landingHeight(const Fighter& f, int dir) {
    return pelvisHeight(f, jumpClip(f, dir).clip, f.data().move.landAt, 90.0);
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
const AttackData* airAttackPress(Fighter& f, bool normals, bool chain = false) {
    const CharacterData& d = f.data();
    // in an air kombo the buttons give the kombo's own moves, where the character has them
    const auto& table = chain && !d.airChain.empty() ? d.airChain : d.airButtons;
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

void NeutralState::enter(Fighter& f) { show(f, Mode::Idle, f.data().idle, 8); }

void NeutralState::show(Fighter& f, Mode mode, const AnimRef& anim, int blend) {
    if (mode == mode_) return;
    mode_ = mode;
    time_ = anim.from;
    f.play(anim.clip, time_, blend);
}

void NeutralState::update(Fighter& f) {
    const CharacterData& d = f.data();
    // EXECUTION: nothing but the fatality's button, and only once the wait is over (presses before it are dropped)
    if (f.opponent() && f.opponent()->awaitingExecution() && d.fatality.valid()) {
        if (f.opponent()->executionOpen() && f.takePressIf([](const Fighter::Press& p) { return p.fatality; })) {
            f.setState(std::make_unique<PairedStartState>(d.fatality, PairedKind::Fatality));
            return;
        }
        f.dropPresses();
        show(f, Mode::Idle, d.idle);
        time_ = wrap(time_ + kFrameTime * d.idle.rate, d.idle);
        f.pose(time_);
        return;
    }
    if (fatalInput(f) && f.fatalBlowReady()) {
        f.setState(std::make_unique<PairedStartState>(d.fatalBlow, PairedKind::FatalBlow));
        return;
    }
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
        f.setState(std::make_unique<DashState>(f.dashTap() > 0));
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
    show(f, Mode::Idle, d.idle);
    time_ = wrap(time_ + kFrameTime * d.idle.rate, d.idle);
    f.pose(time_);
}

// ---------------------------------------------------------------- FinishHimState

void FinishHimState::enter(Fighter& f) {
    const CharacterData& d = f.data();
    const AnimRef& a = d.dazeStart.anim.clip.empty() ? d.idle : d.dazeStart.anim;
    time_ = a.from;
    f.play(a.clip, time_, 6);
}

void FinishHimState::update(Fighter& f) {
    const CharacterData& d = f.data();
    ++frame_;
    if (frame_ >= kWaitFrames) {   // nobody finished it: it collapses
        f.setFinished();
        f.setState(std::make_unique<KnockdownState>(d.koFall.anim, d.koFall.frames, d.knockdown.rise,
                                                    d.knockdown.riseFrames, d.knockdown.lieFrames));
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
    f.play(a.clip, a.from, 3);
}

void BlockState::update(Fighter& f) {
    if (!f.holding(kBlock)) {
        f.setState(std::make_unique<NeutralState>());
        return;
    }
    if (fatalInput(f) && f.fatalBlowReady()) {
        f.setState(std::make_unique<PairedStartState>(f.data().fatalBlow, PairedKind::FatalBlow));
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

AttackState::AttackState(const AttackData& attack, std::vector<const KomboString*> strings, std::size_t step,
                         double start, int blend, double chase)
    : attack_(&attack), strings_(std::move(strings)), step_(step), start_(start), blend_(blend), chase_(chase) {}

void AttackState::start(Fighter& f, const AttackData& attack, int blend) {
    std::vector<const KomboString*> strings;
    if (!attack.special)
        for (const KomboString& s : f.data().strings)
            if (!s.steps.empty() && s.steps[0].attack == attack.id) strings.push_back(&s);
    f.setState(std::make_unique<AttackState>(attack, std::move(strings), 0, -1.0, blend));
}

void AttackState::enter(Fighter& f) {
    clipTime_ = attack_->clipTimeAt(0, start_);
    f.play(attack_->anim.clip, clipTime_, blend_);
    // the other fighter reels in a kombo (knocked back, or up in the air): step in after it during
    // the wind-up, so a new string picks the kombo up where the last one left it
    const Fighter* o = f.opponent();
    if (o && o->inCombo()) {
        double gap = (o->x() - f.x()) * f.facing();
        double want = attack_->hit.reach + o->data().hurt - 15.0;
        if (gap > want) chase_ = std::max(chase_, std::min(gap - want, kMaxChase));
    }
}

const AttackData* AttackState::liveAttack() const { return liveHit() ? attack_ : nullptr; }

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

int AttackState::attackPhase() const {
    int s = attack_->startupFrom(start_);
    return frame_ < s ? 1 : frame_ < s + attack_->active ? 2 : 3;
}

void AttackState::update(Fighter& f) {
    ++frame_;
    if (frame_ == attack_->vanishTo && f.opponent()) {   // back from a teleport
        const Fighter& o = *f.opponent();
        if (attack_->reappear == "above") {
            f.setX(o.x() - f.facing() * 25.0);
        } else {   // on its other side, turned round to it
            f.setX(o.x() + f.facing() * (o.data().width + f.data().width + 25.0));
            f.setFacing(-f.facing());
        }
    }
    double t = attack_->clipTimeAt(frame_, start_);
    // which multi-hit blow is live (for connected())
    hitIndex_ = -1;
    for (std::size_t i = 0; i < attack_->more.size() && i < 32; ++i)
        if (t >= attack_->more[i].time && t < attack_->more[i].time + 4 * kFrameTime) hitIndex_ = static_cast<int>(i);
    double step = f.lib().clipTravel(attack_->anim, clipTime_, t) * attack_->travelScale;
    if (attack_->forwardOnly) step = std::max(0.0, step);
    bool allLanded = connected_ && moreDone_ == (attack_->more.empty() ? 0u : (1u << std::min<std::size_t>(attack_->more.size(), 31)) - 1u);
    if (attack_->stopOnHit && allLanded) step = 0.0;
    // a multi-hit move that has landed stays on the reeling body, so the rest of it lands too
    if (!attack_->more.empty() && landed_ && !allLanded && f.opponent() && f.opponent()->inCombo()) {
        double gap = (f.opponent()->x() - f.x()) * f.facing() - step;
        if (gap > 95.0) step += std::min(gap - 95.0, 6.0);
    }
    f.moveForward(step);
    int windup = std::max(1, attack_->startupFrom(start_));
    // stepping in after a body that is still walking back from the last blow, through the wind-up
    const Fighter* o = f.opponent();
    if (frame_ <= windup && o && o->inCombo() && chased_ < kMaxChase) {
        double gap = (o->x() - f.x()) * f.facing();
        double want = attack_->hit.reach + o->data().hurt - 15.0;
        double in = std::min({gap - want, kChaseStep, kMaxChase - chased_});
        if (in > 0.0) {
            f.moveForward(in);
            chased_ += in;
        }
    } else if (chase_ > 0.0 && frame_ <= windup) {
        f.moveForward(chase_ / windup);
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
    clipTime_ = t;
    f.pose(t - debt_);
    int recoveryStart = attack_->startupFrom(start_) + attack_->active;

    // enhancing a special: 擋 during its wind-up, for a bar of meter
    if (attack_->special && !attack_->enhanced.empty() && frame_ <= kEnhanceWindow && f.pressed(kBlock)) {
        const AttackData* e = f.data().attack(attack_->enhanced);
        if (e && f.spendMeter(Fighter::kBar)) {
            if (e->anim.clip != attack_->anim.clip) f.play(e->anim.clip, t, 2);
            attack_ = e;
        }
    }
    // a normal that connected (hit or blocked) cancels into a special
    if (!attack_->special && connected_ && frame_ >= recoveryStart - attack_->active) {
        auto press = f.takePressIf([](const Fighter::Press& p) { return p.special != nullptr; });
        if (press) {
            f.addMeter(3);
            f.setState(std::make_unique<AttackState>(*press->special, std::vector<const KomboString*>{}, 0, -1.0, 3, followed()));
            return;
        }
    }
    // a kombo string's next input, pressed any time during this attack, waits for the cancel point
    if (!queued_ && !strings_.empty()) {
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
    // the string goes on at the step's cancel point (where the two poses line up best), or at the
    // latest kMaxStringWait frames after the blow: the blend covers the rest
    if (queued_ && frame_ >= recoveryStart - attack_->active + kMinStringWait
        && (t >= queued_->steps[step_].cancel || frame_ >= recoveryStart + kMaxStringWait)) {
        const StringStep& next = queued_->steps[step_ + 1];
        if (const AttackData* a = f.data().attack(next.attack)) {
            std::vector<const KomboString*> still;
            for (const KomboString* s : strings_)
                if (s->steps.size() > step_ + 1 && s->steps[step_ + 1].input == next.input && s->steps[step_ + 1].attack == next.attack)
                    still.push_back(s);
            f.setState(std::make_unique<AttackState>(*a, std::move(still), step_ + 1, next.start, 4, followed()));
            return;
        }
    }
    int cancelAt = attack_->hitCancel >= 0 ? attack_->hitCancel : airHit_ ? kJuggleCancel
                 : attack_->hit.launch > 0.0 ? kLaunchJumpCancel : -1;
    if (landed_ && attack_->followJump && frame_ >= recoveryStart) {
        // the launcher carries on into a leap after the body
        Flight fl;
        fl.h = pelvisHeight(f, attack_->anim.clip, t, 90.0) + f.y();
        // the launcher's own leap already carries the body up: a little more, to meet the other one
        fl.vy = 260.0;
        fl.vx = 120.0;
        f.setState(std::make_unique<JumpState>(0, fl, 0));
        return;
    }
    // up pressed any time after the launcher landed (in its hit stop too) is kept for its jump cancel
    if (landed_ && cancelAt >= 0 && jumpWanted_ == -2) jumpWanted_ = f.recentUp(frame_ - (recoveryStart - attack_->active) + 12);
    if (landed_ && cancelAt >= 0 && frame_ >= recoveryStart + cancelAt) {
        // a launcher that landed: jump after the body (an air kombo) ...
        int way = jumpWanted_;
        if (way > -2 && !jumpClip(f, way).clip.empty()) {
            const Fighter* o = f.opponent();
            if (way >= 0 && o && o->airborne()) {
                // MK1's jump cancel after a launch: up to where the body is, and across to it
                Flight fl;
                fl.h = pelvisHeight(f, attack_->anim.clip, t, 90.0) + f.y();
                double g = std::max(1.0, f.data().move.jumpGravity);
                fl.vy = speedToRise(std::max(0.0, std::max(o->bodyHeight(), o->apex()) + 10.0 - fl.h), g);
                int up = 0;
                for (double v = fl.vy; v > 0.0 && up < 120; ++up) v -= apexGravity(g, v) * kFrameTime;
                double gap = (o->x() - f.x()) * f.facing() - 70.0;
                fl.vx = std::clamp(gap / (std::max(1, up) * kFrameTime), 0.0, 450.0);
                f.setState(std::make_unique<JumpState>(1, fl, 0));
                return;
            }
            f.setState(std::make_unique<JumpState>(way));
            return;
        }
        // ... or go on with any attack
        if (auto press = f.takePress()) {
            if (const AttackData* a = attackFor(f, *press)) {
                AttackState::start(f, *a, 3);
                return;
            }
        }
    }
    if (frame_ >= recoveryStart + attack_->recovery) f.setState(freeState(f));
}

// ---------------------------------------------------------------- JumpState

void JumpState::enter(Fighter& f) {
    const AnimRef& a = jumpClip(f, dir_);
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
    const AnimRef& a = jumpClip(f, dir_);
    if (!air_) {
        // crouching down for the jump, quicker than the clip
        time_ = std::min(m.takeoff, time_ + 2.0 * kFrameTime);
        f.pose(time_);
        if (time_ < m.takeoff) return;
        air_ = true;
        fl_.h = pelvisHeight(f, a.clip, m.takeoff, 90.0);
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
        f.setState(std::make_unique<LandingState>(AnimRef{a.clip, m.landAt, a.to, 1.0, {}}, m.landFrames));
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
    if (bounce_) {
        bounce_ = false;
        if (attack_.dive > 0.0) {   // a dive bounces back off what it hit
            fl_.vy = 450.0;
            fl_.vx = -150.0;
        } else {                    // an air kombo: hang there with the other body, side by side
            fl_.vy = std::max(fl_.vy, 160.0);
            fl_.vx = 0.0;
            hang_ = kHangFrames;
        }
    }
    bool diving = attack_.dive > 0.0 && !connected_;
    double g = diving ? 0.0 : (hang_ > 0 ? 0.45 : 1.0) * apexGravity(m.jumpGravity, fl_.vy);
    if (hang_ > 0) --hang_;
    fly(f, fl_, g);
    time_ = std::min(attack_.anim.to, time_ + kFrameTime);
    if (diving) time_ = std::min(time_, attack_.hit.time);   // a dive holds its blow out all the way down
    f.pose(time_);
    if (fl_.vy < 0.0 && fl_.h <= landingHeight(f, dir_)) {
        // landing: a whiffed jump attack lands a little slower
        const AnimRef& j = jumpClip(f, dir_);
        f.setY(0.0);
        f.setState(std::make_unique<LandingState>(AnimRef{j.clip, m.landAt, j.to, 1.0, {}},
                                                  m.landFrames + (connected_ ? 0 : 4)));
        return;
    }
    f.setY(fl_.h - pelvisHeight(f, attack_.anim.clip, time_, fl_.h));
    int blowEnd = attack_.startup + attack_.active;
    // once the blow has landed: an air kombo goes on at once (when it hit a body in the air), an
    // air special cancels it
    if (connected_ && !bounce_ && attacks_ < kMaxAirChain && frame_ >= blowEnd + kAirChainDelay) {
        if (const AttackData* at = airAttackPress(f, airHit_, airHit_)) {
            auto next = std::make_unique<AirAttackState>(*at, dir_, fl_, attacks_ + 1);
            next->hang_ = hang_;
            f.setState(std::move(next));
            return;
        }
    }
    if (frame_ < blowEnd) return;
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

// ---------------------------------------------------------------- HitstunState

namespace {

// the deepest moment of a hit reaction: where the blow has thrown the head furthest down from where
// it started, looked for in the first 60% of the stretch (the rest is the way back up). A clip that
// hardly moves the head: a third of the way in.
double deepestPose(const Fighter& f, const AnimRef& r) {
    double len = r.to - r.from;
    double fallback = r.from + 0.3 * len;
    if (len <= 0.0 || !f.lib().hasClip(r.clip)) return fallback;
    const ClipInfo& c = f.lib().clip(r.clip);
    double h0 = c.heightAt("head", r.from);
    if (h0 < 0.0) return fallback;
    double best = r.from, low = 0.0;
    for (double t = r.from + kFrameTime; t <= r.from + 0.6 * len + 1e-9; t += kFrameTime) {
        double d = c.heightAt("head", t) - h0;
        if (d < low) {
            low = d;
            best = t;
        }
    }
    if (low > -4.0) return fallback;
    return std::max(best, r.from + 3 * kFrameTime);
}

}  // namespace

void HitstunState::enter(Fighter& f) {
    const AnimRef& r = reaction_;
    deep_ = deepestPose(f, r);
    snap_ = r.from + kSnapAt * (deep_ - r.from);
    end_ = deep_ + kSettle * (r.to - deep_);
    // the hold counts the hit stop the fight freezes on the snap pose; a Kounter or a heavy blow
    // (a long hit stop) holds a frame more
    int want = kHold + (counter_ || hitstop_ >= 5 ? 1 : 0);
    hold_ = std::clamp(want - hitstop_, 1, want);
    // a short hitstun: the hold and the jolt squeeze into it, a couple of frames left to settle
    int room = std::max(2, frames_ - 2);
    jolt_ = std::min(kJolt, std::max(1, room - 1));
    hold_ = std::min(hold_, std::max(1, room - jolt_));
    // the snap: into the pose at once (a one-frame blend, the blur MK shows) and shoved back with it,
    // the reaction's own steps up to that pose included
    time_ = snap_;
    f.play(r.clip, time_, 1);
    f.moveForward(f.lib().clipTravel(r, r.from, snap_));
    double shove = std::min(push_ * kSnapShove, kMaxSnapShove);
    f.moveForward(-shove);
    shoveLeft_ = push_ - shove;
}

double HitstunState::clipAt(int frame) const {
    double held = snap_ + kHoldCreep * (deep_ - snap_);
    if (frame <= hold_) return snap_ + (held - snap_) * frame / hold_;   // held, barely moving
    if (frame <= hold_ + jolt_) {   // the jolt: fast out, slowing into the deepest pose
        double s = static_cast<double>(frame - hold_) / jolt_;
        return held + (deep_ - held) * (1.0 - (1.0 - s) * (1.0 - s));
    }
    // settling: drifting on from the deepest pose, slower and slower
    int left = std::max(1, frames_ - hold_ - jolt_);
    double s = std::min(1.0, static_cast<double>(frame - hold_ - jolt_) / left);
    return deep_ + (end_ - deep_) * (1.0 - (1.0 - s) * (1.0 - s));
}

void HitstunState::update(Fighter& f) {
    ++frame_;
    double t = clipAt(frame_);
    f.moveForward(f.lib().clipTravel(reaction_, time_, t));   // the reaction's own steps
    time_ = t;
    f.pose(t);
    // the rest of the shove goes with the jolt, most of it at its start (weights jolt, jolt-1, ... 1)
    int j = frame_ - hold_;
    if (j >= 1 && j <= jolt_) f.moveForward(-shoveLeft_ * (jolt_ + 1 - j) / (jolt_ * (jolt_ + 1) / 2.0));
    if (frame_ >= frames_) f.setState(freeState(f));
}

// ---------------------------------------------------------------- JuggleState

const TimedAnim& JuggleState::reaction(const Fighter& f, const std::string& id) const {
    const Juggle& j = f.data().juggle;
    auto it = j.airReactions.find(id);
    if (it != j.airReactions.end()) return it->second;
    return j.airReactions.empty() ? j.launch : j.airReactions.begin()->second;
}

double JuggleState::pelvis(const Fighter& f, double t) const {
    return pelvisHeight(f, anim_->anim.clip, t, h_);
}

// the pose's hips at the body's height, but nothing of it below the floor
void JuggleState::place(Fighter& f) const {
    double y = h_ - pelvis(f, t_);
    if (f.lib().hasClip(anim_->anim.clip)) {
        const ClipInfo& c = f.lib().clip(anim_->anim.clip);
        double lowest = 1e9;
        for (const char* part : {"pelvis", "head", "hand_l", "hand_r", "foot_l", "foot_r"}) {
            double z = c.heightAt(part, t_);
            if (z >= 0.0) lowest = std::min(lowest, z);
        }
        if (lowest < 1e9) y = std::max(y, -lowest);
    }
    f.setY(y);
}

void JuggleState::show(Fighter& f, const TimedAnim& anim, Phase phase, int blend) {
    anim_ = &anim;
    phase_ = phase;
    t_ = anim.anim.from;
    animFrame_ = 0;
    f.play(anim.anim.clip, t_, blend);
}

void JuggleState::enter(Fighter& f) {
    const Juggle& j = f.data().juggle;
    gravity_ = j.gravity;
    vx_ = j.carry;
    if (startHeight_ == kFromFloor) {   // bouncing up off the floor
        show(f, reaction(f, "bound"), Phase::Reaction, 3);
        h_ = pelvis(f, t_);
        lastReaction_ = "bound";
    } else if (reaction_ == "wall") {   // bounced off a wall, back towards the attacker
        show(f, reaction(f, "wall"), Phase::Reaction, 4);
        h_ = startHeight_;
        vx_ = -0.55 * j.knockAway;
        lastReaction_ = "wall";
    } else if (startHeight_ < 0.0) {   // off the ground: knocked up from where its hips are now
        h_ = pelvisHeight(f, f.anim().clip, f.anim().time, 90.0) + f.y();
        show(f, j.launch, Phase::Launch, 4);
    } else {                    // out of the air
        show(f, reaction(f, reaction_), Phase::Reaction, 4);
        h_ = startHeight_;
    }
    place(f);
    peak_ = h_ + riseHeight(vy_, gravity_);   // as the frames step it
}

void JuggleState::update(Fighter& f) {
    const Juggle& j = f.data().juggle;
    ++frame_;
    ++animFrame_;
    if (splat_ > 0) {   // stuck to the wall
        const AnimRef& a = anim_->anim;
        t_ = std::min(a.to, t_ + (a.to - a.from) / std::max(1, anim_->frames));
        f.pose(t_);
        place(f);
        if (--splat_ == 0) {   // bounced off, back towards the attacker
            vx_ = -0.55 * j.knockAway;
            vy_ = 420.0;
            peak_ = std::max(peak_, h_ + riseHeight(vy_, gravity_));
            show(f, reaction(f, "wall"), Phase::Reaction, 4);
        }
        return;
    }
    vy_ -= (hang_ > 0 ? 0.45 : 1.0) * apexGravity(gravity_, vy_) * kFrameTime;
    if (hang_ > 0) --hang_;
    h_ += vy_ * kFrameTime;
    if (frame_ > j.upFrames) f.moveForward(-vx_ * kFrameTime);   // up first, then away

    const AnimRef& a = anim_->anim;
    if (phase_ == Phase::Float) {
        // the float pose follows the arc: rising towards the apex pose, falling on from it; it eases
        // there (a blow that lifts the body again doesn't snap it back)
        const AnimRef& fa = j.floating.anim;
        double want = vy_ > 0.0 ? j.floatApex - (j.floatApex - fa.from) * std::clamp(vy_ / 700.0, 0.0, 1.0)
                                : j.floatApex + (fa.to - j.floatApex) * std::clamp(-vy_ / 900.0, 0.0, 1.0);
        double most = 1.6 * kFrameTime;
        t_ += std::clamp(want - t_, -most, most);
        f.pose(t_);
    } else {
        double next = std::min(a.to, t_ + (a.to - a.from) / std::max(1, anim_->frames));
        t_ = next;
        f.pose(t_);
    }
    // the launch or a big reaction played out: into the float pose (or, without one, the fall)
    if (j.hasFloat() && (phase_ == Phase::Launch || phase_ == Phase::Reaction) && t_ >= a.to) {
        show(f, j.floating, Phase::Float, 10);
        t_ = vy_ > 0.0 ? 0.5 * (j.floating.anim.from + j.floatApex) : j.floatApex;
        f.pose(t_);
    } else if (!j.hasFloat() && phase_ != Phase::Fall && t_ >= a.to && vy_ < -120.0) {
        show(f, j.fall, Phase::Fall, 8);
    }
    // a blow's flinch over it: in quickly, out slowly
    if (flinch_) {
        ++flinchFrame_;
        double k = flinchFrame_ <= 3 ? flinchFrame_ / 3.0 : std::exp(-(flinchFrame_ - 3) / 7.0);
        const AnimRef& r = flinch_->anim;
        double ft = r.from + (r.to - r.from) * std::min(1.0, static_cast<double>(flinchFrame_) / std::max(1, flinch_->frames));
        f.poseLayer(r.clip, ft, kFlinchWeight * k);
        if (flinchFrame_ >= kFlinchFrames) {
            flinch_ = nullptr;
            f.poseLayer("", 0.0, 0.0);
        }
    }
    if (slam_ && vy_ < 0.0 && h_ <= 25.0) {   // slammed into the floor: bounces back up
        slam_ = false;
        h_ = 25.0;
        vy_ = kBounceSpeed * 0.85;
        peak_ = std::max(peak_, h_ + riseHeight(vy_, gravity_));
        show(f, reaction(f, "bound"), Phase::Reaction, 3);
        lastReaction_ = "bound";
        place(f);
        return;
    }
    if (vy_ < 0.0 && h_ <= pelvisHeight(f, j.landing.anim.clip, j.landing.anim.from, 40.0)) {
        f.setY(0.0);
        f.setState(std::make_unique<KnockdownState>(j.landing.anim, j.landing.frames, j.rise, j.riseFrames,
                                                    f.data().knockdown.lieFrames));
        return;
    }
    place(f);
}

bool JuggleState::takeHit(Fighter& f, const HitInfo& hit) {
    const Juggle& j = f.data().juggle;
    ++hits_;
    // a small bump, never above where the launch would have taken it: the body only stays in reach
    double pop = (hit.launch > 0.0 ? 0.5 * hit.launch : j.pop) * std::pow(j.popDecay, hits_ - 1);
    double cap = speedToRise(peak_ - h_, gravity_);
    vy_ = std::max(vy_, std::min(pop, cap));
    // gravity scaling (MK): each hit knocks the body back up, to a height that drops hit by hit;
    // a launcher lifts it higher again (twice at most)
    double target = j.relift - j.reliftDrop * (hits_ - 1);
    if (hit.launch > 0.0 && relaunches_ < 2) {
        target = std::max(target, j.relift + 35.0 - 30.0 * relaunches_);
        peak_ = std::max(peak_, target + 5.0);
        ++relaunches_;
    }
    target = std::min(target, peak_);
    if (target > h_) vy_ = std::max(vy_, speedToRise(target - h_, gravity_));
    gravity_ *= 1.06;
    vx_ = j.carry * 0.6;
    // a heavy blow sends it flying back (into the wall, where the kombo can go on)
    if (hit.reaction == "knockdown" || hit.reaction == "heavy") vx_ = j.knockAway;
    if (hit.fromAir) {   // an air kombo (托球): a little lift, floating beside the attacker
        vy_ = std::max(vy_, 220.0);
        vx_ = 0.0;
        hang_ = AirAttackState::kHangFrames;
    }
    frame_ = std::max(frame_, j.upFrames);
    if (hit.groundBounce && !f.groundBounced()) {   // slammed down; it bounces on landing
        f.setGroundBounced();
        slam_ = true;
        vy_ = -900.0;
        vx_ = 0.0;
    }
    // each hit shows its own reaction: never the same one twice running
    std::string id = hit.air.empty() ? std::string("arch") : hit.air;
    if (id == lastReaction_) {
        auto it = j.airReactions.upper_bound(id);
        for (int n = 0; n < 8; ++n, ++it) {
            if (it == j.airReactions.end()) it = j.airReactions.begin();
            if (it->first != id && it->first != "wall" && it->first != "wallhit" && it->first != "bound") { id = it->first; break; }
        }
    }
    lastReaction_ = id;
    // a small blow in the air: the body keeps its soft float pose and flinches (MK); a big one
    // (a spin, a screw) plays its own reaction
    bool soft = id == "arch" || id == "flat" || id == "fold" || id == "air2";
    if (j.hasFloat() && soft && phase_ != Phase::Launch) {
        if (phase_ != Phase::Float) show(f, j.floating, Phase::Float, 6);
        flinch_ = &reaction(f, id);
        flinchFrame_ = 0;
    } else {
        flinch_ = nullptr;
        show(f, reaction(f, id), Phase::Reaction, 5);
    }
    place(f);
    return true;
}

void JuggleState::hitWall(Fighter& f) {
    const Juggle& j = f.data().juggle;
    if (f.wallBounced() || vx_ < 0.7 * j.knockAway) return;   // only a body flung into it bounces
    // MK: slammed flat against the wall, stuck there a moment, then bounced off back into a juggle
    f.setWallBounced();
    splat_ = kSplatFrames;
    vx_ = vy_ = 0.0;
    show(f, reaction(f, j.airReactions.count("wallhit") ? "wallhit" : "wall"), Phase::Reaction, 1);
    lastReaction_ = "wall";
    place(f);
}

// ---------------------------------------------------------------- KnockdownState

void KnockdownState::hitWall(Fighter& f) {
    if (frame_ > fallFrames_ / 2 || f.wallBounced()) return;   // still flying back from the blow
    f.setWallBounced();
    f.setState(std::make_unique<JuggleState>(380.0, f.bodyHeight() + 20.0, std::string("wall")));
}

void KnockdownState::enter(Fighter& f) {
    clipTime_ = fall_.from;
    f.play(fall_.clip, clipTime_, 3);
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
    if (frame_ <= fallFrames_) {
        playOn(fall_, frame_, fallFrames_, true);
        return;
    }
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
    time_ = p_.start;
    f.play(p_.attacker.clip, time_, 3);
}

void PairedStartState::update(Fighter& f) {
    ++frame_;
    double t = p_.start + frame_ * kFrameTime;
    f.moveForward(f.lib().clipTravel(p_.attacker, time_, t));
    time_ = t;
    f.pose(t);
    if (frame_ == p_.startup) f.requestPaired(kind_);   // Fight looks for the other fighter
    else if (frame_ > p_.startup + 1) f.pairedWhiff(p_);
}

// ---------------------------------------------------------------- PairedState

void PairedState::enter(Fighter& f) {
    f.play(attacker_ ? p_.attacker.clip : p_.victim.clip, time_, 2);
}

void PairedState::update(Fighter& f) {
    ++frame_;
    const AnimRef& a = attacker_ ? p_.attacker : p_.victim;
    double t = time_ + kFrameTime;
    f.moveForward(f.lib().clipTravel(a, time_, t));
    if (attacker_)
        for (const auto& [at, damage] : p_.hits)
            if (time_ < at && t >= at) f.outgoingDamage().push_back(damage);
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

// ---------------------------------------------------------------- WhiffState

void WhiffState::enter(Fighter& f) { f.play(anim_.clip, anim_.from, 3); }

void WhiffState::update(Fighter& f) {
    ++frame_;
    double u = std::min(1.0, static_cast<double>(frame_) / std::max(1, frames_));
    f.pose(anim_.from + (anim_.to - anim_.from) * u);
    if (frame_ >= frames_) f.setState(std::make_unique<NeutralState>());
}

}  // namespace sd::fight
