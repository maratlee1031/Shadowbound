#pragma once
#include <string>
#include <vector>

#include "story/PlayerRecord.h"

namespace sd::story {

enum class TrophyRank { Bronze, Silver, Gold, Crown };   // (Crown: for all the others)

// One thing to be done in the game, and how far a player's record has come with it. Nothing of a trophy is saved: it is
// won when the record says so, so a new one is there at once for whoever did it long ago.
struct Trophy {
    const char* id;
    const char* name;
    const char* how;
    TrophyRank rank;
    int goal;
    int (*done)(const PlayerRecord&);

    int progress(const PlayerRecord& p) const;             // 0 .. goal
    bool won(const PlayerRecord& p) const { return progress(p) >= goal; }
};

// all of them, in the order the Trophies page shows them
const std::vector<Trophy>& trophies();
int trophiesWon(const PlayerRecord& p);
// what `after` has won and `before` had not
std::vector<const Trophy*> newTrophies(const PlayerRecord& before, const PlayerRecord& after);
// one number for all of them (the leaderboard's): the harder ones count more
int trophyPoints(const PlayerRecord& p);

}  // namespace sd::story
