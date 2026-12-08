#include <string>

#include "TestFramework.h"
#include "combat/Controls.h"
#include "combat/HitResolver.h"
#include "combat/LibraryValidator.h"
#include "combat/MoveLibrary.h"

using namespace sd;

namespace sd {
std::ostream& operator<<(std::ostream& os, Direction v) { return os << toString(v); }
}  // namespace sd

namespace {

// A tiny library with two styles: the default walk and its own (capoeira-like) walk.
const char* kStyles = R"({
  "clips": {
    "idle": { "file": "idle.fbx" }, "walk": { "file": "walk.fbx" }, "ginga": { "file": "ginga.fbx" },
    "jab": { "file": "jab.fbx" }, "kick": { "file": "kick.fbx" }, "hit": { "file": "hit.fbx" },
    "guard": { "file": "guard.fbx" }, "duck": { "file": "duck.fbx" },
    "throw": { "file": "throw.fbx" }, "thrown": { "file": "thrown.fbx" }, "land": { "file": "land.fbx" }
  },
  "locomotion": {
    "idle": [ { "clip": "idle", "from": 0, "to": 2 } ],
    "forward": { "clip": "walk", "from": 0, "to": 1, "speed": 1.4 },
    "backward": { "clip": "walk", "from": 0, "to": 1, "speed": 1.2 }
  },
  "guards": [
    { "id": "block", "clip": "guard", "from": 0, "to": 1, "active": [0.3, 0.5], "blocks": ["high"] },
    { "id": "duck", "type": "dodge", "clip": "duck", "from": 0, "to": 1, "active": [0.2, 0.6], "blocks": ["high"] }
  ],
  "movements": [ { "id": "roll", "clip": "duck", "from": 0, "to": 1, "rate": 1.2 } ],
  "reactions": [
    { "id": "flinch", "steps": [ { "clip": "hit", "from": 0, "to": 0.4 } ] },
    { "id": "thrown", "steps": [ { "clip": "thrown", "from": 1.5, "to": 3, "sync": true } ] }
  ],
  "moves": [
    { "id": "jab", "clip": "jab", "from": 0, "to": 0.8, "hits": [ { "time": 0.3, "level": "high", "onHit": "flinch" } ],
      "chains": [ { "button": "punch", "into": "kick", "window": [0.4, 0.7] } ] },
    { "id": "kick", "clip": "kick", "from": 0, "to": 1.2, "hits": [ { "time": 0.6, "level": "mid", "onHit": "flinch" } ] },
    { "id": "rising_kick", "cost": 20, "clip": "kick", "from": 0.5, "to": 1.2, "mirror": true,
      "hits": [ { "time": 0.8, "level": "mid", "onHit": "flinch" } ] },
    { "id": "leap_throw", "kind": "throw", "cost": 40, "clip": "throw", "from": 0, "to": 2,
      "pairing": { "mode": "offset", "distance": 0.3, "lateral": 0.1, "yaw": 15 },
      "lift": { "from": 0.6, "to": 2, "dy": -0.1, "ramp": 0.3 },
      "hold": { "from": 1.2, "to": 1.9, "victim": "Head", "attacker": ["Hips"], "offset": 0.2 },
      "recover": { "clip": "land", "from": 0.5, "to": 1.5, "rate": 2 },
      "hits": [ { "time": 1.0, "level": "throw", "onHit": "thrown" } ] }
  ],
  "styles": [
    { "id": "boxer", "name": "Boxer",
      "controls": {
        "punch": { "neutral": "jab", "up_forward": "kick" },
        "kick":  { "neutral": "kick" },
        "guard": { "neutral": "block", "back": "duck" },
        "move":  { "neutral": "roll" },
        "super": { "neutral": "leap_throw" } } },
    { "id": "dancer", "name": "Dancer",
      "locomotion": {
        "idle": [ { "clip": "ginga", "from": 0, "to": 3 } ],
        "forward": { "clip": "ginga", "from": 3, "to": 4, "rate": 1.25, "speed": 1.0 },
        "backward": { "clip": "ginga", "from": 4, "to": 5, "speed": 0.75 } },
      "controls": {
        "punch": { "neutral": "jab" }, "kick": { "neutral": "kick" },
        "guard": { "neutral": "block" }, "move": { "neutral": "roll" }, "super": { "neutral": "leap_throw" } },
      "wakeUp": "rising_kick" }
  ],
  "characters": [
    { "id": "bo", "name": "Bo", "title": "The Boxer", "style": "boxer", "bio": "Quick hands." },
    { "id": "di", "name": "Di", "style": "dancer", "model": "characters/di.fbx" },
    { "id": "di_alt", "name": "Di Alt", "style": "dancer" }
  ]
})";

MoveLibrary styled() { return MoveLibrary::fromJsonText(kStyles); }

bool mentions(const std::vector<std::string>& problems, const std::string& text) {
    for (const auto& p : problems) {
        if (p.find(text) != std::string::npos) return true;
    }
    return false;
}

}  // namespace

TEST("controls: phone tilt picks one of 8 directions relative to the facing") {
    CHECK_EQ(directionFromTilt(0.05, 0.1, 1), Direction::Neutral);   // inside the dead zone
    CHECK_EQ(directionFromTilt(0.8, 0.0, 1), Direction::Forward);
    CHECK_EQ(directionFromTilt(0.8, 0.0, -1), Direction::Back);      // facing left: tilting right walks away
    CHECK_EQ(directionFromTilt(0.0, 0.8, 1), Direction::Up);
    CHECK_EQ(directionFromTilt(0.0, -0.8, -1), Direction::Down);
    CHECK_EQ(directionFromTilt(0.6, 0.6, 1), Direction::UpForward);
    CHECK_EQ(directionFromTilt(-0.6, 0.6, 1), Direction::UpBack);
    CHECK_EQ(directionFromTilt(0.6, -0.6, 1), Direction::DownForward);
    CHECK_EQ(directionFromTilt(0.6, -0.6, -1), Direction::DownBack);
    CHECK_EQ(directionFromTilt(0.9, 0.3, 1), Direction::Forward);    // 18 degrees: still the forward sector
    CHECK_EQ(parseDirection("up_back"), Direction::UpBack);
    CHECK_THROWS(parseDirection("sideways"), std::invalid_argument);
}

TEST("controls: an unbound diagonal falls back to horizontal, vertical, then neutral") {
    ControlScheme c;
    c.bind(Button::Punch, Direction::Neutral, "jab");
    c.bind(Button::Punch, Direction::Forward, "cross");
    c.bind(Button::Punch, Direction::Up, "uppercut");
    c.bind(Button::Punch, Direction::UpBack, "hook");
    CHECK_EQ(*c.action(Button::Punch, Direction::UpBack), std::string("hook"));      // its own
    CHECK_EQ(*c.action(Button::Punch, Direction::UpForward), std::string("cross"));  // horizontal part first
    CHECK_EQ(*c.action(Button::Punch, Direction::DownBack), std::string("jab"));     // nothing near: neutral
    CHECK_EQ(*c.action(Button::Punch, Direction::Up), std::string("uppercut"));
    CHECK(c.action(Button::Kick, Direction::Neutral) == nullptr);                    // button not bound at all
}

TEST("styles: each style has its own controls, and its own walk if it says so") {
    const MoveLibrary lib = styled();
    CHECK_EQ(lib.styles().size(), 2u);
    const FightingStyle* boxer = lib.style("boxer");
    const FightingStyle* dancer = lib.style("dancer");
    CHECK(boxer && dancer);
    CHECK_EQ(boxer->locomotion().forward.clip, std::string("walk"));    // the library's default walk
    CHECK_EQ(dancer->locomotion().forward.clip, std::string("ginga"));   // its own
    CHECK_NEAR(dancer->locomotion().forwardRate, 1.25, 1e-9);
    CHECK_EQ(*boxer->controls().action(Button::Super, Direction::DownForward), std::string("leap_throw"));
    CHECK_EQ(*boxer->controls().action(Button::Guard, Direction::DownBack), std::string("duck"));   // back: a dodge on the spot
    CHECK_EQ(*dancer->controls().action(Button::Guard, Direction::Forward), std::string("block"));
    CHECK(!boxer->hasWakeUp());
    CHECK(dancer->hasWakeUp() && dancer->wakeUp() == "rising_kick");   // the super button while knocked down
    CHECK(lib.move("rising_kick")->staging().mirror && !lib.move("jab")->staging().mirror);
    CHECK(LibraryValidator().check(lib).empty());
}

TEST("characters: each one fights with a style from the library; styles can be shared") {
    MoveLibrary lib = styled();
    CHECK_EQ(lib.characters().size(), 3u);
    const CharacterData* bo = lib.character("bo");
    CHECK(bo && bo->name() == "Bo" && bo->title() == "The Boxer" && bo->styleId() == "boxer" && bo->model().empty());
    CHECK(lib.character("di")->model() == "characters/di.fbx");
    CHECK(lib.character("di")->styleId() == lib.character("di_alt")->styleId());   // same moves, another look
    CHECK(LibraryValidator().check(lib).empty());

    lib.addCharacter(CharacterData("ghost", "Ghost", "no_such_style"));
    lib.addCharacter(CharacterData("nameless", "", "boxer", "", "", "nomodel"));
    const auto problems = LibraryValidator().check(lib);
    CHECK(mentions(problems, "character \"ghost\": unknown style \"no_such_style\""));
    CHECK(mentions(problems, "character \"nameless\": needs a name"));
    CHECK(mentions(problems, "character \"nameless\": \"model\" must be a model file"));
    CHECK_THROWS(lib.addCharacter(CharacterData("bo", "Bo again", "boxer")), std::invalid_argument);
}

TEST("chains: pressing again inside a move's window goes on into the next one") {
    MoveLibrary lib = styled();
    const MoveData& jab = *lib.move("jab");
    const ChainLink* c = jab.chainFor(Button::Punch, 0.5);
    CHECK(c && c->into == "kick" && c->to == 0.7);           // starts at 0.7, the rest of the jab skipped
    CHECK(!jab.chainFor(Button::Punch, 0.3));                // too early: the jab is still landing
    CHECK(!jab.chainFor(Button::Punch, 0.75));               // too late
    CHECK(!jab.chainFor(Button::Kick, 0.5));                 // another button
    CHECK(!lib.move("kick")->chainFor(Button::Punch, 0.5));  // a move without follow-ups
    CHECK(LibraryValidator().check(lib).empty());

    MoveData bad("bad_chain", "", "", jab.clip(), jab.hits());
    bad.setChains({{Button::Guard, "kick", 0.4, 0.7}, {Button::Punch, "leap_throw", 0.4, 0.7},
                   {Button::Kick, "nothing_like_this", 0.4, 0.7}, {Button::Punch, "kick", 0.6, 1.5}});
    lib.addMove(bad);
    const auto problems = LibraryValidator().check(lib);
    CHECK(mentions(problems, "chain guard -> \"kick\": only 拳, 腳 and 大招 go on into another move"));
    CHECK(mentions(problems, "chain punch -> \"leap_throw\": must go on into a standing strike"));
    CHECK(mentions(problems, "chain kick -> \"nothing_like_this\": no such move"));
    CHECK(mentions(problems, "chain punch -> \"kick\": its window must lie inside the move's clip"));
}

TEST("Mortal Kombat notation: inputs and motions") {
    const Input b2 = parseInput("B2");
    CHECK(b2.button == Button::Two && b2.direction == Direction::Back);
    CHECK(parseInput("4").direction == Direction::Neutral && parseInput("DF3").direction == Direction::DownForward);
    CHECK_EQ(toString(parseInput("DF3")), std::string("DF3"));
    CHECK(parseButton("block") == Button::Block && parseButton("throw") == Button::Throw);
    const auto motion = parseMotion("B,F");
    CHECK(motion.size() == 2u && motion[0] == Direction::Back && motion[1] == Direction::Forward);
    bool threw = false;
    try { parseInput("B5"); } catch (const std::invalid_argument&) { threw = true; }
    CHECK(threw);
}

TEST("validator: a style's wake-up must be a super that isn't a throw or a floor attack") {
    MoveLibrary lib = styled();
    const FightingStyle& boxer = *lib.style("boxer");
    for (const char* id : {"leap_throw", "jab", "nothing_like_this"}) {
        FightingStyle s(std::string("wake_") + id, "", lib.locomotion(), boxer.controls());
        s.setWakeUp(id);
        lib.addStyle(s);
    }
    const auto problems = LibraryValidator().check(lib);
    CHECK(mentions(problems, "style \"wake_leap_throw\" wakeUp -> \"leap_throw\": a wake-up must be a super"));   // a throw
    CHECK(mentions(problems, "style \"wake_jab\" wakeUp -> \"jab\": a wake-up must be a super"));                // costs nothing
    CHECK(mentions(problems, "style \"wake_nothing_like_this\" wakeUp -> \"nothing_like_this\": no such move"));
    CHECK(!mentions(problems, "style \"dancer\""));
}

TEST("validator: style buttons must lead to the right kind of action") {
    MoveLibrary lib = styled();
    ControlScheme bad;
    bad.bind(Button::Punch, Direction::Neutral, "duck");         // a dodge on the punch button
    bad.bind(Button::Kick, Direction::Neutral, "leap_throw");    // a super on the kick button
    bad.bind(Button::Move, Direction::Neutral, "jab");           // a strike on the move button
    bad.bind(Button::Guard, Direction::Forward, "roll");         // a movement on guard, and no neutral guard
    bad.bind(Button::Super, Direction::Neutral, "kick");         // a super must cost energy
    bad.bind(Button::Kick, Direction::Up, "nothing_like_this");
    lib.addStyle(FightingStyle("broken", "", lib.locomotion(), bad));
    const auto problems = LibraryValidator().check(lib);
    CHECK(mentions(problems, "punch+neutral -> \"duck\": attack buttons do standing strikes"));
    CHECK(mentions(problems, "kick+neutral -> \"leap_throw\": attack buttons do standing strikes (not supers or throws)"));
    CHECK(mentions(problems, "move+neutral -> \"jab\": move must be a movement"));
    CHECK(mentions(problems, "guard+forward -> \"roll\": guard must be a block or a dodge"));
    CHECK(mentions(problems, "super+neutral -> \"kick\": super must be a standing move with a \"cost\""));
    CHECK(mentions(problems, "style \"broken\": guard has no \"neutral\" binding"));
    CHECK(mentions(problems, "no such move, guard or movement"));
}

TEST("staging: lift eases in and out, recover adds to the busy time, hold is read") {
    const MoveLibrary lib = styled();
    const MoveData& m = *lib.move("leap_throw");
    const MoveStaging& s = m.staging();
    CHECK(s.lift.active());
    CHECK_NEAR(s.lift.at(0.5), 0.0, 1e-9);     // before it starts
    CHECK_NEAR(s.lift.at(0.75), -0.05, 1e-9);  // half way through the ease-in
    CHECK_NEAR(s.lift.at(1.3), -0.1, 1e-9);    // fully lowered
    CHECK_NEAR(s.lift.at(2.0), 0.0, 1e-9);     // back by the end
    CHECK(s.recover.has_value());
    CHECK_NEAR(m.busyTime(), 2.0 + 0.5, 1e-9);  // 1 s of landing clip at double speed
    CHECK(s.hold.has_value());
    CHECK_EQ(s.hold->victimBone, std::string("Head"));
    CHECK_NEAR(*s.hold->offset, 0.2, 1e-9);
    CHECK_NEAR(m.pairing().yaw, 15.0, 1e-9);
    CHECK(!lib.move("jab")->staging().recover && !lib.move("jab")->staging().lift.active());
}

TEST("validator: staging must fit its move") {
    MoveLibrary lib = styled();
    MoveData strike = *lib.move("jab");
    MoveData copy("jab_hold", "", "", strike.clip(), strike.hits());
    MoveStaging s;
    Hold hold;                                                           // a strike holds nobody
    hold.from = 0.1; hold.to = 0.5; hold.victimBone = "Head"; hold.attackerBones = {"Hips"};
    s.hold = hold;
    s.lift = Lift{1.5, 3.0, -0.1, 0.3};                                  // starts after the clip (0 - 0.8)
    s.recover = Recovery{{"missing_clip", 0.0, 1.0}, 0.2, 1.0};
    copy.setStaging(s);
    lib.addMove(copy);
    MoveData hop("jab_hop", "", "", strike.clip(), strike.hits());     // a lift still on at the end is fine
    MoveStaging h;
    h.lift = Lift{0.2, 3.0, -0.5, 0.3};
    hop.setStaging(h);
    lib.addMove(hop);
    const auto problems = LibraryValidator().check(lib);
    CHECK(mentions(problems, "move \"jab_hold\": only throws can \"hold\""));
    CHECK(mentions(problems, "move \"jab_hold\": \"lift\" must overlap the clip window"));
    CHECK(mentions(problems, "move \"jab_hold\" recover: unknown clip \"missing_clip\""));
    CHECK(!mentions(problems, "move \"jab_hop\""));
}

TEST("spacing: a defender standing too close is pushed out to where the move connects") {
    CHECK_NEAR(HitResolver::pushIntoRange(0.15, 0.55), 0.40, 1e-9);
    CHECK_NEAR(HitResolver::pushIntoRange(0.53, 0.55), 0.0, 1e-9);   // close enough already
    CHECK_NEAR(HitResolver::pushIntoRange(0.90, 0.55), 0.0, 1e-9);   // too far is a real miss: never pulled in
}
