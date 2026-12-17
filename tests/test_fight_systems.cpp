// Murdock's Mortal Kombat systems: strings, juggles that stay in reach, specials and their cancels,
// enhanced specials, throws and breaking them off, the fatal blow, jumps and dashes.
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "TestFramework.h"
#include "fight/Fight.h"
#include "fight/KombatData.h"
#include "util/Json.h"

using namespace sd::fight;

namespace {

const KombatLibrary& kombat() {
    static KombatLibrary lib = KombatLibrary::fromFiles(std::string(SD_DATA_DIR) + "/kombat.json",
                                                        std::string(SD_DATA_DIR) + "/kombat_clips.json");
    return lib;
}

// two bodies that stand close (their pushboxes all but touching): every first blow reaches the other
constexpr double kClose = 80.0;

// Murdock (or another character) against a Murdock that stands still (or holds what `right` says), recording what happens
struct Arena : FightListener {
    Fight fight;
    std::vector<FightEvent> events;
    FrameInput right;
    int maxCombo = 0;
    double maxHeight = 0.0;

    explicit Arena(double distance, const std::string& left = "murdock", const KombatLibrary& lib = kombat())
        : fight(lib, left, "murdock", distance) {
        fight.addListener(this);
    }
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

TEST("systems: every Murdock string lands in full from close and mid range") {
    for (const KomboString& str : kombat().character("murdock").strings) {
        for (double distance : {kClose, kClose + 10.0}) {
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

TEST("systems: a juggle hardly lifts the body above the launch") {
    Arena alone(kClose);   // the launch by itself: how high it goes
    alone.presses({"B1", "1", "1", "2"});
    alone.wait(80);
    const double launchPeak = alone.maxHeight;

    Arena a(kClose);       // the same launch, juggled
    a.presses({"B1", "1", "1", "2"});
    for (int i = 0; i < 30 && !a.fight.fighter(1).airborne(); ++i) a.wait(1);
    CHECK(a.fight.fighter(1).airborne());
    a.presses({"1", "1"});
    a.wait(120);
    std::cout << "    juggle: " << a.maxCombo << " hits, launch peak " << static_cast<int>(launchPeak)
              << " cm, highest while juggled " << static_cast<int>(a.maxHeight) << " cm\n";
    CHECK(a.maxHeight <= launchPeak + 30.0);   // (the blow that knocks it away throws it up a little)
    CHECK_EQ(a.maxCombo, 6);   // the string's four and two more
}

TEST("systems: back, forward + 2 is the rush punch special; a jab that hits cancels into it") {
    Arena a(150);
    a.motion("BF");
    a.press("F2");
    a.wait(2);
    CHECK_EQ(a.leftClip(), std::string("Frank_FS3_Combo04_3"));

    Arena c(kClose);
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
    Arena a(kClose);
    a.pressButtons(kThrow);
    a.wait(10);
    CHECK_EQ(a.count(FightEvent::Type::Throw), 1);
    CHECK(a.fight.fighter(1).pairedVictim());   // the one thrown
    CHECK(!a.fight.fighter(0).pairedVictim());
    a.wait(200);
    int thrown = 0;   // every blow of the throw
    for (const auto& h : kombat().character("murdock").throwForward.hits) thrown += h.second;
    CHECK_EQ(a.fight.fighter(1).health(), 1000 - thrown);
    CHECK(a.fight.fighter(1).lying() || a.fight.fighter(1).canAct());

    Arena m(320);
    m.pressButtons(kThrow);
    m.wait(10);
    CHECK_EQ(m.count(FightEvent::Type::Throw), 0);
    CHECK_EQ(std::string(m.fight.fighter(0).stateName()), std::string("whiff"));
}

TEST("systems: a throw recorded on the victim's back takes it turned away, from where the recording has it") {
    auto read = [](const std::string& name) {
        std::ifstream file(std::string(SD_DATA_DIR) + name);
        std::stringstream all;
        all << file.rdbuf();
        return all.str();
    };
    std::string text = read("/kombat.json");
    const std::string key = "\"throw_forward\": {";   // (the first one: Murdock's)
    text.insert(text.find(key) + key.size(), "\"fromBehind\": true, ");
    const KombatLibrary lib = KombatLibrary::load(sd::JsonValue::parse(text), sd::JsonValue::parse(read("/kombat_clips.json")));
    const Paired& grab = lib.character("murdock").throwForward;
    CHECK(grab.fromBehind);
    Fight fight(lib, "murdock", "murdock", 100);
    FrameInput in;
    in.held = kThrow;
    fight.step(in, {});
    for (int i = 0; i < 20 && !fight.fighter(1).pairedVictim(); ++i) fight.step({}, {});
    CHECK(fight.fighter(1).pairedVictim());
    CHECK_EQ(fight.fighter(1).facing(), fight.fighter(0).facing());
}

TEST("systems: a special launches open only when it is enhanced") {
    for (const bool bar : {false, true}) {   // down, back + 4: the flip kick, a launcher both ways
        Arena a(kClose);
        if (bar) a.fight.fighter(0).addMeter(Fighter::kBar);
        a.step(Arena::stick('D'));
        a.step(Arena::stick('1'));
        a.press("B4");
        a.pressButtons(kBlock);
        for (int i = 0; i < 60 && !a.fight.fighter(1).juggled(); ++i) a.wait(1);
        CHECK_EQ(a.count(FightEvent::Type::Launch), 1);
        CHECK_EQ(a.fight.fighter(1).untouchable(), !bar);
    }
}

TEST("systems: throw pressed just after the grab breaks it off, and both stagger apart") {
    const int window = kombat().rules().throwEscape;
    auto grabbed = [](Arena& a) {   // till the throw has taken hold
        a.pressButtons(kThrow);
        for (int i = 0; i < 20 && a.count(FightEvent::Type::Throw) == 0; ++i) a.wait(1);
        CHECK(a.fight.fighter(1).canEscape());
    };
    Arena a(kClose);
    grabbed(a);
    a.wait(window - 2);
    a.right.held = kThrow;
    a.wait(1);
    a.right.held = 0;
    CHECK_EQ(a.count(FightEvent::Type::ThrowEscape), 1);
    CHECK_EQ(a.fight.fighter(1).health(), 1000);
    for (int i = 0; i < 2; ++i) CHECK_EQ(std::string(a.fight.fighter(i).stateName()), std::string("throw_break"));
    const double apart = a.fight.fighter(1).x() - a.fight.fighter(0).x();
    int first = -1, second = -1;   // neither is free before the other
    for (int f = 0; f < 80 && (first < 0 || second < 0); ++f) {
        a.wait(1);
        if (first < 0 && a.fight.fighter(0).canAct()) first = f;
        if (second < 0 && a.fight.fighter(1).canAct()) second = f;
    }
    CHECK(first >= 0 && first == second);
    CHECK(a.fight.fighter(1).x() - a.fight.fighter(0).x() > apart + 40.0);

    Arena late(kClose);   // too late: thrown
    grabbed(late);
    late.wait(window + 2);
    CHECK(!late.fight.fighter(1).canEscape());
    late.right.held = kThrow;
    late.wait(1);
    late.right.held = 0;
    late.wait(200);
    CHECK_EQ(late.count(FightEvent::Type::ThrowEscape), 0);
    CHECK(late.fight.fighter(1).health() < 1000);
}

TEST("systems: two throws at once: neither gets hold") {
    Arena a(kClose);
    a.right.held = kThrow;
    a.pressButtons(kThrow);
    a.right.held = 0;
    a.wait(20);
    CHECK_EQ(a.count(FightEvent::Type::Throw), 0);
    CHECK_EQ(a.count(FightEvent::Type::ThrowEscape), 1);
    CHECK_EQ(a.fight.fighter(0).health(), 1000);
    CHECK_EQ(a.fight.fighter(1).health(), 1000);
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

TEST("systems: nobody jumps after a launched body") {
    Arena a(kClose);
    a.press("D2");
    a.wait(4);
    for (int i = 0; i < 8; ++i) a.step(Arena::stick('9'));
    bool leapt = false;
    for (int i = 0; i < 12; ++i) { a.wait(1); leapt |= a.fight.fighter(0).airborne(); }
    CHECK_EQ(a.count(FightEvent::Type::Launch), 1);
    CHECK(!leapt);
    a.wait(160);
    CHECK_EQ(a.landed(), 1);
    CHECK(a.fight.fighter(1).canAct());   // knocked down, and up again
}

TEST("systems: every special of the fighters besides Murdock lands all its blows, and enhanced it launches or knocks down") {
    for (const std::string who : {"twinblast", "oni", "aurora", "knight", "monk", "countess"}) {
        const CharacterData& ch = kombat().character(who);
        CHECK_EQ(ch.specials.size(), std::size_t(5));
        for (const Special& special : ch.specials) {
            for (bool enhanced : {false, true}) {
                Arena a(kClose, who);
                a.fight.fighter(0).addMeter(100);
                std::string dirs;
                for (int d : special.motion) dirs += d == 6 ? 'F' : d == 4 ? 'B' : 'D';
                a.motion(dirs);
                a.press(special.button);
                for (int i = 0; enhanced && i < 4; ++i) a.pressButtons(kBlock);
                a.wait(120);
                const AttackData* move = ch.attack(special.attack);
                if (enhanced) move = ch.attack(move->enhanced);
                CHECK(move != nullptr && !a.events.empty());
                CHECK_EQ(a.events.back().attack, move->id);
                if (a.landed() != 1 + static_cast<int>(move->more.size()))
                    std::cout << "    " << who << " " << move->id << ": " << a.landed() << " of " << 1 + move->more.size() << "\n";
                CHECK_EQ(a.landed(), 1 + static_cast<int>(move->more.size()));
                const FightEvent::Type last = a.events.back().type;
                if (enhanced) CHECK(last == FightEvent::Type::Launch || last == FightEvent::Type::Knockdown);
            }
        }
    }
}

TEST("systems: the knight's counter catches a blow on the shield he holds out and strikes back; a low one gets through") {
    for (const std::string blow : {"1", "D3"}) {
        Arena a(kClose, "knight");
        a.motion("DB");
        a.press("3");
        CHECK(a.fight.fighter(0).catches(Height::High) && !a.fight.fighter(0).catches(Height::Low));
        a.right = Arena::stick(blow.size() > 1 ? 'D' : '5');
        a.right.held = blow == "1" ? kButton1 : kButton3;
        a.step({});
        a.right = {};
        a.wait(70);
        CHECK(!a.events.empty() && a.events.front().attacker == 1);
        const int lost = a.fight.fighter(0).data().health - a.fight.fighter(0).health();
        if (blow == "1") {
            CHECK(a.events.size() == 2 && a.events.front().type == FightEvent::Type::Block && lost == 0);
            CHECK(a.events.back().attacker == 0 && a.events.back().attack == "riposte");
            CHECK(a.events.back().type == FightEvent::Type::Knockdown);
        } else {
            CHECK(a.events.size() == 1 && a.events.front().type == FightEvent::Type::Hit && lost > 0);
        }
    }
    // his shield charge is only guarded when it is enhanced
    for (bool enhanced : {false, true}) {
        Arena a(200, "knight");
        a.fight.fighter(0).addMeter(100);
        a.motion("BF");
        a.press("3");
        if (enhanced) a.pressButtons(kBlock);
        CHECK_EQ(a.fight.fighter(0).catches(Height::Mid), enhanced);
    }
}

TEST("systems: only throws are filmed close: no string or special asks for a close-up") {
    Arena a(kClose);
    a.presses({"1", "2", "4"});           // a whole string
    a.wait(60);
    CHECK_EQ(a.landed(), 3);
    a.wait(200);
    a.fight.fighter(0).setX(a.fight.fighter(1).x() - kClose);
    a.fight.fighter(0).addMeter(100);
    a.motion("DB");                       // an enhanced special
    a.press("1");
    a.pressButtons(kBlock);
    a.wait(120);
    CHECK(a.landed() >= 5);
    for (const FightEvent& e : a.events) CHECK(!e.closeup);
}

namespace {

// kombat.json with an ender for Murdock's 1 1 2: his back throw, from where he has hold of the other one
const KombatLibrary& withEnder() {
    static const KombatLibrary lib = [] {
        auto read = [](const char* name) {
            std::ifstream f(std::string(SD_DATA_DIR) + name, std::ios::binary);
            std::ostringstream s;
            s << f.rdbuf();
            return s.str();
        };
        std::string moves = read("/kombat.json");
        const std::string steps = "\"steps\":";
        moves.insert(moves.find(steps, moves.find("\n    \"murdock\": {")),
            "\"ender\": {\"attacker\": {\"clip\": \"Frank_FS3_Grapple_B1\"}, \"victim\": {\"clip\": \"Frank_FS3_Hit_Grapple_B1\"}, "
            "\"start\": 0.15, \"distance\": 190, \"hits\": [[0.8, 60]]}, ");
        return KombatLibrary::load(sd::JsonValue::parse(moves), sd::JsonValue::parse(read("/kombat_clips.json")));
    }();
    return lib;
}

}  // namespace

TEST("systems: a string landed whole goes on into its ender, once a round") {
    Arena a(kClose, "murdock", withEnder());
    std::vector<std::string> inputs;
    for (const StringStep& s : withEnder().character("murdock").strings.front().steps) inputs.push_back(s.input);
    CHECK(withEnder().character("murdock").strings.front().ender.valid());
    a.presses(inputs);
    double jump = 0.0, was = a.fight.fighter(1).x();
    for (int i = 0; i < 30; ++i) {
        a.wait(1);
        jump = std::max(jump, std::abs(a.fight.fighter(1).x() - was));
        was = a.fight.fighter(1).x();
    }
    CHECK_EQ(a.count(FightEvent::Type::Throw), 1);
    CHECK(a.fight.fighter(1).pairedVictim());
    CHECK(jump < 20.0);          // taken to its place, not put there
    a.wait(40);
    CHECK_EQ(a.events.back().damage, 60);
    CHECK_EQ(a.events.back().combo, static_cast<int>(inputs.size()) + 1);   // the string's count goes on
    a.wait(300);
    CHECK_EQ(std::string(a.fight.fighter(1).stateName()), std::string("neutral"));
    a.fight.fighter(0).setX(a.fight.fighter(1).x() - 105.0 * a.fight.fighter(0).facing());
    a.presses(inputs);
    a.wait(60);
    CHECK_EQ(a.count(FightEvent::Type::Throw), 1);
}

TEST("systems: an ender does not come out of a string that was blocked, or that won the round") {
    const std::vector<std::string> inputs = {"1", "1", "2"};
    Arena blocked(kClose, "murdock", withEnder());
    blocked.right.held = kBlock;
    blocked.presses(inputs);
    blocked.wait(60);
    CHECK_EQ(blocked.count(FightEvent::Type::Throw), 0);
    Arena won(kClose, "murdock", withEnder());
    won.fight.fighter(1).takeDamage(won.fight.fighter(1).health() - 100);
    won.presses(inputs);
    won.wait(60);
    CHECK_EQ(won.count(FightEvent::Type::Throw), 0);
    CHECK_EQ(won.fight.fighter(1).health(), 0);
}

TEST("systems: a throw by the wall moves both off it, so the two stay as far apart as the recording has them") {
    Arena a(kClose);
    const double edge = a.fight.stageHalfWidth() - a.fight.fighter(1).data().width;
    a.fight.fighter(1).setX(edge);
    a.fight.fighter(0).setX(edge - 90.0);
    a.wait(2);
    a.pressButtons(kThrow, -1);
    a.wait(Fight::kThrowSettle + 8);
    CHECK_EQ(a.count(FightEvent::Type::Throw), 1);
    const Paired& p = a.fight.fighter(0).data().throwBack;
    const double t = a.fight.fighter(0).anim().time;
    const double want = p.distance - kombat().clipTravel(p.attacker, 0.0, t) - kombat().clipTravel(p.victim, 0.0, t);
    CHECK(std::abs(a.fight.fighter(1).x() - a.fight.fighter(0).x() - want) < 3.0);
}
