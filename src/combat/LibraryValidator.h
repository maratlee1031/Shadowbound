#pragma once

#include <string>
#include <vector>

namespace sd {

class MoveLibrary;

// Checks that the data in a MoveLibrary fits together, so mistakes in data/moves.json are
// caught when the game starts (or in the tests) instead of in the middle of a fight:
//  - every clip, reaction and guard reference exists, and every time window is valid;
//  - hits fall inside their move's clip window and don't overlap;
//  - reaction steps chain by pose (a fall ending face up is followed by a face-up get-up)
//    and every reaction ends standing;
//  - throws hold the defender (pairing + a synced first reaction step starting at the grab);
//  - no guard claims to stop throws.
class LibraryValidator {
public:
    // Human-readable problems; empty when the library is consistent.
    std::vector<std::string> check(const MoveLibrary& lib) const;

private:
    void checkClipRefs(const MoveLibrary& lib, std::vector<std::string>& out) const;
    void checkMoves(const MoveLibrary& lib, std::vector<std::string>& out) const;
    void checkReactions(const MoveLibrary& lib, std::vector<std::string>& out) const;
    void checkGuards(const MoveLibrary& lib, std::vector<std::string>& out) const;
};

}  // namespace sd
