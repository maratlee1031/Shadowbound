#include <string>

#include "TestFramework.h"
#include "combat/Energy.h"
#include "combat/LibraryValidator.h"
#include "combat/MoveLibrary.h"

using namespace sd;

namespace {

// Two strikes, a super (a jump attack with a cost), a dash with a slowed stretch, a guard, a roll.
const char* kArena = R"({
  "clips": { "idle": { "file": "idle.fbx" }, "jab": { "file": "jab.fbx" }, "hit": { "file": "hit.fbx" },
             "leap": { "file": "leap.fbx" }, "dash": { "file": "dash.fbx" }, "block": { "file": "block.fbx" },
             "roll": { "file": "roll.fbx" } },
  "locomotion": { "idle": [ { "clip": "idle", "from": 0, "to": 2 } ],
                  "forward": { "clip": "idle", "from": 0, "to": 1 }, "backward": { "clip": "idle", "from": 0, "to": 1 } },
  "energy": { "max": 100, "perDamage": 2, "block": 15, "whiffedGuard": 4 },
  "guards": [ { "id": "block", "clip": "block", "from": 0, "to": 1, "active": [0.2, 0.6], "blocks": ["high"] } ],
  "movements": [ { "id": "roll", "name": "Roll", "clip": "roll", "from": 0.2, "to": 1.4, "rate": 1.2,
                    "rootMotion": [ { "from": 0.3, "to": 1.0, "scale": 0.5 }, { "from": 1.0, "to": 1.4, "shift": -0.2 } ] } ],
  "reactions": [ { "id": "flinch", "steps": [ { "clip": "hit", "from": 0, "to": 0.4 } ] } ],
  "moves": [
    { "id": "jab", "clip": "jab", "from": 0, "to": 0.8, "hits": [ { "time": 0.3, "damage": 5, "level": "high", "onHit": "flinch" } ] },
    { "id": "leap", "cost": 40, "clip": "leap", "from": 0, "to": 2,
      "hits": [ { "time": 1.0, "damage": 20, "level": "high", "onHit": "flinch" } ] },
    { "id": "dash", "clip": "dash", "from": 0, "to": 1.6, "pace": [ { "from": 0.2, "to": 0.6, "rate": 0.5 } ],
      "rootMotion": [ { "from": 0.2, "to": 0.6, "scale": 0.4 } ],
      "hits": [ { "time": 0.4, "window": 0.1, "damage": 8, "level": "low", "onHit": "flinch" } ] }
  ],
  "styles": [
    { "id": "s", "controls": { "punch": { "neutral": "jab" }, "kick": { "neutral": "dash" }, "guard": { "neutral": "block" },
                               "move": { "neutral": "roll" }, "super": { "neutral": "leap" } } }
  ]
})";

MoveLibrary arena() { return MoveLibrary::fromJsonText(kArena); }

bool mentions(const std::vector<std::string>& problems, const std::string& text) {
    for (const auto& p : problems) {
        if (p.find(text) != std::string::npos) return true;
    }
    return false;
}

}  // namespace

TEST("energy: blows and blocks fill the bar, guarding at nothing drains it, supers spend it") {
    const MoveLibrary lib = arena();
    CHECK(LibraryValidator().check(lib).empty());
    const MoveData& jab = *lib.move("jab");
    const MoveData& leap = *lib.move("leap");
    EnergyMeter e(lib.energyRules());
    CHECK_NEAR(e.value(), 0.0, 1e-9);
    e.hitLanded(jab.hits()[0], jab);            // 5 damage x 2
    CHECK_NEAR(e.value(), 10.0, 1e-9);
    e.blocked();
    CHECK_NEAR(e.value(), 25.0, 1e-9);
    e.guardWhiffed();
    CHECK_NEAR(e.value(), 21.0, 1e-9);
    CHECK(!e.canAfford(leap));
    CHECK(!e.spend(leap));                      // not enough: nothing is spent
    CHECK_NEAR(e.value(), 21.0, 1e-9);
    for (int i = 0; i < 20; ++i) e.blocked();   // full, and no further
    CHECK_NEAR(e.value(), 100.0, 1e-9);
    CHECK_NEAR(e.fraction(), 1.0, 1e-9);
    CHECK(e.spend(leap));
    CHECK_NEAR(e.value(), 60.0, 1e-9);
    e.hitLanded(leap.hits()[0], leap);          // a super's own blow earns nothing
    CHECK_NEAR(e.value(), 60.0, 1e-9);
    for (int i = 0; i < 30; ++i) e.guardWhiffed();
    CHECK_NEAR(e.value(), 0.0, 1e-9);           // never below empty
    CHECK(leap.isSuper() && !jab.isSuper());
}

TEST("movements: rolls and flips are read with their speed") {
    const MoveLibrary lib = arena();
    const MovementData* roll = lib.movement("roll");
    CHECK(roll);
    CHECK_EQ(roll->name(), std::string("Roll"));
    CHECK_NEAR(roll->time(), 1.2 / 1.2, 1e-9);
    CHECK_EQ(*lib.style("s")->controls().action(Button::Move, Direction::Forward), std::string("roll"));
    CHECK_EQ(roll->rootMotion().size(), 2u);                    // a slide made shorter, then a step back
    CHECK_NEAR(roll->rootMotion()[0].scale, 0.5, 1e-9);
    CHECK_NEAR(roll->rootMotion()[1].shift, -0.2, 1e-9);
    CHECK_NEAR(roll->rootMotion()[1].scale, 1.0, 1e-9);
    CHECK_NEAR(lib.move("dash")->staging().rootMotion.at(0).scale, 0.4, 1e-9);
    CHECK_EQ(*lib.style("s")->controls().action(Button::Super, Direction::Up), std::string("leap"));
    CHECK(parseButton("super") == Button::Super);
    CHECK_THROWS(parseButton("dodge"), std::invalid_argument);
}

TEST("pace: a stretch of the clip plays at its own speed") {
    const MoveLibrary lib = arena();
    const MoveData& dash = *lib.move("dash");
    CHECK_NEAR(dash.rateAt(0.1), 1.0, 1e-9);
    CHECK_NEAR(dash.rateAt(0.3), 0.5, 1e-9);
    CHECK_NEAR(dash.secondsBetween(0.0, 1.6), 0.2 + 0.8 + 1.0, 1e-9);   // 0.4 s of clip takes 0.8 s
    CHECK_NEAR(dash.totalTime(), 2.0, 1e-9);
    CHECK_NEAR(dash.startupTime(), 0.2 + (0.35 - 0.2) / 0.5, 1e-9);     // until the hit opens at 0.35
    CHECK_NEAR(dash.recoveryTime(), (0.6 - 0.45) / 0.5 + 1.0, 1e-9);    // from 0.45 to the end
}

TEST("tempo: moves and movements play faster as a whole; a kind or a move can keep its own pace") {
    std::string text = kArena;
    const std::string at = "\"energy\":";
    text.replace(text.find(at), at.size(), "\"tempo\": { \"moves\": 2, \"movements\": 1.5, \"byMove\": { \"leap\": 1 } }, " + at);
    const MoveLibrary base = arena(), fast = MoveLibrary::fromJsonText(text);
    CHECK_NEAR(fast.move("jab")->rate(), 2.0, 1e-9);
    CHECK_NEAR(fast.move("jab")->totalTime(), base.move("jab")->totalTime() / 2.0, 1e-9);
    // the slowed dash keeps its rhythm: its slow stretch speeds up as much as the rest
    CHECK_NEAR(fast.move("dash")->rateAt(0.4), 1.0, 1e-9);
    CHECK_NEAR(fast.move("dash")->secondsBetween(0.0, 1.6), base.move("dash")->secondsBetween(0.0, 1.6) / 2.0, 1e-9);
    CHECK_NEAR(fast.move("leap")->rate(), 1.0, 1e-9);           // kept as it was
    CHECK_NEAR(fast.movement("roll")->rate(), 1.2 * 1.5, 1e-9);
    CHECK(LibraryValidator().check(fast).empty());

    Tempo t;
    t.moves = 1.2;
    t.byKind["dagger"] = 1.0;
    t.byMove["flying_kick"] = 0.9;
    CHECK_NEAR(t.forMove("cut", "dagger"), 1.0, 1e-9);
    CHECK_NEAR(t.forMove("flying_kick", "kick"), 0.9, 1e-9);   // a move's own wins over its kind's
    CHECK_NEAR(t.forMove("jab", "punch"), 1.2, 1e-9);
    MoveLibrary bad = arena();
    t.byMove["nothing_like_this"] = 1.0;
    t.movements = 0.0;
    bad.setTempo(t);
    const auto problems = LibraryValidator().check(bad);
    CHECK(mentions(problems, "tempo byMove \"nothing_like_this\": no such move"));
    CHECK(mentions(problems, "tempo: \"moves\" and \"movements\" must be positive"));
}

TEST("validator: supers cost energy within the bar, movements and pace are checked") {
    MoveLibrary lib = arena();
    MoveData pricey = *lib.move("leap");
    MoveData copy("pricey", "", "", pricey.clip(), pricey.hits());
    copy.setCost(150);
    lib.addMove(copy);
    MoveData paced("bad_pace", "", "", pricey.clip(), pricey.hits());
    paced.setPace({{0.5, 0.4, 1.0}});
    lib.addMove(paced);
    lib.addMovement(MovementData("jab", "", {"roll", 0, 1}));            // id clashes with a move
    lib.addMovement(MovementData("slow_roll", "", {"roll", 0, 1}, 0.0)); // no speed
    MovementData slide("long_slide", "", {"roll", 0, 1});
    slide.setRootMotion({{0.5, 2.0, 0.5, 0.0}});                          // runs past the clip
    lib.addMovement(slide);
    EnergyRules rules = lib.energyRules();
    rules.block = -1;
    lib.setEnergyRules(rules);
    const auto problems = LibraryValidator().check(lib);
    CHECK(mentions(problems, "move \"pricey\": costs more energy than a full bar"));
    CHECK(mentions(problems, "move \"bad_pace\": \"pace\" spans must lie inside the clip window"));
    CHECK(mentions(problems, "movement \"jab\": the id is also a move or a guard"));
    CHECK(mentions(problems, "movement \"slow_roll\": \"rate\" must be positive"));
    CHECK(mentions(problems, "movement \"long_slide\": \"rootMotion\" spans must lie inside the clip window"));
    CHECK(mentions(problems, "energy: gains and losses must not be negative"));
}

#ifndef SD_DATA_DIR
#define SD_DATA_DIR "data"
#endif

TEST("data/moves.json: get-ups are quick, and a spinning back kick doesn't knock down") {
    const MoveLibrary lib = MoveLibrary::fromFile(std::string(SD_DATA_DIR) + "/moves.json");
    for (const ReactionData& r : lib.reactions()) {
        for (const ReactionStep& s : r.steps()) {
            if (s.startPose != Pose::Stand && s.endPose == Pose::Stand) CHECK(s.rate > 1.0);   // standing up from the floor
        }
    }
    CHECK(lib.getupRate(Pose::LieFaceDown) > 1.0);
    CHECK_NEAR(lib.getupRate(Pose::Kneel), 1.0, 1e-9);                 // none defined
    const ReactionData* r = lib.reaction(lib.move("spin_back_kick")->hits().front().onHit);
    CHECK(r && !r->knocksDown());
    CHECK(lib.move("corkscrew_kick") && lib.move("corkscrew_kick")->isSuper() && !lib.movement("corkscrew_kip"));
}

TEST("data/moves.json: two characters with Mortal Kombat-style buttons, specials and kombo strings") {
    const MoveLibrary lib = MoveLibrary::fromFile(std::string(SD_DATA_DIR) + "/moves.json");
    // the two characters (trial styles built from new animation packs end in "_fx")
    CHECK(lib.style("fighter") && lib.style("street"));
    for (const FightingStyle& st : lib.styles()) {
        if (st.id().size() > 3 && st.id().compare(st.id().size() - 3, 3, "_fx") == 0) continue;
        for (Button b : {Button::One, Button::Two, Button::Three, Button::Four, Button::Block, Button::Throw, Button::Super}) {
            CHECK(st.controls().action(b, Direction::Neutral) != nullptr);
        }
        CHECK(st.specials().size() >= 3);
        CHECK(st.strings().size() >= 6);
        // a light attack lands fast (Mortal Kombat jabs take about 0.1 s)
        const MoveData* one = lib.move(*st.controls().action(Button::One, Direction::Neutral));
        CHECK(one && one->startupTime() <= 0.17);
    }
    const FightingStyle& fighter = *lib.style("fighter");
    // 1, 2, B2: jab, cross, hook
    const auto twoIn = fighter.stringsStartingWith({parseInput("1"), parseInput("2")});
    CHECK(twoIn.size() == 1u && twoIn[0]->steps[2].moveId == "hook_head" && twoIn[0]->steps[2].input.direction == Direction::Back);
    // the four-punch recording is cut into one move per blow, each continuing the last
    const MoveData* p2 = lib.move("fp_2");
    const MoveData* p3 = lib.move("fp_3");
    CHECK(p2 && p3 && p2->clip().clip == p3->clip().clip && p2->clip().to == p3->clip().from && p2->hits().size() == 1u);
    CHECK(!lib.move("shoulder_throw")->isSuper() && lib.move("hell_slammer")->isSuper());   // 摔 is free, 大招 costs
    // launchers (浮空): the uppercut sends the opponent up into the air, to be juggled until it lands
    const HitData& up = lib.move("uppercut")->hits().front();
    CHECK(up.launch > 0.0 && lib.reaction(up.onHit)->steps().front().endPose == Pose::Air);
}
