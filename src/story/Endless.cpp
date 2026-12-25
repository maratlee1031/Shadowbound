#include "story/Endless.h"

#include <algorithm>
#include <utility>

namespace sd::story {

namespace {

const char* const kFighters[] = {"murdock", "monk", "oni", "knight", "twinblast", "cyborg"};
constexpr int kFighterCount = 6;

struct Twist {
    const char* text;
    void (*change)(fight::FightTerms&);
};
const Twist kTwists[] = {
    {"Hits harder, breaks sooner", [](fight::FightTerms& t) { t.deals *= 1.35; t.health *= 0.8; }},
    {"Slow to fall", [](fight::FightTerms& t) { t.health *= 1.35; t.deals *= 0.9; }},
    {"Heals when left alone", [](fight::FightTerms& t) { t.regen = 14.0; }},
    {"Drinks what it takes", [](fight::FightTerms& t) { t.leech = 0.3; }},
    {"Cuts through your guard", [](fight::FightTerms& t) { t.chip = 0.35; }},
    {"Deadly when nearly beaten", [](fight::FightTerms& t) { t.lastStand = 1.7; }},
    {"Its throws break bones", [](fight::FightTerms& t) { t.throws = 1.9; }},
    {"Starts with full power", [](fight::FightTerms& t) { t.startMeter = 200; t.meter = 1.6; }},   // (the last: not for a shadow, which has no meter)
};

}  // namespace

const std::vector<Boon>& EndlessRun::boons() {
    static const std::vector<Boon> all{
        {"edge", "Sharper", "All damage +12%", 0, 5},
        {"skin", "Thicker Skin", "Damage taken -10%", 0, 4},
        {"heart", "Bigger Heart", "Health +15%", 0, 4},
        {"rest", "Second Breath", "Win back 25% health now", 0, 99},
        {"thirst", "Thirst", "Win back 8% of the damage you do", 0, 3},
        {"grip", "Iron Grip", "Throw damage +40%", 0, 3},
        {"spark", "Quick Blood", "Meter fills 40% faster", 0, 3},
        {"mirror", "Mirror Guard", "A perfect block heals 25", 3, 3},
        {"answer", "The Answer", "Counter damage +30%", 6, 3},
        {"calm", "Calm", "Heal 6 a second while unhurt", 10, 3},
        {"crush", "Crushing Blows", "15% of damage goes through a guard", 15, 3},
        {"corner", "Cornered Beast", "Damage +35% below 30% health", 21, 2},
        {"charge", "Loaded", "Start each fight with a full bar", 28, 2},
        {"bargain", "The Bargain", "Damage +40%, health -20%", 36, 2},
    };
    return all;
}

const Boon* EndlessRun::boon(const std::string& id) {
    for (const Boon& b : boons())
        if (b.id == id) return &b;
    return nullptr;
}

EndlessRun::EndlessRun(std::string hero, std::uint32_t seed, int stars) : hero_(std::move(hero)), rng_(seed), stars_(stars) { draw(); }

int EndlessRun::taken(const std::string& id) const { return static_cast<int>(std::count(taken_.begin(), taken_.end(), id)); }

fight::FightTerms EndlessRun::terms() const {
    fight::FightTerms t;
    for (const std::string& id : taken_) {
        if (id == "edge") t.deals += 0.12;
        else if (id == "skin") t.takes *= 0.9;
        else if (id == "heart") t.health += 0.15;
        else if (id == "thirst") t.leech += 0.08;
        else if (id == "grip") t.throws += 0.4;
        else if (id == "spark") t.meter += 0.4;
        else if (id == "mirror") t.perfectHeal += 25;
        else if (id == "answer") t.counters += 0.3;
        else if (id == "calm") t.regen += 6.0;
        else if (id == "crush") t.chip += 0.15;
        else if (id == "corner") t.lastStand += 0.35;
        else if (id == "charge") t.startMeter += 100;
        else if (id == "bargain") { t.deals += 0.4; t.health *= 0.8; }
    }
    t.startHealth = health_;
    return t;
}

void EndlessRun::draw() {
    next_ = {};
    next_.boss = floor_ % kBossEvery == 0;
    do next_.rival = kFighters[pick(kFighterCount)];
    while (next_.rival == lastRival_);
    lastRival_ = next_.rival;
    next_.stage = pick(2) ? "temple" : "dojo";
    next_.skill = std::min(1.5, 0.25 + 0.06 * (floor_ - 1));
    next_.foe.health = 0.6 + 0.035 * (floor_ - 1);
    next_.foe.deals = 0.8 + 0.025 * (floor_ - 1);
    if (next_.boss) {
        next_.foe.health *= 1.3;
        next_.skill = std::min(1.5, next_.skill + 0.2);
        next_.foe.boosts = false;
    }
    // from the third fight on every other rival has something of its own, a boss always
    if (next_.boss || (floor_ > 2 && pick(2) == 0)) {
        const Twist& twist = kTwists[pick(static_cast<int>(std::size(kTwists)) - (next_.boss ? 1 : 0))];
        twist.change(next_.foe);
        next_.twist = twist.text;
    }
}

void EndlessRun::won(double healthLeft) {
    health_ = std::min(1.0, std::max(0.0, healthLeft) + (next_.boss ? kBossRest : kRest));
    ++floor_;
    draw();
    offer();
}

void EndlessRun::offer() {
    std::vector<std::string> open;
    for (const Boon& b : boons())
        if (stars_ >= b.stars && taken(b.id) < b.most && !(b.id == "rest" && health_ > 0.9)) open.push_back(b.id);
    offers_.clear();
    while (offers_.size() < 3 && !open.empty()) {
        const auto at = open.begin() + pick(static_cast<int>(open.size()));
        offers_.push_back(*at);
        open.erase(at);
    }
}

void EndlessRun::take(int offer) {
    if (offer < 0 || offer >= static_cast<int>(offers_.size())) return;
    const std::string id = offers_[static_cast<std::size_t>(offer)];
    if (id == "rest") health_ = std::min(1.0, health_ + 0.25);
    taken_.push_back(id);
    offers_.clear();
}

}  // namespace sd::story
