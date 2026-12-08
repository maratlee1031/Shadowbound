// The frame-by-frame fight (src/fight): frame data, strings, blocking, juggles, spacing, hit stop.
#include <cmath>
#include <iostream>
#include <string>
#include <vector>

#include "TestFramework.h"
#include "fight/Fight.h"
#include "fight/FighterStates.h"
#include "fight/KombatData.h"

using namespace sd::fight;

namespace {

const KombatLibrary& kombat() {
    static KombatLibrary lib = KombatLibrary::fromFiles(std::string(SD_DATA_DIR) + "/kombat.json",
                                                        std::string(SD_DATA_DIR) + "/kombat_clips.json");
    return lib;
}

// Runs a boxer against a boxer and records what happens
struct Sim : FightListener {
    Fight fight;
    std::vector<FightEvent> events;
    FrameInput right;              // what the right fighter holds the whole time
    int maxCombo = 0;
    double maxHeight = 0.0;
    int firstHitFrame = -1;

    explicit Sim(double distance) : fight(kombat(), "boxer", "boxer", distance) { fight.addListener(this); }
    void onFightEvent(const FightEvent& e) override {
        events.push_back(e);
        if (e.type != FightEvent::Type::Block) {
            maxCombo = std::max(maxCombo, e.combo);
            if (firstHitFrame < 0) firstHitFrame = fight.frame();
        }
    }
    void step(const FrameInput& left) {
        fight.step(left, right);
        maxHeight = std::max(maxHeight, fight.fighter(1).y());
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

TEST("fight: an attack's clip is fitted to its frame data") {
    const AttackData& jab = *kombat().character("boxer").attack("c1_1");
    CHECK(std::abs(jab.clipTimeAt(0, -1.0) - jab.windupStart()) < 1e-9);
    CHECK(std::abs(jab.clipTimeAt(jab.startup, -1.0) - jab.hit.time) < 1e-9);    // the blow on the first live frame
    // the wind-up plays at most startupRate times as fast: the slow start of the clip is cut instead
    CHECK((jab.hit.time - jab.windupStart()) / (jab.startup * kFrameTime) <= jab.startupRate + 1e-9);
    // the follow-through plays at recoveryRate (slower than the clip), not fast-forwarded to the clip's end
    double a = jab.clipTimeAt(jab.startup + jab.active + 1, -1.0), b = jab.clipTimeAt(jab.startup + jab.active + 2, -1.0);
    CHECK(std::abs((b - a) - kFrameTime * jab.recoveryRate) < 1e-9);
    CHECK(jab.startupFrom(0.15) < jab.startup);   // a string skips part of the wind-up
    CHECK(jab.hit.reach > 90.0);                  // measured from the clip: the right fist ~1 m ahead
}

TEST("fight: a jab lands on its first live frame and the defender reels") {
    Sim s(150);
    s.press("1");
    s.wait(10);
    const AttackData& jab = *kombat().character("boxer").attack("c1_1");
    CHECK_EQ(s.firstHitFrame, jab.startup + 1);   // pressed on frame 1
    CHECK_EQ(s.landed(), 1);
    CHECK_EQ(s.fight.fighter(1).health(), 1000 - jab.hit.damage);
    CHECK_EQ(std::string(s.fight.fighter(1).stateName()), std::string("hitstun"));
}

TEST("fight: an attack out of reach whiffs") {
    Sim s(450);
    s.press("1");
    s.wait(40);
    CHECK_EQ(static_cast<int>(s.events.size()), 0);
}

TEST("fight: holding block stops the blow; a high blow passes over a crouch") {
    Sim s(150);
    s.right.held = kBlock;
    s.wait(3);
    s.press("1");
    s.wait(12);
    CHECK_EQ(s.count(FightEvent::Type::Block), 1);
    CHECK_EQ(s.fight.fighter(1).health(), 1000);

    Sim c(150);
    c.right.y = -1;   // crouching
    c.wait(3);
    c.press("1");     // the jab is high
    c.wait(30);
    CHECK_EQ(static_cast<int>(c.events.size()), 0);
}

TEST("fight: the 1,1,2 string lands every blow as one combo, later blows scaled down") {
    Sim s(150);
    s.presses({"1", "1", "2"});
    s.wait(60);
    CHECK_EQ(s.landed(), 3);
    CHECK_EQ(s.maxCombo, 3);
    const AttackData& last = *kombat().character("boxer").attack("c1_3");
    CHECK(s.events.back().damage < last.hit.damage);
}

TEST("fight: every string lands in full from close and from mid range") {
    for (const KomboString& str : kombat().character("boxer").strings) {
        for (double distance : {100.0, 125.0}) {
            Sim s(distance);
            std::vector<std::string> inputs;
            for (const StringStep& st : str.steps) inputs.push_back(st.input);
            s.presses(inputs);
            s.wait(80);
            if (s.landed() != static_cast<int>(inputs.size()))
                std::cout << "    " << str.name << " from " << distance << " cm: " << s.landed() << " of " << inputs.size() << "\n";
            CHECK_EQ(s.landed(), static_cast<int>(inputs.size()));
        }
    }
}

TEST("fight: a launcher sends the defender up and blows in the air juggle it") {
    Sim s(110);
    s.presses({"B1", "1", "1", "2"});
    for (int i = 0; i < 40 && !s.fight.fighter(1).airborne(); ++i) s.wait(1);
    CHECK(s.fight.fighter(1).airborne());
    CHECK(s.fight.fighter(1).juggled());
    s.wait(6);
    s.presses({"1", "1", "2"});   // the 1,1,2 string under the falling body
    s.wait(120);
    CHECK(s.maxHeight > 60.0);
    CHECK(s.maxCombo >= 6);
    std::cout << "    juggle: " << s.maxCombo << " hits, up to " << static_cast<int>(s.maxHeight) << " cm\n";
}

TEST("fight: the knockdown string floors the defender, who gets up later") {
    Sim s(150);
    s.presses({"2", "1", "2", "1"});
    s.wait(30);
    CHECK_EQ(s.count(FightEvent::Type::Knockdown), 1);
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
    Sim s(150);
    s.press("1");
    while (s.events.empty()) s.wait(1);
    double t = s.fight.fighter(0).anim().time;
    int stop = s.events.back().hitstop;
    CHECK(stop > 0);
    s.wait(stop);
    CHECK(std::abs(s.fight.fighter(0).anim().time - t) < 1e-9);   // frozen
    s.wait(1);
    CHECK(s.fight.fighter(0).anim().time > t);                    // moving again
}

TEST("fight: a character with a base borrows the base's moves in its own body") {
    const CharacterData& frank = kombat().character("frank");
    const CharacterData& yin = kombat().character("yin");
    CHECK(yin.base == "frank" && frank.base.empty());
    CHECK(yin.attacks.size() == frank.attacks.size() && yin.buttons == frank.buttons);
    CHECK(yin.animFolder == frank.animFolder && yin.idle.clip == frank.idle.clip);
    CHECK(yin.mesh != frank.mesh && yin.meshScale == 1.0);
    CHECK(kombat().character("revenant").meshScale < 1.0);
    // its own weapon is left out of the model (the borrowed moves are bare-handed); the base's own list is not borrowed
    CHECK(kombat().character("countess").hideMaterials == std::vector<std::string>{"Sword"});
    CHECK((frank.hideMaterials == std::vector<std::string>{"Weapon", "Gun"}));
    CHECK((kombat().character("aurora").hideMaterials == std::vector<std::string>{"m13_sword", "M13_Weapons"}));
    // other looks: a model each, with more parts left out where its weapon is named differently
    CHECK(yin.skins.size() == 2);
    CHECK(yin.skins[0].name == "Crypt Goddess");
    CHECK(yin.skins[0].mesh.find("Yin_CryptGoddess") != std::string::npos);
    CHECK((yin.skins[0].hideMaterials == std::vector<std::string>{"M06_Weapon", "Decos", "badagebelt"}));
    CHECK(yin.skins[1].hideMaterials.empty());
    CHECK(frank.skins.size() == 7 && kombat().character("boxer").skins.empty());
    Fight f(kombat(), "yin", "aurora", 200);   // fights like Frank against Frank
    for (int i = 0; i < 30; ++i) f.step(FrameInput{}, FrameInput{});
    CHECK(f.fighter(0).health() == frank.health);
}

namespace {

// Frank against Frank, the right one out of health and left standing dazed (EXECUTION)
struct ExecutionSim : FightListener {
    Fight fight;
    std::vector<FightEvent> events;
    explicit ExecutionSim(double distance, bool executable = true) : fight(kombat(), "frank", "frank", distance) {
        fight.addListener(this);
        fight.fighter(1).setExecutable(executable);
        fight.fighter(1).takeDamage(fight.fighter(1).health());
        for (int f = 0; f < 120 && !fight.fighter(1).dazed(); ++f) fight.step({}, {});
    }
    void onFightEvent(const FightEvent& e) override { events.push_back(e); }
    bool fatality() const {
        for (const FightEvent& e : events)
            if (e.type == FightEvent::Type::Fatality) return true;
        return false;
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
    CHECK(early.fight.fighter(1).dazed());
    early.pressX(20);   // too soon: dropped
    CHECK(!early.fatality());

    ExecutionSim far(600.0);
    far.pressX(Fighter::kExecutionDelay + 5);
    CHECK(far.fatality());
    CHECK(far.fight.fighter(1).finished());
}

TEST("fight: blows do not touch a fighter waiting for its EXECUTION") {
    ExecutionSim sim(120.0);
    for (int f = 0; f < 200; ++f) {
        FrameInput in;
        if (f % 20 == 0) in.held = kButton1;
        sim.fight.step(in, {});
    }
    int hits = 0;
    for (const FightEvent& e : sim.events) hits += e.type == FightEvent::Type::Hit || e.type == FightEvent::Type::KO;
    CHECK_EQ(hits, 0);
    CHECK(sim.fight.fighter(1).dazed());
}

TEST("fight: a daze with no EXECUTION (a round that does not decide the match) is not executed") {
    ExecutionSim sim(150.0, false);
    sim.pressX(Fighter::kExecutionDelay + 5);
    CHECK(!sim.fatality());
}

TEST("fight: a hit snaps into its pose, holds it, then jolts back (MK1's rhythm)") {
    Fight fight(kombat(), "frank", "frank", 110.0);
    const AnimRef& head = fight.fighter(1).data().reactions.at("head");
    FrameInput jab;
    jab.held = kButton1;
    double before = fight.fighter(1).x();
    int f = 0;
    for (; f < 40 && std::string(fight.fighter(1).stateName()) != "hitstun"; ++f) {
        before = fight.fighter(1).x();
        fight.step(f == 0 ? jab : FrameInput{}, {});
    }
    CHECK_EQ(std::string(fight.fighter(1).stateName()), std::string("hitstun"));
    // the contact frame: already in the blow's pose (not its first frame) and shoved back
    CHECK(fight.fighter(1).anim().time > head.from + 2 * kFrameTime);
    CHECK(fight.fighter(1).x() - before > 8.0);
    // then: still while the blow sinks in, a fast jolt back, and hardly any more after it
    std::vector<double> step;
    double x = fight.fighter(1).x();
    for (int i = 0; i < 16; ++i) {
        fight.step({}, {});
        step.push_back(fight.fighter(1).x() - x);
        x = fight.fighter(1).x();
    }
    int hold = HitstunState::kHold;   // the hit stop and the hold together
    double held = 0.0, jolt = 0.0, after = 0.0;
    for (int i = 0; i < hold - 1; ++i) held += step[static_cast<std::size_t>(i)];
    for (int i = hold - 1; i < hold - 1 + HitstunState::kJolt; ++i) jolt += step[static_cast<std::size_t>(i)];
    for (int i = hold - 1 + HitstunState::kJolt; i < 16; ++i) after = std::max(after, step[static_cast<std::size_t>(i)]);
    CHECK(held < 3.0);
    CHECK(jolt > 10.0);
    CHECK(after < jolt / HitstunState::kJolt);
}
