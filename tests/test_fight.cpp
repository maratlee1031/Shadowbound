// The frame-by-frame fight (src/fight): frame data, strings, blocking, juggles, spacing, hit stop.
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
