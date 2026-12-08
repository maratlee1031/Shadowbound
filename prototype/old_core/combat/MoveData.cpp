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

void MoveData::setPace(std::vector<PaceSpan> pace) {
    std::sort(pace.begin(), pace.end(), [](const PaceSpan& a, const PaceSpan& b) { return a.from < b.from; });
    pace_ = std::move(pace);
}

const ChainLink* MoveData::chainFor(Button button, double clipTime) const {
    for (const ChainLink& c : chains_) {
        if (c.button == button && clipTime >= c.from && clipTime <= c.to) return &c;
    }
    return nullptr;
}

void MoveData::scaleSpeed(double factor) {
    rate_ *= factor;
    for (PaceSpan& s : pace_) s.rate *= factor;
    if (staging_.recover) staging_.recover->rate *= factor;
}

double MoveData::rateAt(double clipTime) const {
    for (const PaceSpan& s : pace_) {
        if (clipTime >= s.from && clipTime < s.to) return s.rate;
    }
    return rate_;
}

double MoveData::secondsBetween(double a, double b) const {
    if (b <= a) return 0.0;
    double seconds = 0.0, t = a;
    for (const PaceSpan& s : pace_) {   // sorted and apart: walk them in order
        if (s.to <= t || s.rate <= 0.0) continue;
        if (s.from >= b) break;
        if (s.from > t) { seconds += (s.from - t) / rate_; t = s.from; }
        const double end = std::min(s.to, b);
        seconds += (end - t) / s.rate;
        t = end;
    }
    return seconds + (b - t) / rate_;
}

double MoveData::startupTime() const {
    if (hits_.empty()) return totalTime();
    return secondsBetween(clip_.from, std::max(clip_.from, hits_.front().activeStart()));
}

double MoveData::recoveryTime() const {
    if (hits_.empty()) return 0.0;
    return secondsBetween(std::min(clip_.to, hits_.back().activeEnd()), clip_.to);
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
