#include "combat/MoveData.h"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace sd {

Hold::Mover parseHoldMover(const std::string& s) {
    if (s == "victim") return Hold::Mover::Victim;
    if (s == "attacker") return Hold::Mover::Attacker;
    throw std::invalid_argument("unknown hold mover \"" + s + "\" (expected victim or attacker)");
}

MoveData::MoveData(std::string id, std::string name, std::string kind, ClipRange clip, std::vector<HitData> hits,
                   Pairing pairing, double blendIn, double blendOut, Pose startPose, double rate, Pose endPose)
    : id_(std::move(id)),
      name_(std::move(name)),
      kind_(std::move(kind)),
      clip_(std::move(clip)),
      hits_(std::move(hits)),
      pairing_(pairing),
      blendIn_(blendIn),
      blendOut_(blendOut),
      startPose_(startPose),
      rate_(rate),
      endPose_(endPose) {
    std::sort(hits_.begin(), hits_.end(), [](const HitData& a, const HitData& b) { return a.time < b.time; });
}

double Lift::at(double clipTime) const {
    if (!active() || clipTime <= from || clipTime >= to) return 0.0;
    const auto smooth = [](double x) { x = std::clamp(x, 0.0, 1.0); return x * x * (3.0 - 2.0 * x); };
    const double r = ramp > 0.0 ? ramp : 1e-9;
    return height * std::min(smooth((clipTime - from) / r), smooth((to - clipTime) / r));
}

double MoveData::busyTime() const { return totalTime() + (staging_.recover ? staging_.recover->time() : 0.0); }

bool MoveData::isThrow() const {
    return std::any_of(hits_.begin(), hits_.end(), [](const HitData& h) { return h.level == AttackLevel::Throw; });
}

double MoveData::startupTime() const {
    if (hits_.empty()) return totalTime();
    return std::max(0.0, hits_.front().activeStart() - clip_.from) / rate_;
}

double MoveData::recoveryTime() const {
    if (hits_.empty()) return 0.0;
    return std::max(0.0, clip_.to - hits_.back().activeEnd()) / rate_;
}

MovePhase MoveData::phaseAt(double clipTime) const {
    if (clipTime > clip_.to) return MovePhase::Finished;
    if (hits_.empty()) return MovePhase::Recovery;
    if (clipTime < hits_.front().activeStart()) return MovePhase::Startup;
    if (hitAt(clipTime)) return MovePhase::Active;
    if (clipTime > hits_.back().activeEnd()) return MovePhase::Recovery;
    return MovePhase::Startup;   // between two hits of a combo: winding up the next one
}

const HitData* MoveData::hitAt(double clipTime) const {
    for (const HitData& h : hits_) {
        if (h.isActiveAt(clipTime)) return &h;
    }
    return nullptr;
}

}  // namespace sd
