#include "story/MatchTally.h"

#include <algorithm>

namespace sd::story {

using fight::FightEvent;

void MatchTally::beginRound(fight::Fight& fight) {
    fight_ = &fight;
    fight.addListener(this);
}

void MatchTally::endRound(int winner) {
    if (!fight_) return;
    frames += fight_->frame();
    if (winner == 0) {
        ++roundsWon;
        const fight::Fighter& me = fight_->fighter(0);
        healthLeft = static_cast<double>(me.health()) / me.maxHealth();
    } else if (winner == 1) {
        ++roundsLost;
    }
    fight_ = nullptr;
}

void MatchTally::onFightEvent(const FightEvent& e) {
    if (!fight_) return;
    if (e.attacker == 1) {
        if (e.type == FightEvent::Type::Block) {
            ++blocks;
            if (e.perfect) ++perfects;
        }
        return;
    }
    switch (e.type) {
        case FightEvent::Type::Throw:   // (a string's ender begins as a throw does, by the string's name)
            if (fight_->fighter(0).paired() == &fight_->fighter(0).data().throwForward
                || fight_->fighter(0).paired() == &fight_->fighter(0).data().throwBack) ++throws;
            return;
        case FightEvent::Type::Launch: ++launches; break;
        case FightEvent::Type::Hit:
        case FightEvent::Type::Knockdown: break;
        default: return;
    }
    if (fight_->fighter(1).dazed()) return;   // (the execution)
    maxCombo = std::max(maxCombo, e.combo);
    if (e.counter || e.punish) ++counters;
    if (!e.attack.empty() && e.combo > 0) {
        const fight::AttackData* a = fight_->fighter(0).data().attack(e.attack);
        if (a && a->special && e.attack != lastSpecial_) ++specials;
        lastSpecial_ = a && a->special ? e.attack : "";   // (one of several blows counts once)
    }
}

int MatchTally::progress(const Goal& goal) const {
    switch (goal.kind) {
        case Goal::Kind::Combo: return maxCombo;
        case Goal::Kind::Throws: return throws;
        case Goal::Kind::Specials: return specials;
        case Goal::Kind::Launches: return launches;
        case Goal::Kind::Perfects: return perfects;
        case Goal::Kind::Counters: return counters;
        default: return 0;
    }
}

bool MatchTally::met(const Goal& goal, bool wonMatch) const {
    if (!wonMatch) return false;
    switch (goal.kind) {
        case Goal::Kind::Win: return true;
        case Goal::Kind::Flawless: return roundsLost == 0;
        case Goal::Kind::Health: return healthLeft * 100.0 >= goal.amount;
        case Goal::Kind::Time: return frames <= goal.amount * fight::kFps;
        case Goal::Kind::NoThrows: return throws == 0;
        case Goal::Kind::NoBlock: return blocks == 0;
        default: return progress(goal) >= goal.amount;
    }
}

unsigned MatchTally::stars(const StoryFight& fight, bool wonMatch) const {
    unsigned bits = 0;
    for (std::size_t i = 0; i < fight.goals.size(); ++i)
        if (met(fight.goals[i], wonMatch)) bits |= 1u << i;
    return bits;
}

}  // namespace sd::story
