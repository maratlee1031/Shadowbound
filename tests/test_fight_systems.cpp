// Frank's Mortal Kombat systems: strings, juggles that stay in reach, specials and their cancels,
// enhanced specials, throws, the fatal blow, jumps and dashes.
#include <algorithm>
#include <cmath>
#include <iostream>
#include <string>
#include <vector>

#include "TestFramework.h"
#include "fight/Fight.h"
#include "fight/KombatData.h"

using namespace sd::fight;

namespace {

const KombatLibrary& kombat() {
    static KombatLibrary lib = KombatLibrary::fromFiles(std::string(SD_DATA_DIR) + "/kombat.json",
                                                        std::string(SD_DATA_DIR) + "/kombat_clips.json");
    return lib;
}

// Frank against a Frank that stands still (or holds what `right` says), recording what happens
struct Arena : FightListener {
    Fight fight;
    std::vector<FightEvent> events;
    FrameInput right;
    int maxCombo = 0;
    double maxHeight = 0.0;

    explicit Arena(double distance) : fight(kombat(), "frank", "frank", distance) { fight.addListener(this); }
    void onFightEvent(const FightEvent& e) override {
        events.push_back(e);
        if (e.type != FightEvent::Type::Block) maxCombo = std::max(maxCombo, e.combo);
    }
    void step(const FrameInput& left) {
        fight.step(left, right);
        maxHeight = std::max(maxHeight, fight.fighter(1).bodyHeight() * (fight.fighter(1).airborne() ? 1 : 0));
    }
    void wait(int frames) { for (int i = 0; i < frames; ++i) step({}); }
    static FrameInput stick(char d) {
        FrameInput in;   // the left fighter faces right: B is left
        in.x = (d == 'F' || d == '3' || d == '9') ? 1 : (d == 'B' || d == '1' || d == '7') ? -1 : 0;
        in.y = (d == 'D' || d == '1' || d == '3') ? -1 : (d == 'U' || d == '7' || d == '9') ? 1 : 0;
        return in;
    }
    // holds directions one frame each (a motion), e.g. "BF"
    void motion(const std::string& dirs) {
        for (char d : dirs) step(stick(d));
    }
    // presses an input like "2", "B1" or "D2" for one frame
    void press(const std::string& input, std::uint8_t extra = 0) {
        FrameInput in = input.size() > 1 ? stick(input[0]) : FrameInput{};
        char b = input.back();
        in.held = static_cast<std::uint8_t>(extra | (b == '1' ? kButton1 : b == '2' ? kButton2 : b == '3' ? kButton3 : kButton4));
        step(in);
        in.held = 0;
        step(in);
    }
    void pressButtons(std::uint8_t buttons, int dirX = 0) {
        FrameInput in;
        in.x = dirX;
        in.held = buttons;
        step(in);
        step({});
    }
    // a string the way a player does it: each input a few frames after the attack before came out
    void presses(const std::vector<std::string>& inputs) {
        for (const std::string& in : inputs) {
            std::uint32_t serial = fight.fighter(0).anim().serial;
            press(in);
            for (int i = 0; i < 60 && fight.fighter(0).anim().serial == serial; ++i) wait(1);
            wait(6);
        }
    }
    int count(FightEvent::Type t) const {
        return static_cast<int>(std::count_if(events.begin(), events.end(), [t](const FightEvent& e) { return e.type == t; }));
    }
    int landed() const {
        return static_cast<int>(std::count_if(events.begin(), events.end(), [](const FightEvent& e) {
            return e.type == FightEvent::Type::Hit || e.type == FightEvent::Type::Launch || e.type == FightEvent::Type::Knockdown;
        }));
    }
    std::string leftClip() const { return fight.fighter(0).anim().clip; }
};

}  // namespace

TEST("systems: every Frank string lands in full from close and mid range") {
    for (const KomboString& str : kombat().character("frank").strings) {
        for (double distance : {90.0, 105.0}) {
            Arena a(distance);
            std::vector<std::string> inputs;
            for (const StringStep& st : str.steps) inputs.push_back(st.input);
            a.presses(inputs);
            a.wait(80);
            if (a.landed() < static_cast<int>(inputs.size()))
                std::cout << "    " << str.name << " from " << distance << " cm: " << a.landed() << " of " << inputs.size() << "\n";
            CHECK(a.landed() >= static_cast<int>(inputs.size()));   // (a multi-hit step lands more than once)
        }
    }
}

TEST("systems: a juggle never lifts the body above the launch, and blows only land at its height") {
    Arena alone(110);   // the launch by itself: how high it goes
    alone.presses({"3", "2", "2"});
    alone.wait(80);
    double launchPeak = alone.maxHeight;

    Arena a(110);       // the same launch, juggled
    a.presses({"3", "2", "2"});
    for (int i = 0; i < 30 && !a.fight.fighter(1).airborne(); ++i) a.wait(1);
    CHECK(a.fight.fighter(1).airborne());
    a.presses({"1", "1", "2"});
    a.wait(120);
    std::cout << "    juggle: " << a.maxCombo << " hits, launch peak " << static_cast<int>(launchPeak)
              << " cm, highest while juggled " << static_cast<int>(a.maxHeight) << " cm\n";
    CHECK(a.maxHeight <= launchPeak + 1.0);
    CHECK(a.maxCombo >= 4);
}

TEST("systems: back, forward + 2 is the rush punch special; a jab that hits cancels into it") {
    Arena a(150);
    a.motion("BF");
    a.press("F2");
    a.wait(2);
    CHECK_EQ(a.leftClip(), std::string("Frank_FS3_Combo04_3"));

    Arena c(110);
    c.press("1");
    c.wait(5);
    c.motion("BF");
    c.press("F2");
    c.wait(60);
    CHECK_EQ(c.landed(), 2);
    CHECK_EQ(c.maxCombo, 2);
}

TEST("systems: 擋 during a special's wind-up enhances it for a bar of meter") {
    Arena a(130);
    a.fight.fighter(0).addMeter(Fighter::kBar);
    a.motion("BF");
    a.press("F2");
    a.pressButtons(kBlock, 1);
    a.wait(60);
    CHECK_EQ(a.fight.fighter(0).meter() < Fighter::kBar, true);
    CHECK(a.fight.fighter(1).airborne() || std::string(a.fight.fighter(1).stateName()) == "knockdown");   // the enhanced one launches

    Arena b(130);   // no meter: plain
    b.motion("BF");
    b.press("F2");
    b.pressButtons(kBlock, 1);
    b.wait(60);
    CHECK_EQ(b.count(FightEvent::Type::Launch), 0);
}

TEST("systems: a throw takes a standing opponent in range and floors it; out of range it misses") {
    Arena a(100);
    a.pressButtons(kThrow);
    a.wait(10);
    CHECK_EQ(a.count(FightEvent::Type::Throw), 1);
    CHECK(a.fight.fighter(1).pairedVictim());   // the one thrown
    CHECK(!a.fight.fighter(0).pairedVictim());
    a.wait(200);
    int thrown = 0;   // every blow of the throw
    for (const auto& h : kombat().character("frank").throwForward.hits) thrown += h.second;
    CHECK_EQ(a.fight.fighter(1).health(), 1000 - thrown);
    CHECK(a.fight.fighter(1).lying() || a.fight.fighter(1).canAct());

    Arena m(320);
    m.pressButtons(kThrow);
    m.wait(10);
    CHECK_EQ(m.count(FightEvent::Type::Throw), 0);
    CHECK_EQ(std::string(m.fight.fighter(0).stateName()), std::string("whiff"));
}

TEST("systems: the fatal blow only below 30% health, once, and it hits hard") {
    Arena a(150);
    a.pressButtons(kBlock | kStance);
    a.wait(40);
    CHECK_EQ(a.count(FightEvent::Type::FatalBlow), 0);   // full health: not yet

    Arena b(150);
    b.fight.fighter(0).takeDamage(750);
    CHECK(b.fight.fighter(0).fatalBlowReady());
    b.pressButtons(kBlock | kStance);
    b.wait(320);
    CHECK_EQ(b.count(FightEvent::Type::FatalBlow), 1);
    CHECK_EQ(b.fight.fighter(1).health(), 1000 - 330);
    CHECK(!b.fight.fighter(0).fatalBlowReady());   // used up
}

TEST("systems: a forward jump carries the fighter forward through the air; a jump kick lands") {
    Arena a(400);
    double x0 = a.fight.fighter(0).x();
    a.step(Arena::stick('9'));
    bool flew = false;
    for (int i = 0; i < 50; ++i) { a.step({}); flew |= a.fight.fighter(0).airborne(); }
    CHECK(flew);
    CHECK(a.fight.fighter(0).x() - x0 > 150.0);

    Arena k(260);
    k.step(Arena::stick('9'));
    double prev = 0.0;   // a jump-in kick comes on the way down, as the jump nears the other fighter
    for (int i = 0; i < 60; ++i) {
        k.wait(1);
        double h = k.fight.fighter(0).bodyHeight();
        if (k.fight.fighter(0).airborne() && h < prev && h < 240.0) break;
        prev = h;
    }
    k.press("3");
    k.wait(60);
    CHECK_EQ(k.landed(), 1);
}

TEST("systems: forward twice dashes in; back twice dashes out") {
    Arena a(400);
    double x0 = a.fight.fighter(0).x();
    a.motion("F5F");
    a.wait(25);
    CHECK(a.fight.fighter(0).x() - x0 > 70.0);
    Arena b(200);
    double y0 = b.fight.fighter(0).x();
    b.motion("B5B");
    b.wait(25);
    CHECK(y0 - b.fight.fighter(0).x() > 50.0);
}

TEST("systems: MK1 air kombo: an uppercut jump-cancels after the body, punch, punch, and the slam is filmed close") {
    Arena a(100);
    a.press("D2");                       // the uppercut launches
    a.wait(4);
    for (int i = 0; i < 8; ++i) a.step(Arena::stick('9'));   // up-forward: jump after it
    for (int i = 0; i < 30 && !a.fight.fighter(0).airborne(); ++i) a.wait(1);   // the cancel comes in the launcher's recovery
    CHECK(a.fight.fighter(0).airborne());
    a.wait(6);
    a.pressButtons(kButton1);
    a.wait(14);
    a.pressButtons(kButton2);
    a.wait(14);
    FrameInput slam = Arena::stick('D');
    slam.held = kButton1;
    a.step(slam);
    a.wait(40);
    CHECK(a.landed() >= 4);
    int closeups = 0;
    for (const FightEvent& e : a.events) closeups += e.closeup ? 1 : 0;
    CHECK_EQ(closeups, 1);               // only the slam ("always"); the uppercut was no Kounter
}

TEST("systems: a close-up comes only with its condition, and adds no damage (MK1 has no Krushing Blows)") {
    Arena plain(100);
    plain.press("D2");
    plain.wait(30);
    CHECK(plain.landed() >= 1);
    for (const FightEvent& e : plain.events) CHECK(!e.closeup);   // the uppercut's close-up needs a Kounter
    CHECK_EQ(1000 - plain.fight.fighter(1).health(), kombat().character("frank").attack("uppercut")->hit.damage);
}
