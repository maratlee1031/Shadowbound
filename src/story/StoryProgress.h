#pragma once
#include <map>
#include <set>
#include <string>

#include "story/StoryBook.h"

namespace sd::story {

// What the player has done: the stars of each fight, the endings seen, the best Endless run of each fighter
class StoryProgress {
public:
    static StoryProgress parse(const std::string& json);   // throws sd::JsonError; what it doesn't know is left out
    std::string toJson() const;

    unsigned starsOf(const std::string& fight) const;      // a bit for each goal met so far
    bool won(const std::string& fight) const { return (starsOf(fight) & 1u) != 0 || passed_.count(fight) != 0; }
    void pass(const std::string& fight) { passed_.insert(fight); }   // behind one, without a star
    unsigned addStars(const std::string& fight, unsigned stars);   // the ones that are new
    int stars() const;                                     // all of them
    static int count(unsigned stars);

    bool isOpen(const StoryBook& book, const Chapter& chapter) const;
    bool isOpen(const StoryBook& book, const std::string& fight) const;   // its chapter is, and the fight before it is won
    bool isPlayable(const StoryBook& book, const std::string& fight) const;   // open, and not one that is lost only once
    bool finished(const Chapter& chapter) const;           // (whichever way to the end was taken)
    // what comes after a fight: the next one on the way taken, or the next chapter's first (nullptr: the end, or the way
    // has yet to be chosen: isParting)
    const StoryFight* next(const StoryBook& book, const std::string& fight) const;
    bool isParting(const StoryBook& book, const std::string& fight) const;    // the fight after this one depends on the way
    // the terms one fights on: the fight's own, the King's help if it was taken, and what all of it costs
    fight::FightTerms heroTerms(const StoryFight& fight) const;
    static constexpr double kHelpDeals = 1.3, kHelpTakes = 0.75;   // ... what one of his helps is worth in its fight
    static constexpr double kToll = 0.1;                           // ... and the share of the health it costs in the end
    int chaptersFinished(const StoryBook& book) const;

    std::set<std::string> endings;
    bool sawOpening = false;
    std::string owed;                                      // a fight that was lost, but not yet the film after it seen
    std::string path;                                      // the way chosen at the end (an Ending's id)
    std::set<std::string> helped;                          // the fights the King's help was taken in: a part of the body each
    int bestOf(const std::string& hero) const;             // fights won in one Endless run
    int best() const;
    bool endlessOver(const std::string& hero, int wins);   // true: a new best

private:
    std::map<std::string, unsigned> stars_;
    std::set<std::string> passed_;
    std::map<std::string, int> endless_;
};

}  // namespace sd::story
