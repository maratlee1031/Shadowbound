#pragma once

#include <string>
#include <vector>

#include "combat/FightingStyle.h"

namespace sd {

class MoveLibrary;

// Checks that the data in a MoveLibrary fits together, so mistakes in data/moves.json are
// caught when the game starts (or in the tests) instead of in the middle of a fight:
//  - every clip, reaction and guard reference exists, and every time window is valid;
//  - hits fall inside their move's clip window and don't overlap; "pace" spans lie inside it;
//  - reaction steps chain by pose (a fall ending face up is followed by a face-up get-up)
//    and every reaction ends standing;
//  - throws hold the defender (pairing + a synced first reaction step starting at the grab),
//    and are supers: they cost energy;
//  - no guard claims to stop throws;
//  - staging (lift, hold, recover) overlaps its move, and only throws hold a victim;
//  - movements have valid clips, and no id is both a move, a guard and a movement;
//  - the energy rules make sense, and no super costs more than a full bar;
//  - every fighting style walks with valid clips and binds each button to the right kind of
//    action: punch / kick -> standing strikes, guard -> blocks or dodges, move -> movements,
//    super -> supers (moves with a cost), and every button has a neutral binding to fall back on;
//  - weapons have a size, styles carry known weapons (one per hand), and a hit with the "Weapon"
//    limb belongs to a move whose weapon is a blade.
class LibraryValidator {
public:
    // Human-readable problems; empty when the library is consistent.
    std::vector<std::string> check(const MoveLibrary& lib) const;

private:
    void checkClipRefs(const MoveLibrary& lib, std::vector<std::string>& out) const;
    void checkMoves(const MoveLibrary& lib, std::vector<std::string>& out) const;
    void checkChains(const MoveLibrary& lib, std::vector<std::string>& out) const;
    void checkReactions(const MoveLibrary& lib, std::vector<std::string>& out) const;
    void checkGuards(const MoveLibrary& lib, std::vector<std::string>& out) const;
    void checkMovements(const MoveLibrary& lib, std::vector<std::string>& out) const;
    void checkEnergy(const MoveLibrary& lib, std::vector<std::string>& out) const;
    void checkStyles(const MoveLibrary& lib, std::vector<std::string>& out) const;
    void checkKombat(const MoveLibrary& lib, const FightingStyle& style, const std::string& where,
                     std::vector<std::string>& out) const;
    void checkCharacters(const MoveLibrary& lib, std::vector<std::string>& out) const;
    void checkWeapons(const MoveLibrary& lib, std::vector<std::string>& out) const;
};

}  // namespace sd
