#pragma once

#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "combat/CharacterData.h"
#include "combat/Energy.h"
#include "combat/Tempo.h"
#include "combat/FightingStyle.h"
#include "combat/GuardData.h"
#include "combat/Locomotion.h"
#include "combat/MoveData.h"
#include "combat/MovementData.h"
#include "combat/ReactionData.h"
#include "combat/WeaponData.h"

namespace sd {

class JsonValue;

// How to stand up from a lying pose: a clip, played at its own speed.
struct GetupData {
    Pose from = Pose::LieFaceUp;
    ClipRange clip;
    double rate = 1.0;
};

// An animation file the library refers to by id.
struct ClipInfo {
    std::string id;
    std::string file;   // path under raw_assets/, e.g. "motions/kinemiq/Punch_jab_left_2.fbx"
};

// Thrown when data/moves.json cannot be read or is missing required fields.
class LibraryLoadError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// Every move, reaction, guard, movement, style and weapon in the game, and the energy rules,
// loaded from data (data/moves.json).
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
    void setGetup(Pose from, ClipRange clip, double rate = 1.0);   // how to stand up from a lying pose
    void addStyle(FightingStyle style);
    void addCharacter(CharacterData character);
    void addWeapon(WeaponData weapon);
    void addMovement(MovementData movement);
    void setEnergyRules(EnergyRules rules) { energy_ = rules; }
    // How fast moves and movements play; fromJsonText applies it to each one as it reads them, so
    // the rates stored are already at this tempo. Set by hand, it only records it.
    void setTempo(Tempo tempo) { tempo_ = std::move(tempo); }

    // Lookup by id; nullptr when unknown
    const ClipInfo* clip(std::string_view id) const;
    const MoveData* move(std::string_view id) const;
    const ReactionData* reaction(std::string_view id) const;
    const GuardData* guard(std::string_view id) const;
    const MovementData* movement(std::string_view id) const;
    const ClipRange* getup(Pose from) const;   // nullptr when none is defined for that pose
    double getupRate(Pose from) const;         // its playback speed (1 when none)
    const FightingStyle* style(std::string_view id) const;
    const CharacterData* character(std::string_view id) const;
    const WeaponData* weapon(std::string_view id) const;

    const std::vector<ClipInfo>& clips() const { return clips_; }
    const std::vector<MoveData>& moves() const { return moves_; }
    const std::vector<ReactionData>& reactions() const { return reactions_; }
    const std::vector<GuardData>& guards() const { return guards_; }
    const LocomotionData& locomotion() const { return locomotion_; }
    const std::vector<GetupData>& getups() const { return getups_; }
    const std::vector<FightingStyle>& styles() const { return styles_; }
    const std::vector<CharacterData>& characters() const { return characters_; }
    const std::vector<WeaponData>& weapons() const { return weapons_; }
    const std::vector<MovementData>& movements() const { return movements_; }
    const EnergyRules& energyRules() const { return energy_; }
    const Tempo& tempo() const { return tempo_; }

private:
    static ClipRange readRange(const JsonValue& v);
    static ControlScheme readControls(const JsonValue& v);
    static MoveData readMove(const JsonValue& v);
    static MoveStaging readStaging(const JsonValue& v);
    static ReactionData readReaction(const JsonValue& v);
    static GuardData readGuard(const JsonValue& v);
    static LocomotionData readLocomotion(const JsonValue& v);
    static WeaponData readWeapon(const JsonValue& v);
    static MovementData readMovement(const JsonValue& v);
    static EnergyRules readEnergy(const JsonValue& v);
    static Tempo readTempo(const JsonValue& v);
    static std::vector<RootMotionSpan> readRootMotion(const JsonValue& v);

    std::vector<ClipInfo> clips_;
    std::vector<MoveData> moves_;
    std::vector<ReactionData> reactions_;
    std::vector<GuardData> guards_;
    LocomotionData locomotion_;
    std::vector<GetupData> getups_;
    std::vector<FightingStyle> styles_;
    std::vector<CharacterData> characters_;
    std::vector<WeaponData> weapons_;
    std::vector<MovementData> movements_;
    EnergyRules energy_;
    Tempo tempo_;
};

}  // namespace sd
