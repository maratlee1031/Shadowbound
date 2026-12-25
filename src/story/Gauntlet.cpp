#include "story/Gauntlet.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "fight/Fighter.h"

namespace sd::story {

namespace {

const std::vector<std::string> kRivals{"murdock", "monk", "oni", "knight", "twinblast", "cyborg"};
const std::vector<std::string> kStages{"dojo", "dungeon", "canal", "lotus"};

std::vector<std::string> gifts() {
    std::vector<std::string> ids;
    for (const fight::Power::Info& p : fight::Power::all()) ids.push_back(p.id);
    return ids;
}

}  // namespace

GauntletRun::GauntletRun(std::string hero, std::uint32_t seed) : hero_(std::move(hero)), rng_(seed) { draw(); }

std::string GauntletRun::deal(std::vector<std::string>& deck, const std::vector<std::string>& all, std::string& last) {
    if (deck.empty()) deck = all;
    std::size_t at = static_cast<std::size_t>(pick(static_cast<int>(deck.size())));
    if (deck[at] == last && deck.size() > 1) at = (at + 1) % deck.size();
    last = deck[at];
    deck.erase(deck.begin() + static_cast<std::ptrdiff_t>(at));
    return last;
}

void GauntletRun::draw() {
    next_ = {};
    next_.rival = deal(rivals_, kRivals, lastRival_);
    next_.stage = deal(stages_, kStages, lastStage_);
    const double far = static_cast<double>(won_) / (kFights - 1);   // 0 the first fight, 1 the last
    next_.skill = 0.05 + 1.05 * std::pow(far, 1.3);
    next_.foe.health = 0.55 + 0.5 * far;
    next_.foe.deals = 0.8 + 0.3 * far;
    const int level = won_ >= 7 ? 3 : won_ >= 4 ? 2 : 1;
    next_.powers.push_back({deal(gifts_, gifts(), lastGift_), level});
    if (number() == kFights / 2 || number() == kFights) {   // half way, and at the end: two of them
        const std::vector<std::string> all = gifts();
        std::string other;
        do other = all[static_cast<std::size_t>(pick(static_cast<int>(all.size())))];
        while (other == next_.powers[0].id);
        next_.powers.push_back({other, level});
        next_.foe.health *= 1.15;
    }
}

int GauntletRun::levelOf(const std::string& power) const {
    for (const HeldPower& p : powers_)
        if (p.id == power) return p.level;
    return 0;
}

fight::FightTerms GauntletRun::terms() const {
    fight::FightTerms t;
    t.startHealth = health_;
    return t;
}

void GauntletRun::won(double healthLeft) {
    if (finished()) return;
    ++won_;
    health_ = std::min(1.0, std::max(0.0, healthLeft) + kBreath);
    prizes_.clear();
    if (finished()) return;
    for (const HeldPower& p : next_.powers)
        if (const int had = levelOf(p.id); had < fight::Power::kLevels) prizes_.push_back({p.id, had + 1});
    prizes_.push_back({});
    draw();
}

void GauntletRun::take(int prize) {
    if (prize < 0 || prize >= static_cast<int>(prizes_.size())) return;
    const GauntletPrize taken = prizes_[static_cast<std::size_t>(prize)];
    prizes_.clear();
    if (taken.power.empty()) {
        health_ = std::min(1.0, health_ + kRest);
        return;
    }
    for (HeldPower& p : powers_)
        if (p.id == taken.power) {
            p.level = taken.level;
            return;
        }
    powers_.push_back({taken.power, taken.level});
}

void GauntletRun::arm(fight::Fighter& fighter, int side) const {
    std::vector<std::unique_ptr<fight::Power>> held;
    for (const HeldPower& p : side == 0 ? powers_ : next_.powers) held.push_back(fight::Power::make(p.id, p.level));
    fighter.setPowers(std::move(held));
}

}  // namespace sd::story
