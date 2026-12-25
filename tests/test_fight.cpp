// The frame-by-frame fight (src/fight): frame data, strings, blocking, juggles, spacing, hit stop.
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "TestFramework.h"
#include "fight/Fight.h"
#include "fight/FighterStates.h"
#include "fight/KombatData.h"
#include "util/Json.h"

using namespace sd::fight;
using sd::JsonValue;

namespace {

const KombatLibrary& kombat() {
    static KombatLibrary lib = KombatLibrary::fromFiles(std::string(SD_DATA_DIR) + "/kombat.json",
                                                        std::string(SD_DATA_DIR) + "/kombat_clips.json");
    return lib;
}

// the flight a body is shown in: the clip tells which
const BodyFlight& flightShown(const Fighter& body) {
    const Juggle& j = body.data().juggle;
    return j.flight(body.anim().clip == j.faceDown.clip);
}

// two bodies that stand close (their pushboxes all but touching): every first blow reaches the other
constexpr double kClose = 80.0;

// Runs a fighter against its double and records what happens
struct Sim : FightListener {
    Fight fight;
    std::vector<FightEvent> events;
    FrameInput right;              // what the right fighter holds the whole time
    int maxCombo = 0;
    double maxHeight = 0.0;   // of the defender's hips while it is off the floor
    int firstHitFrame = -1;

    explicit Sim(double distance, const std::string& who = "murdock") : fight(kombat(), who, who, distance) { fight.addListener(this); }
    void onFightEvent(const FightEvent& e) override {
        events.push_back(e);
        if (e.type != FightEvent::Type::Block) {
            maxCombo = std::max(maxCombo, e.combo);
            if (firstHitFrame < 0) firstHitFrame = fight.frame();
        }
    }
    void step(const FrameInput& left) {
        fight.step(left, right);
        if (fight.fighter(1).airborne()) maxHeight = std::max(maxHeight, fight.fighter(1).bodyHeight());
    }
    void wait(int frames) { for (int i = 0; i < frames; ++i) step({}); }
    // presses an input like "1" or "B1" for one frame (the left fighter faces right: B is left)
    void press(const std::string& input) {
        FrameInput in;
        char d = input.size() > 1 ? input[0] : ' ';
        in.x = d == 'F' ? 1 : d == 'B' ? -1 : 0;
        in.y = d == 'D' ? -1 : d == 'U' ? 1 : 0;
        char b = input.back();
        in.held = static_cast<std::uint8_t>(b == '1' ? kButton1 : b == '2' ? kButton2 : b == '3' ? kButton3 : kButton4);
        step(in);
        in.held = 0;
        step(in);
    }
    // plays inputs the way a player does a string: each one a few frames after the attack before
    // it has come out (an early press is remembered by that attack and comes out at its cancel point)
    void presses(const std::vector<std::string>& inputs, int after = 6) {
        for (const std::string& in : inputs) {
            std::uint32_t serial = fight.fighter(0).anim().serial;
            press(in);
            for (int i = 0; i < 60 && fight.fighter(0).anim().serial == serial; ++i) wait(1);
            wait(after);
        }
    }
    int count(FightEvent::Type t) const {
        int n = 0;
        for (const FightEvent& e : events) n += e.type == t;
        return n;
    }
    int landed() const { return static_cast<int>(events.size()) - count(FightEvent::Type::Block); }
};

}  // namespace

TEST("fight: the kombat data has no problems") {
    std::vector<std::string> problems = kombat().validate();
    for (const std::string& p : problems) std::cout << "    " << p << "\n";
    CHECK(problems.empty());
}

TEST("fight: no blow swings faster than the eye follows (3 frames at least: the blur joins them)") {
    for (const char* who : {"murdock", "monk", "oni", "knight", "twinblast", "cyborg"}) {
        for (const auto& [id, a] : kombat().character(who).attacks) {
            for (std::size_t n = 0; n <= a.more.size(); ++n) {
                const HitInfo& blow = n ? a.more[n - 1] : a.hit;
                int swinging = 0, f = 0;
                double last = -1.0;
                for (; f < 400 && a.clipTimeAt(f, -1.0) < blow.time - 1e-9; ++f) {
                    const double t = a.clipTimeAt(f, -1.0);
                    CHECK(t >= last);   // it never runs backwards
                    last = t;
                    if (blow.setsOff >= 0.0 && blow.setsOff < blow.time && t >= blow.setsOff - 1e-6) ++swinging;
                }
                if (n == 0) CHECK_EQ(f, a.startup);   // and the blow comes when it always did
                if (blow.setsOff >= 0.0 && swinging < AttackData::kLeastFrames)
                    std::cout << "    " << who << " " << id << ": blow " << n << " swings " << swinging << " frames\n";
                if (blow.setsOff >= 0.0) CHECK(swinging >= AttackData::kLeastFrames);
            }
        }
    }
}

TEST("fight: an attack's clip is fitted to its frame data") {
    const AttackData& jab = *kombat().character("murdock").attack("bx_back_jab");
    CHECK(std::abs(jab.clipTimeAt(0, -1.0) - jab.windupStart()) < 1e-9);
    CHECK(std::abs(jab.clipTimeAt(jab.startup, -1.0) - jab.hit.time) < 1e-9);    // the blow on the first live frame
    // the wind-up plays at most startupRate times as fast: the slow start of the clip is cut instead
    CHECK((jab.hit.time - jab.windupStart()) / (jab.startup * kFrameTime) <= jab.startupRate + 1e-9);
    // the follow-through plays at recoveryRate (slower than the clip), not fast-forwarded to the clip's end
    double a = jab.clipTimeAt(jab.startup + jab.active + 1, -1.0), b = jab.clipTimeAt(jab.startup + jab.active + 2, -1.0);
    CHECK(std::abs((b - a) - kFrameTime * jab.recoveryRate) < 1e-9);
    // a string's next blow, started late in its wind-up, still gets kLeastSwing frames to come round
    CHECK_EQ(jab.startupFrom(jab.hit.time - kFrameTime), AttackData::kLeastSwing);
    CHECK(jab.hit.reach > 70.0);                  // measured from the clip: the fist well ahead of the body
}

TEST("fight: an attack whose clip stops before its recovery is over settles into that pose, and stays there") {
    AttackData a = *kombat().character("murdock").attack("jab");
    const double end = a.hit.time + a.active * kFrameTime * a.activeRate;
    const int first = a.startup + a.active;
    a.anim.to = end + 0.4 * a.recovery * kFrameTime * a.recoveryRate;
    double step = a.clipTimeAt(first + 1, -1.0) - end;
    CHECK(step > 0.6 * kFrameTime * a.recoveryRate);   // it goes on at about its own speed ...
    for (int f = 2; f <= a.recovery; ++f) {
        const double next = a.clipTimeAt(first + f, -1.0) - a.clipTimeAt(first + f - 1, -1.0);
        CHECK(next >= -1e-9 && next <= step + 1e-9);   // ... slows down all the way ...
        step = next;
    }
    CHECK(step < 0.2 * kFrameTime * a.recoveryRate);
    CHECK(std::abs(a.clipTimeAt(first + a.recovery, -1.0) - a.anim.to) < 1e-9);   // ... and is there
    CHECK(std::abs(a.clipTimeAt(first + a.recovery + 9, -1.0) - a.anim.to) < 1e-9);
}

TEST("fight: a jab lands on its first live frame and the defender reels") {
    Sim s(kClose);
    s.press("1");
    s.wait(10);
    const AttackData& jab = *kombat().character("murdock").attack("jab");
    CHECK_EQ(s.firstHitFrame, jab.startup + 1);   // pressed on frame 1
    CHECK_EQ(s.landed(), 1);
    CHECK_EQ(s.fight.fighter(1).health(), s.fight.fighter(1).data().health - jab.hit.damage);
    CHECK_EQ(std::string(s.fight.fighter(1).stateName()), std::string("hitstun"));
}

TEST("fight: an attack out of reach whiffs") {
    Sim s(450);
    s.press("1");
    s.wait(40);
    CHECK_EQ(static_cast<int>(s.events.size()), 0);
}

TEST("fight: a blow bleeds where its limb lands, on the part of the body its height goes for") {
    HitInfo h;
    h.height = Height::Mid;
    h.z = 100.0;
    CHECK(std::abs(h.landsAt(1.0, 0.0, false) - 100.0) < 1e-9);   // at the limb
    CHECK(std::abs(h.landsAt(0.95, 0.0, false) - 95.0) < 1e-9);   // a smaller body's limb is lower
    CHECK(std::abs(h.landsAt(1.0, 20.0, false) - 120.0) < 1e-9);  // and one in a jump higher
    h.z = 60.0;
    CHECK(std::abs(h.landsAt(1.0, 0.0, false) - 75.0) < 1e-9);    // a mid blow at the thighs bleeds at the hips
    h.z = 130.0;
    CHECK(std::abs(h.landsAt(1.0, 0.0, true) - HitInfo::kCrouchTop) < 1e-9);   // no higher than a crouch's head
    h.height = Height::Low;
    CHECK(std::abs(h.landsAt(1.0, 0.0, false) - 75.0) < 1e-9);    // a low one no higher than the knees' reach
    h.z = -1.0;
    CHECK(std::abs(h.landsAt(1.0, 0.0, false) - 40.0) < 1e-9);    // its limb not measured: at the shins

    // the Oni's first button, a cut at the shoulder: its blood comes at the blade, up on the body
    Sim s(kClose, "oni");
    s.press("1");
    s.wait(40);
    const CharacterData& oni = kombat().character("oni");
    const AttackData& cut = *oni.attackFor("1");
    bool seen = false;
    for (const FightEvent& e : s.events)
        if (e.type == FightEvent::Type::Hit && !seen) {
            CHECK(std::abs(e.z - cut.hit.landsAt(oni.meshScale, 0.0, false)) < 1e-6);
            CHECK(e.z > 100.0);
            seen = true;
        }
    CHECK(seen);
}

TEST("fight: a blade's blow measured landing low is aimed up at the body, over its swing") {
    // a blade's mid or high blow measured landing low (the first of the fighters'): the upper body turns up into the
    // blow, so the tip comes to the belly
    const AttackData* low = nullptr;
    for (const char* who : {"knight", "oni", "twinblast", "cyborg"})
        for (const auto& [id, a] : kombat().character(who).attacks)
            if (!low && a.aimAt(a.hit.time) > 3.0) low = &a;
    CHECK(low != nullptr);
    if (!low) return;
    const AttackData& thrust = *low;
    const double aim = thrust.aimAt(thrust.hit.time);
    CHECK(aim > 3.0);
    CHECK(aim <= AttackData::kMostAim);
    const double ahead = std::max(thrust.hit.reach, 60.0) * thrust.stature;
    const double waist = AttackData::kAimWaist * thrust.stature, z = thrust.hit.z * thrust.stature;
    const double radians = std::atan2(z - waist, ahead) + aim * 3.14159265358979323846 / 180.0;
    const double tip = waist + ahead * std::tan(radians);
    CHECK(tip > z + 10.0);
    CHECK(tip < AttackData::kAimMid + 1.0);
    // none before the swing, none once the move is over, less on the way
    CHECK(thrust.aimAt(thrust.windupStart()) < 1e-9);
    CHECK(thrust.aimAt(thrust.anim.to) < 1e-9);
    const double early = thrust.aimAt(thrust.windupStart() + 0.75 * (thrust.hit.time - thrust.windupStart()));
    CHECK(early > 0.0);
    CHECK(early < aim);
    // a low blow and a fist are left as they are
    const AttackData& legs = *kombat().character("oni").attack("kick_low");
    CHECK(legs.hit.height == Height::Low);
    CHECK(legs.aimAt(legs.hit.time) == 0.0);
    const AttackData& punch = *kombat().character("monk").attack("thai_1");
    CHECK(punch.aimAt(punch.hit.time) == 0.0);
}

TEST("fight: holding block stops the blow; a high blow passes over a crouch") {
    Sim s(kClose);
    s.right.held = kBlock;
    s.wait(3);
    s.press("1");
    s.wait(12);
    CHECK_EQ(s.count(FightEvent::Type::Block), 1);
    CHECK_EQ(s.fight.fighter(1).health(), s.fight.fighter(1).data().health);

    Sim c(kClose);
    c.right.y = -1;   // crouching
    c.wait(3);
    c.press("1");     // the jab is high
    c.wait(30);
    CHECK_EQ(static_cast<int>(c.events.size()), 0);
}

TEST("fight: a blocked blow knocks the guard back at once, held, then it comes back up (MK1)") {
    Sim s(kClose);
    s.right.held = kBlock;
    s.wait(3);
    s.press("1");
    double most = 0.0;
    int knocked = 0, frames = 0;
    for (int i = 0; i < 60; ++i) {
        s.step({});
        const Fighter& d = s.fight.fighter(1);
        if (std::string(d.stateName()) != "blockstun") {
            CHECK(d.guardKnock() == 0.0);
            continue;
        }
        ++frames;
        if (frames <= BlockstunState::kKnockRise + BlockstunState::kKnockHold) {
            CHECK(d.guardKnock() >= most);   // it only gives, at first
        }
        most = std::max(most, d.guardKnock());
        if (d.guardKnock() > 0.3) ++knocked;
    }
    CHECK(frames > 0);
    CHECK(most > 0.5);
    CHECK(knocked >= BlockstunState::kKnockHold);
    CHECK(knocked < frames);   // and it is back up before the blockstun ends
    CHECK(s.fight.fighter(1).guardKnock() == 0.0);
}

TEST("fight: the 1,1,2 string lands every blow as one combo, later blows scaled down") {
    Sim s(kClose);
    s.presses({"1", "1", "2"});
    s.wait(60);
    CHECK_EQ(s.landed(), 3);
    CHECK_EQ(s.maxCombo, 3);
    const AttackData& last = *kombat().character("murdock").attack("bx_straight");
    CHECK(s.events.back().damage < last.hit.damage);
}

TEST("fight: every string of the fighters besides Murdock lands in full from close and from mid range") {
    for (const std::string who : {"twinblast", "oni", "knight", "monk", "cyborg"}) {
        for (const KomboString& str : kombat().character(who).strings) {
            // from close, and from as far as its first blow touches a body standing up
            const AttackData& first = *kombat().character(who).attack(str.steps.front().attack);
            for (double distance : {kClose, std::clamp(first.hit.reach + kombat().character("murdock").hurt - 5.0, kClose, 125.0)}) {
                Sim s(distance, who);
                std::vector<std::string> inputs;
                int blows = 0;   // (a step may strike more than once)
                for (const StringStep& st : str.steps) {
                    inputs.push_back(st.input);
                    blows += 1 + static_cast<int>(kombat().character(who).attack(st.attack)->more.size());
                }
                s.presses(inputs);
                s.wait(80);
                const bool goesOn = str.ender.valid() && s.landed() > blows;   // ... into its move for two
                if (s.landed() != blows && !goesOn) {
                    std::cout << "    " << who << " " << str.name << " from " << distance << " cm: " << s.landed() << " of " << blows << ":";
                    for (const FightEvent& e : s.events)
                        if (e.type == FightEvent::Type::Hit || e.type == FightEvent::Type::Block)
                            std::cout << " " << e.attack << (e.type == FightEvent::Type::Hit ? " hit" : " blocked");
                    std::cout << "\n";
                }
                CHECK_EQ(s.landed() > blows, str.ender.valid());
                CHECK(s.landed() >= blows);
            }
        }
    }
}

namespace {

// presses a button every few frames till the body is on its feet again (or 400 frames); false: it never was
// presses the first button every few frames till the body is up again (bInAir: only while it is still in the air,
// a juggle; a long reach could otherwise meet it just as it stands up, which is no follow-up)
bool mashTillUp(Sim& s, int every = 9, bool bInAir = false) {
    const Fighter& body = s.fight.fighter(1);
    for (int f = 0; f < 400; ++f) {
        FrameInput in;
        if (f % every == 0 && (!bInAir || body.juggled())) in.held = kButton1;
        s.step(in);
        if (!body.juggled() && !body.lying()) return true;
    }
    return false;
}

void untilUp(Sim& s) {
    for (int i = 0; i < 40 && !s.fight.fighter(1).juggled(); ++i) s.wait(1);
    CHECK(s.fight.fighter(1).juggled());
}

}  // namespace

TEST("fight: a string's launcher opens a juggle: a few more attacks land, from the ground, the last one knocks it down (MK11)") {
    Sim s(110);
    s.presses({"B1", "1", "1", "2"});
    untilUp(s);
    const Fighter& body = s.fight.fighter(1);
    const Fighter& attacker = s.fight.fighter(0);
    CHECK(!body.untouchable());
    int landed = s.landed();
    CHECK_EQ(landed, 4);
    s.wait(6);
    for (int follow = 1; follow <= kombat().rules().juggleHits; ++follow) {
        s.press(follow == 1 ? "1" : "2");
        for (int f = 0; f < 60 && s.landed() == landed; ++f) {
            const double before = body.x();
            s.wait(1);
            CHECK(!attacker.airborne());
            CHECK(std::abs(body.x() - before) < 10.0);   // it flies by itself, nobody shoves it along
        }
        CHECK_EQ(s.landed(), ++landed);
        CHECK(body.juggled());
        // each blow starts the flight over: arched, hips up (the U comes later, as it falls)
        const BodyFlight& way = flightShown(body);
        CHECK(body.anim().clip == way.clip);
        CHECK(body.anim().time < way.from + 0.1);
        CHECK_EQ(body.untouchable(), follow == kombat().rules().juggleHits);
    }
    CHECK(mashTillUp(s, 9, true));   // nothing touches it any more till it is up again
    CHECK_EQ(s.landed(), landed);
}

TEST("fight: whoever's string opens a juggle, its body flies over the attacker's head and as many attacks can follow as may") {
    for (const char* who : {"murdock", "twinblast", "oni", "knight", "monk", "cyborg"}) {
        int openers = 0;
        for (const KomboString& string : kombat().character(who).strings) {
            std::vector<std::string> presses;
            for (const auto& step : string.steps) presses.push_back(step.input);
            Sim s(110, who);
            s.presses(presses);
            const Fighter& body = s.fight.fighter(1);
            for (int i = 0; i < 40 && !body.juggled(); ++i) s.wait(1);
            if (!body.juggled() || body.untouchable()) continue;
            ++openers;
            double top = 0.0;
            for (int follow = 1; follow <= kombat().rules().juggleHits; ++follow) {
                const int before = s.landed();
                s.press("1");
                for (int f = 0; f < 60 && s.landed() == before && body.juggled(); ++f) {
                    top = std::max(top, body.bodyHeight());
                    s.wait(1);
                }
                if (s.landed() == before) std::cout << "    " << who << " " << presses[0] << ".. follow " << follow << " missed\n";
                CHECK(s.landed() > before);
            }
            CHECK(top > 190.0);
        }
        CHECK(openers > 0);
    }
}

TEST("fight: everybody flips over in a forward or back jump, off the floor and back on it upright (MK11)") {
    for (const char* who : {"murdock", "twinblast", "oni", "knight", "monk", "cyborg"}) {
        for (int way : {1, -1}) {
            Fight fight(kombat(), who, who, 400);
            const Fighter& f = fight.fighter(0);
            FrameInput in;
            in.x = way;
            in.y = 1;
            bool over = false;
            double first = 0.0, last = 0.0, upright = -1.0;
            for (int i = 0; i < 80; ++i) {
                fight.step(i < 2 ? in : FrameInput{}, {});
                if (!f.airborne()) continue;
                const ClipInfo& clip = kombat().clip(f.anim().clip);
                upright = clip.heightAt("head", f.anim().time) - clip.heightAt("pelvis", f.anim().time);
                over = over || upright < -25.0;
                if (first == 0.0 && upright < 10.0) first = clip.aheadAt("head", f.anim().time);
                if (last > 0.0) CHECK(f.anim().time - last < 0.04 && f.anim().time >= last);   // it turns evenly
                last = f.anim().time;
            }
            CHECK(over);
            CHECK(first * way > 0.0);   // head first the way it goes
            CHECK(upright > 15.0);
        }
    }
}

TEST("fight: in a juggle the next button can be pressed as soon as the last blow has landed") {
    for (const char* button : {"1", "2", "3", "4"}) {
        Sim s(110, "monk");
        s.presses({"2", "4"});
        untilUp(s);
        s.press("1");
        int before = s.landed();
        for (int f = 0; f < 60 && s.landed() == before; ++f) s.wait(1);
        CHECK_EQ(s.landed(), ++before);
        s.press(button);   // (monk's 1 goes on with 1 only: the others are no string)
        for (int f = 0; f < 60 && s.landed() == before; ++f) s.wait(1);
        CHECK(s.landed() > before);
    }
}

TEST("fight: a launcher that cost nothing only sends the body flying: no blow can follow (MK11)") {
    for (const char* who : {"murdock", "twinblast", "oni", "knight", "monk", "cyborg"}) {
        Sim s(105, who);
        s.press("D2");
        untilUp(s);
        CHECK_EQ(s.count(FightEvent::Type::Launch), 1);
        CHECK(s.fight.fighter(1).untouchable());
        CHECK(mashTillUp(s, 9, true));
        if (s.landed() != 1)
            for (const FightEvent& e : s.events)
                if (e.type == FightEvent::Type::Hit) std::cout << "    " << who << " landed " << e.attack << "\n";
        CHECK_EQ(s.landed(), 1);
    }
}

TEST("fight: an attack of several blows counts once in a juggle, and all of them land") {
    Sim s(110);
    s.presses({"B4", "3"});
    untilUp(s);
    const Fighter& body = s.fight.fighter(1);
    const int before = s.landed();
    s.wait(4);
    FrameInput in;   // down, back, 1: the rush of four punches
    in.y = -1;
    s.step(in);
    in.y = 0;
    in.x = -1;
    s.step(in);
    in.held = kButton1;
    s.step(in);
    for (int i = 0; i < 90 && s.landed() < before + 4 && body.juggled(); ++i) s.wait(1);
    CHECK_EQ(s.landed(), before + 4);
    CHECK(body.juggled());
    CHECK(!body.untouchable());   // one attack so far
}

TEST("fight: a body knocked away can't be hit till it is up again") {
    Sim s(kClose);
    s.press("D4");   // swept off its feet: not a launch
    untilUp(s);
    CHECK(s.fight.fighter(1).untouchable());
    CHECK(mashTillUp(s, 9, true));
    CHECK_EQ(s.landed(), 1);
}

TEST("fight: a string stops when its blow has knocked the body away") {
    Sim s(110);
    s.presses({"B4", "3"});
    untilUp(s);
    s.wait(4);
    for (int i = 2; i < kombat().rules().juggleHits; ++i) {
        const int before = s.landed();
        s.press("3");
        for (int f = 0; f < 60 && s.landed() == before; ++f) s.wait(1);
    }
    s.presses({"1", "2"});   // the last attack a juggle allows: 1,2,4 would go on
    for (int i = 0; i < 60 && !s.fight.fighter(1).untouchable(); ++i) s.wait(1);
    CHECK(s.fight.fighter(1).untouchable());
    s.press("4");
    const std::string blow = s.fight.fighter(0).anim().clip;
    for (int i = 0; i < 60; ++i) {
        s.wait(1);
        const std::string clip = s.fight.fighter(0).anim().clip;
        CHECK(clip == blow || clip == s.fight.fighter(0).data().idle.clip);
    }
}

TEST("fight: a perfect block: pressed just before the blow lands it pushes nobody back and frees at once") {
    const KombatLibrary& lib = kombat();
    const AttackData& jab = *lib.character("murdock").attack("jab");
    auto blocked = [&](int early, bool mashed, Sim& s) {   // block goes down `early` frames before the blow lands
        const int lands = jab.startup + 1;
        for (int f = std::min(1, lands - early); f <= lands; ++f) {
            FrameInput in;
            if (f == 1) in.held = kButton1;
            const bool tap = mashed && f == lands - early - 3;
            s.right.held = tap || f >= lands - early ? kBlock : 0;
            s.step(in);
        }
        CHECK_EQ(s.count(FightEvent::Type::Block), 1);
        return s.events.empty() ? false : s.events.back().perfect;
    };
    Sim late(kClose), soon(kClose), mash(kClose);
    CHECK(blocked(2, false, late));
    CHECK(!blocked(lib.character("murdock").perfectBlock + 1, false, soon));
    CHECK(!blocked(1, true, mash));
    auto freeAfter = [](Sim& s) {
        const double x = s.fight.fighter(1).x();
        int n = 0;
        s.right.held = 0;
        for (; n < 60 && std::string(s.fight.fighter(1).stateName()) != "neutral"; ++n) s.wait(1);
        return std::make_pair(n, std::abs(s.fight.fighter(1).x() - x));
    };
    const auto a = freeAfter(late), b = freeAfter(soon);
    CHECK(a.first < b.first);
    CHECK(a.second < 1.0);
    CHECK(b.second > 10.0);
}

TEST("fight: the knockdown string floors the defender, who gets up later") {
    Sim s(kClose);
    s.presses({"1", "2", "4"});
    s.wait(30);
    CHECK_EQ(s.count(FightEvent::Type::Knockdown), 1);
    CHECK(s.fight.fighter(1).juggled());   // off its feet, then down
    s.wait(40);
    CHECK(s.fight.fighter(1).lying());
    s.wait(150);
    CHECK(s.fight.fighter(1).canAct());
}

TEST("fight: two fighters walking into each other never overlap") {
    Sim s(300);
    s.right.x = -1;   // the right fighter walks left, towards the other
    double closest = 1e9;
    for (int i = 0; i < 150; ++i) {
        FrameInput in;
        in.x = 1;
        s.step(in);
        closest = std::min(closest, std::abs(s.fight.fighter(1).x() - s.fight.fighter(0).x()));
    }
    CHECK(closest >= 59.9);
}

TEST("fight: a blow that lands freezes both fighters for its hit stop") {
    Sim s(kClose);
    s.press("1");
    for (int i = 0; i < 60 && s.events.empty(); ++i) s.wait(1);
    CHECK(!s.events.empty());
    double t = s.fight.fighter(0).anim().time;
    int stop = s.events.back().hitstop;
    CHECK(stop > 0);
    s.wait(stop);
    CHECK(std::abs(s.fight.fighter(0).anim().time - t) < 1e-9);   // frozen
    s.wait(1);
    CHECK(s.fight.fighter(0).anim().time > t);                    // moving again
}

namespace {

std::string readFile(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream out;
    out << in.rdbuf();
    return out.str();
}

} // namespace

TEST("fight: a character with a base borrows the base's moves in its own body") {
    const CharacterData& murdock = kombat().character("murdock");
    // (none of the six does: one is written into a copy of the data)
    const std::string text = readFile("data/kombat.json"), top = "\"characters\": {";
    const std::size_t at = text.find(top) + top.size();
    const JsonValue data = JsonValue::parse(text.substr(0, at)
        + R"("double": {"base": "murdock", "selectable": false, "name": "Double", "mesh": "/Game/D.D", "meshScale": 0.9, "hideMaterials": ["Ring"]},)"
        + text.substr(at));
    const KombatLibrary lib = KombatLibrary::load(data, JsonValue::parse(readFile("data/kombat_clips.json")));
    const CharacterData& twin = lib.character("double");
    CHECK(twin.base == "murdock" && murdock.base.empty());
    CHECK(twin.attacks.size() == murdock.attacks.size() && twin.buttons == murdock.buttons);
    CHECK(twin.animFolder == murdock.animFolder && twin.idle.clip == murdock.idle.clip);
    CHECK(twin.mesh != murdock.mesh && twin.meshScale == 0.9);
    // its own weapon is left out of the model (the borrowed moves are bare-handed); the base's own list is not borrowed
    CHECK((kombat().character("twinblast").hideMaterials == std::vector<std::string>{"Pistol", "Grenade"}));
    CHECK((murdock.hideMaterials == std::vector<std::string>{"Weapon", "Gun"}));
    CHECK((twin.hideMaterials == std::vector<std::string>{"Ring"}));
    // the knight carries a sword and a shield
    const CharacterData& knight = kombat().character("knight");
    CHECK_EQ(knight.props.size(), std::size_t(2));
    // his model is made on other bones: the mesh that plays his clips is posed unseen, the model through a retargeter
    CHECK(!knight.model.empty() && !knight.retargeter.empty() && knight.model != knight.mesh);
    CHECK(murdock.model.empty() && murdock.retargeter.empty());
    // the monk's rifle is left out of his model: he fights with bare hands
    const CharacterData& monk = kombat().character("monk");
    CHECK(monk.model.empty() && (monk.hideMaterials == std::vector<std::string>{"M03_weapon"}));
    CHECK(monk.wear.empty());
    // the oni carries his sword and wears his mask, both hung on his own bones
    const CharacterData& oni = kombat().character("oni");
    CHECK_EQ(oni.props.size(), std::size_t(3));
    CHECK(oni.model.empty());
    // the cyborg's dagger takes the place of her own two swords
    CHECK((kombat().character("cyborg").hideMaterials == std::vector<std::string>{"M03_Swords"}));
    CHECK_EQ(kombat().character("cyborg").props.size(), std::size_t(1));
    CHECK(murdock.selectable && monk.selectable && !twin.selectable);
    Fight f(lib, "double", "double", 200);   // fights like Murdock against Murdock
    for (int i = 0; i < 30; ++i) f.step(FrameInput{}, FrameInput{});
    CHECK(f.fighter(0).health() == murdock.health);
}

namespace {

// a fighter against Murdock, who is out of health (and left standing dazed if the other one can execute him)
struct ExecutionSim : FightListener {
    Fight fight;
    std::vector<FightEvent> events;
    explicit ExecutionSim(double distance, const std::string& by = "murdock", const KombatLibrary& lib = kombat())
        : fight(lib, by, "murdock", distance) {
        fight.addListener(this);
    }
    void finish() {
        fight.fighter(1).takeDamage(fight.fighter(1).health());
        for (int f = 0; f < 120 && fight.fighter(1).finish() == Finish::Alive; ++f) fight.step({}, {});
    }
    void onFightEvent(const FightEvent& e) override { events.push_back(e); }
    int count(FightEvent::Type t) const {
        int n = 0;
        for (const FightEvent& e : events) n += e.type == t;
        return n;
    }
    // X (button 3) pressed on frame `at` of the daze, then nothing more for a while
    void pressX(int at) {
        for (int f = 0; f < at + 30; ++f) {
            FrameInput in;
            if (f == at) in.held = kButton3;
            fight.step(in, {});
        }
    }
};

}  // namespace

TEST("fight: EXECUTION waits 1.5 s, then X alone executes, from anywhere") {
    ExecutionSim early(150.0);
    early.finish();
    CHECK(early.fight.fighter(1).dazed());
    early.pressX(20);   // too soon: dropped
    CHECK_EQ(early.count(FightEvent::Type::Fatality), 0);

    ExecutionSim far(600.0);
    far.finish();
    far.pressX(Fighter::kExecutionDelay + 5);
    CHECK_EQ(far.count(FightEvent::Type::Fatality), 1);
    CHECK(far.fight.fighter(1).finished());
    for (const FightEvent& e : far.events)
        if (e.type == FightEvent::Type::Fatality) CHECK(e.frames > 60);
}

TEST("fight: an execution plays in the middle of the stage, even from a corner") {
    ExecutionSim s(1300.0, "oni");   // each with its back to a wall
    s.finish();
    s.pressX(Fighter::kExecutionDelay + 5);
    CHECK(s.fight.fighter(1).finished());
    double lo = 1e9, hi = -1e9;
    for (int i = 0; i < 900 && s.fight.fighter(0).paired(); ++i) {
        s.fight.step({}, {});
        for (int k = 0; k < 2; ++k) {
            lo = std::min(lo, s.fight.fighter(k).x());
            hi = std::max(hi, s.fight.fighter(k).x());
        }
    }
    CHECK(std::abs((lo + hi) / 2) < 40.0);
}

TEST("fight: the third attack in a row leaves the fighter stiff, but not one whose string goes on") {
    auto busy = [](int count) {   // how long the last of `count` kicks at nobody takes, one after the other
        Sim s(1300.0);
        int frames = 0;
        for (int i = 0; i < count; ++i) {
            for (int k = 0; k < 200 && !s.fight.fighter(0).canAct(); ++k) s.wait(1);
            s.press("4");
            for (frames = 0; frames < 200 && !s.fight.fighter(0).canAct(); ++frames) s.wait(1);
        }
        return frames;
    };
    const int stiff = kombat().rules().stiffAfterThree;
    CHECK(stiff > 0);
    CHECK(busy(2) == busy(1));
    CHECK(busy(3) == busy(1) + stiff);
}

TEST("fight: blows do not touch a fighter waiting for its EXECUTION") {
    ExecutionSim sim(120.0);
    sim.finish();
    for (int f = 0; f < 200; ++f) {
        FrameInput in;
        if (f % 20 == 0) in.held = kButton1;
        sim.fight.step(in, {});
    }
    CHECK_EQ(sim.count(FightEvent::Type::Hit) + sim.count(FightEvent::Type::KO), 0);
    CHECK(sim.fight.fighter(1).dazed());
}

TEST("fight: the second execution of a match is another one, and the one after it the first again") {
    auto round = [&](const Fight* last) {
        auto sim = std::make_unique<ExecutionSim>(150.0);
        if (last) sim->fight.continueFrom(*last);
        sim->finish();
        sim->pressX(Fighter::kExecutionDelay + 5);
        CHECK_EQ(sim->count(FightEvent::Type::Fatality), 1);
        return sim;
    };
    auto first = round(nullptr);
    auto second = round(&first->fight);
    auto third = round(&second->fight);
    const auto& executions = kombat().character("murdock").executions;
    CHECK_EQ(executions.size(), std::size_t{2});
    CHECK(first->fight.fighter(0).anim().clip == executions[0].attacker.clip);
    CHECK(second->fight.fighter(0).anim().clip == executions[1].attacker.clip);
    CHECK(third->fight.fighter(0).anim().clip == executions[0].attacker.clip);
    CHECK_EQ(third->fight.fighter(1).executionsDone(), 0);
}

TEST("fight: everybody on the select screen has two throws and two executions, and each is played to its end between the walls") {
    for (const std::string id : {"murdock", "twinblast", "oni", "knight", "monk", "cyborg"}) {
        const CharacterData& ch = kombat().character(id);
        CHECK(ch.throwForward.valid() && ch.throwBack.valid());
        CHECK_EQ(ch.executions.size(), std::size_t{2});
        for (const double corner : {0.0, 640.0, -640.0}) {
            for (int which = 0; which < 2; ++which) {
                ExecutionSim sim(150.0, id);
                sim.fight.fighter(0).setExecutionsDone(which);
                sim.fight.fighter(0).setX(corner - 75.0);
                sim.fight.fighter(1).setX(corner + 75.0);
                sim.finish();
                sim.pressX(Fighter::kExecutionDelay + 5);
                CHECK_EQ(sim.count(FightEvent::Type::Fatality), 1);
                const Paired& p = ch.executions[static_cast<std::size_t>(which)];
                const double edge = sim.fight.stageHalfWidth();
                for (int f = 0; f < p.framesFrom(0.0) * 2 && sim.fight.fighter(1).pairedVictim(); ++f) {
                    sim.fight.step({}, {});
                    CHECK(std::abs(sim.fight.fighter(0).x()) <= edge && std::abs(sim.fight.fighter(1).x()) <= edge);
                }
                CHECK_EQ(sim.count(FightEvent::Type::Hit), static_cast<int>(p.hits.size()));
            }
        }
    }
}

TEST("fight: a fighter with no execution knocks the other one out") {
    const KombatLibrary& lib = kombat();
    std::string none;
    for (const std::string id : {"murdock", "twinblast", "oni", "knight", "monk", "cyborg"})
        if (lib.character(id).executions.empty()) none = id;
    if (none.empty()) return;   // (all of them have theirs)
    ExecutionSim sim(120.0, none, lib);
    sim.finish();
    CHECK(sim.fight.fighter(1).finished());
    CHECK_EQ(sim.count(FightEvent::Type::KO), 1);
    CHECK_EQ(sim.count(FightEvent::Type::FinishHim), 0);
    for (int f = 0; f < 200; ++f) sim.fight.step({}, {});
    CHECK(sim.fight.fighter(1).lying());
}

TEST("fight: a move ends with its own motion: the clip plays on to the stance, and any input cuts it") {
    Fight fight(kombat(), "murdock", "murdock", kClose);
    const CharacterData& d = fight.fighter(0).data();
    const std::string jab = d.attack("jab")->anim.clip, reaction = d.reaction("head", false).clip;   // (a jab is light)
    FrameInput press;
    press.held = kButton1;
    fight.step(press, {});
    bool attackerTail = false, victimTail = false;
    double last = 0.0, biggest = 0.0;
    for (int i = 0; i < 120; ++i) {
        fight.step({}, {});
        const Fighter& a = fight.fighter(0);
        const Fighter& b = fight.fighter(1);
        attackerTail |= a.canAct() && a.anim().clip == jab;
        victimTail |= b.canAct() && b.anim().clip == reaction;
        if (b.anim().clip == reaction) {   // and it never jumps ahead in the clip after the jolt
            if (last > 0.15) biggest = std::max(biggest, b.anim().time - last);
            last = b.anim().time;
        }
    }
    CHECK(attackerTail && victimTail);
    CHECK(biggest > 0.0 && biggest < 2.1 * kFrameTime);
    CHECK(fight.fighter(0).anim().clip == d.idle.clip && fight.fighter(1).anim().clip == d.idle.clip);

    Fight cut(kombat(), "murdock", "murdock", 400.0);
    cut.step(press, {});
    for (int i = 0; i < 60 && !cut.fighter(0).canAct(); ++i) cut.step({}, {});
    CHECK(cut.fighter(0).anim().clip == jab);   // free, the jab still on its way back
    FrameInput walk;
    walk.x = -1;
    cut.step(walk, {});
    CHECK(cut.fighter(0).anim().clip == d.walkB.clip);
}

// where the head of a fighter's pose shows, along the floor (each clip's pose is shifted back by its anchor)
static double headX(const Fighter& f) {
    const ClipInfo& c = kombat().clip(f.anim().clip);
    return f.x() + f.facing() * (c.aheadAt("head", f.anim().time) - c.anchor());
}

TEST("fight: a blow keeps the two in contact through the hit stop, then jolts the body back") {
    Fight fight(kombat(), "murdock", "murdock", kClose);
    const AnimRef& head = fight.fighter(1).data().reactions.at("head");
    FrameInput jab;
    jab.held = kButton1;
    double before = fight.fighter(1).x(), headBefore = headX(fight.fighter(1));
    int f = 0;
    for (; f < 40 && std::string(fight.fighter(1).stateName()) != "hitstun"; ++f) {
        before = fight.fighter(1).x();
        headBefore = headX(fight.fighter(1));
        fight.step(f == 0 ? jab : FrameInput{}, {});
    }
    CHECK_EQ(std::string(fight.fighter(1).stateName()), std::string("hitstun"));
    // the contact frame: the head gives way as far as the fist goes on into it and kContactGive more, not at
    // once all the way: the two are seen together through the hit stop
    const double away = -fight.fighter(1).facing();
    CHECK(fight.fighter(1).anim().time >= head.from);
    CHECK((headX(fight.fighter(1)) - headBefore) * away <= HitstunState::kContactGive + 25.0);   // (the fist itself goes on into it, and the two are kept apart)
    CHECK((fight.fighter(1).x() - before) * away >= 0.0);
    // then a fast jolt back, the head thrown well back, and hardly any more after it
    const double contactHead = headX(fight.fighter(1)), x0 = fight.fighter(1).x();
    double x = x0, deepest = 0.0, after = 0.0;
    for (int i = 0; i < 16; ++i) {
        fight.step({}, {});
        const double step = (fight.fighter(1).x() - x) * away;
        x = fight.fighter(1).x();
        if (i < 10) deepest = std::max(deepest, (headX(fight.fighter(1)) - contactHead) * away);
        else after = std::max(after, step);
    }
    const double jolt = (x - x0) * away;
    CHECK(deepest > 15.0);
    CHECK(jolt > 10.0);
    CHECK(after < jolt / HitstunState::kJolt);
}

// how high the head of a fighter's pose is
static double headOf(const Fighter& f) { return kombat().clip(f.anim().clip).heightAt("head", f.anim().time) + f.y(); }

TEST("fight: every blow of a string brings the body up again, then folds it all the way (MK)") {
    int cameUp = 0;
    for (const bool gut : {false, true}) {   // 1,2,4 (to the head), and 1,1,2, which goes on with two to the belly
        Fight fight(kombat(), "murdock", "murdock", kClose);
        const Fighter& hit = fight.fighter(1);
        int blows = 0, since = 0;
        double contact = 0.0, lowest = 0.0, bent = 1000.0;   // (bent: the lowest its head got since the last blow)
        for (int f = 0; f < 130; ++f) {
            FrameInput in;
            if (f == 10) in.held = kButton1;
            if (f == 24) in.held = gut ? kButton1 : kButton2;
            if (f == 48 && gut) in.held = kButton2;
            const double hp = hit.health();
            fight.step(in, {});
            if (hit.health() < hp) {
                ++blows;
                contact = lowest = headOf(hit);
                since = 0;
                CHECK(contact > 130.0);   // upright, whatever it was before
                if (bent < 125.0) {       // it was bent over: it is seen to have come up
                    ++cameUp;
                    CHECK(contact > bent + 8.0);
                }
                bent = contact;
            } else if (blows > 0 && (bent = std::min(bent, headOf(hit)), ++since <= 16)) {
                if (since < HitstunState::kHold) CHECK(headOf(hit) > contact - 8.0);   // held there
                lowest = std::min(lowest, headOf(hit));
                if (since == 16) CHECK(lowest < contact - 6.0);                        // and folded the rest of the way
            }
        }
        CHECK_EQ(blows, gut ? 3 : 2);
    }
    CHECK(cameUp > 0);
}

TEST("fight: a blow from the left and one from the right are taken differently") {
    for (const std::string id : {"murdock", "twinblast", "oni", "knight", "monk", "cyborg"}) {
        const CharacterData& c = kombat().character(id);
        CHECK(c.reaction("side_l").clip != c.reaction("side_r").clip);
        CHECK(c.reaction("side_l").clip != c.reaction("head").clip);
    }
    // a body without its own way to take a blow takes it the plain way, never at random
    CharacterData blade = kombat().character("twinblast");
    for (const char* own : {"low_l", "stagger_head"}) blade.reactions.erase(own);
    CHECK_EQ(blade.reaction("low_l").clip, blade.reactions.at("low").clip);
    CHECK_EQ(blade.reaction("stagger_head").clip, blade.reactions.at("head").clip);
    // 1,2: the straight jab throws the head back, the hook across throws it to its side
    Fight fight(kombat(), "murdock", "murdock", kClose);
    std::vector<std::string> shown;
    for (int f = 0; f < 60; ++f) {
        FrameInput in;
        if (f == 10) in.held = kButton1;
        if (f == 24) in.held = kButton2;
        const double hp = fight.fighter(1).health();
        fight.step(in, {});
        if (fight.fighter(1).health() < hp) shown.push_back(fight.fighter(1).anim().clip);
    }
    const auto& r = kombat().character("murdock").reactions;
    CHECK_EQ(shown.size(), std::size_t{2});
    CHECK_EQ(shown.at(0), kombat().character("murdock").reaction("head", false).clip);   // (a jab is light)
    CHECK_EQ(shown.at(1), r.at("side_r").clip);
}

TEST("fight: a low kick takes the leg away, the body drops (MK1)") {
    const CharacterData& murdock = kombat().character("murdock");
    for (const std::string id : {"murdock", "monk", "oni", "knight", "twinblast", "cyborg"})   // each leg its own way
        CHECK(kombat().character(id).reaction("low_l").clip != kombat().character(id).reaction("low_r").clip);
    Fight fight(kombat(), "murdock", "murdock", kClose);
    const Fighter& hit = fight.fighter(1);
    const double stood = headOf(hit);
    double lowest = stood;
    bool struck = false;
    for (int f = 0; f < 50; ++f) {
        FrameInput in;
        if (f >= 8) in.y = -1;
        if (f == 10) in.held = kButton3;
        const double hp = hit.health();
        fight.step(in, {});
        if (hit.health() < hp) {
            struck = true;
            CHECK_EQ(hit.anim().clip, murdock.reactions.at("low_r").clip);
        }
        if (struck) lowest = std::min(lowest, headOf(hit));
    }
    CHECK(struck);
    CHECK(lowest < stood - 20.0);
}

TEST("fight: between two blows the body stands its ground, it does not glide away (MK1)") {
    Fight fight(kombat(), "murdock", "murdock", kClose);
    double last = 0.0;
    int since = -1, checked = 0;
    for (int f = 0; f < 130; ++f) {
        FrameInput in;
        if (f == 10) in.x = 1, in.held = kButton1;
        if (f == 24) in.held = kButton3;
        const double hp = fight.fighter(1).health();
        last = fight.fighter(1).x();
        fight.step(in, {});
        if (fight.fighter(1).health() < hp) since = 0;
        else if (since >= 0) ++since;
        // folded, its feet set down (a slow step at most), the next blow on its way
        if (since >= 16 && since <= 20 && f < 41) {   // (past the knock-back slide)
            CHECK(std::abs(fight.fighter(1).x() - last) < 2.5);
            ++checked;
        }
    }
    CHECK(checked > 3);
}

TEST("fight: a blow that takes the body off its feet first holds it upright on the ground (MK1)") {
    for (const char* last : {"3", "4"}) {   // two knockdowns, from a bent body
        Fight fight(kombat(), "murdock", "murdock", kClose);
        const Fighter& hit = fight.fighter(1);
        int contact = -1, lifted = -1;
        for (int f = 0; f < 160 && lifted < 0; ++f) {
            FrameInput in;
            if (*last == '3' && f == 10) in.x = 1, in.held = kButton1;        // F1,3,3,4
            if (*last == '3' && (f == 22 || f == 46)) in.held = kButton3;
            if (*last == '3' && f == 72) in.held = kButton4;
            if (*last == '4' && f == 10) in.held = kButton1;                  // 1,2,4
            if (*last == '4' && f == 20) in.held = kButton2;
            if (*last == '4' && f == 46) in.held = kButton4;
            fight.step(in, {});
            const std::string s = hit.stateName();
            if (s != "juggle" && s != "knockdown") continue;
            if (contact < 0) contact = f;
            // (face up: snapped upright first; face down: folded over the blow)
            if (hit.anim().clip == flightShown(hit).clip) lifted = f;
            else CHECK(headOf(hit) > (*last == '3' ? 75.0 : 115.0));
        }
        CHECK(contact > 0);
        // (a string landed whole is filmed close: the close-up holds the blow longer)
        const int hold = std::max(HitstunState::kHold, Fight::kCloseupStop);
        CHECK(lifted - contact >= HitstunState::kHold - 1);
        CHECK(lifted - contact <= hold + 6);
    }
}

TEST("fight: between two blows of a string the body stays bent over but never still (MK1)") {
    for (const char* who : {"murdock", "twinblast", "oni", "knight", "monk", "cyborg"}) {
        Fight fight(kombat(), who, who, kClose);
        const CharacterData& c = kombat().character(who);
        const Fighter& hit = fight.fighter(1);
        const double standing = kombat().clip(c.reactions.at("head").clip).heightAt("head", 0.0);
        int blows = 0, still = 0, frames = 0;
        double last = -1.0, highest = 0.0;
        std::string clip;
        for (int f = 0; f < 120 && blows < 2; ++f) {
            FrameInput in;
            if (f == 10 || f == 24) in.held = kButton1;
            const bool was = hit.inCombo();
            const double hp = hit.health();
            fight.step(in, {});
            if (hit.health() < hp) ++blows, frames = 0;
            if (!was || blows != 1) continue;
            // past the hold and the jolt, till the next blow
            if (++frames > HitstunState::kHold + HitstunState::kJolt) {
                const AnimFrame& a = hit.anim();
                if (a.clip == clip && a.time <= last + 1e-6) ++still;
                highest = std::max(highest, kombat().clip(a.clip).heightAt("head", a.time));
            }
            clip = hit.anim().clip;
            last = hit.anim().time;
        }
        CHECK_EQ(blows, 2);
        CHECK_EQ(still, 0);
        CHECK(highest < standing + 4.0);
    }
}

TEST("fight: nobody walks onto a body on the floor, so it never gets up inside the other") {
    Fight fight(kombat(), "murdock", "murdock", kClose);
    const double gap = fight.fighter(0).data().width + fight.fighter(1).data().width;
    FrameInput low;   // D2: the launcher, then straight after the body
    low.y = -1;
    low.held = kButton2;
    FrameInput walk;
    walk.x = 1;
    bool floored = false;
    double before = fight.fighter(1).x() - fight.fighter(0).x();
    double jump = 0.0;
    for (int i = 0; i < 260; ++i) {
        fight.step(i < 2 ? low : walk, {});
        const double apart = fight.fighter(1).x() - fight.fighter(0).x();
        if (fight.fighter(1).lying()) {
            floored = true;
            CHECK(apart > gap - 12.0);
        }
        if (floored) jump = std::max(jump, std::abs(apart - before));
        before = apart;
    }
    CHECK(floored);
    CHECK(jump < 20.0);   // and no snap apart when it is up
}

TEST("fight: one who comes down on the other is eased off, not thrown off") {
    Fight fight(kombat(), "murdock", "murdock", 240.0);
    const double gap = fight.fighter(0).data().width + fight.fighter(1).data().width;
    FrameInput jump;
    jump.x = 1;
    jump.y = 1;
    double most = 0.0, x = fight.fighter(1).x();
    for (int i = 0; i < 120; ++i) {
        fight.step(i < 3 ? jump : FrameInput{}, {});
        most = std::max(most, std::abs(fight.fighter(1).x() - x));
        x = fight.fighter(1).x();
    }
    CHECK(most < Fight::kPartStep + 1.0);
    CHECK(std::abs(fight.fighter(1).x() - fight.fighter(0).x()) > gap - 0.1);
}

TEST("fight: the two never part further than the picture shows") {
    Sim s(300);
    s.right.x = 1;   // both walk away from the other
    FrameInput away;
    away.x = -1;
    double widest = 0.0;
    for (int i = 0; i < 400; ++i) {
        s.step(away);
        widest = std::max(widest, s.fight.fighter(1).x() - s.fight.fighter(0).x());
    }
    CHECK(widest <= Fight::kMaxApart + 0.01);
    CHECK(widest > Fight::kMaxApart - 5.0);
    // the one at the picture's edge is not pulled along when the other comes nearer
    s.right.x = 0;
    const double stays = s.fight.fighter(1).x();
    FrameInput nearer;
    nearer.x = 1;
    for (int i = 0; i < 30; ++i) s.step(nearer);
    CHECK(std::abs(s.fight.fighter(1).x() - stays) < 1.0);
    CHECK(s.fight.fighter(1).x() - s.fight.fighter(0).x() < widest - 20.0);
}

TEST("fight: a body knocked off its feet bends into a U and comes down hips first, it never turns over (MK1)") {
    struct Blow { const char* who; const char* input; };
    for (const Blow& b : {Blow{"murdock", "D2"}, Blow{"murdock", "D4"}, Blow{"twinblast", "D2"}}) {
        Fight fight(kombat(), b.who, b.who, 105);
        const Fighter& body = fight.fighter(1);
        const std::string flight = body.data().juggle.flight(b.input[1] == '4').clip;   // a sweep: face down
        auto above = [&](const char* part) {   // cm the part is over the hips
            const ClipInfo& c = kombat().clip(body.anim().clip);
            return c.heightAt(part, body.anim().time) - c.heightAt("pelvis", body.anim().time);
        };
        double head = 0.0, feet = 0.0;
        bool flew = false, landed = false;
        for (int f = 0; f < 160 && !landed; ++f) {
            FrameInput in;
            if (f == 10) {
                in.y = -1;
                in.held = b.input[1] == '2' ? kButton2 : kButton4;
            }
            fight.step(in, {});
            if (body.juggled() && body.anim().clip == flight) {
                flew = true;
                head = above("head");
                feet = std::min(above("foot_l"), above("foot_r"));
            }
            landed = flew && body.lying();
        }
        CHECK(landed);
        CHECK(head > 15.0);    // both ends above the hips as they touch the floor
        CHECK(feet > 15.0);
    }
}

TEST("fight: a body comes down a step away, or knocked right away if no blow can follow, wherever the attacker's move carries it") {
    // a launcher, a sweep, a kick that steps back, a kick that flies forward after the body, and the others' own
    struct Blow { const char* who; std::vector<std::pair<int, std::string>> presses; bool away; };
    const std::vector<Blow> blows = {
        {"murdock", {{10, "D2"}}, true},
        {"murdock", {{10, "D4"}}, false},
        {"murdock", {{10, "B4"}, {20, "3"}}, false},
        {"murdock", {{10, "B"}, {11, "F"}, {12, "F4"}}, true},
        {"twinblast", {{10, "D2"}}, true},
        {"twinblast", {{10, "D"}, {11, "B"}, {12, "B2"}}, true},
    };
    for (const Blow& b : blows) {
        Fight fight(kombat(), b.who, b.who, 105);
        const Fighter& body = fight.fighter(1);
        bool flew = false, up = false;
        for (int f = 0; f < 300 && !up; ++f) {
            FrameInput in;
            for (const auto& [at, keys] : b.presses) {
                if (f != at) continue;
                for (char k : keys) {
                    if (k == 'D') in.y = -1;
                    else if (k == 'B') in.x = -1;
                    else if (k == 'F') in.x = 1;
                    else in.held = k == '2' ? kButton2 : k == '3' ? kButton3 : kButton4;
                }
            }
            fight.step(in, {});
            flew = flew || body.juggled();
            up = flew && !body.juggled() && !body.lying();
        }
        CHECK(up);
        const double apart = std::abs(body.x() - fight.fighter(0).x());
        if (b.away ? apart < 240.0 || apart > 345.0 : apart < 120.0 || apart > 190.0)
            std::cout << "    " << b.who << " " << b.presses.back().second << " " << apart << " cm apart\n";
        CHECK(apart > (b.away ? 240.0 : 120.0));   // beside it, not on it
        CHECK(apart < (b.away ? 345.0 : 190.0));   // ... where a blow reaches it without a dash
    }
}

TEST("fight: the move decides whether a body flies face up or face down, not how it was before (MK1)") {
    struct Blow { const char* who; std::vector<std::string> presses; bool down; };
    const std::vector<Blow> blows = {
        {"murdock", {"D2"}, false},             // to the chin: thrown back
        {"murdock", {"D4"}, true},              // the legs taken away
        {"murdock", {"B4", "3"}, true},         // into the belly: folded over the foot
        {"murdock", {"B1", "1", "1", "2", "4"}, true},   // the next blow turns it over ...
        {"murdock", {"B4", "3", "1"}, false},   // ... either way
        {"twinblast", {"D2"}, false},
        {"twinblast", {"3", "3", "2", "4"}, true},
    };
    for (const Blow& b : blows) {
        Fight fight(kombat(), b.who, b.who, 105);
        const Fighter& body = fight.fighter(1);
        int dealt = 0, hp = body.health(), pressed = 0, next = 10;
        bool flew = false;
        for (int f = 0; f < 400 ; ++f) {
            FrameInput in;
            if (pressed < static_cast<int>(b.presses.size()) && f == next) {
                for (char k : b.presses[pressed]) {
                    if (k == 'D') in.y = -1;
                    else if (k == 'B') in.x = -1;
                    else in.held = k == '1' ? kButton1 : k == '2' ? kButton2 : k == '3' ? kButton3 : kButton4;
                }
                ++pressed;
                next = 100000;
            }
            fight.step(in, {});
            if (body.health() < hp) {
                hp = body.health();
                ++dealt;
                next = f + 8;
            }
            const std::string clip = body.anim().clip;
            if (dealt == static_cast<int>(b.presses.size()) && body.juggled() &&
                (clip == body.data().juggle.faceUp.clip || clip == body.data().juggle.faceDown.clip)) {
                flew = true;
                CHECK(clip == body.data().juggle.flight(b.down).clip);
            }
            if (flew && body.lying()) break;
        }
        CHECK_EQ(dealt, static_cast<int>(b.presses.size()));
        CHECK(flew);
        CHECK(body.lying());
        CHECK(body.anim().clip == body.data().juggle.flight(b.down).landing.clip);
        // and it gets up from its back or from its belly
        for (int f = 0; f < 60; ++f) fight.step({}, {});
        CHECK(body.anim().clip == body.data().juggle.flight(b.down).rise.clip);
    }
}

TEST("fight: a blow drives both fighters as far as MK11's do, and only one at the head snaps the head back") {
    const FightRules& r = kombat().rules();
    CHECK(r.lunge >= 40.0);
    // one blow from a step away: the attacker comes forward, the body is driven well back, fast at first
    Fight fight(kombat(), "murdock", "murdock", 140.0);
    FrameInput jab;
    jab.held = kButton1;
    const double from = fight.fighter(0).x();
    int f = 0;
    for (; f < 40 && std::string(fight.fighter(1).stateName()) != "hitstun"; ++f) fight.step(f == 0 ? jab : FrameInput{}, {});
    CHECK_EQ(std::string(fight.fighter(1).stateName()), std::string("hitstun"));
    CHECK(std::abs(fight.fighter(0).x() - from) > 40.0);
    const double stood = fight.fighter(1).x();
    double early = 0.0;
    for (int i = 0; i < 24; ++i) {
        fight.step({}, {});
        if (i == 9) early = std::abs(fight.fighter(1).x() - stood);
    }
    const double driven = std::abs(fight.fighter(1).x() - stood);
    CHECK(driven > 35.0);
    CHECK(early > 0.5 * driven);

    HitInfo h;
    h.height = Height::High;
    h.reaction = "head";
    CHECK_EQ(h.reactionAt(150.0, false), std::string("head"));
    CHECK_EQ(h.reactionAt(115.0, false), std::string("body"));
    CHECK_EQ(h.reactionAt(100.0, true), std::string("head"));   // (a crouching body's head is lower)
    h.reaction = "side_l";
    h.height = Height::Mid;
    CHECK_EQ(h.reactionAt(135.0, false), std::string("body_l"));
    h.reaction = "knockdown";
    CHECK_EQ(h.reactionAt(100.0, false), std::string("knockdown"));
}
