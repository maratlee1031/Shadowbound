#pragma once

#include <map>
#include <string>

namespace sd {

// How fast the game plays its moves and movements, on top of each one's own "rate" ("tempo" in
// the data): the whole fight sped up without retiming every move. A kind of move, or one move, can
// keep its own pace (the karambit's cuts, timed at full speed already; the flying kick). Applied as
// the library is read, so every timing after that (startup, recovery, MoveData::secondsBetween) is
// already at this speed.
struct Tempo {
    double moves = 1.0;
    double movements = 1.0;
    std::map<std::string, double> byKind;   // move kind -> its own factor instead of `moves`
    std::map<std::string, double> byMove;   // move id -> its own factor (wins over its kind's)

    double forMove(const std::string& id, const std::string& kind) const {
        if (const auto m = byMove.find(id); m != byMove.end()) return m->second;
        if (const auto k = byKind.find(kind); k != byKind.end()) return k->second;
        return moves;
    }
};

}  // namespace sd
