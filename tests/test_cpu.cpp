// The computer opponent (src/fight/CpuController): it reads the fighter's moves from the data, walks
// in and attacks, blocks what it sees coming, finishes its strings, and two of them can fight.
#include <algorithm>
#include <string>
#include <vector>

#include "TestFramework.h"
#include "fight/CpuController.h"
#include "fight/Fight.h"
#include "fight/KombatData.h"

using namespace sd::fight;

namespace {

const KombatLibrary& kombat() {
    static KombatLibrary lib = KombatLibrary::fromFiles(std::string(SD_DATA_DIR) + "/kombat.json",
                                                        std::string(SD_DATA_DIR) + "/kombat_clips.json");
    return lib;
}

// A fight with a computer on the left; the right side is given by `right` each frame
struct CpuSim : FightListener {
    Fight fight;
    std::vector<FightEvent> events;
    explicit CpuSim(const std::string& left = "murdock", const std::string& right = "murdock", double distance = 300.0,
                    const KombatLibrary& lib = kombat())
        : fight(lib, left, right, distance) {
        fight.addListener(this);
    }
    void onFightEvent(const FightEvent& e) override { events.push_back(e); }
    int count(FightEvent::Type t, int attacker) const {
        return static_cast<int>(std::count_if(events.begin(), events.end(),
                                              [&](const FightEvent& e) { return e.type == t && e.attacker == attacker; }));
    }
    int maxCombo(int attacker) const {
        int m = 0;
        for (const FightEvent& e : events)
            if (e.attacker == attacker && e.type == FightEvent::Type::Hit) m = std::max(m, e.combo);
        return m;
    }
};

// a profile with every chance at 0, to switch on one behaviour at a time
CpuProfile only() {
    CpuProfile p = CpuProfile::normal();
    p.name = "test";
    p.blockChance = p.readLowChance = p.punishChance = p.antiAirChance = p.stringChance = 0.0;
    p.specialChance = p.throwChance = p.wakeupChance = p.fatalityChance = 0.0;
    p.perfectChance = p.escapeChance = 0.0;
    p.guessChance = p.coverChance = p.learns = 0.0;
    p.aggression = 0.0;
    return p;
}

}  // namespace

TEST("cpu: the moves it knows come from the character's data, each with a reach") {
    const Fight fight(kombat(), "murdock", "murdock", 300.0);
    std::vector<CpuController::Option> options = CpuController::optionsFor(fight.fighter(0));
    CHECK(options.size() >= 10);
    bool string = false;
    bool special = false;
    for (const CpuController::Option& o : options) {
        CHECK(o.attack != nullptr);
        CHECK(o.reach > 20.0);
        CHECK(o.reach < 400.0);
        string |= !o.strings.empty();
        special |= o.special != nullptr;
    }
    CHECK(string);
    CHECK(special);
}

TEST("cpu: easy, normal and hard differ in how fast and how well they play") {
    CpuProfile e = CpuProfile::forLevel(0);
    CpuProfile n = CpuProfile::forLevel(1);
    CpuProfile h = CpuProfile::forLevel(2);
    CHECK(e.name == "easy" && n.name == "normal" && h.name == "hard");
    CHECK(e.reactFrames > n.reactFrames && n.reactFrames > h.reactFrames);
    CHECK(e.blockChance < n.blockChance && n.blockChance < h.blockChance);
    CHECK(e.punishChance < n.punishChance && n.punishChance < h.punishChance);
    CHECK(CpuProfile::forLevel(-3).name == "easy");
    CHECK(CpuProfile::forLevel(9).name == "hard");
}

TEST("cpu: walks up to a fighter that stands still and beats it") {
    CpuSim sim;
    CpuController cpu(CpuProfile::hard(), 7);
    for (int f = 0; f < 60 * 90 && sim.fight.winner() < 0; ++f) sim.fight.step(cpu.nextInput(sim.fight, 0), {});
    CHECK(sim.count(FightEvent::Type::Hit, 0) > 5);
    CHECK(sim.fight.winner() == 0);
}

// the right fighter keeps walking in and jabs every 50 frames
static FrameInput presser(const Fight& fight, int f) {
    FrameInput in;
    in.x = fight.fighter(0).x() < fight.fighter(1).x() ? -1 : 1;
    if (f % 50 == 9 || f % 50 == 10) in.x = 0;
    if (f % 50 == 10) in.held = kButton1;
    return in;
}

TEST("cpu: blocks blows it sees coming") {
    CpuProfile p = only();
    p.blockChance = 1.0;
    p.reactFrames = 2;
    CpuSim sim("murdock", "murdock", 150.0);
    CpuController cpu(p, 3);
    for (int f = 0; f < 60 * 10; ++f) {
        FrameInput l = cpu.nextInput(sim.fight, 0);
        sim.fight.step(l, presser(sim.fight, f));
    }
    int blocked = sim.count(FightEvent::Type::Block, 1);
    int hit = sim.count(FightEvent::Type::Hit, 1);
    CHECK(blocked >= 8);
    CHECK(blocked > hit * 3);
}

TEST("cpu: a cpu that never blocks takes those blows") {
    CpuSim sim("murdock", "murdock", 150.0);
    CpuController cpu(only(), 3);
    for (int f = 0; f < 60 * 12; ++f) {
        FrameInput l = cpu.nextInput(sim.fight, 0);
        sim.fight.step(l, presser(sim.fight, f));
    }
    CHECK(sim.count(FightEvent::Type::Block, 1) == 0);
    CHECK(sim.count(FightEvent::Type::Hit, 1) >= 8);
}

TEST("cpu: breaks off throws, and waits for a perfect block, as often as its profile says") {
    auto against = [](const CpuProfile& p, FightEvent::Type type) {
        int n = 0;
        CpuSim sim("murdock", "murdock", 100.0);
        CpuController cpu(p, 5);
        for (int f = 0; f < 60 * 40; ++f) {   // the right one throws, or kicks slowly, again and again
            FrameInput r;
            r.x = sim.fight.fighter(0).x() < sim.fight.fighter(1).x() ? -1 : 1;
            if (f % 70 == 10) r.held = type == FightEvent::Type::ThrowEscape ? kThrow : kButton4;
            for (int i = 0; i < 2; ++i)   // (nobody runs out of health)
                if (sim.fight.fighter(i).health() < 500) sim.fight.fighter(i).takeDamage(-500);
            const std::size_t before = sim.events.size();
            sim.fight.step(cpu.nextInput(sim.fight, 0), r);
            for (std::size_t i = before; i < sim.events.size(); ++i)
                n += sim.events[i].type == type && sim.events[i].attacker == 1 && (type != FightEvent::Type::Block || sim.events[i].perfect);
        }
        return n;
    };
    CpuProfile p = only();
    p.reactFrames = 4;
    CHECK_EQ(against(p, FightEvent::Type::ThrowEscape), 0);
    p.escapeChance = 1.0;
    CHECK(against(p, FightEvent::Type::ThrowEscape) >= 5);
    p.blockChance = 1.0;
    CHECK_EQ(against(p, FightEvent::Type::Block), 0);
    p.perfectChance = 1.0;
    CHECK(against(p, FightEvent::Type::Block) >= 5);
}

TEST("cpu: goes on with its strings") {
    // the attacks only a string's later inputs give (no button gives them on its own)
    const CharacterData& murdock = kombat().character("murdock");
    std::vector<std::string> later;
    for (const KomboString& s : murdock.strings)
        for (std::size_t i = 1; i < s.steps.size(); ++i) {
            bool direct = false;
            for (const auto& b : murdock.buttons) direct |= b.second == s.steps[i].attack;
            if (!direct) later.push_back(s.steps[i].attack);
        }
    CHECK(!later.empty());
    auto laterBlows = [&](double stringChance) {
        CpuProfile p = only();
        p.aggression = 1.0;
        p.stringChance = stringChance;
        CpuSim sim;
        CpuController cpu(p, 11);
        for (int f = 0; f < 60 * 30 && sim.fight.winner() < 0; ++f) sim.fight.step(cpu.nextInput(sim.fight, 0), {});
        int n = 0;
        for (const FightEvent& e : sim.events)
            if (e.attacker == 0 && std::find(later.begin(), later.end(), e.attack) != later.end()) ++n;
        return n;
    };
    CHECK(laterBlows(1.0) >= 5);
    CHECK(laterBlows(0.0) == 0);
}

TEST("cpu: two computers fight it out, the same way each time for the same seeds") {
    auto run = [](std::uint32_t a, std::uint32_t b, int& hits0, int& hits1, int& frames) {
        CpuSim sim;
        CpuController left(CpuProfile::normal(), a);
        CpuController right(CpuProfile::normal(), b);
        for (frames = 0; frames < 60 * 120 && sim.fight.winner() < 0; ++frames) {
            FrameInput l = left.nextInput(sim.fight, 0);
            FrameInput r = right.nextInput(sim.fight, 1);
            sim.fight.step(l, r);
            CHECK(std::abs(sim.fight.fighter(0).x()) <= sim.fight.stageHalfWidth() + 1.0);
            CHECK(std::abs(sim.fight.fighter(1).x()) <= sim.fight.stageHalfWidth() + 1.0);
        }
        hits0 = sim.count(FightEvent::Type::Hit, 0);
        hits1 = sim.count(FightEvent::Type::Hit, 1);
    };
    int a0 = 0, a1 = 0, af = 0, b0 = 0, b1 = 0, bf = 0;
    run(1, 2, a0, a1, af);
    run(1, 2, b0, b1, bf);
    CHECK(a0 > 0 && a1 > 0);
    CHECK(a0 == b0 && a1 == b1 && af == bf);
}

TEST("cpu: each level beats the one below it, whoever they play") {
    const char* who[] = {"murdock", "monk", "oni", "knight", "twinblast", "cyborg"};
    for (int level = 0; level < 2; ++level) {
        int wins = 0;
        for (std::uint32_t i = 0; i < 6; ++i) {
            CpuSim sim(who[i], who[i]);
            CpuController lower(CpuProfile::forLevel(level), i + 1);
            CpuController higher(CpuProfile::forLevel(level + 1), i + 101);
            for (int f = 0; f < 60 * 180 && sim.fight.winner() < 0; ++f) {
                FrameInput l = lower.nextInput(sim.fight, 0);
                FrameInput r = higher.nextInput(sim.fight, 1);
                sim.fight.step(l, r);
            }
            int w = sim.fight.winner();
            if (w == 1 || (w < 0 && sim.fight.fighter(1).health() > sim.fight.fighter(0).health())) ++wins;
        }
        CHECK(wins >= 5);
    }
}

TEST("cpu: plays every character") {
    for (const auto& [id, data] : kombat().characters()) {
        CpuSim sim(id, id);
        CpuController left(CpuProfile::normal(), 5);
        CpuController right(CpuProfile::normal(), 6);
        for (int f = 0; f < 60 * 40 && sim.fight.winner() < 0; ++f) {
            FrameInput l = left.nextInput(sim.fight, 0);
            FrameInput r = right.nextInput(sim.fight, 1);
            sim.fight.step(l, r);
        }
        if (sim.count(FightEvent::Type::Hit, 0) + sim.count(FightEvent::Type::Hit, 1) == 0)
            test::fail(__FILE__, __LINE__, id + ": nobody landed a blow in 40 s");
    }
}

TEST("cpu: waits out the EXECUTION's delay, then executes") {
    CpuSim sim("murdock", "murdock", 300.0, kombat());
    sim.fight.fighter(1).takeDamage(sim.fight.fighter(1).health());
    CpuController cpu(CpuProfile::hard(), 4);
    int executedAt = -1;
    for (int f = 0; f < 60 * 8 && executedAt < 0; ++f) {
        sim.fight.step(cpu.nextInput(sim.fight, 0), {});
        if (sim.count(FightEvent::Type::Fatality, 0) > 0) executedAt = sim.fight.fighter(1).dazedFrames();
    }
    CHECK(sim.count(FightEvent::Type::Fatality, 0) == 1);
    CHECK(executedAt >= Fighter::kExecutionDelay);
}

TEST("cpu: no level just stands there while it could act, and each blocks a fair share of a masher's blows") {
    for (int level = 0; level < 3; ++level) {
        int still = 0, free = 0, blocked = 0, landed = 0;
        for (std::uint32_t seed = 1; seed <= 8; ++seed) {
            CpuSim sim("murdock", "oni");
            CpuController cpu(CpuProfile::forLevel(level), seed);
            for (int t = 0; t < 1800 && sim.fight.fighter(1).health() > 0 && sim.fight.fighter(0).health() > 0; ++t) {
                FrameInput in;
                in.x = sim.fight.fighter(0).facing();
                if (t % 5 < 2) in.held = kButton1;
                const FrameInput out = cpu.nextInput(sim.fight, 1);
                if (sim.fight.fighter(1).canAct() && !sim.fight.fighter(0).lying() && !sim.fight.fighter(0).untouchable()) {
                    ++free;
                    if (out.x == 0 && out.y == 0 && out.held == 0) ++still;
                }
                sim.fight.step(in, out);
            }
            blocked += sim.count(FightEvent::Type::Block, 0);
            landed += sim.count(FightEvent::Type::Hit, 0);
        }
        CHECK(still * 3 < free);
        CHECK(blocked * 5 > landed);
    }
}
