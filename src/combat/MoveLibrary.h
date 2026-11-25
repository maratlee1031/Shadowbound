#pragma once

#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "combat/GuardData.h"
#include "combat/MoveData.h"
#include "combat/ReactionData.h"

namespace sd {

class JsonValue;

// An animation file the library refers to by id.
struct ClipInfo {
    std::string id;
    std::string file;   // path under raw_assets/, e.g. "motions/kinemiq/Punch_jab_left_2.fbx"
};

// Standing, walking forward and walking backward.
struct LocomotionData {
    ClipRange idle;
    ClipRange forward;
    ClipRange backward;
    double forwardSpeed = 0.3;    // body heights per second
    double backwardSpeed = 0.25;
};

// Thrown when data/moves.json cannot be read or is missing required fields.
class LibraryLoadError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// Every move, reaction and guard in the game, loaded from data (data/moves.json).
// Adding a move means adding an entry to the data file; no code changes.
// The library only stores and looks up; consistency checks live in LibraryValidator.
class MoveLibrary {
public:
    static MoveLibrary fromJsonText(std::string_view text);
    static MoveLibrary fromFile(const std::string& path);

    // Building a library in code (tests, tools). Each throws std::invalid_argument on a duplicate id.
    void addClip(ClipInfo clip);
    void addMove(MoveData move);
    void addReaction(ReactionData reaction);
    void addGuard(GuardData guard);
    void setLocomotion(LocomotionData locomotion) { locomotion_ = std::move(locomotion); }

    // Lookup by id; nullptr when unknown
    const ClipInfo* clip(std::string_view id) const;
    const MoveData* move(std::string_view id) const;
    const ReactionData* reaction(std::string_view id) const;
    const GuardData* guard(std::string_view id) const;

    const std::vector<ClipInfo>& clips() const { return clips_; }
    const std::vector<MoveData>& moves() const { return moves_; }
    const std::vector<ReactionData>& reactions() const { return reactions_; }
    const std::vector<GuardData>& guards() const { return guards_; }
    const LocomotionData& locomotion() const { return locomotion_; }

private:
    static ClipRange readRange(const JsonValue& v);
    static MoveData readMove(const JsonValue& v);
    static ReactionData readReaction(const JsonValue& v);
    static GuardData readGuard(const JsonValue& v);
    static LocomotionData readLocomotion(const JsonValue& v);

    std::vector<ClipInfo> clips_;
    std::vector<MoveData> moves_;
    std::vector<ReactionData> reactions_;
    std::vector<GuardData> guards_;
    LocomotionData locomotion_;
};

}  // namespace sd
