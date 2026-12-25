#pragma once
#include <cstdint>
#include <random>
#include <string>
#include <vector>

#include "fight/FightTerms.h"

namespace sd::story {

// Something one takes between two fights of an Endless run. It can be taken again, up to `most` times
struct Boon {
    std::string id, name, text;
    int stars = 0;   // on offer from so many stars of the story on
    int most = 3;
};

struct EndlessFight {
    std::string rival, stage;
    bool boss = false;     // every fifth: a shadow
    double skill = 0.0;
    fight::FightTerms foe;
    std::string twist;     // what is special about this rival, in words (empty: nothing)
};

// A run of the Endless mode: one round against one rival after another, the health one has left carried on. After each
// win one of three boons. It ends with the first loss. The same seed gives the same run, so a run can be saved.
class EndlessRun {
public:
    EndlessRun(std::string hero, std::uint32_t seed, int stars);

    static const std::vector<Boon>& boons();
    static const Boon* boon(const std::string& id);

    const std::string& hero() const { return hero_; }
    int floor() const { return floor_; }   // the fight to come, from 1
    const EndlessFight& next() const { return next_; }
    fight::FightTerms terms() const;       // the hero's, with all it has taken
    double health() const { return health_; }

    void won(double healthLeft);           // the share of its health: a little is won back, the next fight is drawn
    bool choosing() const { return !offers_.empty(); }
    const std::vector<std::string>& offers() const { return offers_; }
    void take(int offer);
    int taken(const std::string& id) const;
    const std::vector<std::string>& all() const { return taken_; }

    static constexpr double kRest = 0.12;      // of its health won back after a fight ...
    static constexpr double kBossRest = 0.4;   // ... and after a boss
    static constexpr int kBossEvery = 5;

private:
    void draw();
    void offer();
    int pick(int n) { return static_cast<int>(rng_() % static_cast<std::uint32_t>(n)); }

    std::string hero_;
    std::mt19937 rng_;
    int stars_;
    int floor_ = 1;
    double health_ = 1.0;
    EndlessFight next_;
    std::string lastRival_;
    std::vector<std::string> offers_, taken_;
};

}  // namespace sd::story
