#pragma once
#include <array>
#include <map>
#include <string>
#include <vector>

#include "fight/Fight.h"

namespace sd::story {

struct Score {
    int fights = 0, wins = 0;
};

// What one match adds to the player's record
struct MatchDeeds {
    std::string fighter;         // the character's id
    std::string foe;             // ... and the other one's
    std::string against;         // "cpu", "versus", "online", "gauntlet"
    bool won = false;
    int longest = 0;             // the hits of its longest combo
    int executions = 0, perfects = 0, escapes = 0;
    int run = 0;                 // gauntlet: the fights won so far in the run it was part of
};

// Counts both sides' deeds over a match. It listens to each round's Fight.
class DeedCounter : public fight::FightListener {
public:
    void beginMatch() { deeds_ = {}; }
    void beginRound(fight::Fight& fight) { fight.addListener(this); }
    void onFightEvent(const fight::FightEvent& e) override;
    const MatchDeeds& of(int side) const { return deeds_[static_cast<std::size_t>(side)]; }

private:
    std::array<MatchDeeds, 2> deeds_;
};

// One of the last matches, as the Profile page lists them
struct PastMatch {
    std::string fighter, foe, against;
    bool won = false;
};

// All that the player has done in the game's fights, for the Profile page
class PlayerRecord {
public:
    void add(const MatchDeeds& match);
    int losses() const { return all.fights - all.wins; }
    int winRate() const;                             // in hundredths of its fights (none yet: 0)
    std::string favourite() const;                   // the fighter played most (none yet: empty)
    Score with(const std::string& fighter) const;    // ... and against, by name
    Score in(const std::string& mode) const;
    int bestRun() const;                             // the most rivals beaten in one gauntlet ...
    int bestRun(const std::string& fighter) const;   // ... with this fighter

    Score all;
    int streak = 0, bestStreak = 0;                  // won one after another: now, and the most ever
    int longest = 0, executions = 0, perfects = 0, escapes = 0;
    std::map<std::string, Score> fighters, modes;
    std::map<std::string, int> runs;                 // the best gauntlet of each fighter
    std::vector<PastMatch> last;                     // the latest first, no more than kLast
    std::string picture;                             // the fighter whose face it shows (empty: its favourite's), or kPhoto

    static constexpr std::size_t kLast = 8;
    static constexpr const char* kPhoto = "photo";   // a picture of the player's own

    static PlayerRecord parse(const std::string& json);   // throws sd::JsonError; what it doesn't know is left out
    std::string toJson() const;
};

}  // namespace sd::story
