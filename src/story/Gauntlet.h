#pragma once
#include <cstdint>
#include <random>
#include <string>
#include <vector>

#include "fight/FightTerms.h"

namespace sd::fight { class Fighter; }

namespace sd::story {

struct HeldPower {
    std::string id;
    int level = 1;
};

struct GauntletFight {
    std::string rival, stage;
    double skill = 0.0;                 // of the computer (CpuProfile::forSkill)
    fight::FightTerms foe;
    std::vector<HeldPower> powers;      // the rival's
};

// What a win gives: a power of the one who was beaten, or a rest
struct GauntletPrize {
    std::string power;   // empty: the rest
    int level = 0;       // the level it would then have
};

// A run of the gauntlet: one round against one rival after another, each with a power of its own, the health one has left
// carried on. After a win one takes the beaten rival's power (had already, it goes up a level), or a rest instead. It ends
// with the first loss, or with the last rival beaten. The same seed gives the same run.
class GauntletRun {
public:
    GauntletRun(std::string hero, std::uint32_t seed);

    const std::string& hero() const { return hero_; }
    int number() const { return won_ + 1; }            // of the fight to come, from 1
    int wins() const { return won_; }
    bool finished() const { return won_ >= kFights; }   // every rival beaten
    const GauntletFight& next() const { return next_; }
    const std::vector<HeldPower>& powers() const { return powers_; }
    int levelOf(const std::string& power) const;       // 0: not had
    double health() const { return health_; }
    fight::FightTerms terms() const;                   // the hero's

    void won(double healthLeft);                       // the share of its health it has left
    const std::vector<GauntletPrize>& prizes() const { return prizes_; }   // what it may take now (none: nothing to choose)
    void take(int prize);

    // the powers in its hands (0 the hero, 1 the rival of the next fight), new for a round
    void arm(fight::Fighter& fighter, int side) const;

    static constexpr int kFights = 10;
    static constexpr double kBreath = 0.15;   // of its health won back after every fight ...
    static constexpr double kRest = 0.4;     // ... and by a rest

private:
    void draw();
    int pick(int n) { return static_cast<int>(rng_() % static_cast<std::uint32_t>(n)); }
    // names in an order that no two of the same come one after another in: each of them once, then all again
    std::string deal(std::vector<std::string>& deck, const std::vector<std::string>& all, std::string& last);

    std::string hero_;
    std::mt19937 rng_;
    int won_ = 0;
    double health_ = 1.0;
    GauntletFight next_;
    std::vector<HeldPower> powers_;
    std::vector<GauntletPrize> prizes_;
    std::vector<std::string> rivals_, stages_, gifts_;   // still to come, before all begin again
    std::string lastRival_, lastStage_, lastGift_;
};

}  // namespace sd::story
