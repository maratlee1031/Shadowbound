#include "combat/ReactionData.h"

#include <utility>

namespace sd {

ReactionData::ReactionData(std::string id, std::string name, std::vector<ReactionStep> steps)
    : id_(std::move(id)), name_(std::move(name)), steps_(std::move(steps)) {}

double ReactionData::duration() const {
    double total = 0.0;
    for (const ReactionStep& s : steps_) total += s.length();
    return total;
}

Pose ReactionData::startPose() const {
    return steps_.empty() ? Pose::Stand : steps_.front().startPose;
}

Pose ReactionData::endPose() const {
    return steps_.empty() ? Pose::Stand : steps_.back().endPose;
}

bool ReactionData::knocksDown() const {
    for (const ReactionStep& s : steps_) {
        if (s.endPose == Pose::LieFaceUp || s.endPose == Pose::LieFaceDown) return true;
    }
    return false;
}

bool ReactionData::isPaired() const {
    return !steps_.empty() && steps_.front().syncWithAttacker;
}

}  // namespace sd
