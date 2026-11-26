#include <string>

#include "TestFramework.h"
#include "combat/LibraryValidator.h"
#include "combat/MoveLibrary.h"

using namespace sd;

namespace {

// A knight with a sword and a shield, and a flying throw that holds the neck between the legs.
const char* kKnight = R"({
  "clips": {
    "idle": { "file": "idle.fbx" }, "walk": { "file": "walk.fbx" }, "slash": { "file": "slash.fbx" },
    "jab": { "file": "jab.fbx" }, "hit": { "file": "hit.fbx" }, "block": { "file": "block.fbx" },
    "duck": { "file": "duck.fbx" }, "leap": { "file": "leap.fbx" }, "thrown": { "file": "thrown.fbx" }
  },
  "locomotion": {
    "idle": [ { "clip": "idle", "from": 0, "to": 2 } ],
    "forward": { "clip": "walk", "from": 0, "to": 1 },
    "backward": { "clip": "walk", "from": 0, "to": 1 }
  },
  "guards": [
    { "id": "shield_up", "clip": "block", "from": 0, "to": 1, "active": [0.2, 0.6], "blocks": ["high", "mid"] },
    { "id": "duck", "type": "dodge", "clip": "duck", "from": 0, "to": 1, "active": [0.2, 0.6], "blocks": ["high"] }
  ],
  "reactions": [
    { "id": "flinch", "steps": [ { "clip": "hit", "from": 0, "to": 0.4 } ] },
    { "id": "thrown", "steps": [ { "clip": "thrown", "from": 1, "to": 3, "sync": true } ] }
  ],
  "weapons": [
    { "id": "sword", "name": "Sword", "hand": "RightHand", "blade": 0.42, "width": 0.028 },
    { "id": "shield", "name": "Shield", "kind": "shield", "hand": "LeftHand", "radius": 0.17 }
  ],
  "moves": [
    { "id": "slash", "weapon": "sword", "clip": "slash", "from": 0, "to": 1.2,
      "hits": [ { "time": 0.5, "limb": "Weapon", "level": "high", "onHit": "flinch" } ] },
    { "id": "jab", "clip": "jab", "from": 0, "to": 0.8, "hits": [ { "time": 0.3, "limb": "LeftHand", "level": "high", "onHit": "flinch" } ] },
    { "id": "leap", "kind": "throw", "clip": "leap", "from": 0, "to": 2,
      "pairing": { "mode": "offset", "distance": 0.3 },
      "hold": { "from": 0.9, "to": 1.9, "victim": "Neck", "attacker": ["LeftUpLeg", "RightUpLeg"], "offset": 0,
                "vertical": true, "mover": "attacker", "squeeze": "legs" },
      "hits": [ { "time": 1.0, "level": "throw", "onHit": "thrown" } ] }
  ],
  "styles": [
    { "id": "knight", "name": "Knight", "weapons": ["sword", "shield"],
      "controls": { "punch": { "neutral": "slash" }, "kick": { "neutral": "jab" },
                    "dodge": { "neutral": "duck" }, "guard": { "neutral": "shield_up", "forward": "leap" } } }
  ]
})";

MoveLibrary knight() { return MoveLibrary::fromJsonText(kKnight); }

bool mentions(const std::vector<std::string>& problems, const std::string& text) {
    for (const auto& p : problems) {
        if (p.find(text) != std::string::npos) return true;
    }
    return false;
}

}  // namespace

TEST("weapons: read from data; a style carries them and a move strikes with one") {
    const MoveLibrary lib = knight();
    CHECK_EQ(lib.weapons().size(), 2u);
    const WeaponData* sword = lib.weapon("sword");
    const WeaponData* shield = lib.weapon("shield");
    CHECK(sword && shield);
    CHECK(sword->strikes() && !shield->strikes());
    CHECK_EQ(shield->hand(), std::string("LeftHand"));
    CHECK_NEAR(sword->tipDistance(), 0.04 + 0.42, 1e-9);   // default guard position + blade
    CHECK_NEAR(shield->shape().radius, 0.17, 1e-9);
    CHECK_EQ(lib.move("slash")->weapon(), std::string("sword"));
    CHECK(lib.move("jab")->weapon().empty());
    CHECK_EQ(lib.style("knight")->weapons().size(), 2u);
    CHECK(LibraryValidator().check(lib).empty());
    CHECK_THROWS(parseWeaponKind("bow"), std::invalid_argument);
}

TEST("validator: a weapon hit needs a blade, and a style one known weapon per hand") {
    MoveLibrary lib = knight();
    const MoveData& slash = *lib.move("slash");
    MoveData bare("bare_slash", "", "", slash.clip(), slash.hits());           // "Weapon" hit, no weapon
    MoveData bash("shield_slash", "", "", slash.clip(), slash.hits());         // "Weapon" hit with a shield
    bash.setWeapon("shield");
    MoveData lost("lost_slash", "", "", slash.clip(), slash.hits());
    lost.setWeapon("axe");
    lib.addMove(bare);
    lib.addMove(bash);
    lib.addMove(lost);
    lib.addWeapon(WeaponData("dagger", "", WeaponKind::Blade, "RightHand", WeaponShape{}));   // no blade length
    lib.addStyle(FightingStyle("dual", "", lib.locomotion(), lib.style("knight")->controls(), {"sword", "dagger", "spear"}));
    const auto problems = LibraryValidator().check(lib);
    CHECK(mentions(problems, "move \"bare_slash\": a \"Weapon\" hit needs the move's \"weapon\" to be a blade"));
    CHECK(mentions(problems, "move \"shield_slash\": a \"Weapon\" hit needs"));
    CHECK(mentions(problems, "move \"lost_slash\": unknown weapon \"axe\""));
    CHECK(mentions(problems, "weapon \"dagger\": a blade needs a length and a width"));
    CHECK(mentions(problems, "style \"dual\": two weapons in the RightHand"));
    CHECK(mentions(problems, "style \"dual\": unknown weapon \"spear\""));
}

TEST("hold: the attacker in the air is moved, in height too, and its legs squeeze") {
    const MoveLibrary lib = knight();
    const Hold& h = *lib.move("leap")->staging().hold;
    CHECK(h.mover == Hold::Mover::Attacker);
    CHECK(h.vertical);
    CHECK_EQ(h.squeeze, std::string("legs"));
    CHECK_NEAR(*h.offset, 0.0, 1e-9);
    CHECK(parseHoldMover("victim") == Hold::Mover::Victim);
    CHECK_THROWS(parseHoldMover("both"), std::invalid_argument);

    MoveLibrary bad = knight();
    MoveData leap = *bad.move("leap");
    MoveData copy("leap_bad", "", "throw", leap.clip(), leap.hits(), leap.pairing());
    MoveStaging s = leap.staging();
    s.hold->mover = Hold::Mover::Victim;   // a standing victim can't be lifted
    s.hold->squeeze = "toes";
    copy.setStaging(s);
    bad.addMove(copy);
    const auto problems = LibraryValidator().check(bad);
    CHECK(mentions(problems, "move \"leap_bad\": a \"vertical\" hold must move the attacker"));
    CHECK(mentions(problems, "move \"leap_bad\": \"squeeze\" must be legs or arms"));
}
