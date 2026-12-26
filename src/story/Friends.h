#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "story/Board.h"

namespace sd::story {

// A player is known to others by a code of eight letters, which can be told to a friend ("K7QM-2XPA"). What lets somebody
// write as that player is another thing, which nobody ever sees (Board.json's "id").
namespace code {
inline constexpr std::size_t kLength = 8;
// (none of I, O, 0, 1: they are taken for each other)
inline constexpr const char* kLetters = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
std::string made(std::uint64_t random);
// what somebody typed, as a code: capitals, without what was put between; empty: it is none
std::string tidy(const std::string& typed);
std::string shown(const std::string& code);   // with its dash
}  // namespace code

struct Friend {
    // Friends: each has added the other. Asked: they have not answered yet. Asks: they have added this player
    enum class State { Friends, Asked, Asks };
    std::string code;
    State state = State::Asked;
    BoardLine line;           // (its name is empty: nothing is known of them yet)
    double seen = 0.0;        // when their game was last heard of (seconds, the server's clock; 0: never)
    std::string room;         // the online room they wait in
    bool isHere(double now) const { return seen > 0.0 && now - seen < kHere; }
    static constexpr double kHere = 150.0;   // (a game that runs is heard of every minute)
};

// The player's friends: whom they have added (kept here), who has added them (the server's "links"), and how each is doing.
// As with the board, what comes from other computers is never believed.
class Friends {
public:
    static constexpr std::size_t kMost = 50;

    // the codes this player has added, as kept; whatever is none is left out
    void keep(const std::vector<std::string>& codes, const std::string& mine);
    const std::vector<std::string>& added() const { return added_; }
    // false: no code, their own, there already, or too many
    bool add(const std::string& typed);
    void remove(const std::string& code);

    // the server's answers: {"<code>": "<name>", ..} who added this player; one player's line; {"t": milliseconds, "room": ".."}
    // (each throws sd::JsonError when it isn't JSON at all)
    void hearLinks(const std::string& json);
    void hearLine(const std::string& code, const std::string& json);
    void hearHere(const std::string& code, const std::string& json);

    // those who ask first, then those who are here, then the rest by name; the ones who have not answered last
    std::vector<Friend> list(double now) const;
    std::vector<std::string> codes() const;   // everyone on it
    int asking() const;

private:
    struct Known {
        BoardLine line;
        double seen = 0.0;
        std::string room;
    };
    std::string mine_;
    std::vector<std::string> added_;
    std::map<std::string, std::string> links_;   // code -> name
    std::map<std::string, Known> known_;
};

}  // namespace sd::story
