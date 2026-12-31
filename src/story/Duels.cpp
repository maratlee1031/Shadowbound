#include "story/Duels.h"

#include <algorithm>
#include <memory>
#include <utility>

#include "fight/Fight.h"

namespace sd::story {

using fight::Power;
using fight::Trial;

DuelsRun::DuelsRun(std::string hero) : hero_(std::move(hero)) {
    for (const char* id : {"knight", "oni", "murdock", "cyborg", "monk", "twinblast"})
        if (id != hero_ && Trial::find(id)) rivals_.push_back(id);
    if (!rivals_.empty()) now_ = rivals_.front();
}

bool DuelsRun::beaten(const std::string& rival) const { return std::find(beaten_.begin(), beaten_.end(), rival) != beaten_.end(); }

int DuelsRun::losses(const std::string& rival) const { return static_cast<int>(std::count(lost_.begin(), lost_.end(), rival)); }

const char* DuelsRun::stageOf(const std::string& rival) {
    return rival == "knight" ? "dungeon" : rival == "oni" ? "dojo" : rival == "monk" ? "lotus" : "canal";
}

double DuelsRun::skill() const { return 0.40 + 0.1 * wins() - 0.08 * std::min(3, losses(now_)); }

int DuelsRun::help() const { return std::clamp(losses(now_) - 1, 0, 3); }

fight::FightTerms DuelsRun::foe() const {
    fight::FightTerms t;
    t.health = 1.0 + 0.05 * wins();
    return t;
}

void DuelsRun::prepare(fight::Fight& f) const {
    f.fighter(1).setTerms(foe());
    f.setTrial(1, Trial::make(now_, help()));
    std::vector<std::unique_ptr<Power>> held;
    for (const std::string& id : powers_) held.push_back(Power::make(id, 1));
    f.fighter(0).setPowers(std::move(held));
}

void DuelsRun::won() {
    if (beaten(now_)) return;
    beaten_.push_back(now_);
    const Trial::Info* rule = Trial::find(now_);
    offered_ = rule ? rule->prize : "";
    if (!offered_.empty() && static_cast<int>(powers_.size()) < kHands) {
        powers_.push_back(offered_);
        offered_.clear();
    }
}

void DuelsRun::lost() { lost_.push_back(now_); }

void DuelsRun::swap(int hand) {
    if (!offered_.empty() && hand >= 0 && hand < static_cast<int>(powers_.size())) powers_[static_cast<std::size_t>(hand)] = offered_;
    offered_.clear();
}

}  // namespace sd::story
