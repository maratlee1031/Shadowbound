#include "fight/Power.h"

#include <algorithm>
#include <cmath>

namespace sd::fight {

const std::vector<Power::Info>& Power::all() {
    static const std::vector<Info> list{
        {"thunder", "Thunder", {"Every third blow strikes with lightning.", "The lightning hits much harder.", "Every second blow brings it."}},
        {"leech", "Leech", {"Your blows give you health.", "They give more of it.", "A throw gives back all it takes."}},
        {"blink", "Blink", {"Dash forward to vanish and stand behind them.", "Ready again twice as soon.", "The blow right after it hits half as hard again."}},
    };
    return list;
}

const Power::Info* Power::find(const std::string& id) {
    static const std::vector<Info> won{   // (from the rivals of the duels: Trial)
        {"paralyse", "Thunder", {"Every 5 seconds a hit paralyses them. They take 50% more then."}},
        {"ward", "Shield", {"When it is ready, it takes the next hit on you."}},
        {"quake", "Quake", {"Every 6 seconds, landing from a jump knocks them down."}},
        {"blood", "Blood", {"A quarter of the harm you do comes back to you as health."}},
        {"venom", "Poison", {"Your hits poison them. They lose health for 4 seconds."}},
        {"heat", "Heat", {"Each hit makes the next one stronger. Stop, and you cool down."}},
    };
    for (const Info& i : won)
        if (i.id == id) return &i;
    for (const Info& i : all())
        if (i.id == id) return &i;
    return nullptr;
}

std::unique_ptr<Power> Power::make(const std::string& id, int level) {
    level = std::clamp(level, 1, kLevels);
    if (id == "thunder") return std::make_unique<ThunderPower>(level);
    if (id == "leech") return std::make_unique<LeechPower>(level);
    if (id == "paralyse") return std::make_unique<ParalysePower>(level);
    if (id == "ward") return std::make_unique<WardPower>(level);
    if (id == "blood") return std::make_unique<BloodPower>(level);
    if (id == "quake") return std::make_unique<QuakePower>(level);
    if (id == "venom") return std::make_unique<VenomPower>(level);
    if (id == "heat") return std::make_unique<HeatPower>(level);
    if (id == "blink") return std::make_unique<BlinkPower>(level);
    return nullptr;
}

void ThunderPower::strike(Strike& s) {
    if (++blows_ < every()) return;
    blows_ = 0;
    s.damage += bolt();
    s.stun += kStun;
    s.uses.push_back({id(), bolt()});
}

void LeechPower::strike(Strike& s) {
    const int won = static_cast<int>(std::lround(s.damage * share(s.paired)));
    if (won <= 0) return;
    s.heals += won;
    s.uses.push_back({id(), won});
}

void ParalysePower::strike(Strike& s) {
    if (open_ > 0) s.damage = static_cast<int>(std::lround(s.damage * kOpen));
    if (since_ < kRest || s.paired) return;
    since_ = 0;
    open_ = kShock;
    s.damage += kBolt;
    s.shock = kShock;
    s.uses.push_back({id(), kBolt});
}

bool WardPower::wards() {
    if (since_ < kRest) return false;
    since_ = 0;
    return true;
}

int QuakePower::lands(double apart) {
    if (since_ < kRest || apart > kReach) return 0;
    since_ = 0;
    return kHarm;
}

void VenomPower::strike(Strike& s) {
    s.poison = kFrames;
    s.uses.push_back({id(), 0});
}

void HeatPower::update() {
    if (++since_ > kHolds) heat_ = std::max(0.0, heat_ - kCools);
}

void HeatPower::strike(Strike& s) {
    const int more = static_cast<int>(std::lround(s.damage * kMost * heat_));
    s.damage += more;
    if (more > 0) s.uses.push_back({id(), more});
    heat_ = std::min(1.0, heat_ + kEach);
    since_ = 0;
}

void BlinkPower::update() {
    if (since_ < 100000) ++since_;
    if (since_ > kEdge) edge_ = false;
}

void BlinkPower::blinked() {
    since_ = 0;
    edge_ = level() >= 3;
}

void BlinkPower::strike(Strike& s) {
    if (!edge_) return;
    edge_ = false;
    const int more = static_cast<int>(std::lround(s.damage * (kEdgeBy - 1.0)));
    s.damage += more;
    s.uses.push_back({id(), more});
}

}  // namespace sd::fight
