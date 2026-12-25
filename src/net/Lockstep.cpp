#include "net/Lockstep.h"

#include <algorithm>

namespace sd::net {

void Lockstep::begin(int round, int delay) {
    round_ = round;
    delay_ = std::max(0, delay);
    frame_ = seen_ = 0;
    heard_ = false;
    theirs_.clear();
    // (nobody can have pressed anything for the first frames)
    ours_.assign(static_cast<std::size_t>(delay_), fight::FrameInput());
}

bool Lockstep::press(const fight::FrameInput& in) {
    if (!wants()) return false;
    ours_.push_back(in);
    return true;
}

bool Lockstep::ready() const {
    return round_ >= 0 && frame_ < static_cast<int>(ours_.size()) && frame_ < static_cast<int>(theirs_.size());
}

std::pair<fight::FrameInput, fight::FrameInput> Lockstep::next() {
    const auto f = static_cast<std::size_t>(frame_++);
    return {ours_[f], theirs_[f]};
}

int Lockstep::waiting() const { return static_cast<int>(theirs_.size()) - frame_; }

std::vector<fight::FrameInput> Lockstep::unseen(int& first) const {
    first = seen_;
    const int to = std::min(static_cast<int>(ours_.size()), seen_ + kMostSent);
    return {ours_.begin() + first, ours_.begin() + to};
}

void Lockstep::received(int round, int first, const std::vector<fight::FrameInput>& ins, int has) {
    if (round != round_) return;   // (of the round before, or the next one: that is sent again)
    heard_ = true;
    seen_ = std::max(seen_, std::min(has, static_cast<int>(ours_.size())));
    if (first > have()) return;    // (a gap: they are sent until we say we have them)
    for (std::size_t i = static_cast<std::size_t>(have() - first); i < ins.size(); ++i) theirs_.push_back(ins[i]);
}

}  // namespace sd::net
