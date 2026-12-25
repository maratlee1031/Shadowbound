// A player's record (src/story/PlayerRecord): what a match adds to it, and that it is saved and read back whole.
#include <fstream>
#include <iterator>

#include "TestFramework.h"
#include "story/PlayerRecord.h"

using namespace sd::story;
using sd::fight::FightEvent;

TEST("record: matches add up, by fighter and by mode") {
    PlayerRecord p;
    CHECK(p.favourite().empty() && p.winRate() == 0);
    p.add({"oni", "monk", "cpu", true, 5, 2, 1, 0});
    p.add({"oni", "monk", "versus", true, 3, 1, 0, 2});
    p.add({"knight", "monk", "online", false, 7, 0, 4, 0});
    CHECK_EQ(p.all.fights, 3);
    CHECK_EQ(p.all.wins, 2);
    CHECK_EQ(p.losses(), 1);
    CHECK_EQ(p.winRate(), 67);
    CHECK_EQ(p.favourite(), std::string("oni"));
    CHECK_EQ(p.with("oni").wins, 2);
    CHECK_EQ(p.in("online").fights, 1);
    CHECK_EQ(p.in("gauntlet").fights, 0);
    CHECK_EQ(p.streak, 0);
    CHECK_EQ(p.bestStreak, 2);
    CHECK_EQ(p.longest, 7);
    CHECK_EQ(p.executions, 3);
    CHECK_EQ(p.perfects, 5);
    CHECK_EQ(p.escapes, 2);
}

TEST("record: each side's deeds are its own") {
    DeedCounter c;
    FightEvent e;
    e.type = FightEvent::Type::Hit, e.attacker = 1, e.combo = 4;
    c.onFightEvent(e);
    e.type = FightEvent::Type::Block, e.attacker = 0, e.perfect = true, e.combo = 0;   // (side 1 blocked it)
    c.onFightEvent(e);
    e.type = FightEvent::Type::ThrowEscape, e.attacker = 1;                            // (side 0 broke it off)
    c.onFightEvent(e);
    e.type = FightEvent::Type::Fatality, e.attacker = 0;
    c.onFightEvent(e);
    CHECK_EQ(c.of(1).longest, 4);
    CHECK_EQ(c.of(1).perfects, 1);
    CHECK_EQ(c.of(0).escapes, 1);
    CHECK_EQ(c.of(0).executions, 1);
    CHECK_EQ(c.of(0).longest + c.of(0).perfects + c.of(1).escapes + c.of(1).executions, 0);
    c.beginMatch();
    CHECK_EQ(c.of(1).longest, 0);
}

TEST("record: saved and read back") {
    PlayerRecord p;
    p.add({"oni", "knight", "cpu", true, 5, 2, 1, 0});
    p.add({"oni", "monk", "gauntlet", false, 2, 1, 0, 0, 3});
    p.add({"oni", "cyborg", "gauntlet", true, 2, 1, 0, 0, 6});
    p.add({"oni", "murdock", "gauntlet", true, 2, 1, 0, 0, 1});
    p.picture = PlayerRecord::kPhoto;
    const PlayerRecord back = PlayerRecord::parse(p.toJson());
    CHECK_EQ(back.toJson(), p.toJson());
    CHECK_EQ(back.picture, std::string("photo"));
    CHECK_EQ(back.bestRun("oni"), 6);
    CHECK_EQ(back.bestRun(), 6);
    CHECK_EQ(back.bestRun("monk"), 0);
    CHECK_EQ(back.streak, 2);
    CHECK_EQ(back.last.size(), std::size_t(4));
    CHECK_EQ(back.last[0].foe, std::string("murdock"));   // (the latest first)
    CHECK(back.last[1].won && !back.last[2].won);
    CHECK_EQ(back.last[3].against, std::string("cpu"));
    CHECK_EQ(PlayerRecord::parse("{}").all.fights, 0);
}

TEST("record: it lists the last few matches, and no more") {
    PlayerRecord p;
    for (int i = 0; i < 20; ++i) p.add({"oni", i < 19 ? "monk" : "knight", "cpu", i % 2 == 0, 0, 0, 0, 0});
    CHECK_EQ(p.last.size(), PlayerRecord::kLast);
    CHECK_EQ(p.last[0].foe, std::string("knight"));
    CHECK_EQ(p.last[1].foe, std::string("monk"));
}

TEST("record: a file of the time there were two players") {
    const PlayerRecord p = PlayerRecord::parse("{\"players\": [{\"fights\": 7, \"wins\": 5, \"picture\": \"oni\", \"runs\": {\"monk\": 3}}, {\"fights\": 2}]}");
    CHECK_EQ(p.all.fights, 7);
    CHECK_EQ(p.all.wins, 5);
    CHECK_EQ(p.picture, std::string("oni"));
    CHECK_EQ(p.bestRun("monk"), 3);
    CHECK(p.last.empty());
    CHECK_EQ(PlayerRecord::parse("{\"players\": []}").all.fights, 0);
}
