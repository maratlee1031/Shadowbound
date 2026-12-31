#pragma once
#include <string>
#include <vector>

#include "fight/FightTerms.h"

namespace sd::fight { class Fight; }

namespace sd::story {

// The duels: one fighter against the others, in whatever order the player likes. Each rival has a rule of its own
// (fight::Trial) and leaves its power to whoever beats it; two can be carried, a third takes the place of one. A lost duel
// is simply fought again, and from the second loss on the rival shows what it does earlier and longer.
class DuelsRun {
public:
    explicit DuelsRun(std::string hero);

    const std::string& hero() const { return hero_; }
    // everybody but the hero whose rule is made
    const std::vector<std::string>& rivals() const { return rivals_; }
    bool beaten(const std::string& rival) const;
    int wins() const { return static_cast<int>(beaten_.size()); }
    bool finished() const { return beaten_.size() == rivals_.size(); }
    int losses(const std::string& rival) const;

    // the duel being fought
    void choose(const std::string& rival) { now_ = rival; }
    const std::string& rival() const { return now_; }
    static const char* stageOf(const std::string& rival);
    double skill() const;                            // of the computer (CpuProfile::forSkill)
    fight::FightTerms foe() const;
    int help() const;                                // Trial::make
    void prepare(fight::Fight& fight) const;         // the rule, the powers and the terms, new for a round

    // how it ended. A won power goes to a free hand; with both full it waits for swap()
    void won();
    void lost();
    const std::vector<std::string>& powers() const { return powers_; }
    const std::string& offered() const { return offered_; }   // ("": nothing to decide)
    void swap(int hand);                                       // it takes this one's place (-1: it is left behind)

    static constexpr int kHands = 2;
    static constexpr int kRivals = 5;   // of whoever is played

private:
    std::string hero_, now_, offered_;
    std::vector<std::string> rivals_, beaten_, powers_, lost_;
};

}  // namespace sd::story
