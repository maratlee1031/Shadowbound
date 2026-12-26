#pragma once
#include <string>
#include <vector>

#include "story/PlayerRecord.h"

namespace sd::story {

// One player's line on the leaderboard that everyone who has the game is on
struct BoardLine {
    std::string id;        // the computer it is from (letters and digits, made up once): never shown
    std::string name;
    std::string fighter;   // the one they play most
    int score = 0, wins = 0, fights = 0, trophies = 0, run = 0, executions = 0;

    int winRate() const;   // in hundredths
    std::string toJson() const;   // (without the id)
};

// The leaderboard: what a record is worth, and the lines in order. The lines come from other people's computers: whatever is
// wrong with one of them, it is left out or put right, never believed.
class Board {
public:
    static BoardLine lineOf(const PlayerRecord& record, const std::string& id, const std::string& name);
    static int scoreOf(const PlayerRecord& record);
    // {"<id>": {"name": .., "score": .., ..}, ..}; throws sd::JsonError when it isn't JSON at all
    static Board parse(const std::string& json);

    // this line in place of the one with its id
    void put(const BoardLine& line);
    const std::vector<BoardLine>& lines() const { return lines_; }   // the best first
    int placeOf(const std::string& id) const;                        // 1: the first (0: not on it)

    // a name as it may be shown: letters, digits and a few marks, no longer than kName
    static std::string plainName(const std::string& text);
    static constexpr std::size_t kName = 16;    // letters
    static constexpr int kMost = 999999;

private:
    void sort();
    std::vector<BoardLine> lines_;
};

}  // namespace sd::story
