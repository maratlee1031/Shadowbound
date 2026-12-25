#include "fight/CpuController.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "fight/Fight.h"
#include "fight/Fighter.h"
#include "fight/FighterStates.h"

namespace sd::fight {

// ---------------------------------------------------------------- profiles

CpuProfile CpuProfile::easy() {
    CpuProfile p;
    p.name = "easy";
    p.reactFrames = 24;
    p.thinkFrames = 22;
    p.blockChance = 0.35;
    p.readLowChance = 0.1;
    p.perfectChance = 0.0;
    p.punishChance = 0.25;
    p.antiAirChance = 0.1;
    p.stringChance = 0.3;
    p.specialChance = 0.05;
    p.throwChance = 0.05;
    p.escapeChance = 0.1;
    p.wakeupChance = 0.05;
    p.fatalityChance = 0.2;
    p.aggression = 0.45;
    p.guessChance = 0.18;
    p.coverChance = 0.35;
    p.learns = 0.2;
    return p;
}

CpuProfile CpuProfile::normal() {
    CpuProfile p;
    p.name = "normal";
    p.reactFrames = 16;
    p.thinkFrames = 15;
    p.blockChance = 0.6;
    p.readLowChance = 0.4;
    p.perfectChance = 0.1;
    p.punishChance = 0.55;
    p.antiAirChance = 0.35;
    p.stringChance = 0.65;
    p.specialChance = 0.15;
    p.throwChance = 0.25;
    p.escapeChance = 0.35;
    p.wakeupChance = 0.2;
    p.fatalityChance = 0.6;
    p.aggression = 0.6;
    p.guessChance = 0.34;
    p.coverChance = 0.65;
    p.learns = 0.4;
    return p;
}

CpuProfile CpuProfile::hard() {
    CpuProfile p;
    p.name = "hard";
    p.reactFrames = 8;
    p.thinkFrames = 10;
    p.blockChance = 0.85;
    p.readLowChance = 0.8;
    p.perfectChance = 0.35;
    p.punishChance = 0.85;
    p.antiAirChance = 0.7;
    p.stringChance = 0.9;
    p.specialChance = 0.25;
    p.throwChance = 0.5;
    p.escapeChance = 0.65;
    p.wakeupChance = 0.4;
    p.fatalityChance = 1.0;
    p.aggression = 0.65;
    p.guessChance = 0.42;
    p.coverChance = 0.88;
    p.learns = 0.6;
    return p;
}

CpuProfile CpuProfile::forLevel(int level) {
    if (level <= 0) return easy();
    if (level == 1) return normal();
    return hard();
}

CpuProfile CpuProfile::master() {
    CpuProfile p = hard();
    p.name = "master";
    p.reactFrames = 6;
    p.thinkFrames = 7;
    p.blockChance = 0.93;
    p.readLowChance = 0.92;
    p.perfectChance = 0.5;
    p.punishChance = 0.95;
    p.antiAirChance = 0.85;
    p.stringChance = 0.95;
    p.throwChance = 0.6;
    p.escapeChance = 0.8;
    p.aggression = 0.75;
    p.coverChance = 0.95;
    p.learns = 0.85;
    return p;
}

CpuProfile CpuProfile::forSkill(double skill) {
    skill = std::clamp(skill, 0.0, 1.5);
    const CpuProfile steps[] = {easy(), normal(), hard(), master()};
    const int at = std::min(2, static_cast<int>(skill * 2.0));
    const double t = skill * 2.0 - at;
    const CpuProfile& a = steps[at];
    const CpuProfile& b = steps[at + 1];
    CpuProfile p = a;
    p.name = "skill";
    const auto between = [t](int x, int y) { return static_cast<int>(std::lround(x + (y - x) * t)); };
    p.reactFrames = between(a.reactFrames, b.reactFrames);
    p.thinkFrames = between(a.thinkFrames, b.thinkFrames);
    for (double CpuProfile::* m : {&CpuProfile::blockChance, &CpuProfile::readLowChance, &CpuProfile::perfectChance, &CpuProfile::punishChance,
                                   &CpuProfile::antiAirChance, &CpuProfile::stringChance, &CpuProfile::specialChance, &CpuProfile::throwChance,
                                   &CpuProfile::escapeChance, &CpuProfile::wakeupChance, &CpuProfile::fatalityChance, &CpuProfile::aggression, &CpuProfile::guessChance, &CpuProfile::coverChance,
                                   &CpuProfile::learns})
        p.*m = a.*m + (b.*m - a.*m) * t;
    return p;
}

// ---------------------------------------------------------------- the moves it knows

namespace {

std::uint8_t buttonBit(char digit) {
    switch (digit) {
        case '1': return kButton1;
        case '2': return kButton2;
        case '3': return kButton3;
        case '4': return kButton4;
        default: return 0;
    }
}

// the stick for a numpad direction relative to the facing (6 forward, 2 down, 3 down-forward ...)
FrameInput stick(int numpad, int facing) {
    FrameInput in;
    in.x = ((numpad - 1) % 3 - 1) * facing;
    in.y = (numpad - 1) / 3 - 1;
    return in;
}

// cm from the attacker's centre to the blow's furthest point: the limb's reach at contact plus the
// ground the attack covers on the way there
double reachOf(const Fighter& self, const AttackData& a) {
    double travel = 0.0;
    try {
        travel = self.lib().clipTravel(a.anim, a.windupStart(), a.hit.time) * a.travelScale;
    } catch (const std::exception&) {
        travel = 0.0;   // a clip that wasn't measured: no travel known
    }
    return a.hit.reach + std::max(0.0, travel) + (a.vanishTo > 0 ? 0.0 : self.data().lunge);
}

}  // namespace

std::vector<CpuController::Option> CpuController::optionsFor(const Fighter& self) {
    const CharacterData& d = self.data();
    std::vector<Option> out;
    for (const auto& [input, id] : d.buttons) {
        const AttackData* a = d.attack(id);
        if (!a || a->air) continue;
        Option o;
        o.input = input;
        o.attack = a;
        o.reach = reachOf(self, *a);
        for (const KomboString& s : d.strings)
            if (s.steps.size() > 1 && s.steps.front().input == input) o.strings.push_back(&s);
        out.push_back(o);
    }
    for (const Special& s : d.specials) {
        const AttackData* a = d.attack(s.attack);
        if (!a || a->air) continue;
        Option o;
        o.special = &s;
        o.attack = a;
        o.reach = reachOf(self, *a);
        out.push_back(o);
    }
    return out;
}

// ---------------------------------------------------------------- each frame

CpuController::CpuController(CpuProfile profile, std::uint32_t seed)
    : profile_(std::move(profile)), rng_(seed) {}

void CpuController::reset() {
    seen_.clear();
    lastDistance_ = -1.0;
    plan_.clear();
    soft_ = false;
    follow_.clear();
    lastPhase_ = 0;
    answered_ = 0;
    wait_ = 0;
    knockdownFrames_ = -1;
    wakeup_ = false;
    grabbed_ = false;
    escapeIn_ = -1;
    doing_.clear();
}

CpuView CpuController::look(const Fight& fight, int self) {
    const Fighter& me = fight.fighter(self);
    const Fighter& other = fight.fighter(1 - self);
    CpuView v;
    v.distance = std::abs(other.x() - me.x());
    v.toward = other.x() >= me.x() ? 1 : -1;
    v.roomBehind = v.toward > 0 ? me.x() + fight.stageHalfWidth() : fight.stageHalfWidth() - me.x();
    v.free = me.canAct() && !me.airborne();
    v.action = other.anim().serial;
    v.attack = other.currentAttack();
    v.phase = other.attackPhase();
    v.juggled = other.juggled();
    v.airborne = other.airborne();
    v.blocking = other.blocking();
    // (a body knocked away through the air is as good as lying: nothing can touch it)
    v.lying = other.lying() || other.untouchable();
    v.dazed = other.dazed();
    v.reeling = other.inCombo();
    v.closing = lastDistance_ < 0.0 ? 0.0 : lastDistance_ - v.distance;
    lastDistance_ = v.distance;
    return v;
}

FrameInput CpuController::nextInput(const Fight& fight, int self) {
    const Fighter& me = fight.fighter(self);
    if (optionsOf_ != me.data().id) {
        options_ = optionsFor(me);
        optionsOf_ = me.data().id;
    }

    // what it sees: the other fighter as it was reactFrames ago; itself and the spacing as they are
    CpuView now = look(fight, self);
    seen_.push_back(now);
    while (static_cast<int>(seen_.size()) > profile_.reactFrames + 1) seen_.pop_front();
    CpuView v = seen_.front();
    v.distance = now.distance;
    v.toward = now.toward;
    v.roomBehind = now.roomBehind;
    v.free = now.free;

    if (fight.winner() >= 0 || me.finished()) {
        plan_.clear();
        return {};
    }
    learn(fight, self);
    if (reeling_ && !me.inCombo() && !me.lying() && !expects_) {
        expects_ = roll(profile_.coverChance);
        expectsLow_ = false;
    }
    reeling_ = me.inCombo();
    if (me.sinceStruck() == 0) guarded_ = !me.inCombo() && me.blocking();

    // hit, thrown or dazed: nothing to do till it is free again (whatever was planned is off), but break
    // off a throw that has only just taken hold, once a throw, a moment after the grab. The fighter is
    // asked what it is going through, never which state it is in by name.
    const bool grabbed = me.canEscape();
    if (grabbed && !grabbed_ && roll(profile_.escapeChance))
        escapeIn_ = std::min(profile_.reactFrames / 2, me.lib().rules().throwEscape - 2);
    if (!grabbed) escapeIn_ = -1;
    grabbed_ = grabbed;
    if (me.inCombo() || me.pairedVictim() || me.dazed()) {
        plan_.clear();
        follow_.clear();
        lastPhase_ = 0;
        FrameInput in;
        if (escapeIn_ >= 0 && escapeIn_-- == 0) {
            in.held = kThrow;
            doing_ = "escape";
        }
        return in;
    }

    // knocked down: once a fall, it decides whether to get up with an attack, and if so keeps
    // tapping a kick till the attack comes out (a throw's victim lies down too, but went out above)
    if (me.lying()) {
        plan_.clear();
        follow_.clear();
        if (knockdownFrames_ < 0) {
            knockdownFrames_ = 0;
            wakeup_ = roll(profile_.wakeupChance);
            if (wakeup_) doing_ = "wakeup";
        }
        ++knockdownFrames_;
        FrameInput in;
        if (wakeup_ && knockdownFrames_ % 4 == 0) in.held = kButton3;
        return in;
    }
    knockdownFrames_ = -1;

    // the string it started: the next input goes in as each blow comes out (the fighter keeps it
    // till the string can go on)
    const int phase = me.attackPhase();
    if (!follow_.empty() && phase == 2 && lastPhase_ != 2) {
        press(follow_.front(), me.facing());
        follow_.erase(follow_.begin());
    }
    if (phase == 0 && plan_.empty()) follow_.clear();
    lastPhase_ = phase;

    // walking or waiting is cut short when the other fighter starts something to answer
    const bool alert = v.phase > 0 || v.airborne;
    if (soft_ && v.free && alert && v.action != answered_) {
        plan_.clear();
        soft_ = false;
    }
    if (wait_ > 0) --wait_;
    if (plan_.empty() && v.free) decide(fight, self, v);

    if (plan_.empty()) return {};
    FrameInput out = plan_.front();
    plan_.pop_front();
    return out;
}

// a blow that opens a combo on it is remembered; the same one a second time and more, and it expects the next
void CpuController::learn(const Fight& fight, int self) {
    const int struck = fight.fighter(self).sinceStruck();
    const bool now = struck < lastStruck_;
    lastStruck_ = struck;
    const AttackData* by = fight.fighter(1 - self).currentAttack();
    if (!now || profile_.learns <= 0.0 || !by || !fight.fighter(self).inCombo() || fight.combo(1 - self) != 1) return;
    const int times = ++openedBy_[by->id];
    expects_ = times > 1 && roll(1.0 - std::pow(1.0 - profile_.learns, times - 1));
    expectsLow_ = by->hit.height == Height::Low;
}

// ---------------------------------------------------------------- deciding

void CpuController::decide(const Fight& fight, int self, const CpuView& v) {
    if (expects_ && !v.lying && !v.dazed && v.distance < 260.0) {
        FrameInput in;
        in.held = kBlock;
        if (expectsLow_) in.y = -1;
        hold(in, 26);
        expects_ = soft_ = false;
        doing_ = "expect";
        return;
    }
    if (answer(fight, self, v)) return;
    // a blow blocked: the other one may have given up its turn (not every time: a string gets to go on now and then)
    if (guarded_) {
        guarded_ = false;
        if (const Option* o = fastest(inReach(v.distance, fight.fighter(1 - self).data().hurt)); o && roll(0.6 * profile_.punishChance)) {
            attackWith(*o, fight.fighter(self).facing(), "punish");
            return;
        }
    }
    if (wait_ > 0) {
        footwork(fight, self, v);
        return;
    }
    play(fight, self, v);
    wait_ = profile_.thinkFrames;
}

// Between two decisions it keeps moving, in and out of the distance its own blows reach, or has its guard up when the other
// one could strike.
void CpuController::footwork(const Fight& fight, int self, const CpuView& v) {
    if (v.lying || v.dazed || v.juggled || v.reeling) return;
    const double close = fight.fighter(1 - self).data().hurt + 150.0;
    FrameInput in;
    if (v.distance < close + 30.0 && roll(profile_.guessChance)) {
        in.held = kBlock;
        hold(in, 14);
        doing_ = "guard";
    } else {
        const bool in_ = v.distance > close + 40.0 || (v.distance > close - 50.0 && roll(0.5)) || v.roomBehind < 120.0;
        in.x = in_ ? v.toward : -v.toward;
        hold(in, 7 + static_cast<int>(rng_() % 8));
        doing_ = "step";
    }
    soft_ = true;
}

// What the other fighter just did calls for an answer. Each of its actions is rolled for once.
bool CpuController::answer(const Fight& fight, int self, const CpuView& v) {
    if (v.action == answered_) return false;
    answered_ = v.action;
    const Fighter& me = fight.fighter(self);
    const Fighter& other = fight.fighter(1 - self);
    const double hurt = other.data().hurt;

    // a blow coming that can reach it: block, crouching for a low one
    if (v.attack && (v.phase == 1 || v.phase == 2) && !v.airborne) {
        double reach = reachOf(other, *v.attack) + me.data().hurt + 30.0;
        // a slow one it can catch on a shield held out, and answer (the stick's motion takes a few frames)
        const int left = v.attack->startup - profile_.reactFrames;
        if (v.phase == 1 && v.distance <= reach && v.attack->hit.height != Height::Low) {
            for (const Option* o : inReach(v.distance, hurt)) {
                const int motionFrames = o->special ? 2 * static_cast<int>(o->special->motion.size()) + 1 : 0;
                if (!o->attack->guardStartup || motionFrames >= left || !roll(0.4 * profile_.punishChance)) continue;
                attackWith(*o, me.facing(), "counter");
                return true;
            }
        }
        // (with its guard up already, it keeps it up for the rest of the string)
        if (v.distance <= reach && roll(me.blocking() ? std::max(profile_.blockChance, profile_.coverChance) : profile_.blockChance)) {
            FrameInput in;
            in.held = kBlock;
            if (v.attack->hit.height == Height::Low && roll(profile_.readLowChance)) in.y = -1;
            int frames = v.attack->startup + v.attack->active + v.attack->hit.blockstun / 2;
            // a slow blow seen early: it can wait and press at the last moment
            const int early = v.attack->startup - profile_.reactFrames - me.data().perfectBlock / 2;
            if (early > 0 && roll(profile_.perfectChance)) hold({}, early);
            hold(in, std::max(10, frames));
            soft_ = false;
            doing_ = "block";
            return true;
        }
        return false;
    }

    // its attack is over and it can't block yet (a miss, the recovery after a block, a landing): punish
    if (v.phase == 3) {
        if (const Option* o = fastest(inReach(v.distance, hurt)); o && roll(profile_.punishChance)) {
            attackWith(*o, me.facing(), "punish");
            return true;
        }
        return false;
    }

    // jumping in: meet it with a launcher or an uppercut
    if (v.airborne && !v.reeling && !v.juggled && v.closing > 0.0 && v.distance < 260.0) {
        std::vector<const Option*> up;
        for (const Option& o : options_)
            if (!o.special && (o.attack->hit.launch > 0.0 || o.input == "D2")) up.push_back(&o);
        if (const Option* o = fastest(up); o && roll(profile_.antiAirChance)) {
            attackWith(*o, me.facing(), "anti-air");
            return true;
        }
    }
    return false;
}

// Nothing to answer: finish the other fighter off, throw it, attack it, or move.
void CpuController::play(const Fight& fight, int self, const CpuView& v) {
    const Fighter& me = fight.fighter(self);
    const Fighter& other = fight.fighter(1 - self);
    const CharacterData& d = me.data();
    const int facing = me.facing();
    const double hurt = other.data().hurt;
    std::vector<const Option*> inRange = inReach(v.distance, hurt);
    double longest = 0.0;
    for (const Option& o : options_) longest = std::max(longest, o.reach + hurt);

    FrameInput forward;
    forward.x = v.toward;
    FrameInput back;
    back.x = -v.toward;

    // EXECUTION: waits out the delay, then its button (from anywhere)
    if (v.dazed) {
        if (other.executionOpen() && roll(profile_.fatalityChance)) {
            press("3", facing);
            doing_ = "fatality";
        } else {
            hold({}, 6);
            soft_ = true;
            doing_ = "wait";
        }
        return;
    }

    // the other fighter is down: walk up to it and wait for it to get up
    if (v.lying) {
        if (v.distance > longest * 0.8) {
            hold(forward, profile_.thinkFrames);
            doing_ = "approach";
        } else {
            hold({}, profile_.thinkFrames);
            doing_ = "wait";
        }
        soft_ = true;
        return;
    }

    // it has knocked the other up: hit it again on its way down, with a string if it can
    if (v.juggled) {
        std::vector<const Option*> follow;
        for (const Option* o : inRange)
            if (!o->special && !o->strings.empty() && o->attack->hit.height != Height::Low) follow.push_back(o);
        if (const Option* o = any(follow); o && roll(profile_.stringChance)) {
            attackWith(*o, facing, "juggle");
        } else {
            hold({}, 4);
            soft_ = true;
            doing_ = "wait";
        }
        return;
    }

    // a bar of meter: a boost, now and then
    if (me.meter() >= Fighter::kBar && me.boostStacks() < Fighter::kMaxBoost && roll(0.35)) {
        FrameInput in;
        in.held = kSuper;
        hold(in, 1);
        hold({}, 1);
        soft_ = false;
        doing_ = "boost";
        return;
    }

    // a fighter that blocks up close: throw it
    if (v.blocking && d.throwForward.valid() && v.distance <= d.throwForward.range && roll(profile_.throwChance)) {
        FrameInput in;
        in.held = kThrow;
        hold(in, 1);
        hold({}, 1);
        soft_ = false;
        doing_ = "throw";
        return;
    }

    // a blink behind the other one: past the attack it is in, or out of nowhere
    if (me.blinks() && v.distance > 110.0 && roll(profile_.aggression * (v.phase > 0 ? 0.8 : 0.35))) {
        hold(forward, 1);
        hold({}, 1);
        hold(forward, 1);
        hold({}, BlinkState::kFree - 2);
        soft_ = false;
        doing_ = "blink";
        return;
    }

    // in reach: attack (more often the more aggressive it is)
    if (!inRange.empty() && roll(profile_.aggression)) {
        std::vector<const Option*> specials;
        std::vector<const Option*> normals;
        for (const Option* o : inRange) (o->special ? specials : normals).push_back(o);
        const Option* o = !specials.empty() && roll(profile_.specialChance) ? any(specials) : any(normals);
        if (!o) o = any(inRange);
        attackWith(*o, facing, "attack");
        return;
    }

    // too far for anything: come in, walking or with a dash
    if (inRange.empty() && v.distance > longest) {
        if (!d.move.dash.clip.empty() && roll(profile_.aggression * 0.4)) {
            hold(forward, 1);
            hold({}, 1);
            hold(forward, 1);
            hold({}, 2);
            soft_ = false;
            doing_ = "dash";
        } else {
            hold(forward, profile_.thinkFrames);
            soft_ = true;
            doing_ = "approach";
        }
        return;
    }

    // close but not attacking: step back, keep a guard up, or edge in
    if (roll((1.0 - profile_.aggression) * 0.5) && v.roomBehind > 120.0) {
        hold(back, profile_.thinkFrames);
        doing_ = "back off";
    } else if (roll(profile_.blockChance * 0.6)) {
        FrameInput in;
        in.held = kBlock;
        hold(in, profile_.thinkFrames);
        doing_ = "guard";
    } else {
        hold(forward, profile_.thinkFrames / 2);
        doing_ = "approach";
    }
    soft_ = true;
}

// ---------------------------------------------------------------- the plan

void CpuController::press(const std::string& input, int facing) {
    if (input.empty()) return;
    FrameInput in;
    for (char c : input.substr(0, input.size() - 1)) {
        if (c == 'D') in.y = -1;
        else if (c == 'U') in.y = 1;
        else if (c == 'F') in.x = facing;
        else if (c == 'B') in.x = -facing;
    }
    if (in.x != 0 || in.y != 0) hold(in, 1);   // the direction a frame before the button
    in.held = buttonBit(input.back());
    hold(in, 1);
    hold({}, 1);                                 // let go, so the next press is a new one
}

void CpuController::motion(const std::vector<int>& numpad, const std::string& button, int facing) {
    if (numpad.empty() || button.empty()) return;
    for (int n : numpad) hold(stick(n, facing), 2);
    FrameInput in = stick(numpad.back(), facing);
    in.held = buttonBit(button[0]);
    hold(in, 1);
    hold({}, 1);
    soft_ = false;
}

void CpuController::hold(const FrameInput& in, int frames) {
    for (int i = 0; i < frames; ++i) plan_.push_back(in);
}

void CpuController::attackWith(const Option& o, int facing, const char* why) {
    if (o.special) motion(o.special->motion, o.special->button, facing);
    else press(o.input, facing);
    follow_.clear();
    if (!o.strings.empty() && roll(profile_.stringChance)) {
        std::uniform_int_distribution<std::size_t> pickOne(0, o.strings.size() - 1);
        const KomboString* s = o.strings[pickOne(rng_)];
        for (std::size_t i = 1; i < s->steps.size(); ++i) follow_.push_back(s->steps[i].input);
    }
    soft_ = false;
    doing_ = why;
}

// ---------------------------------------------------------------- choosing

std::vector<const CpuController::Option*> CpuController::inReach(double distance, double otherHurt) const {
    std::vector<const Option*> out;
    for (const Option& o : options_)
        if (o.reach + otherHurt >= distance) out.push_back(&o);
    return out;
}

const CpuController::Option* CpuController::fastest(const std::vector<const Option*>& from) const {
    const Option* best = nullptr;
    for (const Option* o : from)
        if (!best || o->attack->startup < best->attack->startup) best = o;
    return best;
}

const CpuController::Option* CpuController::any(const std::vector<const Option*>& from) {
    if (from.empty()) return nullptr;
    std::uniform_int_distribution<std::size_t> pickOne(0, from.size() - 1);
    return from[pickOne(rng_)];
}

bool CpuController::roll(double chance) {
    if (chance >= 1.0) return true;
    if (chance <= 0.0) return false;
    return std::uniform_real_distribution<double>(0.0, 1.0)(rng_) < chance;
}

}  // namespace sd::fight
