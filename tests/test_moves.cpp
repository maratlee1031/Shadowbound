#include <string>

#include "TestFramework.h"
#include "combat/HitResolver.h"
#include "combat/LibraryValidator.h"
#include "combat/MoveLibrary.h"

using namespace sd;

// so CHECK_EQ can print enum values
namespace sd {
std::ostream& operator<<(std::ostream& os, MovePhase v) { return os << toString(v); }
std::ostream& operator<<(std::ostream& os, AttackLevel v) { return os << toString(v); }
std::ostream& operator<<(std::ostream& os, Pose v) { return os << toString(v); }
}  // namespace sd

#ifndef SD_DATA_DIR
#define SD_DATA_DIR "data"
#endif

namespace {

// A small but complete library: one strike, one two-hit combo, one throw, two guards.
const char* kSample = R"({
  "clips": {
    "idle": { "file": "idle.fbx" }, "walk": { "file": "walk.fbx" },
    "jab": { "file": "jab.fbx" }, "combo": { "file": "combo.fbx" },
    "throw": { "file": "throw.fbx" }, "thrown": { "file": "thrown.fbx" },
    "hit": { "file": "hit.fbx" }, "fall": { "file": "fall.fbx" }, "getup": { "file": "getup.fbx" },
    "guard": { "file": "guard.fbx" }
  },
  "locomotion": {
    "idle": [ { "clip": "idle", "from": 0, "to": 2 }, { "clip": "idle", "from": 2, "to": 3.5 } ],
    "forward": { "clip": "walk", "from": 0, "to": 1, "rate": 1.4, "speed": 0.4 },
    "backward": { "clip": "walk", "from": 0, "to": 1, "speed": 0.3 }
  },
  "guards": [
    { "id": "guard_high", "clip": "guard", "from": 0, "to": 1, "active": [0.3, 0.5], "blocks": ["high", "mid"] },
    { "id": "guard_low", "clip": "guard", "from": 0, "to": 1, "active": [0.3, 0.5], "blocks": ["low", "mid"] }
  ],
  "reactions": [
    { "id": "flinch", "steps": [ { "clip": "hit", "from": 0, "to": 0.4 } ] },
    { "id": "knockdown", "steps": [
      { "clip": "fall", "from": 0, "to": 1, "end": "lie_up", "holdEnd": 0.5 },
      { "clip": "getup", "from": 0, "to": 1.5, "start": "lie_up" } ] },
    { "id": "thrown", "steps": [
      { "clip": "thrown", "from": 1.0, "to": 3, "sync": true, "end": "lie_up" },
      { "clip": "getup", "from": 0, "to": 1.5, "start": "lie_up" } ] }
  ],
  "moves": [
    { "id": "jab", "name": "Jab", "kind": "punch", "clip": "jab", "from": 0.1, "to": 0.8,
      "hits": [ { "time": 0.3, "window": 0.1, "level": "high", "damage": 4, "onHit": "flinch" } ] },
    { "id": "combo", "kind": "kick", "clip": "combo", "from": 0, "to": 2,
      "hits": [ { "time": 1.2, "level": "high", "damage": 8, "onHit": "knockdown", "mirror": true, "knockback": 0.5 },
                { "time": 0.6, "level": "low", "damage": 5, "onHit": "flinch" } ] },
    { "id": "throw", "kind": "throw", "cost": 30, "clip": "throw", "from": 0.5, "to": 3, "pairing": { "mode": "shared" },
      "hits": [ { "time": 1.0, "level": "throw", "damage": 15, "onHit": "thrown" } ] },
    { "id": "upkick", "kind": "kick", "clip": "combo", "from": 0, "to": 1, "startPose": "lie_up",
      "hits": [ { "time": 0.5, "level": "mid", "damage": 6, "onHit": "flinch" } ] }
  ]
})";

MoveLibrary sample() { return MoveLibrary::fromJsonText(kSample); }

bool mentions(const std::vector<std::string>& problems, const std::string& text) {
    for (const auto& p : problems) {
        if (p.find(text) != std::string::npos) return true;
    }
    return false;
}

}  // namespace

TEST("library: loads clips, moves, reactions and guards") {
    const MoveLibrary lib = sample();
    CHECK_EQ(lib.clips().size(), 10u);
    CHECK_EQ(lib.moves().size(), 4u);
    CHECK_EQ(lib.reactions().size(), 3u);
    CHECK_EQ(lib.guards().size(), 2u);
    CHECK(lib.move("jab") != nullptr);
    CHECK(lib.move("nope") == nullptr);
    CHECK_EQ(lib.move("jab")->name(), std::string("Jab"));
    CHECK_EQ(lib.locomotion().idles.size(), 2u);
    CHECK_NEAR(lib.locomotion().forwardSpeed, 0.4, 1e-12);
    CHECK_NEAR(lib.locomotion().forwardRate, 1.4, 1e-12);
    CHECK_NEAR(lib.locomotion().backwardRate, 1.0, 1e-12);
    CHECK(LibraryValidator().check(lib).empty());
}

TEST("library: optional hit and move fields") {
    const MoveLibrary lib = sample();
    const HitData& plain = lib.move("jab")->hits()[0];
    CHECK(!plain.mirrorReaction);
    CHECK_NEAR(plain.knockback, 0.1, 1e-12);   // default
    const HitData& heavy = lib.move("combo")->hits()[1];
    CHECK(heavy.mirrorReaction);
    CHECK_NEAR(heavy.knockback, 0.5, 1e-12);
    CHECK_EQ(lib.move("jab")->startPose(), Pose::Stand);
    CHECK_EQ(lib.move("upkick")->startPose(), Pose::LieFaceUp);
    CHECK_NEAR(lib.move("jab")->rate(), 1.0, 1e-12);
}

TEST("move: rate speeds up the real-time timing, not the clip times") {
    HitData h;
    h.time = 0.6;
    h.window = 0.1;
    h.onHit = "flinch";
    const MoveData fast("fast", "", "", {"jab", 0.2, 1.2}, {h}, {}, 0.1, 0.15, Pose::Stand, 2.0);
    CHECK_NEAR(fast.totalTime(), 0.5, 1e-9);       // 1.0 clip second at double speed
    CHECK_NEAR(fast.startupTime(), 0.175, 1e-9);   // (0.55 - 0.2) / 2
    CHECK_NEAR(fast.recoveryTime(), 0.275, 1e-9);  // (1.2 - 0.65) / 2
    CHECK_EQ(fast.phaseAt(0.6), MovePhase::Active);  // phases are still looked up by clip time
}

TEST("guard: works only inside its active window") {
    const MoveLibrary lib = sample();
    const HitResolver resolver(lib);
    const GuardData& g = *lib.guard("guard_high");   // active 0.3 .. 0.5
    CHECK_NEAR(g.startupTime(), 0.3, 1e-12);
    CHECK_NEAR(g.activeTime(), 0.2, 1e-12);
    HitData hit;
    hit.level = AttackLevel::High;
    hit.onHit = "flinch";
    CHECK(resolver.resolve(hit, &g, 0.1).result == HitOutcome::Result::Hit);       // too early
    CHECK(resolver.resolve(hit, &g, 0.4).result == HitOutcome::Result::Blocked);
    CHECK(resolver.resolve(hit, &g, 0.8).result == HitOutcome::Result::Hit);       // too late
}

TEST("move: phases follow the hit windows") {
    const MoveLibrary lib = sample();
    const MoveData& jab = *lib.move("jab");   // active 0.25 .. 0.35
    CHECK_EQ(jab.phaseAt(0.1), MovePhase::Startup);
    CHECK_EQ(jab.phaseAt(0.24), MovePhase::Startup);
    CHECK_EQ(jab.phaseAt(0.3), MovePhase::Active);
    CHECK_EQ(jab.phaseAt(0.5), MovePhase::Recovery);
    CHECK_EQ(jab.phaseAt(0.81), MovePhase::Finished);
    CHECK_NEAR(jab.startupTime(), 0.15, 1e-9);
    CHECK_NEAR(jab.recoveryTime(), 0.45, 1e-9);
}

TEST("move: hits are sorted and looked up by time") {
    const MoveLibrary lib = sample();
    const MoveData& combo = *lib.move("combo");
    CHECK_NEAR(combo.hits()[0].time, 0.6, 1e-12);   // written second in the file
    CHECK(combo.hitAt(0.6) != nullptr);
    CHECK_EQ(combo.hitAt(0.6)->level, AttackLevel::Low);
    CHECK_EQ(combo.hitAt(1.2)->level, AttackLevel::High);
    CHECK(combo.hitAt(0.9) == nullptr);
    CHECK_EQ(combo.phaseAt(0.9), MovePhase::Startup);   // between the two hits
    CHECK(!combo.isThrow());
    CHECK(lib.move("throw")->isThrow());
}

TEST("reaction: duration, poses and knockdown") {
    const MoveLibrary lib = sample();
    const ReactionData& kd = *lib.reaction("knockdown");
    CHECK_NEAR(kd.duration(), 1.0 + 0.5 + 1.5, 1e-12);
    CHECK_EQ(kd.startPose(), Pose::Stand);
    CHECK_EQ(kd.endPose(), Pose::Stand);
    CHECK(kd.knocksDown());
    CHECK(!lib.reaction("flinch")->knocksDown());
    CHECK(lib.reaction("thrown")->isPaired());
}

TEST("guard rule: each guard stops only its levels, throws beat every guard") {
    const MoveLibrary lib = sample();
    const HitResolver resolver(lib);
    const GuardData* high = lib.guard("guard_high");
    const GuardData* low = lib.guard("guard_low");
    HitData hit;
    hit.onHit = "flinch";
    hit.damage = 7;

    hit.level = AttackLevel::High;
    CHECK(resolver.resolve(hit, high).result == HitOutcome::Result::Blocked);
    CHECK(resolver.resolve(hit, low).result == HitOutcome::Result::Hit);

    hit.level = AttackLevel::Low;
    CHECK(resolver.resolve(hit, high).result == HitOutcome::Result::Hit);
    CHECK(resolver.resolve(hit, low).result == HitOutcome::Result::Blocked);

    hit.level = AttackLevel::Mid;
    CHECK(resolver.resolve(hit, high).result == HitOutcome::Result::Blocked);
    CHECK(resolver.resolve(hit, low).result == HitOutcome::Result::Blocked);

    hit.level = AttackLevel::Throw;
    CHECK(resolver.resolve(hit, high).result == HitOutcome::Result::Hit);
    CHECK(resolver.resolve(hit, low).result == HitOutcome::Result::Hit);
}

TEST("hit resolver: damage and reaction on hit, blockstun on block") {
    const MoveLibrary lib = sample();
    const HitResolver resolver(lib);
    const HitData& h = lib.move("jab")->hits()[0];
    const HitOutcome hit = resolver.resolve(h, nullptr);
    CHECK(hit.result == HitOutcome::Result::Hit);
    CHECK_EQ(hit.damage, 4);
    CHECK(hit.reaction == lib.reaction("flinch"));
    const HitOutcome blocked = resolver.resolve(h, lib.guard("guard_high"));
    CHECK(blocked.result == HitOutcome::Result::Blocked);
    CHECK_EQ(blocked.damage, 0);
    CHECK(blocked.reaction == nullptr);
    CHECK_NEAR(blocked.blockstun, h.blockstun, 1e-12);
}

TEST("hit resolver: range check for strikes and throws") {
    HitData strike;
    strike.reach = 0.4;
    CHECK(HitResolver::inRange(strike, 0.3));
    CHECK(HitResolver::inRange(strike, 0.4 + HitResolver::kReachTolerance));
    CHECK(!HitResolver::inRange(strike, 0.7));
    CHECK(!HitResolver::inRange(strike, -0.1));
    HitData grab;
    grab.level = AttackLevel::Throw;
    grab.reach = 1.0;
    CHECK(HitResolver::inRange(grab, 1.1));
    CHECK(!HitResolver::inRange(grab, 0.5));   // too close to start the throw animation
    CHECK(!HitResolver::inRange(grab, 1.5));
}

TEST("validator: unknown references and bad windows") {
    MoveLibrary lib = sample();
    lib.addMove(MoveData("broken", "", "", {"no_such_clip", 1.0, 0.5}, {HitData{2.0, 0.06, "", AttackLevel::High, 3, 0, "no_such_reaction"}}));
    const auto problems = LibraryValidator().check(lib);
    CHECK(mentions(problems, "unknown clip \"no_such_clip\""));
    CHECK(mentions(problems, "\"to\" must be after \"from\""));
    CHECK(mentions(problems, "outside the clip window"));
    CHECK(mentions(problems, "unknown reaction \"no_such_reaction\""));
}

TEST("validator: reaction steps must chain by pose and end standing") {
    MoveLibrary lib = sample();
    ReactionStep fall{{"fall", 0, 1}, Pose::Stand, Pose::LieFaceUp};
    ReactionStep wrongGetup{{"getup", 0, 1}, Pose::LieFaceDown, Pose::Stand};
    lib.addReaction(ReactionData("mismatch", "", {fall, wrongGetup}));
    lib.addReaction(ReactionData("stays_down", "", {fall}));
    const auto problems = LibraryValidator().check(lib);
    CHECK(mentions(problems, "reaction \"mismatch\": step 1 ends lie_up but step 2 starts lie_down"));
    CHECK(mentions(problems, "reaction \"stays_down\": must end standing"));
}

TEST("validator: throws need pairing and a synced reaction at the grab") {
    MoveLibrary lib = sample();
    lib.addMove(MoveData("bad_throw", "", "throw", {"throw", 0.5, 3}, {HitData{1.2, 0.1, "", AttackLevel::Throw, 10, 0, "thrown"}}));
    Pairing shared;
    shared.mode = Pairing::Mode::SharedSpace;
    lib.addMove(MoveData("late_grab", "", "throw", {"throw", 0.5, 3}, {HitData{1.2, 0.1, "", AttackLevel::Throw, 10, 0, "thrown"}}, shared));
    Pairing apart;
    apart.mode = Pairing::Mode::Offset;
    MoveData apartGrab("apart_grab", "", "throw", {"throw", 0.5, 3}, {HitData{1.2, 0.1, "", AttackLevel::Throw, 10, 0, "thrown"}}, apart);
    apartGrab.setCost(30);
    lib.addMove(apartGrab);
    lib.addMove(MoveData("strike_with_throw_reaction", "", "punch", {"jab", 0, 1}, {HitData{0.5, 0.06, "", AttackLevel::Mid, 3, 0, "thrown"}}));
    const auto problems = LibraryValidator().check(lib);
    CHECK(mentions(problems, "move \"bad_throw\": a throw needs \"pairing\""));
    CHECK(mentions(problems, "move \"late_grab\": synced reaction \"thrown\" must start at the grab time"));
    CHECK(!mentions(problems, "move \"apart_grab\""));   // clips recorded apart may be offset in time
    CHECK(mentions(problems, "strike uses the throw reaction"));
    CHECK(mentions(problems, "move \"late_grab\": a throw is a super: it needs a \"cost\""));
}

TEST("guard rule: a dodge avoids its levels completely") {
    MoveLibrary lib = sample();
    lib.addGuard(GuardData("duck", "", {"guard", 0, 1}, 0.2, 0.5, {AttackLevel::High}, GuardKind::Dodge));
    const HitResolver resolver(lib);
    HitData hit;
    hit.onHit = "flinch";
    hit.damage = 9;
    hit.level = AttackLevel::High;
    const HitOutcome under = resolver.resolve(hit, lib.guard("duck"), 0.3);
    CHECK(under.result == HitOutcome::Result::Evaded);
    CHECK_EQ(under.damage, 0);
    CHECK_NEAR(under.blockstun, 0.0, 1e-12);   // unlike a block, no blockstun
    hit.level = AttackLevel::Low;               // ducking doesn't help against a sweep
    CHECK(resolver.resolve(hit, lib.guard("duck"), 0.3).result == HitOutcome::Result::Hit);
    CHECK(lib.guard("guard_high")->kind() == GuardKind::Block);
}

TEST("hit resolver: only stomps hit a fighter on the floor") {
    HitData kick;
    HitData stomp;
    stomp.hitsDowned = true;
    CHECK(HitResolver::canHit(kick, Pose::Stand));
    CHECK(!HitResolver::canHit(kick, Pose::LieFaceUp));
    CHECK(!HitResolver::canHit(kick, Pose::LieFaceDown));
    CHECK(HitResolver::canHit(stomp, Pose::LieFaceUp));
    CHECK(HitResolver::canHit(stomp, Pose::Stand));
}

TEST("validator: a move that ends on the floor needs a way to get up") {
    MoveLibrary lib = sample();
    HitData h;
    h.time = 0.5;
    h.onHit = "flinch";
    lib.addMove(MoveData("floor_kick", "", "kick", {"combo", 0, 1}, {h}, {}, 0.1, 0.15, Pose::LieFaceUp, 1.0, Pose::LieFaceUp));
    CHECK(mentions(LibraryValidator().check(lib), "move \"floor_kick\": ends lie_up but \"getups\" has no way up"));
    lib.setGetup(Pose::LieFaceUp, {"getup", 0, 1.5});
    CHECK(!mentions(LibraryValidator().check(lib), "floor_kick"));
    CHECK(lib.getup(Pose::LieFaceUp) != nullptr);
    CHECK(lib.getup(Pose::LieFaceDown) == nullptr);
}

TEST("validator: guards cannot block throws") {
    MoveLibrary lib = sample();
    lib.addGuard(GuardData("cheat", "", {"guard", 0, 2}, 0.5, 1.5, {AttackLevel::Throw}));
    lib.addGuard(GuardData("late", "", {"guard", 0, 1}, 0.5, 1.5, {AttackLevel::High}));
    const auto problems = LibraryValidator().check(lib);
    CHECK(mentions(problems, "guard \"cheat\": throws cannot be blocked"));
    CHECK(mentions(problems, "guard \"late\": \"active\" must lie inside [from, to]"));
}

TEST("library: errors name the entry that is wrong") {
    const std::string bad = std::string(kSample).replace(std::string(kSample).find("\"level\": \"high\", \"damage\": 4"),
                                                        std::string("\"level\": \"high\"").size(), "\"level\": \"sky\"");
    try {
        MoveLibrary::fromJsonText(bad);
        test::fail(__FILE__, __LINE__, "expected LibraryLoadError");
    } catch (const LibraryLoadError& e) {
        const std::string msg = e.what();
        CHECK(msg.find("moves[0] (\"jab\")") != std::string::npos);
        CHECK(msg.find("sky") != std::string::npos);
    }
    CHECK_THROWS(MoveLibrary::fromJsonText("{ not json"), LibraryLoadError);
    CHECK_THROWS(MoveLibrary::fromFile("does/not/exist.json"), LibraryLoadError);
}

TEST("library: duplicate ids are rejected") {
    MoveLibrary lib = sample();
    CHECK_THROWS(lib.addMove(*lib.move("jab")), std::invalid_argument);
    CHECK_THROWS(lib.addClip({"jab", "x.fbx"}), std::invalid_argument);
}

TEST("data/moves.json: loads and passes every check") {
    const MoveLibrary lib = MoveLibrary::fromFile(std::string(SD_DATA_DIR) + "/moves.json");
    const auto problems = LibraryValidator().check(lib);
    for (const auto& p : problems) std::cout << "        " << p << "\n";
    CHECK(problems.empty());
    CHECK(lib.moves().size() >= 15);
    CHECK(lib.guard("guard_high") && lib.guard("guard_low"));
    for (const MoveData& m : lib.moves()) {
        for (const HitData& h : m.hits()) CHECK(h.reach > 0.0);   // measured with prototype/move_tester
    }
    // every attack level is covered by at least one move
    for (AttackLevel level : {AttackLevel::High, AttackLevel::Mid, AttackLevel::Low, AttackLevel::Throw}) {
        bool found = false;
        for (const MoveData& m : lib.moves()) {
            for (const HitData& h : m.hits()) found = found || h.level == level;
        }
        CHECK(found);
    }
}
