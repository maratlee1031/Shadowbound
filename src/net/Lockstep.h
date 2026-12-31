#pragma once
#include <cstdint>
#include <map>
#include <utility>
#include <vector>

#include "fight/FightTypes.h"

namespace sd::net {

// What a player does in one frame: the buttons for the fight, and whether it asks for a pause. The pause travels with the
// buttons, so both computers stop on the very same frame.
struct Press {
    fight::FrameInput in;
    bool pause = false;
};

// One round fought on two computers: both step the very same fight, one frame at a time, and a frame is stepped only when
// the buttons of both players for it are known. So the two pictures can never disagree. A player's buttons count `delay`
// frames after they were pressed, which is the time they have to reach the other computer.
class Lockstep {
public:
    void begin(int round, int delay);   // a round starts: everything from frame 0 again
    int round() const { return round_; }
    int delay() const { return delay_; }

    // it takes one more frame of this player's buttons now
    bool wants() const { return static_cast<int>(ours_.size()) < frame_ + delay_ + kAhead; }
    // this player's buttons now; true when they were taken (false: far enough ahead of the other one already)
    bool press(const Press& p);
    // both players' buttons for the next frame are here
    bool ready() const;
    // ... and are used up: this player's, the other's
    std::pair<Press, Press> next();
    int frame() const { return frame_; }        // frames stepped
    int waiting() const;                        // frames of the other one's that are here and not used yet

    // what to send: the buttons the other one has not said it has, from frame `first`
    std::vector<Press> unseen(int& first) const;
    // what came: its buttons from frame `first`, and up to which frame it has ours
    void received(int round, int first, const std::vector<Press>& ins, int has);
    int have() const { return static_cast<int>(theirs_.size()); }   // its frames that are here without a gap
    bool heard() const { return heard_; }       // the other one is in this round too

    static constexpr int kMostSent = 64;        // frames in one packet
    static constexpr int kAhead = 1;            // frames it may be ahead of what it can step

private:
    int round_ = -1;
    int delay_ = 4;
    int frame_ = 0;
    int seen_ = 0;       // of ours, the other one has everything before this
    bool heard_ = false;
    std::vector<Press> ours_, theirs_;
};

}  // namespace sd::net
