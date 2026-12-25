#pragma once
#include "fight/Fight.h"
#include "story/StoryBook.h"

namespace sd::story {

// Counts what the player (fighter 0) does over a match, for its goals. It listens to each round's Fight.
class MatchTally : public fight::FightListener {
public:
    void beginRound(fight::Fight& fight);          // a round starts: listens to it from now on
    void endRound(int winner);                     // 0 the player, 1 the rival, -1 nobody
    void onFightEvent(const fight::FightEvent& e) override;

    bool met(const Goal& goal, bool wonMatch) const;
    unsigned stars(const StoryFight& fight, bool wonMatch) const;   // a bit for each goal met, none if the match is lost
    int progress(const Goal& goal) const;          // so far, for the counted ones (else 0)

    int maxCombo = 0, throws = 0, specials = 0, launches = 0, perfects = 0, counters = 0, blocks = 0;
    int roundsWon = 0, roundsLost = 0;
    int frames = 0;           // of fighting, all rounds together
    double healthLeft = 0.0;  // of the last round won, as a share of the whole

private:
    const fight::Fight* fight_ = nullptr;
    std::string lastSpecial_;
};

}  // namespace sd::story
