// A player's record (src/story/PlayerRecord): what a match adds to it, and that it is saved and read back whole.
#include <fstream>
#include <iterator>
#include <set>

#include "TestFramework.h"
#include "fight/KombatData.h"
#include "story/PlayerRecord.h"
#include "story/Duels.h"
#include "story/Trophies.h"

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

TEST("trophies: won by the record alone, and told once") {
    PlayerRecord p;
    CHECK_EQ(trophiesWon(p), 0);
    PlayerRecord q = p;
    q.add({"oni", "oni", "cpu", true, 9, 1, 1, 0});
    const std::vector<const Trophy*> won = newTrophies(p, q);
    std::string ids;
    for (const Trophy* t : won) ids += std::string(t->id) + " ";
    CHECK_EQ(ids, std::string("first win combo8 perfect kill mirror "));
    CHECK_EQ(trophiesWon(q), 6);
    CHECK_EQ(trophyPoints(q), 60);
    CHECK(newTrophies(q, q).empty());
}

TEST("trophies: a slump, and the way out of it") {
    PlayerRecord p;
    for (int i = 0; i < 3; ++i) p.add({"monk", "oni", "cpu", false, 0, 0, 0, 0});
    CHECK_EQ(p.worstStreak, 3);
    CHECK_EQ(p.turnarounds, 0);
    MatchDeeds m{"monk", "oni", "cpu", true, 0, 0, 0, 0};
    m.roundsLost = 1, m.hour = 3, m.quickest = 900, m.finales = {"PA_F09", "PA_F09"};
    p.add(m);
    CHECK_EQ(p.turnarounds, 1);
    CHECK_EQ(p.comebacks, 1);
    CHECK_EQ(p.nights, 1);
    CHECK_EQ(p.losing, 0);
    CHECK_EQ(p.finales.at("PA_F09"), 2);
    CHECK_EQ(PlayerRecord::parse(p.toJson()).toJson(), p.toJson());
    std::string ids;
    for (const Trophy& t : trophies()) ids += t.won(p) ? std::string(t.id) + " " : "";
    CHECK_EQ(ids, std::string("first win plot behind quick burst night "));
}

TEST("trophies: each has its own name and words, and the crown wants all the others") {
    std::set<std::string> ids, names;
    int crowns = 0;
    for (const Trophy& t : trophies()) {
        ids.insert(t.id), names.insert(t.name);
        CHECK(t.goal > 0 && *t.how);
        if (t.rank != TrophyRank::Crown) continue;
        ++crowns;
        CHECK_EQ(t.goal, static_cast<int>(trophies().size()) - 1);
    }
    CHECK_EQ(ids.size(), trophies().size());
    CHECK_EQ(names.size(), trophies().size());
    CHECK_EQ(crowns, 1);
}

TEST("trophies: a run of duels can win what is asked of it") {
    PlayerRecord p;
    const auto won = [&p] {
        std::string ids;
        for (const Trophy& t : trophies())
            if (std::string(t.id).rfind("run", 0) == 0 && t.won(p)) ids += std::string(t.id) + " ";
        return ids;
    };
    p.runs["oni"] = 2;
    CHECK_EQ(won(), std::string(""));
    p.runs["oni"] = 3;
    CHECK_EQ(won(), std::string("run5 "));
    p.runs["oni"] = DuelsRun::kRivals;
    CHECK_EQ(won(), std::string("run5 run "));
    p.runs["monk"] = p.runs["knight"] = DuelsRun::kRivals;
    CHECK_EQ(won(), std::string("run5 run run3 "));
}

TEST("trophies: every execution asked for by name is one of the game's") {
    const sd::fight::KombatLibrary lib = sd::fight::KombatLibrary::fromFiles(std::string(SD_DATA_DIR) + "/kombat.json", std::string(SD_DATA_DIR) + "/kombat_clips.json");
    std::set<std::string> clips;
    for (const char* id : {"oni", "twinblast", "knight", "cyborg", "murdock", "monk"})
        for (const auto& e : lib.character(id).executions) clips.insert(e.attacker.clip);
    CHECK_EQ(clips.size(), std::size_t(12));
    PlayerRecord p;
    for (const char* clip : {"C_Frank_Damage_Critical_Katana", "C_Frank_Damage_Critical_Warrior", "PA_F10", "PA_F09", "PA_Sword2_Skill03"}) CHECK(clips.count(clip) == 1);
    for (const std::string& clip : clips) p.finales[clip] = 1;
    for (const Trophy& t : trophies())
        if (std::string(t.id) == "allkills") CHECK(t.won(p));
}
