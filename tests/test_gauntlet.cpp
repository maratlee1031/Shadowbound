// The powers (src/fight/Power) and the run they are won in (src/story/Gauntlet).
#include <algorithm>
#include <map>
#include <memory>
#include <string>

#include "TestFramework.h"
#include "fight/CpuController.h"
#include "fight/Fight.h"
#include "fight/Power.h"
#include "story/Gauntlet.h"

using namespace sd::fight;
using namespace sd::story;

namespace {

const KombatLibrary& kombat() {
    static KombatLibrary lib = KombatLibrary::fromFiles(std::string(SD_DATA_DIR) + "/kombat.json",
                                                        std::string(SD_DATA_DIR) + "/kombat_clips.json");
    return lib;
}

void give(Fight& f, int who, const std::string& id, int level = 1) {
    std::vector<std::unique_ptr<Power>> p;
    p.push_back(Power::make(id, level));
    f.fighter(who).setPowers(std::move(p));
}

// the left one jabs whenever it is free; what its blows did, blow by blow
std::vector<FightEvent> jabs(Fight& f, int blows) {
    std::vector<FightEvent> landed;
    for (int t = 0; t < 3000 && static_cast<int>(landed.size()) < blows; ++t) {
        FrameInput in;
        in.x = std::abs(f.fighter(1).x() - f.fighter(0).x()) > 110.0 ? f.fighter(0).facing() : 0;
        if (t % 24 < 2) in.held = kButton1, in.x = 0;
        f.step(in, {});
        for (const FightEvent& e : f.events())
            if (e.type == FightEvent::Type::Hit) landed.push_back(e);
    }
    return landed;
}

// forward, let go, forward: a dash
void dash(Fight& f, int who, int after) {
    FrameInput go;
    go.x = f.fighter(who).facing();
    const auto step = [&](const FrameInput& in) { who == 0 ? f.step(in, {}) : f.step({}, in); };
    step(go);
    step({});
    step(go);
    for (int i = 0; i < after; ++i) step({});
}

}  // namespace

TEST("power: every one can be made, and says what each level does") {
    for (const Power::Info& p : Power::all()) {
        CHECK_EQ(static_cast<int>(p.levels.size()), Power::kLevels);
        for (int level = 1; level <= Power::kLevels; ++level) {
            const std::unique_ptr<Power> made = Power::make(p.id, level);
            CHECK(made && made->id() == p.id && made->level() == level);
        }
    }
    CHECK(Power::make("nothing", 1) == nullptr);
    CHECK(Power::find("nothing") == nullptr);
}

TEST("power: thunder comes with every third blow that lands") {
    Fight plain(kombat(), "oni", "knight", 110.0), f(kombat(), "oni", "knight", 110.0);
    give(f, 0, "thunder");
    const std::vector<FightEvent> before = jabs(plain, 3), with = jabs(f, 7);
    CHECK_EQ(static_cast<int>(with.size()), 7);
    for (std::size_t i = 0; i < with.size(); ++i) CHECK_EQ(static_cast<int>(with[i].powers.size()), i % 3 == 2 ? 1 : 0);
    CHECK_EQ(with[2].damage, before[2].damage + ThunderPower::kBolt);
    CHECK_EQ(with[2].powers[0].amount, ThunderPower::kBolt);
    // the third level: every second one
    Fight g(kombat(), "oni", "knight", 110.0);
    give(g, 0, "thunder", 3);
    const std::vector<FightEvent> often = jabs(g, 4);
    CHECK(often[0].powers.empty() && !often[1].powers.empty() && often[2].powers.empty() && !often[3].powers.empty());
}

TEST("power: leech gives back a share of what a blow takes, never more than its whole health") {
    Fight f(kombat(), "oni", "knight", 110.0);
    give(f, 0, "leech");
    f.fighter(0).takeDamage(500);
    const int before = f.fighter(0).health();
    int won = 0;
    for (const FightEvent& e : jabs(f, 3)) won += e.powers.at(0).amount;
    CHECK(won > 0);
    CHECK_EQ(f.fighter(0).health(), before + won);
    f.fighter(0).takeDamage(-5000);
    jabs(f, 2);
    CHECK_EQ(f.fighter(0).health(), f.fighter(0).maxHealth());
}

TEST("power: a blink comes out behind the other one, from anywhere, also at the wall") {
    for (const double apart : {120.0, 250.0, 430.0})
        for (const int who : {0, 1})
            for (const double shift : {0.0, 600.0, -600.0}) {
                Fight f(kombat(), "oni", "cyborg", apart);
                f.fighter(0).setX(f.fighter(0).x() + shift);
                f.fighter(1).setX(f.fighter(1).x() + shift);
                f.step({}, {});
                give(f, who, "blink");
                const double side = f.fighter(1 - who).x() - f.fighter(who).x();
                dash(f, who, 3);
                CHECK(f.fighter(who).hidden() == false);
                dash(f, who, 0);   // (more of it changes nothing)
                bool gone = false;
                for (int i = 0; i < 20; ++i) {
                    f.step({}, {});
                    gone |= f.fighter(who).hidden();
                }
                CHECK(gone);
                const double now = f.fighter(1 - who).x() - f.fighter(who).x();
                CHECK(side * now < 0.0);
                CHECK(std::abs(now) > 60.0 && std::abs(now) < 200.0);
                CHECK(f.fighter(who).facing() * now > 0.0);
                CHECK(!f.fighter(who).blinks());
                for (int i = 0; i < BlinkPower::kRest; ++i) f.step({}, {});
                CHECK(f.fighter(who).blinks());
            }
}

TEST("power: whoever has none dashes as ever") {
    Fight f(kombat(), "oni", "cyborg", 400.0);
    dash(f, 0, 3);
    CHECK_EQ(std::string(f.fighter(0).stateName()), std::string("dash"));
}

TEST("gauntlet: ten rivals, each with a power; the same seed gives the same run") {
    for (std::uint32_t seed = 1; seed <= 40; ++seed) {
        GauntletRun a("oni", seed), b("oni", seed);
        std::string rival, stage;
        std::map<std::string, int> early;
        for (int n = 1; n <= GauntletRun::kFights; ++n) {
            const GauntletFight& f = a.next();
            CHECK(f.rival == b.next().rival && f.stage == b.next().stage && f.powers[0].id == b.next().powers[0].id);
            CHECK(f.rival != rival && f.stage != stage);
            rival = f.rival, stage = f.stage;
            CHECK_EQ(a.number(), n);
            CHECK_EQ(static_cast<int>(f.powers.size()), n % 5 == 0 ? 2 : 1);
            if (n <= 3) ++early[f.powers[0].id];
            a.won(0.5);
            b.won(0.5);
            CHECK(a.finished() == (n == GauntletRun::kFights));
            CHECK(a.prizes().empty() == a.finished());
            if (a.finished()) break;
            CHECK(a.prizes().back().power.empty());   // a rest is always there
            a.take(0);
            b.take(0);
            CHECK(a.prizes().empty());
        }
        CHECK_EQ(static_cast<int>(early.size()), 3);   // the first three show all three
        for (const HeldPower& p : a.powers()) CHECK(p.level <= Power::kLevels);
    }
}

TEST("gauntlet: what is taken is kept, a rest gives health instead") {
    GauntletRun run("oni", 5);
    const std::string first = run.next().powers[0].id;
    run.won(0.3);
    CHECK(std::abs(run.health() - (0.3 + GauntletRun::kBreath)) < 0.001);
    run.take(0);
    CHECK_EQ(run.levelOf(first), 1);
    run.won(0.3);
    run.take(static_cast<int>(run.prizes().size()) - 1);
    CHECK(std::abs(run.health() - (0.3 + GauntletRun::kBreath + GauntletRun::kRest)) < 0.001);
    CHECK_EQ(static_cast<int>(run.powers().size()), 1);
    Fight f(kombat(), "oni", run.next().rival);
    run.arm(f.fighter(0), 0);
    run.arm(f.fighter(1), 1);
    CHECK_EQ(std::string(f.fighter(0).powers().at(0)->id()), first);
    CHECK_EQ(std::string(f.fighter(1).powers().at(0)->id()), run.next().powers[0].id);
}

TEST("gauntlet: two computers fight a run's fights to their end, powers and all") {
    int bolts = 0, drunk = 0, blinks = 0;
    for (std::uint32_t seed = 1; seed <= 9; ++seed) {
        GauntletRun run("oni", seed);
        for (int n = 0; n < 4; ++n) {
            Fight f(kombat(), run.hero(), run.next().rival);
            f.fighter(0).setTerms(run.terms());
            f.fighter(1).setTerms(run.next().foe);
            run.arm(f.fighter(0), 0);
            run.arm(f.fighter(1), 1);
            CpuController a(CpuProfile::hard(), seed * 7 + n), b(CpuProfile::forSkill(run.next().skill), seed * 13 + n);
            int t = 0;
            bool was[2] = {false, false};
            for (; t < 60 * 180 && f.winner() < 0; ++t) {
                f.step(a.nextInput(f, 0), b.nextInput(f, 1));
                for (const FightEvent& e : f.events())
                    for (const PowerUse& u : e.powers) (u.id == "thunder" ? bolts : drunk) += 1;
                for (int i = 0; i < 2; ++i) {
                    const bool now = std::string(f.fighter(i).stateName()) == "blink";
                    blinks += now && !was[i];
                    was[i] = now;
                }
            }
            CHECK(f.winner() >= 0);
            run.won(0.6);
            run.take(0);
        }
    }
    CHECK(bolts > 20);
    CHECK(drunk > 20);
    CHECK(blinks > 20);
}
