// Murdock's Mortal Kombat systems: strings, juggles that stay in reach, specials and their cancels,
// the boost, throws and breaking them off, jumps and dashes.
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <set>
#include <string>
#include <vector>

#include "TestFramework.h"
#include "fight/CpuController.h"
#include "fight/Fight.h"
#include "fight/FighterStates.h"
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
    CHECK_EQ(a.fight.fighter(1).health(), a.fight.fighter(1).data().health - thrown);
    std::vector<bool> last;   // only its last blow says so
    for (const FightEvent& e : a.events)
        if (e.paired) last.push_back(e.last);
    CHECK_EQ(last.size(), kombat().character("murdock").throwForward.hits.size());
    CHECK_EQ(std::count(last.begin(), last.end(), true), 1);
    CHECK(last.back());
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

TEST("systems: a throw from behind: gone a moment, then behind the other one, which never turned round") {
    const Paired& grab = kombat().character("twinblast").throwBack;
    CHECK(grab.behindAt >= 0.0 && grab.fromBehind && grab.vanish > 0);
    Fight fight(kombat(), "twinblast", "murdock", 110);
    const int looks = fight.fighter(1).facing();
    const double side = fight.fighter(1).x() - fight.fighter(0).x();
    FrameInput in;
    in.held = kThrow;
    in.x = -1;   // (back: the back throw)
    fight.step(in, {});
    for (int i = 0; i < 20 && !fight.fighter(1).pairedVictim(); ++i) fight.step({}, {});
    CHECK(fight.fighter(1).pairedVictim());
    CHECK(fight.fighter(0).hidden());
    for (int i = 0; i < grab.vanish; ++i) fight.step({}, {});
    CHECK(!fight.fighter(0).hidden());
    CHECK_EQ(fight.fighter(1).facing(), looks);
    CHECK_EQ(fight.fighter(0).facing(), looks);
    CHECK((fight.fighter(1).x() - fight.fighter(0).x()) * side < 0.0);   // on its other side
}

TEST("systems: a body thrown far by the recording lands nearer where the data says so") {
    const Paired& cut = kombat().character("twinblast").throwForward;
    CHECK(cut.fling < 1.0);
    Fight fight(kombat(), "twinblast", "murdock", 110);
    FrameInput in;
    in.held = kThrow;
    fight.step(in, {});
    for (int i = 0; i < 20 && !fight.fighter(1).pairedVictim(); ++i) fight.step({}, {});
    const double from = fight.fighter(1).x();
    for (int i = 0; i < 200 && fight.fighter(1).pairedVictim(); ++i) fight.step({}, {});
    const double recorded = -kombat().clipTravel(cut.victim, 0.0, cut.victim.to);
    const double went = std::abs(fight.fighter(1).x() - from);
    CHECK(went > 200.0 && went < recorded * 0.7);
}

TEST("systems: a body that is flung away flies there, it is never far off from one frame to the next") {
    int seen = 0;
    for (const auto& [id, data] : kombat().characters())
        for (const Paired& p : data.executions) {
            if (p.fling >= 1.0) continue;
            ++seen;
            for (double t = 0.0; t + kFrameTime < p.victim.to; t += kFrameTime)
                CHECK(std::abs(kombat().clipTravel(p.victim, t, t + kFrameTime)) * p.flung(t) < 60.0);
        }
    CHECK(seen > 0);
}

TEST("systems: where the recording jumps from one pose to another, the one it is done to is thrown round into it") {
    const Paired* jumps = nullptr;
    for (const Paired& p : kombat().character("murdock").executions)
        if (!p.whips.empty()) jumps = &p;
    CHECK(jumps != nullptr);
    if (!jumps) return;
    Fight fight(kombat(), "murdock", "oni", 110);
    Fighter& taker = fight.fighter(1);
    taker.setState(std::make_unique<PairedState>(*jumps, PairedKind::Fatality, false, 0.0, 0.0, 0, 0.0));
    taker.update();   // (it begins)
    std::uint32_t was = taker.anim().serial;
    int changes = 0;
    for (int i = 0; i < int(jumps->victim.to * 60.0) - 2; ++i) {
        taker.update();
        if (taker.anim().serial == was) continue;
        was = taker.anim().serial, ++changes;
        CHECK(taker.anim().blend > 0);
        CHECK_EQ(taker.anim().clip, jumps->victim.clip);
    }
    CHECK_EQ(changes, int(jumps->whips.size()));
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
    CHECK_EQ(a.fight.fighter(1).health(), a.fight.fighter(1).data().health);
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
    CHECK(late.fight.fighter(1).health() < late.fight.fighter(1).data().health);
}

TEST("systems: a throw moves the other one the way the stick is pushed, whichever side it stands on") {
    for (const std::string id : {"murdock", "monk", "oni", "knight", "twinblast", "cyborg"}) {
        for (const bool back : {false, true}) {
            for (const int thrower : {0, 1}) {   // from the left, and from the right
                Fight fight(kombat(), thrower == 0 ? id : "murdock", thrower == 0 ? "murdock" : id, kClose);
                FrameInput in[2];
                const int toOther = thrower == 0 ? 1 : -1, stick = back ? -toOther : toOther;
                const double stood = fight.fighter(1 - thrower).x();
                in[thrower].x = stick;
                in[thrower].held = kThrow;
                fight.step(in[0], in[1]);
                for (int f = 0; f < 400; ++f) fight.step({}, {});
                const double a = fight.fighter(thrower).x(), v = fight.fighter(1 - thrower).x();
                CHECK(fight.fighter(1 - thrower).health() < fight.fighter(1 - thrower).data().health);
                // it was moved that way (or, held from behind, sinks down about where it stood: only the sides change)
                if (!(back && (id == "murdock" || id == "cyborg" || id == "knight"))) CHECK((v - stood) * stick > 100.0);
                CHECK((v - a) * stick > 0.0);         // and is on that side now
            }
        }
    }
}

TEST("systems: a throw to the back changes the sides against either wall as well") {
    for (const std::string id : {"murdock", "monk", "oni", "knight", "twinblast", "cyborg"}) {
        for (const int wall : {-1, 1}) {
            for (const int thrower : {0, 1}) {
                Fight fight(kombat(), thrower == 0 ? id : "murdock", thrower == 0 ? "murdock" : id, kClose);
                FrameInput in[2];
                in[0].x = in[1].x = wall;
                for (int f = 0; f < 400; ++f) fight.step(in[0], in[1]);   // both walk to that wall
                in[0].x = in[1].x = 0;
                for (int f = 0; f < 10; ++f) fight.step({}, {});
                const Fighter &a = fight.fighter(thrower), &v = fight.fighter(1 - thrower);
                const double before = v.x() - a.x();
                in[thrower].x = before > 0.0 ? -1 : 1;
                in[thrower].held = kThrow;
                fight.step(in[0], in[1]);
                for (int f = 0; f < 400; ++f) fight.step({}, {});
                if (v.health() < v.data().health) CHECK((v.x() - a.x()) * before < 0.0);   // (one out of its reach stays where it is)
            }
        }
    }
}

TEST("systems: two throws at once: neither gets hold") {
    Arena a(kClose);
    a.right.held = kThrow;
    a.pressButtons(kThrow);
    a.right.held = 0;
    a.wait(20);
    CHECK_EQ(a.count(FightEvent::Type::Throw), 0);
    CHECK_EQ(a.count(FightEvent::Type::ThrowEscape), 1);
    CHECK_EQ(a.fight.fighter(0).health(), a.fight.fighter(0).data().health);
    CHECK_EQ(a.fight.fighter(1).health(), a.fight.fighter(1).data().health);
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

TEST("systems: every special of the fighters besides Murdock lands all its blows") {
    for (const std::string who : {"twinblast", "oni", "knight", "monk", "cyborg"}) {
        const CharacterData& ch = kombat().character(who);
        CHECK_EQ(ch.specials.size(), std::size_t(5));
        for (const Special& special : ch.specials) {
            {
                Arena a(kClose, who);
                a.fight.fighter(0).addMeter(100);
                std::string dirs;
                for (int d : special.motion) dirs += d == 6 ? 'F' : d == 4 ? 'B' : 'D';
                a.motion(dirs);
                a.press(special.button);
                a.wait(120);
                const AttackData* move = ch.attack(special.attack);
                CHECK(move != nullptr && !a.events.empty());
                CHECK_EQ(a.events.back().attack, move->id);
                if (a.landed() != 1 + static_cast<int>(move->more.size()))
                    std::cout << "    " << who << " " << move->id << ": " << a.landed() << " of " << 1 + move->more.size() << "\n";
                CHECK_EQ(a.landed(), 1 + static_cast<int>(move->more.size()));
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
}

TEST("systems: a whole string's last blow is filmed close, every time") {
    Arena a(kClose);
    auto closeups = [&a] {
        int n = 0;
        for (const FightEvent& e : a.events) n += e.closeup ? 1 : 0;
        return n;
    };
    a.presses({"1", "2", "4"});           // Murdock's 1 2 4 asks for a close-up ("closeup" in kombat.json)
    a.wait(60);
    CHECK_EQ(a.landed(), 3);
    CHECK_EQ(closeups(), 1);
    int hits = 0;
    for (const FightEvent& e : a.events) {
        if (e.type != FightEvent::Type::Hit) continue;
        CHECK_EQ(e.closeup, ++hits == 3);   // on its last blow, not the first two
    }
    a.wait(200);
    a.fight.fighter(0).setX(a.fight.fighter(1).x() - kClose);
    a.presses({"1", "2", "4"});           // the same string again: a close-up again
    a.wait(60);
    CHECK_EQ(a.landed(), 6);
    CHECK_EQ(closeups(), 2);
}

TEST("systems: a bar of meter boosts the fighter: more damage dealt for 10 s, two bars twice as much") {
    Arena a(kClose);
    Fighter& me = a.fight.fighter(0);
    me.addMeter(Fighter::kMeterMax);
    a.pressButtons(kSuper);
    a.wait(2);
    CHECK_EQ(me.boostStacks(), 1);
    CHECK_EQ(me.meter(), Fighter::kBar);
    a.pressButtons(kSuper);
    a.wait(2);
    CHECK_EQ(me.boostStacks(), 2);
    CHECK(std::abs(me.boostPower() - 1.2) < 1e-9);
    a.pressButtons(kSuper);   // there is no third
    a.wait(2);
    CHECK_EQ(me.boostStacks(), 2);
    CHECK_EQ(me.meter(), 0);
    a.wait(kombat().rules().boostFrames);
    CHECK_EQ(me.boostStacks(), 0);
    CHECK(std::abs(me.boostPower() - 1.0) < 1e-9);

    auto dealt = [](bool boosted) {
        Arena b(kClose);
        if (boosted) {
            b.fight.fighter(0).addMeter(Fighter::kBar);
            b.pressButtons(kSuper);
            b.wait(2);
        }
        const int before = b.fight.fighter(1).health();
        b.press("1");
        b.wait(40);
        return before - b.fight.fighter(1).health();
    };
    CHECK(dealt(true) > dealt(false));
}

TEST("systems: a string's first blows are light, its last heavy: the fight stands still on it longer") {
    Arena a(kClose);
    a.presses({"1", "1", "2"});           // Murdock's 1 1 2 (no close-up)
    a.wait(60);
    CHECK_EQ(a.landed(), 3);
    std::vector<const FightEvent*> hits;
    for (const FightEvent& e : a.events)
        if (e.type == FightEvent::Type::Hit || e.type == FightEvent::Type::Knockdown) hits.push_back(&e);
    CHECK_EQ(hits.size(), std::size_t{3});
    for (std::size_t i = 0; i + 1 < hits.size(); ++i) {
        CHECK(!hits[i]->heavy);
        CHECK(hits[i]->hitstop < Fight::kHeavyStop);
    }
    CHECK(hits.back()->heavy);
    CHECK(hits.back()->hitstop >= Fight::kHeavyStop);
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
            "\"ender\": {\"attacker\": {\"clip\": \"PA_F12\"}, \"victim\": {\"clip\": \"PA_F12_Hit\"}, "
            "\"start\": 0.15, \"distance\": 140, \"hits\": [[1.2, 60]]}, ");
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
    a.wait(65);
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

TEST("systems: a narrower stage keeps both fighters inside it") {
    Arena a(kClose);
    a.fight.setStageHalfWidth(400.0);
    CHECK_EQ(a.fight.stageHalfWidth(), 400.0);
    a.fight.fighter(1).setX(700.0);
    a.wait(2);
    CHECK_EQ(a.fight.fighter(1).x(), 400.0 - a.fight.fighter(1).data().width);
}

TEST("systems: thrown from behind with its back to the wall, a fighter is pushed off the wall and the other is behind it") {
    for (const char* id : {"twinblast", "oni", "knight"}) {
        for (const double side : {1.0, -1.0}) {
            const int who = side > 0.0 ? 0 : 1;   // (the one nearer the middle throws)
            Fight fight(kombat(), who == 0 ? id : "murdock", who == 0 ? "murdock" : id, 110);
            Fighter& a = fight.fighter(who);
            Fighter& d = fight.fighter(1 - who);
            const bool back = a.data().throwBack.behindAt >= 0.0;
            const Paired& grab = back ? a.data().throwBack : a.data().throwForward;
            CHECK(grab.behindAt >= 0.0);
            const double edge = fight.stageHalfWidth() - d.data().width;
            d.setX(side * edge);
            a.setX(side * (edge - 80.0));
            for (int i = 0; i < 3; ++i) fight.step({}, {});
            FrameInput in;
            in.held = kThrow;
            in.x = back ? static_cast<int>(-side) : 0;
            fight.step(who == 0 ? in : FrameInput{}, who == 0 ? FrameInput{} : in);
            for (int i = 0; i < 20 && !d.pairedVictim(); ++i) fight.step({}, {});
            CHECK(d.pairedVictim());
            for (int i = 0; i < grab.vanish + 2; ++i) fight.step({}, {});
            CHECK((a.x() - d.x()) * side > 20.0);   // between it and the wall
            CHECK(std::abs(a.x()) <= edge + 1.0);
        }
    }
}

TEST("systems: every clip a fight plays is on the two fighters' lists of clips, to be had ready before it") {
    for (const char* id : {"murdock", "monk", "oni", "knight", "twinblast", "cyborg"}) {
        Fight fight(kombat(), id, "oni", 200);
        std::set<std::string> ready = kombat().character(id).clips();
        ready.merge(kombat().character("oni").clips());
        CHECK(ready.size() > 40);
        CpuController left(CpuProfile::forLevel(2), 7), right(CpuProfile::forLevel(2), 11);
        for (int frame = 0; frame < 60 * 90; ++frame) {
            const FrameInput l = left.nextInput(fight, 0), r = right.nextInput(fight, 1);
            fight.step(l, r);
            for (int i = 0; i < 2; ++i) CHECK(ready.count(fight.fighter(i).anim().clip) == 1);
        }
    }
}

TEST("systems: a throw by the wall moves both off it, so the two stay as far apart as the recording has them") {
    Arena a(kClose);
    const double edge = a.fight.stageHalfWidth() - a.fight.fighter(1).data().width;
    a.fight.fighter(1).setX(edge);
    a.fight.fighter(0).setX(edge - 90.0);
    a.wait(2);
    a.pressButtons(kThrow, 1);
    a.wait(Fight::kThrowSettle + 8);
    CHECK_EQ(a.count(FightEvent::Type::Throw), 1);
    const Paired& p = a.fight.fighter(0).data().throwForward;
    const double t = a.fight.fighter(0).anim().time;
    const double want = p.distance - kombat().clipTravel(p.attacker, 0.0, t) - kombat().clipTravel(p.victim, 0.0, t);
    CHECK(std::abs(a.fight.fighter(1).x() - a.fight.fighter(0).x() - want) < 3.0);
}

// MK: the same button again and again is never a kombo of its own. Whoever guards after the first blow
// guards the next one, in the open and with the wall at their back
TEST("fight: no button pressed again and again holds the other fighter for good") {
    const std::uint8_t buttons[] = {kButton1, kButton2, kButton3, kButton4};
    const int sticks[][2] = {{0, 0}, {1, 0}, {-1, 0}, {0, -1}};
    for (const char* who : {"murdock", "monk", "oni", "knight", "twinblast", "cyborg"})
        for (std::uint8_t button : buttons)
            for (const auto& stick : sticks)
                for (bool wall : {false, true}) {
                    Fight fight(kombat(), who, "murdock", 110.0);
                    if (wall) fight.setStageHalfWidth(90.0);
                    bool struck = false;
                    std::string last;
                    int again = 0, most = 0;
                    for (int t = 0; t < 300; ++t) {
                        FrameInput left, right;
                        left.x = stick[0];
                        left.y = stick[1];
                        if (t % 5 < 2) left.held = button;
                        if (struck) {   // guarding low: only an overhead gets through
                            right.held = kBlock;
                            right.y = -1;
                        }
                        fight.step(left, right);
                        for (const FightEvent& e : fight.events()) {
                            if (e.attacker != 0 || e.type != FightEvent::Type::Hit) continue;
                            struck = true;
                            again = e.combo > 1 && e.attack == last ? again + 1 : 1;
                            last = e.attack;
                            most = std::max(most, again);
                        }
                    }
                    CHECK(most <= 3);
                }
}

// By the wall a throw used to leave its victim behind its attacker: the wall stopped only one of them
TEST("systems: every throw leaves the two as far apart by the wall as in the open") {
    for (const char* who : {"murdock", "monk", "oni", "knight", "twinblast", "cyborg"})
        for (int way : {0, -1}) {
            std::vector<double> apart[2];
            for (int wall = 0; wall < 2; ++wall) {
                Fight fight(kombat(), who, "murdock", 90.0);
                const double at = wall ? fight.stageHalfWidth() - fight.fighter(1).data().width : 0.0;
                fight.fighter(1).setX(at);
                fight.fighter(0).setX(at - 90.0);
                for (int t = 0; t < 260; ++t) {
                    FrameInput left;
                    if (t < 3) { left.held = kThrow; left.x = way; }
                    fight.step(left, {});
                    if (fight.fighter(1).pairedVictim()) apart[wall].push_back(fight.fighter(1).x() - fight.fighter(0).x());
                }
            }
            CHECK(apart[0].size() > 30);
            CHECK_EQ(apart[0].size(), apart[1].size());
            for (std::size_t i = Fight::kThrowSettle + 1; i + 1 < apart[0].size(); ++i) CHECK(std::abs(apart[0][i] - apart[1][i]) < 4.0);
        }
}
