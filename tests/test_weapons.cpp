#include <cmath>
#include <string>
#include <vector>

#include "TestFramework.h"
#include "combat/HitResolver.h"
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
    { "id": "shield_up", "clip": "block", "from": 0, "to": 1, "active": [0.2, 0.6], "blocks": ["high", "mid"],
      "impact": { "clip": "hit", "from": 0, "to": 0.4 } },
    { "id": "duck", "type": "dodge", "clip": "duck", "from": 0, "to": 1, "active": [0.2, 0.6], "blocks": ["high"] }
  ],
  "movements": [ { "id": "roll", "clip": "duck", "from": 0, "to": 1 } ],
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
    { "id": "leap", "kind": "throw", "cost": 50, "clip": "leap", "from": 0, "to": 2,
      "pairing": { "mode": "offset", "distance": 0.3 },
      "hold": { "from": 0.9, "to": 1.9, "victim": "Neck", "attacker": ["LeftUpLeg", "RightUpLeg"], "offset": 0,
                "vertical": true, "mover": "attacker", "squeeze": "legs" },
      "hits": [ { "time": 1.0, "level": "throw", "onHit": "thrown" } ] }
  ],
  "styles": [
    { "id": "knight", "name": "Knight", "weapons": ["sword", "shield"],
      "controls": { "punch": { "neutral": "slash" }, "kick": { "neutral": "jab" },
                    "guard": { "neutral": "shield_up", "back": "duck" }, "move": { "neutral": "roll" },
                    "super": { "neutral": "leap" } } }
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

TEST("guards: a block can rock back under the blow (impact), a dodge can't") {
    MoveLibrary lib = knight();
    const GuardData& shield = *lib.guard("shield_up");
    CHECK(shield.impact().has_value());
    CHECK_EQ(shield.impact()->clip, std::string("hit"));
    CHECK_NEAR(shield.impact()->length(), 0.4, 1e-9);
    CHECK(!lib.guard("duck")->impact());
    GuardData roll("roll", "", {"duck", 0.0, 1.0}, 0.2, 0.6, {AttackLevel::High}, GuardKind::Dodge);
    roll.setImpact({"nowhere", 0.0, 0.5});
    lib.addGuard(roll);
    const auto problems = LibraryValidator().check(lib);
    CHECK(mentions(problems, "guard \"roll\": a dodge is never hit, so it has no \"impact\""));
    CHECK(mentions(problems, "guard \"roll\" impact: unknown clip \"nowhere\""));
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

TEST("guns: a shot lands on anyone in front up to its range; it needs a gun") {
    HitData shot;
    shot.time = 0.35;
    shot.level = AttackLevel::Mid;
    shot.reach = 1.6;
    shot.range = 4.0;
    shot.onHit = "flinch";
    CHECK(shot.isShot());
    CHECK(HitResolver::inRange(shot, 0.4));       // point blank
    CHECK(HitResolver::inRange(shot, 3.9));       // across the stage
    CHECK(!HitResolver::inRange(shot, 4.2));      // too far
    CHECK(!HitResolver::inRange(shot, -0.5));     // behind
    HitData blow = shot;
    blow.range = 0.0;
    CHECK(!blow.isShot() && !HitResolver::inRange(blow, 3.9));

    MoveLibrary lib = knight();
    WeaponShape gun;
    gun.barrel = 0.1;
    lib.addWeapon(WeaponData("pistol", "", WeaponKind::Gun, "RightHand", gun));
    lib.addWeapon(WeaponData("toy", "", parseWeaponKind("gun"), "RightHand", WeaponShape{}));   // no barrel
    const MoveData& jab = *lib.move("jab");
    MoveData fire("fire", "", "", jab.clip(), {shot});
    fire.setWeapon("pistol");
    lib.addMove(fire);
    MoveData bareFire("bare_fire", "", "", jab.clip(), {shot});              // a shot without a gun
    lib.addMove(bareFire);
    const auto problems = LibraryValidator().check(lib);
    CHECK(!mentions(problems, "move \"fire\""));
    CHECK(mentions(problems, "move \"bare_fire\": a shot needs the move's \"weapon\" to be a gun"));
    CHECK(mentions(problems, "weapon \"toy\": a gun needs a barrel length"));
    CHECK(!lib.weapon("pistol")->strikes());
}

TEST("weapons: a curved blade reaches as far as its chord") {
    WeaponShape claw;
    claw.blade = 0.11;
    claw.guardAt = 0.025;
    claw.curve = 1.0;
    const WeaponData karambit("k", "", WeaponKind::Blade, "RightHand", claw);
    CHECK_NEAR(karambit.tipDistance(), 0.025 + 2.0 * 0.11 * std::sin(0.5), 1e-9);
    CHECK(karambit.tipDistance() < 0.025 + 0.11);
}

#ifndef SD_DATA_DIR
#define SD_DATA_DIR "data"
#endif

TEST("data/moves.json: the sword styles carry their weapons and every blade move names one") {
    const MoveLibrary lib = MoveLibrary::fromFile(std::string(SD_DATA_DIR) + "/moves.json");
    const FightingStyle* greatSword = lib.style("great_sword");
    const FightingStyle* swordShield = lib.style("sword_shield");
    CHECK(greatSword && swordShield);
    CHECK_EQ(greatSword->weapons().size(), 1u);
    CHECK(lib.weapon(greatSword->weapons()[0])->shape().twoHanded);
    CHECK_EQ(swordShield->weapons().size(), 2u);   // a sword in the right hand, a shield on the left arm
    int bladeMoves = 0;
    for (const MoveData& m : lib.moves()) {
        for (const HitData& h : m.hits()) {
            if (h.limb != "Weapon") continue;
            ++bladeMoves;
            CHECK(lib.weapon(m.weapon()) && lib.weapon(m.weapon())->strikes());
        }
    }
    CHECK(bladeMoves >= 10);
}

TEST("data/moves.json: the street style throws as supers (大招), the dagger style carries the shortest blade") {
    const MoveLibrary lib = MoveLibrary::fromFile(std::string(SD_DATA_DIR) + "/moves.json");
    const FightingStyle* street = lib.style("street");
    const FightingStyle* dagger = lib.style("dagger");
    CHECK(street && dagger);
    CHECK_EQ(dagger->weapons().size(), 1u);
    CHECK_EQ(dagger->weapons()[0], std::string("dagger"));
    // reach is a big advantage: the dagger is the shortest blade, and no sword is much longer
    CHECK(lib.weapon("dagger")->tipDistance() < lib.weapon("sword")->tipDistance());
    CHECK(lib.weapon("great_sword")->shape().blade <= 0.4 && lib.weapon("sword")->shape().blade <= 0.4);
    CHECK(lib.weapon("dagger")->shape().reverseGrip && !lib.weapon("sword")->shape().reverseGrip);   // held like an ice pick
    CHECK(lib.weapon("great_sword")->shape().width > lib.weapon("sword")->shape().width);           // a heavier blade
    CHECK(lib.weapon("dagger")->tipDistance() < 0.15 && lib.weapon("dagger")->shape().ring);       // a karambit
    const MoveData* shot = lib.move("st_pistol_shot");                                             // a pistol super
    CHECK(shot && shot->isSuper() && shot->hits().front().isShot() && lib.weapon(shot->weapon())->kind() == WeaponKind::Gun);
    // the street fighter is bare-handed and only draws the pistol for its gun supers (each one shot),
    // and it fires from one knee on the way up from the floor (its wake-up)
    CHECK(street->weapons().empty());
    for (Direction d : {Direction::Back, Direction::UpForward, Direction::Down}) {
        const MoveData* m = lib.move(*street->controls().action(Button::Super, d));
        CHECK(m && m->weapon() == "pistol" && m->hits().size() == 1u && m->hits().front().isShot());
    }
    const MoveData* kneel = street->hasWakeUp() ? lib.move(street->wakeUp()) : nullptr;
    CHECK(kneel && kneel->isSuper() && kneel->hits().front().isShot() && kneel->staging().recover);
    // 側身瞄射 was recorded left-handed: it is played mirrored, so the right hand holding the gun fires
    const MoveData* aim = lib.move("gun_side_aim");
    CHECK(aim && aim->staging().mirror && aim->hits().front().limb == "RightHand");
    int throws = 0;
    for (Direction d : {Direction::Neutral, Direction::Forward, Direction::Up, Direction::DownForward,
                        Direction::UpBack, Direction::DownBack}) {
        const std::string* id = street->controls().action(Button::Super, d);
        if (id && lib.move(*id) && lib.move(*id)->isThrow() && lib.move(*id)->isSuper()) ++throws;
    }
    CHECK(throws >= 6);
    // the neck grab (a force-choke recording, which levitates its victim): the victim is held on the
    // floor, with its neck in the attacker's left hand until the shove
    const ReactionData* choked = lib.reaction("choked");
    CHECK(choked && choked->steps().front().keepOnFloor && !choked->steps().back().keepOnFloor);
    const MoveData* choke = lib.move("st_choke");
    CHECK(choke && choke->staging().hold && choke->staging().hold->victimBone == "Neck");
    CHECK(choke && choke->staging().hold->attackerBones == std::vector<std::string>{"LeftHand"});
    const MoveData* knife = lib.move("st_knife");   // grabbed from behind, with a knife
    CHECK(knife && knife->weapon() == "knife" && knife->pairing().yaw == 180.0);
}
