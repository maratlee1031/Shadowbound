#pragma once
#include "fight/FightTypes.h"

namespace sd::fight {

class Fight;

// Where a fighter's controls come from each frame: a player's pad, a script, or the computer.
// The computer opponent is one of these (the Strategy pattern: easy, normal and hard are different
// InputSource classes, and the fight doesn't care which one it is given).
class InputSource {
public:
    virtual ~InputSource() = default;

    // the controls for fighter `self` (0 left, 1 right) this frame, looking at the fight as it is now
    virtual FrameInput nextInput(const Fight& fight, int self) = 0;

    // a new round starts (forget what was planned)
    virtual void reset() {}
};

}  // namespace sd::fight
