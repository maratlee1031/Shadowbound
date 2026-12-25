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
    for (const Info& i : all())
        if (i.id == id) return &i;
    return nullptr;
}

std::unique_ptr<Power> Power::make(const std::string& id, int level) {
    level = std::clamp(level, 1, kLevels);
    if (id == "thunder") return std::make_unique<ThunderPower>(level);
    if (id == "leech") return std::make_unique<LeechPower>(level);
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
