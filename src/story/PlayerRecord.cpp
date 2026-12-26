#include "story/PlayerRecord.h"

#include <algorithm>
#include <utility>

#include "util/Json.h"

namespace sd::story {

using fight::FightEvent;

void DeedCounter::beginRound(fight::Fight& fight) {
    fight.addListener(this);
    fight_ = &fight;
    hurt_ = {};
}

void DeedCounter::endRound(int winner) {
    MatchDeeds& won = deeds_[static_cast<std::size_t>(winner)];
    ++deeds_[static_cast<std::size_t>(1 - winner)].roundsLost;
    won.flawless += hurt_[static_cast<std::size_t>(winner)] ? 0 : 1;
    if (!fight_) return;
    const fight::Fighter& body = fight_->fighter(winner);
    won.narrow += 100 * body.health() <= kNarrow * body.maxHealth() ? 1 : 0;
    won.quickest = won.quickest > 0 ? std::min(won.quickest, fight_->frame()) : fight_->frame();
}

void DeedCounter::onFightEvent(const FightEvent& e) {
    if (e.attacker < 0 || e.attacker > 1) return;
    MatchDeeds& attacker = deeds_[static_cast<std::size_t>(e.attacker)];
    MatchDeeds& other = deeds_[static_cast<std::size_t>(1 - e.attacker)];
    if (e.damage > 0) hurt_[static_cast<std::size_t>(1 - e.attacker)] = true;
    attacker.counters += e.counter ? 1 : 0;
    attacker.punishes += e.punish ? 1 : 0;
    attacker.launches += e.type == FightEvent::Type::Launch ? 1 : 0;
    switch (e.type) {
        case FightEvent::Type::Block: other.perfects += e.perfect ? 1 : 0; break;
        case FightEvent::Type::ThrowEscape: ++other.escapes; break;
        case FightEvent::Type::Throw: ++attacker.throws; break;
        case FightEvent::Type::Fatality:
            ++attacker.executions;
            if (fight_) attacker.finales.push_back(fight_->fighter(e.attacker).anim().clip);
            endRound(e.attacker);
            break;
        case FightEvent::Type::KO: endRound(e.attacker); break;
        default: attacker.longest = std::max(attacker.longest, e.combo); break;
    }
}

namespace {

void count(Score& score, bool won) {
    ++score.fights;
    score.wins += won ? 1 : 0;
}

Score find(const std::map<std::string, Score>& in, const std::string& name) {
    const auto it = in.find(name);
    return it == in.end() ? Score() : it->second;
}

// the counted things, by the names they are saved under
struct Number {
    const char* name;
    int PlayerRecord::*value;
};
constexpr Number kNumbers[] = {
    {"streak", &PlayerRecord::streak},     {"bestStreak", &PlayerRecord::bestStreak}, {"longest", &PlayerRecord::longest},
    {"executions", &PlayerRecord::executions}, {"perfects", &PlayerRecord::perfects}, {"escapes", &PlayerRecord::escapes},
    {"throws", &PlayerRecord::throws},     {"counters", &PlayerRecord::counters},     {"punishes", &PlayerRecord::punishes},
    {"launches", &PlayerRecord::launches}, {"flawless", &PlayerRecord::flawless},     {"narrow", &PlayerRecord::narrow},
    {"losing", &PlayerRecord::losing},     {"worstStreak", &PlayerRecord::worstStreak}, {"turnarounds", &PlayerRecord::turnarounds},
    {"comebacks", &PlayerRecord::comebacks}, {"mostPerfects", &PlayerRecord::mostPerfects}, {"quickest", &PlayerRecord::quickest},
    {"mirrors", &PlayerRecord::mirrors},   {"nights", &PlayerRecord::nights},
};

Score readScore(const JsonValue& v) {
    Score s;
    s.fights = std::max(0, static_cast<int>(v.number("fights", 0.0)));
    s.wins = std::clamp(static_cast<int>(v.number("wins", 0.0)), 0, s.fights);
    return s;
}

std::string write(const Score& s) { return "{\"fights\": " + std::to_string(s.fights) + ", \"wins\": " + std::to_string(s.wins) + "}"; }

std::string write(int n) { return std::to_string(n); }

template <class T>
std::string write(const std::map<std::string, T>& table) {
    std::string s = "{";
    for (const auto& [name, value] : table) s += (s.size() > 1 ? ", \"" : "\"") + name + "\": " + write(value);
    return s + "}";
}

}  // namespace

void PlayerRecord::add(const MatchDeeds& match) {
    count(all, match.won);
    count(fighters[match.fighter], match.won);
    count(modes[match.against], match.won);
    turnarounds += match.won && losing >= kSlump ? 1 : 0;
    comebacks += match.won && match.roundsLost > 0 ? 1 : 0;
    mirrors += match.won && !match.fighter.empty() && match.fighter == match.foe ? 1 : 0;
    nights += match.hour >= kNightFrom && match.hour < kNightTo ? 1 : 0;
    losing = match.won ? 0 : losing + 1;
    worstStreak = std::max(worstStreak, losing);
    streak = match.won ? streak + 1 : 0;
    bestStreak = std::max(bestStreak, streak);
    longest = std::max(longest, match.longest);
    executions += match.executions;
    perfects += match.perfects;
    escapes += match.escapes;
    throws += match.throws;
    counters += match.counters;
    punishes += match.punishes;
    launches += match.launches;
    flawless += match.flawless;
    narrow += match.narrow;
    mostPerfects = std::max(mostPerfects, match.perfects);
    if (match.quickest > 0) quickest = quickest > 0 ? std::min(quickest, match.quickest) : match.quickest;
    for (const std::string& clip : match.finales) ++finales[clip];
    if (match.run > 0) runs[match.fighter] = std::max(bestRun(match.fighter), match.run);
    last.insert(last.begin(), PastMatch{match.fighter, match.foe, match.against, match.won});
    if (last.size() > kLast) last.resize(kLast);
}

int PlayerRecord::winRate() const { return all.fights ? (100 * all.wins + all.fights / 2) / all.fights : 0; }

std::string PlayerRecord::favourite() const {
    std::string most;
    int fights = 0;
    for (const auto& [name, score] : fighters)
        if (score.fights > fights) most = name, fights = score.fights;
    return most;
}

Score PlayerRecord::with(const std::string& fighter) const { return find(fighters, fighter); }
Score PlayerRecord::in(const std::string& mode) const { return find(modes, mode); }

int PlayerRecord::bestRun(const std::string& fighter) const {
    const auto it = runs.find(fighter);
    return it == runs.end() ? 0 : it->second;
}

int PlayerRecord::bestRun() const {
    int best = 0;
    for (const auto& [fighter, wins] : runs) best = std::max(best, wins);
    return best;
}

PlayerRecord PlayerRecord::parse(const std::string& json) {
    const JsonValue root = JsonValue::parse(json);
    PlayerRecord p;
    // (the first files kept two players: the first of them is the one whose computer it is)
    const JsonValue* both = root.find("players");
    if (both && both->asArray().empty()) return p;
    const JsonValue& v = both ? both->asArray().front() : root;
    p.all = readScore(v);
    for (const Number& number : kNumbers) p.*number.value = std::max(0, static_cast<int>(v.number(number.name, 0.0)));
    p.picture = v.string("picture", "");
    for (const auto& [name, table] : {std::pair<const char*, std::map<std::string, Score>*>{"fighters", &p.fighters}, {"modes", &p.modes}})
        if (const JsonValue* list = v.find(name))
            for (const std::string& id : list->keys()) (*table)[id] = readScore(list->at(id));
    for (const auto& [name, table] : {std::pair<const char*, std::map<std::string, int>*>{"runs", &p.runs}, {"finales", &p.finales}})
        if (const JsonValue* list = v.find(name))
            for (const std::string& id : list->keys()) (*table)[id] = std::max(0, static_cast<int>(list->number(id, 0.0)));
    if (const JsonValue* last = v.find("last"))
        for (const JsonValue& m : last->asArray())
            if (p.last.size() < kLast) p.last.push_back({m.string("fighter", ""), m.string("foe", ""), m.string("against", ""), m.number("won", 0.0) > 0.0});
    return p;
}

// (every name in it is one of our own ids: letters, digits and _)
std::string PlayerRecord::toJson() const {
    std::string s = "{\n  \"fights\": " + std::to_string(all.fights) + ", \"wins\": " + std::to_string(all.wins);
    for (const Number& number : kNumbers) s += ", \"" + std::string(number.name) + "\": " + std::to_string(this->*number.value);
    s += ", \"picture\": \"" + picture + "\",\n  \"fighters\": " + write(fighters) + ",\n  \"modes\": " + write(modes) + ",\n  \"runs\": " + write(runs) + ",\n  \"finales\": " + write(finales) + ",\n  \"last\": [";
    const char* comma = "";
    for (const PastMatch& m : last) {
        s += std::string(comma) + "{\"fighter\": \"" + m.fighter + "\", \"foe\": \"" + m.foe + "\", \"against\": \"" + m.against + "\", \"won\": " + (m.won ? "1" : "0") + "}";
        comma = ", ";
    }
    return s + "]\n}\n";
}

}  // namespace sd::story
