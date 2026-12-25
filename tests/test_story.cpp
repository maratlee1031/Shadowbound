// The story mode's core (src/story): the story as written in data/story.json, a fight's own terms, the goals and their
// stars, what is open, the saved progress, the Endless mode, and the computer that learns.
#include <set>
#include <string>

#include "TestFramework.h"
#include "fight/CpuController.h"
#include "fight/Fight.h"
#include "fight/KombatData.h"
#include "story/Endless.h"
#include "story/MatchTally.h"
#include "story/StoryBook.h"
#include "story/StoryProgress.h"

using namespace sd::fight;
using namespace sd::story;

namespace {

const KombatLibrary& kombat() {
    static KombatLibrary lib = KombatLibrary::fromFiles(std::string(SD_DATA_DIR) + "/kombat.json",
                                                        std::string(SD_DATA_DIR) + "/kombat_clips.json");
    return lib;
}

const StoryBook& book() {
    static StoryBook b = StoryBook::fromFile(std::string(SD_DATA_DIR) + "/story.json");
    return b;
}

// the left one presses a button again and again while it walks in; how much health the right one has lost after `frames`
int mash(Fight& f, CpuController* cpu, int frames) {
    for (int t = 0; t < frames && f.fighter(1).health() > 0; ++t) {
        FrameInput in;
        in.x = f.fighter(0).facing();
        if (t % 5 < 2) in.held = kButton1;
        f.step(in, cpu ? cpu->nextInput(f, 1) : FrameInput{});
    }
    return f.fighter(1).maxHealth() - f.fighter(1).health();
}

}  // namespace

TEST("story: story is whole") {
    int won = 0, lost = 0, scenes = 0, helps = 0, stars = 0;
    std::set<std::string> ways;
    for (const Ending& e : book().endings()) ways.insert(e.id);
    for (const Chapter& c : book().chapters()) {
        CHECK(!c.title.empty() && !c.about.empty() && !c.fights.empty() && c.hero == "oni");
        for (const StoryFight& f : c.fights) {
            CHECK((std::set<std::string>{"dojo", "temple", "gate", "forest", "cell", "garden"}.count(f.stage) == 1));
            CHECK(f.path.empty() || ways.count(f.path) == 1);
            if (f.rival.empty()) {   // nobody to fight: only its film
                ++scenes;
                CHECK(f.goals.empty() && !f.film.empty() && f.afterFilm.empty());
                continue;
            }
            (f.lost ? lost : won)++;
            helps += !f.help.empty();
            stars += static_cast<int>(f.goals.size());
            CHECK(f.goals.size() == (f.lost ? 0u : 3u));
            CHECK(!kombat().character(f.rival).id.empty());
            CHECK(f.as.empty() || !kombat().character(f.as).id.empty());
            // whoever cannot win meets somebody who only falls to get up again, and hits harder all the time (and most of
            // them end it with an execution of their own; a hero's shadow only goes down)
            CHECK(!f.lost || (f.foe.rises && f.foe.grows > 0.0 && (f.foe.doom > 0.0) != f.heroShadow && f.rounds == 1 && !f.afterFilm.empty()));
            CHECK((f.hero.awakens > 0.0) == !f.midFilm.empty() && (f.midFilm.empty() || (f.foe.rises && f.rounds == 1)));
            CHECK(f.help.empty() == f.helpVoice.empty());
            CHECK(!f.foe.boosts && f.foe.spared != f.foe.mercy);
            for (const Goal& g : f.goals) CHECK(!g.text().empty());
        }
    }
    CHECK(book().chapters().size() == 7 && won == 17 && lost == 4 && scenes == 2 && helps == 6);
    CHECK(ways.size() == 2);
    CHECK(book().starsInAll() == stars);
    // nobody knows how to boost before the monk teaches it
    CHECK(!book().fight("vow_3")->hero.boosts && book().fight("vow_4")->hero.boosts && book().fight("no_2")->hero.boosts);
}

TEST("story: terms change a fight") {
    Fight plain(kombat(), "oni", "murdock", 150.0);
    Fight strong(kombat(), "oni", "murdock", 150.0);
    FightTerms t;
    t.deals = 2.0;
    strong.fighter(0).setTerms(t);
    const int usual = mash(plain, nullptr, 40), twice = mash(strong, nullptr, 40);
    CHECK(usual > 0);
    CHECK(twice >= 2 * usual - 3 && twice <= 2 * usual + 3);

    Fight tough(kombat(), "oni", "murdock", 150.0);
    FightTerms h;
    h.health = 2.0;
    h.startHealth = 0.5;
    h.startMeter = 150;
    tough.fighter(1).setTerms(h);
    CHECK(tough.fighter(1).maxHealth() == 2 * tough.fighter(1).data().health);
    CHECK(tough.fighter(1).health() == tough.fighter(1).data().health);
    CHECK(tough.fighter(1).meter() == 150);
}

TEST("story: a shadow has no meter and no boost") {
    int shadows = 0;
    for (const auto& chapter : book().chapters())
        for (const auto& fight : chapter.fights) {
            CHECK(!fight.foe.boosts);
            shadows += fight.shadow;
        }
    CHECK(shadows >= 6);

    Fight f(kombat(), "oni", "murdock", 150.0);
    FightTerms t;
    t.boosts = false;
    t.startMeter = 200;
    f.fighter(1).setTerms(t);
    mash(f, nullptr, 200);
    CHECK(f.fighter(0).meter() > 0);
    CHECK(f.fighter(1).meter() == 0 && !f.fighter(1).startBoost());
}

TEST("story: terms drain regen and chip never kill") {
    Fight f(kombat(), "oni", "murdock", 150.0);
    FightTerms burns;
    burns.drain = 5000.0;
    f.fighter(1).setTerms(burns);
    for (int i = 0; i < 120; ++i) f.step({}, {});
    CHECK(f.fighter(1).health() == 1);

    Fight g(kombat(), "oni", "murdock", 400.0);
    FightTerms heals;
    heals.startHealth = 0.5;
    heals.regen = 60.0;
    g.fighter(1).setTerms(heals);
    const int before = g.fighter(1).health();
    for (int i = 0; i < 60; ++i) g.step({}, {});
    CHECK(g.fighter(1).health() >= before + 58 && g.fighter(1).health() <= before + 61);

    Fight c(kombat(), "oni", "murdock", 150.0);
    FightTerms cuts;
    cuts.chip = 100.0;
    c.fighter(0).setTerms(cuts);
    FrameInput guard;
    guard.held = kBlock;
    for (int t2 = 0; t2 < 120; ++t2) {
        FrameInput in;
        if (t2 > 20 && t2 % 20 < 2) in.held = kButton1;
        c.step(in, guard);
    }
    CHECK(c.fighter(1).health() == 1);
}

TEST("story: whoever has more to say is not executed") {
    CHECK(book().fight("tool_1")->foe.spared);
    CHECK(!book().fight("no_1")->foe.spared);
    for (const bool spared : {false, true}) {
        Fight f(kombat(), "oni", "knight", 160.0);
        FightTerms t;
        t.spared = spared;
        f.fighter(1).setTerms(t);
        f.fighter(1).takeDamage(f.fighter(1).health() - 1);
        bool dazed = false;
        mash(f, nullptr, 600);
        for (int i = 0; i < 300; ++i) {
            f.step({}, {});
            dazed |= f.fighter(1).dazed();
        }
        CHECK(dazed == !spared);
        CHECK((f.winner() == 0) == spared);   // (dazed, it is not over yet)
    }
}

TEST("story: tally counts goals") {
    Fight f(kombat(), "oni", "murdock", 150.0);
    MatchTally tally;
    tally.beginRound(f);
    f.fighter(1).takeDamage(f.fighter(1).health() - 1);
    mash(f, nullptr, 200);
    tally.endRound(0);
    CHECK(tally.maxCombo >= 1);
    CHECK(tally.roundsWon == 1 && tally.frames > 0);
    CHECK(tally.met({Goal::Kind::Win, 0}, true) && !tally.met({Goal::Kind::Win, 0}, false));
    CHECK(tally.met({Goal::Kind::Flawless, 0}, true));
    CHECK(tally.met({Goal::Kind::NoThrows, 0}, true));
    CHECK(tally.met({Goal::Kind::NoBlock, 0}, true));
    CHECK(tally.met({Goal::Kind::Health, 100}, true));
    CHECK(!tally.met({Goal::Kind::Combo, 50}, true));
    StoryFight none;
    none.goals = {{Goal::Kind::Win, 0}, {Goal::Kind::Combo, 50}, {Goal::Kind::Health, 50}};
    CHECK(tally.stars(none, true) == 5u);
    CHECK(tally.stars(none, false) == 0u);
}

TEST("story: tally counts throws") {
    Fight f(kombat(), "murdock", "oni", 90.0);
    MatchTally tally;
    tally.beginRound(f);
    FrameInput grab;
    grab.held = kThrow;
    f.step(grab, {});
    for (int i = 0; i < 200; ++i) f.step({}, {});
    CHECK(tally.throws == 1);
}

TEST("story: progress opens and saves") {
    StoryProgress p;
    const Chapter& first = book().chapters().front();
    const Chapter* king = book().chapter("king");
    CHECK(king != nullptr);
    CHECK(p.isOpen(book(), first.fights[0].id));
    CHECK(!p.isOpen(book(), first.fights[1].id));
    CHECK(!p.isOpen(book(), *king));
    CHECK(p.addStars(first.fights[0].id, 5u) == 5u);
    CHECK(p.addStars(first.fights[0].id, 7u) == 2u);   // only what is new
    CHECK(p.stars() == 3);
    CHECK(p.isOpen(book(), first.fights[1].id));
    p.sawOpening = true;
    p.helped.insert("tool_3");
    p.pass("vow_3");
    p.path = "no";
    p.endings.insert("no");
    CHECK(p.endlessOver("oni", 7) && !p.endlessOver("oni", 6));
    const StoryProgress q = StoryProgress::parse(p.toJson());
    CHECK(q.stars() == p.stars() && q.sawOpening && q.endings.count("no") == 1 && q.bestOf("oni") == 7);
    CHECK(q.helped.count("tool_3") == 1 && q.won("vow_3") && q.path == "no");
}

TEST("story: from the first fight to the last, either way") {
    for (const std::string way : {"yes", "no"}) {
        StoryProgress p;
        int fights = 0;
        for (const StoryFight* f = &book().chapters().front().fights.front(); f; f = p.next(book(), f->id)) {
            ++fights;
            CHECK(f->path.empty() || f->path == way);
            CHECK(p.isPlayable(book(), f->id));
            if (f->lost || f->rival.empty()) p.pass(f->id);
            else p.addStars(f->id, 1u);
            CHECK(p.isPlayable(book(), f->id) == !f->lost);   // (what is lost is lost once)
            if (p.isParting(book(), f->id)) {
                CHECK(p.next(book(), f->id) == nullptr);
                p.path = way;
            }
        }
        CHECK(fights == (way == "yes" ? 19 : 21));
        CHECK(p.chaptersFinished(book()) == 7);
        // the other way is open once an ending has been seen
        const std::string other = way == "yes" ? "no_1" : "yes_1";
        CHECK(!p.isOpen(book(), other));
        p.endings.insert(way);
        CHECK(p.isPlayable(book(), other));
    }
}

TEST("story: the King's help is worth something, and is paid for in the end") {
    StoryProgress p;
    const StoryFight& gate = *book().fight("tool_3");
    const StoryFight& last = *book().fight("no_2");
    CHECK(p.heroTerms(gate).deals == 1.0 && p.heroTerms(last).startHealth == 1.0);
    p.helped = {"tool_3"};
    CHECK(p.heroTerms(gate).deals > 1.2 && p.heroTerms(gate).takes < 0.9);
    CHECK(p.heroTerms(*book().fight("hunt_1")).deals == 1.0);   // (that one fight only)
    CHECK(p.heroTerms(last).startHealth < 1.0);
    p.helped = {"tool_3", "hunt_1", "vow_2", "notme_2", "asleep_2", "door_2"};
    CHECK(p.heroTerms(last).startHealth >= 0.5);
}

// the computer plays both sides: whoever cannot win falls within a minute or so, whatever happens to the other one
TEST("story: a fight that cannot be won ends, and is lost") {
    for (const char* id : {"vow_3", "notme_3", "king_1"}) {
        const StoryFight& f = *book().fight(id);
        for (unsigned seed = 1; seed <= 3; ++seed) {
            Fight fight(kombat(), f.as.empty() ? "oni" : f.as, f.rival, 160.0);
            fight.fighter(0).setTerms(f.hero);
            fight.fighter(1).setTerms(f.foe);
            CpuController a(CpuProfile::forSkill(0.8), seed), b(CpuProfile::forSkill(f.skill), seed + 100);
            int t = 0;
            bool struck = false;   // out of nowhere, by the other one's own execution
            for (; t < 60 * 70 && !struck; ++t) {
                const FrameInput left = a.nextInput(fight, 0);
                fight.step(left, b.nextInput(fight, 1));
                CHECK(fight.fighter(1).health() > 0 && !fight.fighter(1).dazed() && !fight.fighter(0).dazed());
                for (const FightEvent& e : fight.events()) struck |= e.type == FightEvent::Type::Fatality && e.attacker == 1;
            }
            CHECK(struck && fight.winner() == 1);
            CHECK(t > 60 * 8);
        }
    }
}

// ... and the hero's shadow goes down before the monk without an execution, whoever plays it
TEST("story: the shadow falls before the monk, and nobody executes it") {
    const StoryFight& f = *book().fight("hunt_2");
    CHECK(f.heroShadow && f.lost && f.hero.spared);
    for (unsigned seed = 1; seed <= 4; ++seed) {
        Fight fight(kombat(), "oni", f.rival, 160.0);
        fight.fighter(0).setTerms(f.hero);
        fight.fighter(1).setTerms(f.foe);
        CpuController a(CpuProfile::forSkill(0.9), seed), b(CpuProfile::forSkill(f.skill), seed + 100);
        int t = 0;
        for (; t < 60 * 100 && fight.winner() < 0; ++t) {
            const FrameInput left = a.nextInput(fight, 0);
            fight.step(left, b.nextInput(fight, 1));
            CHECK(fight.fighter(1).health() > 0);
            for (const FightEvent& e : fight.events()) CHECK(e.type != FightEvent::Type::Fatality);
        }
        std::printf("    the shadow, seed %u: %.1f s\n", seed, t / 60.0);
        CHECK(fight.winner() == 1 && t > 60 * 8);
    }
}

// whoever awakens cannot be beaten, and then its next blow is the last one
TEST("story: the King falls to one blow, once Shura has awakened") {
    const StoryFight& f = *book().fight("no_2");
    for (const bool press : {true, false}) {
        Fight fight(kombat(), "oni", f.rival, 300.0);
        fight.fighter(0).setTerms(f.hero);
        fight.fighter(1).setTerms(f.foe);
        fight.fighter(1).takeDamage(100000);
        CHECK(fight.fighter(1).health() == 1);
        for (int t = 0; t < 60 * 6; ++t) fight.step({}, {});
        CHECK(fight.fighter(1).health() > 1 && !fight.fighter(0).wakes());
        fight.fighter(0).takeDamage(100000);
        CHECK(fight.fighter(0).health() == 1 && fight.fighter(0).wakes());
        fight.awaken(0);
        CHECK(!fight.fighter(0).wakes() && fight.fighter(0).canAct() && fight.fighter(1).canAct());
        CHECK(std::abs(fight.fighter(1).x() - fight.fighter(0).x()) == Fight::kAwakeApart);
        int struck = -1;
        for (int t = 0; t < 60 * 8 && struck < 0; ++t) {
            FrameInput in;
            if (press && t == 30) in.held = kButton1;
            FrameInput foe;   // (it may press what it likes: it only stands there)
            foe.held = t % 2 ? kButton2 : 0;
            fight.step(in, foe);
            for (const FightEvent& e : fight.events()) {
                CHECK(e.attacker == 0);
                if (e.type == FightEvent::Type::Fatality) struck = t;
            }
        }
        CHECK(press ? struck == 30 : struck > 60 * 4);
        CHECK(fight.winner() == 0);
    }
}

TEST("story: a shadow gets up from every execution, and is beaten by being left alone") {
    const StoryFight& f = *book().fight("no_1");
    for (const bool strike : {false, true}) {
        Fight fight(kombat(), "oni", f.rival, 160.0);
        fight.fighter(1).setTerms(f.foe);
        fight.fighter(1).takeDamage(fight.fighter(1).health());
        bool executed = false;
        int dazed = 0;
        for (int t = 0; t < 60 * 12; ++t) {
            FrameInput in;
            if (strike && fight.fighter(1).executionOpen()) in.held = Fighter::kExecutionButton;
            fight.step(in, {});
            dazed += fight.fighter(1).dazed();
            executed |= fight.fighter(1).pairedVictim();
        }
        CHECK(!executed && dazed > 0);
        CHECK((fight.winner() == 0) == !strike);
        CHECK((fight.fighter(1).health() == fight.fighter(1).maxHealth()) == strike);
    }
}

TEST("story: endless goes on and repeats by seed") {
    EndlessRun a("oni", 7, 100), b("oni", 7, 100);
    std::string last;
    for (int i = 1; i <= 30; ++i) {
        CHECK(a.next().rival == b.next().rival && a.next().rival != last);
        last = a.next().rival;
        CHECK(a.floor() == i && a.next().boss == (i % EndlessRun::kBossEvery == 0));
        a.won(0.5);
        b.won(0.5);
        CHECK(a.choosing() && a.offers() == b.offers());
        CHECK(std::set<std::string>(a.offers().begin(), a.offers().end()).size() == a.offers().size());
        a.take(0);
        b.take(0);
        CHECK(!a.choosing());
    }
    for (const Boon& boon : EndlessRun::boons()) CHECK(a.taken(boon.id) <= boon.most);
    CHECK(EndlessRun("oni", 3, 0).terms().deals == 1.0);
    // with no stars only the first boons are on offer
    EndlessRun poor("oni", 11, 0);
    for (int i = 0; i < 20; ++i) {
        poor.won(0.4);
        for (const std::string& id : poor.offers()) CHECK(EndlessRun::boon(id)->stars == 0);
        poor.take(0);
    }
}

TEST("story: cpu learns from a mashed button") {
    int learned = 0, plain = 0;
    for (std::uint32_t seed = 1; seed <= 12; ++seed) {
        CpuProfile p = CpuProfile::forSkill(0.5);
        CpuController clever(p, seed);
        p.learns = 0.0;
        CpuController slow(p, seed);
        Fight a(kombat(), "monk", "murdock", 300.0), b(kombat(), "monk", "murdock", 300.0);
        learned += mash(a, &clever, 1500);
        plain += mash(b, &slow, 1500);
    }
    CHECK(learned < plain);
}
