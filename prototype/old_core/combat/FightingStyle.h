#pragma once

#include <string>
#include <utility>
#include <vector>

#include "combat/Controls.h"
#include "combat/Locomotion.h"

namespace sd {

// A special move (必殺技): a motion of the stick, then a button: "B,F" + 2.
struct SpecialMove {
    std::vector<Direction> motion;
    Button button = Button::One;
    std::string moveId;
};

// A kombo string (連段), Mortal Kombat style: a fixed series of inputs ("1,2,2"), each step a move.
// The next input is accepted once the step's blow has connected (hit or blocked), and the next
// move takes over at `cut` (clip time of this step's move) or at once if that is past. A step cut
// from the same recording as the next one continues it seamlessly when the next one starts at `cut`.
struct StringStep {
    Input input;
    std::string moveId;
    double cut = 0.0;     // unused on the last step
    double start = -1.0;  // clip time this step's move starts from in the string (skipping some of its
                          // wind-up to fit the last step's pose); < 0: the move's own "from"
};
struct KomboString {
    std::string name;
    std::vector<StringStep> steps;
};

// A fighting style (boxing/MMA, capoeira, great sword, ...): how a character stands and walks, which
// weapons it carries, and which move each button does in each direction. Characters pick a style;
// styles share the move library.
class FightingStyle {
public:
    FightingStyle(std::string id, std::string name, LocomotionData locomotion, ControlScheme controls,
                  std::vector<std::string> weapons = {});

    const std::string& id() const { return id_; }
    const std::string& name() const { return name_; }
    const LocomotionData& locomotion() const { return locomotion_; }
    const ControlScheme& controls() const { return controls_; }
    // WeaponData ids held all the time (empty: bare hands)
    const std::vector<std::string>& weapons() const { return weapons_; }
    // The super this style can throw from the floor (the super button while knocked down; empty:
    // none). It waits until the get-up has lifted the body as high as the move's first frame (a
    // kneeling shot comes in at the get-up's crouch), then takes over from there.
    const std::string& wakeUp() const { return wakeUp_; }
    bool hasWakeUp() const { return !wakeUp_.empty(); }
    void setWakeUp(std::string moveId) { wakeUp_ = std::move(moveId); }

    const std::vector<SpecialMove>& specials() const { return specials_; }
    void setSpecials(std::vector<SpecialMove> s) { specials_ = std::move(s); }
    const std::vector<KomboString>& strings() const { return strings_; }
    void setStrings(std::vector<KomboString> s) { strings_ = std::move(s); }
    // the strings whose first inputs are these (a string in progress)
    std::vector<const KomboString*> stringsStartingWith(const std::vector<Input>& inputs) const;

private:
    std::string id_;
    std::string name_;
    LocomotionData locomotion_;
    ControlScheme controls_;
    std::vector<std::string> weapons_;
    std::string wakeUp_;
    std::vector<SpecialMove> specials_;
    std::vector<KomboString> strings_;
};

}  // namespace sd
