// The duels: the rivals' rules (src/fight/Trial), the powers they leave and the run (src/story/Duels).
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>

#include "TestFramework.h"
#include "fight/CpuController.h"
#include "fight/Fight.h"
#include "story/Duels.h"

using namespace sd::fight;
using namespace sd::story;

namespace {

const KombatLibrary& kombat() {
    static KombatLibrary lib = KombatLibrary::fromFiles(std::string(SD_DATA_DIR) + "/kombat.json",
                                                        std::string(SD_DATA_DIR) + "/kombat_clips.json");
    return lib;
}

// somebody who walks up and hits, and never looks at anything else; or who also gives the rule's answer, as late as
// people are (Late frames after it shows)
struct Hands {
    bool answers = false;
    int late = 18, seen = 0, told = 0, beat = 0;
    bool stamps = false;   // jumps in when that shakes the ground (the quake it has won)
    FrameInput next(const Fight& f) {
        const Fighter& me = f.fighter(0);
        const Fighter& him = f.fighter(1);
        const Trial* t = f.trial(1);
        const bool danger = t && t->mood() == Trial::Mood::Danger;
        seen = danger ? seen + 1 : 0;
        told = t && t->helps().find("{JUMP}") != std::string::npos ? told + 1 : 0;
        ++beat;
        FrameInput in;
        const double apart = std::abs(him.x() - me.x());
        if (answers && danger && seen > late) {
            if (him.data().id == "knight") {
                if (apart < 95.0) in.held = beat % 20 < 3 ? kThrow : 0;
                else in.x = me.facing();
                return in;
            }
            if (him.data().id == "murdock") {
                in.y = told > late ? 1 : 0;
                return in;
            }
            if (him.data().id == "monk") {
                if (apart < t->reach() + 30.0) in.x = -me.facing();
                return in;
            }
            if (him.data().id != "cyborg") {
                in.held = kBlock;
                return in;
            }
        }
        // (the wrong way with STILETTO is to wait for her: on guard, a blow now and then)
        if (!answers && him.data().id == "cyborg" && beat % 150 > 25) {
            in.held = kBlock;
            return in;
        }
        if (stamps && apart < 300.0 && !me.powers().empty() && me.powers().front()->ready() >= 1.0) {
            in.y = 1;
            return in;
        }
        if (apart > 105.0) in.x = me.facing();
        else in.held = beat % 14 < 3 ? kButton1 : 0;
        return in;
    }
};

struct Result { bool won = false; int frames = 0, health = 0; int rights = 0, wrongs = 0; };

Result duel(const std::string& hero, const std::string& rival, bool answers, unsigned seed, const std::string& power = "") {
    DuelsRun run(hero);
    run.choose(rival);
    Fight f(kombat(), hero, rival);
    run.prepare(f);
    if (!power.empty()) {
        std::vector<std::unique_ptr<Power>> p;
        p.push_back(Power::make(power, 1));
        f.fighter(0).setPowers(std::move(p));
    }
    CpuController cpu(CpuProfile::forSkill(run.skill()), seed);
    Hands hands;
    hands.answers = answers;
    hands.beat = static_cast<int>(seed) * 5;
    hands.stamps = power == "quake";
    Result r;
    for (; r.frames < 60 * 120 && f.fighter(0).health() > 0 && f.fighter(1).health() > 0; ++r.frames)
        f.step(hands.next(f), cpu.nextInput(f, 1));
    r.won = f.fighter(1).health() <= 0;
    r.health = f.fighter(0).health();
    r.rights = f.trial(1)->rights();
    r.wrongs = f.trial(1)->wrongs();
    return r;
}

}  // namespace

TEST("duels: a shield lets nothing through till a throw breaks it") {
    Fight f(kombat(), "oni", "knight", 90.0);
    f.setTrial(1, Trial::make("knight", 0));
    for (int i = 0; i < 200; ++i) f.step({0, 0, static_cast<std::uint8_t>(i % 20 < 3 ? kButton1 : 0)}, {});
    CHECK_EQ(f.fighter(1).health(), f.fighter(1).maxHealth());
    CHECK(f.trial(1)->wrongs() > 2 && f.trial(1)->mood() == Trial::Mood::Danger);
    CHECK(f.trial(1)->whyLost().find("LOST TO HIS SHIELD") != std::string::npos);
    for (int i = 0; i < 400 && f.trial(1)->rights() == 0; ++i) {
        FrameInput in;
        in.x = std::abs(f.fighter(1).x() - f.fighter(0).x()) > 90.0 ? 1 : 0;
        in.held = in.x == 0 && i % 20 < 3 ? kThrow : 0;
        f.step(in, {});
    }
    CHECK_EQ(f.trial(1)->rights(), 1);
    for (int i = 0; i < 300; ++i) f.step({}, {});
    CHECK(f.fighter(1).health() < f.fighter(1).maxHealth());
    // below half it is back, and comes back again
    CHECK(!f.trial(1)->harder());
    f.fighter(1).takeDamage(f.fighter(1).health() - f.fighter(1).maxHealth() / 2 + 1);
    for (int i = 0; i < 5; ++i) f.step({}, {});
    CHECK(f.trial(1)->harder() && f.trial(1)->mood() == Trial::Mood::Danger);
}

TEST("duels: the charged blow paralyses, or its own fighter when it is blocked") {
    for (const bool guard : {false, true}) {
        Fight f(kombat(), "murdock", "oni", 260.0);
        f.setTrial(1, Trial::make("oni", 0));
        bool shockedMe = false, shockedHim = false, warned = false;
        for (int i = 0; i < 600 && !shockedMe && !shockedHim; ++i) {
            FrameInput in;
            const bool danger = f.trial(1)->mood() == Trial::Mood::Danger;
            warned |= danger;
            if (guard && danger) in.held = kBlock;
            f.step(in, {});
            shockedMe |= std::string(f.fighter(0).stateName()) == "shocked";
            shockedHim |= std::string(f.fighter(1).stateName()) == "shocked";
        }
        CHECK(warned);
        CHECK_EQ(shockedMe, !guard);
        CHECK_EQ(shockedHim, guard);
    }
}

TEST("duels: below half two blows come in a row") {
    Fight f(kombat(), "murdock", "oni", 260.0);
    f.setTrial(1, Trial::make("oni", 0));
    f.fighter(1).takeDamage(f.fighter(1).maxHealth() / 2 + 10);
    int blocks = 0;
    for (int i = 0; i < 900 && f.trial(1)->rights() == 0; ++i) {
        f.step({0, 0, static_cast<std::uint8_t>(f.trial(1)->mood() == Trial::Mood::Danger ? kBlock : 0)}, {});
        for (const FightEvent& e : f.events()) blocks += e.type == FightEvent::Type::Block ? 1 : 0;
    }
    CHECK_EQ(blocks, 2);
    CHECK_EQ(f.trial(1)->rights(), 1);
}

TEST("duels: the ground throws down who stands on it, guard or not, and not who jumps") {
    for (const bool jumps : {false, true}) {
        for (const int late : {0, 14, 26}) {
            Fight f(kombat(), "monk", "murdock", 260.0);
            f.setTrial(1, Trial::make("murdock", 0));
            int told = 0;
            for (int i = 0; i < 700 && f.trial(1)->rights() + f.trial(1)->wrongs() == 0; ++i) {
                told = f.trial(1)->helps().find("{JUMP}") != std::string::npos ? told + 1 : 0;
                f.step({0, jumps && told > late ? 1 : 0, static_cast<std::uint8_t>(jumps ? 0 : kBlock)}, {});
            }
            CHECK_EQ(f.trial(1)->rights(), jumps ? 1 : 0);
            CHECK_EQ(f.trial(1)->wrongs(), jumps ? 0 : 1);
            CHECK_EQ(f.fighter(0).health() < f.fighter(0).maxHealth(), !jumps);
            if (jumps) CHECK_EQ(std::string(f.fighter(1).stateName()), std::string("spent"));
        }
    }
}

TEST("duels: below half the ground shakes twice, and both can be jumped") {
    Fight f(kombat(), "monk", "murdock", 260.0);
    f.setTrial(1, Trial::make("murdock", 0));
    f.fighter(1).takeDamage(f.fighter(1).maxHealth() / 2 + 10);
    int told = 0;
    for (int i = 0; i < 900 && f.trial(1)->rights() + f.trial(1)->wrongs() == 0; ++i) {
        told = f.trial(1)->helps().find("{JUMP}") != std::string::npos ? told + 1 : 0;
        f.step({0, told > 18 ? 1 : 0, 0}, {});
    }
    CHECK_EQ(f.trial(1)->rights(), 1);
    CHECK_EQ(f.trial(1)->bursts(), 2);
    CHECK_EQ(f.fighter(0).health(), f.fighter(0).maxHealth());
}

TEST("duels: left alone she drinks, and a blow breaks it off") {
    Fight f(kombat(), "monk", "cyborg", 200.0);
    f.setTrial(1, Trial::make("cyborg", 0));
    f.fighter(1).takeDamage(200);
    const int hers = f.fighter(1).health();
    for (int i = 0; i < 260; ++i) f.step({}, {});
    CHECK(f.trial(1)->mood() == Trial::Mood::Danger);
    CHECK(f.fighter(1).health() > hers + 30 && f.fighter(0).health() < f.fighter(0).maxHealth() - 20);
    CHECK(f.trial(1)->whyLost().find("DRANK") != std::string::npos);
    for (int i = 0; i < 400 && f.trial(1)->rights() == 0; ++i) {
        FrameInput in;
        in.x = std::abs(f.fighter(1).x() - f.fighter(0).x()) > 105.0 ? 1 : 0;
        in.held = in.x == 0 && i % 14 < 3 ? kButton1 : 0;
        f.step(in, {});
    }
    CHECK_EQ(f.trial(1)->rights(), 1);
    CHECK_EQ(std::string(f.fighter(1).stateName()), std::string("spent"));
}

TEST("duels: the poison costs who stays in it, and is waited out") {
    for (const bool stays : {true, false}) {
        Fight f(kombat(), "oni", "monk", 160.0);
        f.setTrial(1, Trial::make("monk", 0));
        for (int i = 0; i < 700 && std::string(f.fighter(1).stateName()) != "spent"; ++i) {
            const bool danger = f.trial(1)->mood() == Trial::Mood::Danger;
            f.step({!stays && danger ? -1 : 0, 0, 0}, {});
        }
        CHECK_EQ(std::string(f.fighter(1).stateName()), std::string("spent"));
        CHECK_EQ(f.trial(1)->rights(), stays ? 0 : 1);
        const int lost = f.fighter(0).maxHealth() - f.fighter(0).health();
        CHECK(stays ? lost > 140 : lost < PoisonTrial::kSting);
    }
}

TEST("duels: he burns out on a guard, and goes through whoever hits back") {
    for (const bool guard : {true, false}) {
        Fight f(kombat(), "oni", "twinblast", 200.0);
        f.setTrial(1, Trial::make("twinblast", 0));
        int i = 0;
        for (; i < 700 && std::string(f.fighter(1).stateName()) != "spent"; ++i) {
            const bool danger = f.trial(1)->mood() == Trial::Mood::Danger;
            f.step({0, 0, static_cast<std::uint8_t>(!danger ? 0 : guard ? kBlock : i % 14 < 3 ? kButton1 : 0)}, {});
        }
        CHECK_EQ(std::string(f.fighter(1).stateName()), std::string("spent"));
        CHECK_EQ(f.trial(1)->rights(), guard ? 1 : 0);
        CHECK_EQ(f.trial(1)->wrongs() > 0, !guard);
    }
}

TEST("duels: what is won: poison, heat and a landing that throws down") {
    Fight f(kombat(), "monk", "knight", 90.0);
    f.fighter(1).poison(240);
    for (int i = 0; i < 240; ++i) f.step({}, {});
    CHECK_EQ(f.fighter(1).maxHealth() - f.fighter(1).health(), 240 / Fighter::kPoisonEvery);
    Strike a, b;
    a.damage = b.damage = 100;
    HeatPower heat(1);
    heat.strike(a);
    heat.strike(b);
    CHECK(a.damage == 100 && b.damage > 105);
    for (int i = 0; i < 400; ++i) heat.update();
    CHECK_EQ(heat.ready(), 0.0);
    std::vector<std::unique_ptr<Power>> p;
    p.push_back(Power::make("quake", 1));
    Fight g(kombat(), "monk", "knight", 250.0);
    g.fighter(0).setPowers(std::move(p));
    int thrown = 0;
    for (int i = 0; i < 160; ++i) {
        g.step({0, i < 4 || (i > 80 && i < 84) ? 1 : 0, 0}, {});
        for (const FightEvent& e : g.events()) thrown += !e.powers.empty() && e.powers[0].id == "quake";
    }
    CHECK_EQ(thrown, 1);   // (the second jump comes too soon)
}

TEST("duels: what is won: a hit that paralyses, a hit that does nothing") {
    Fight f(kombat(), "murdock", "knight", 90.0);
    std::vector<std::unique_ptr<Power>> p;
    p.push_back(Power::make("paralyse", 1));
    f.fighter(0).setPowers(std::move(p));
    p.clear();
    p.push_back(Power::make("ward", 1));
    f.fighter(1).setPowers(std::move(p));
    bool warded = false, shocked = false;
    for (int i = 0; i < 700 && !shocked; ++i) {
        FrameInput in;
        in.x = std::abs(f.fighter(1).x() - f.fighter(0).x()) > 95.0 ? 1 : 0;
        in.held = in.x == 0 && i % 20 < 3 ? kButton3 : 0;
        f.step(in, {});
        for (const FightEvent& e : f.events()) warded |= e.stopped == "ward";
        shocked |= std::string(f.fighter(1).stateName()) == "shocked";
    }
    CHECK(warded && shocked);
}

TEST("duels: the run") {
    DuelsRun run("oni");
    CHECK_EQ(static_cast<int>(run.rivals().size()), DuelsRun::kRivals);
    DuelsRun other("monk");
    CHECK_EQ(static_cast<int>(other.rivals().size()), DuelsRun::kRivals);
    for (const std::string& id : other.rivals()) CHECK(Power::find(Trial::find(id)->prize) != nullptr);   // (each leaves something)
    other.choose("oni");
    const double before = other.skill();
    other.lost();
    CHECK_EQ(other.help(), 0);
    other.lost();
    CHECK_EQ(other.help(), 1);
    CHECK(other.skill() < before);
    other.won();
    CHECK(other.beaten("oni") && !other.finished() && other.powers().size() == 1 && other.offered().empty());
    other.choose("knight");
    other.won();
    CHECK(!other.finished() && other.powers().size() == 2 && other.offered().empty());
    // two hands only: the third is offered, and takes the place of one
    other.choose("murdock");
    other.won();
    CHECK(other.powers().size() == 2 && other.offered() == "quake");
    other.swap(0);
    CHECK(other.powers()[0] == "quake" && other.powers()[1] == "ward" && other.offered().empty());
    for (const char* id : {"cyborg", "twinblast"}) {
        other.choose(id);
        other.won();
        other.swap(-1);
    }
    CHECK(other.finished());
}

namespace {

// 24 fights by who only hammers one button, and 24 by who gives the answer
void answerWins(const char* rival) {
    int blind = 0, clever = 0, all = 0, wrongs = 0, rights = 0, frames = 0;
    for (const char* hero : {"monk", "murdock", "cyborg", "twinblast", "oni"}) {
        if (std::string(hero) == rival || all >= 24) continue;
        for (unsigned seed = 1; seed <= 6; ++seed, ++all) {
            const Result a = duel(hero, rival, false, seed), b = duel(hero, rival, true, seed);
            blind += a.won;
            clever += b.won;
            wrongs += a.wrongs;
            rights += b.rights;
            frames += b.frames;
        }
    }
    if (std::getenv("SD_SHOW"))
        std::printf("    %s: blind %d, clever %d of %d; wrong %.1f, right %.1f a fight; %.0f s\n", rival, blind, clever, all,
                    double(wrongs) / all, double(rights) / all, frames / 60.0 / all);
    CHECK(blind * 4 <= all);
    CHECK(clever * 3 >= all * 2);
}

// what a prize is worth: the same fights with it and without
void isFelt(const char* power) {
    int without = 0, with = 0, all = 0, left = 0, leftWith = 0, frames = 0, framesWith = 0;
    for (const char* hero : {"monk", "murdock", "cyborg", "twinblast"})
        for (const char* rival : {"knight", "oni"})
            for (unsigned seed = 1; seed <= 6; ++seed, ++all) {
                const Result a = duel(hero, rival, true, seed), b = duel(hero, rival, true, seed, power);
                without += a.won, with += b.won;
                left += a.health, leftWith += b.health;
                frames += a.frames, framesWith += b.frames;
            }
    if (std::getenv("SD_SHOW"))
        std::printf("    %s: %d without, %d with it, of %d; health left %d -> %d; %d s -> %d s\n", power, without, with, all, left / all,
                    leftWith / all, frames / 60 / all, framesWith / 60 / all);
    CHECK(with > without);
}

}  // namespace

TEST("duels: AEGIS: the answer wins, hammering one button does not") { answerWins("knight"); }
TEST("duels: SHURA: the answer wins, hammering one button does not") { answerWins("oni"); }
TEST("duels: GAUNTLET: the answer wins, hammering one button does not") { answerWins("murdock"); }
TEST("duels: STILETTO: the answer wins, hammering one button does not") { answerWins("cyborg"); }
TEST("duels: VAJRA: the answer wins, hammering one button does not") { answerWins("monk"); }
TEST("duels: GEMINI: the answer wins, hammering one button does not") { answerWins("twinblast"); }
TEST("duels: a prize is felt: paralyse") { isFelt("paralyse"); }
TEST("duels: a prize is felt: ward") { isFelt("ward"); }
TEST("duels: a prize is felt: quake") { isFelt("quake"); }
TEST("duels: a prize is felt: blood") { isFelt("blood"); }
TEST("duels: a prize is felt: venom") { isFelt("venom"); }
TEST("duels: a prize is felt: heat") { isFelt("heat"); }

TEST("duels: a duel comes to an end, also with nobody at the buttons") {
    for (const char* rival : {"knight", "oni", "murdock", "cyborg", "monk", "twinblast"})
        for (const bool guards : {false, true})
            for (unsigned seed = 1; seed <= 3; ++seed) {
                const std::string hero = std::string(rival) == "oni" ? "monk" : "oni";
                DuelsRun run(hero);
                run.choose(rival);
                Fight f(kombat(), hero, rival);
                run.prepare(f);
                CpuController cpu(CpuProfile::forSkill(run.skill()), seed);
                FrameInput in;
                in.held = guards ? kBlock : 0;
                int frames = 0;
                for (; frames < 60 * 240 && f.fighter(0).health() > 0; ++frames) f.step(in, cpu.nextInput(f, 1));
                if (f.fighter(0).health() > 0 || std::getenv("SD_SHOW"))
                    std::printf("    %s: %s, %d s, %d health\n", rival, guards ? "guard held" : "nothing", frames / 60, f.fighter(0).health());
                CHECK(f.fighter(0).health() <= 0);
            }
}

TEST("duels: there is always a way out of the poison, at the wall as well") {
    for (const bool wall : {false, true}) {
        for (const bool harder : {false, true}) {
            Fight f(kombat(), "oni", "monk", 200.0);
            for (int i = 0; wall && i < 300; ++i) f.step({-1, 0, 0}, {f.fighter(1).x() > -560.0 ? -1 : 0, 0, 0});
            f.setTrial(1, Trial::make("monk", 0));
            if (harder) f.fighter(1).takeDamage(f.fighter(1).maxHealth() / 2 + 10);
            CHECK_EQ(f.fighter(0).x() < -700.0, wall);
            for (int i = 0; i < 900 && f.trial(1)->rights() + f.trial(1)->wrongs() == 0; ++i) {
                f.step({f.trial(1)->mood() == Trial::Mood::Danger ? -1 : 0, 0, 0}, {});
            }
            CHECK_EQ(f.trial(1)->rights(), 1);
            CHECK(f.fighter(0).health() > f.fighter(0).maxHealth() - 60);
        }
    }
}
