#include "story/StoryBook.h"

#include <array>
#include <fstream>
#include <set>
#include <sstream>
#include <stdexcept>
#include <utility>

#include "util/Json.h"

namespace sd::story {

namespace {

constexpr std::array<std::pair<const char*, Goal::Kind>, 12> kGoals{{
    {"win", Goal::Kind::Win}, {"flawless", Goal::Kind::Flawless}, {"health", Goal::Kind::Health},
    {"time", Goal::Kind::Time}, {"combo", Goal::Kind::Combo}, {"throws", Goal::Kind::Throws},
    {"no_throws", Goal::Kind::NoThrows}, {"specials", Goal::Kind::Specials}, {"launches", Goal::Kind::Launches},
    {"perfects", Goal::Kind::Perfects}, {"counters", Goal::Kind::Counters}, {"no_block", Goal::Kind::NoBlock},
}};

// "you: ...", "rival: ..." or, with nobody named, the voice
std::vector<Line> parseLines(const JsonValue* json) {
    std::vector<Line> lines;
    if (!json) return lines;
    for (const JsonValue& v : json->asArray()) {
        const std::string& s = v.asString();
        if (s.rfind("you: ", 0) == 0) lines.push_back({Line::Who::Hero, s.substr(5)});
        else if (s.rfind("rival: ", 0) == 0) lines.push_back({Line::Who::Rival, s.substr(7)});
        else lines.push_back({Line::Who::Voice, s});
    }
    return lines;
}

std::string counted(const char* before, int n, const char* one, const char* more) {
    return std::string(before) + std::to_string(n) + (n == 1 ? one : more);
}

StoryFight parseFight(const JsonValue& v) {
    StoryFight f;
    f.id = v.at("id").asString();
    f.title = v.at("title").asString();
    f.rival = v.string("rival", "");
    f.shadow = v.boolean("shadow", false);
    f.heroShadow = v.boolean("hero_shadow", false);
    f.stage = v.string("stage", "dojo");
    f.music = v.string("music", "");
    f.skill = v.number("skill", 0.5);
    f.rounds = static_cast<int>(v.number("rounds", 2));
    f.seconds = static_cast<int>(v.number("seconds", 90));
    if (const JsonValue* t = v.find("hero")) f.hero = parseTerms(*t);
    if (const JsonValue* t = v.find("foe")) f.foe = parseTerms(*t);
    f.why = v.string("why", "");
    f.rule = v.string("rule", "");
    f.lost = v.boolean("lost", false);
    if (!f.lost && !f.rival.empty()) f.goals.push_back({Goal::Kind::Win, 0});   // (nobody to fight: only its film)
    if (const JsonValue* goals = v.find("goals"))
        for (const std::string& name : goals->keys())
            f.goals.push_back({parseGoal(name), static_cast<int>(goals->at(name).asNumber())});
    f.before = parseLines(v.find("before"));
    f.after = parseLines(v.find("after"));
    f.king = v.boolean("king", false);
    f.film = v.string("film", "");
    f.afterFilm = v.string("after_film", "");
    f.midFilm = v.string("mid_film", "");
    f.as = v.string("as", "");
    f.help = v.string("help", "");
    f.helpVoice = v.string("help_voice", "");
    f.toll = v.boolean("toll", false);
    f.path = v.string("path", "");
    f.asks = v.boolean("asks", false);
    // only the one who has learned it can boost, and nobody they meet
    f.hero.boosts = v.boolean("boost", false);
    f.foe.boosts = false;
    // (whoever has something to say in the film after it is not cut to pieces first)
    f.foe.spared = f.hero.spared = true;
    if (v.boolean("mercy", false)) {
        f.foe.mercy = true;
        f.foe.spared = false;
    }
    return f;
}

}  // namespace

Goal::Kind parseGoal(const std::string& name) {
    for (const auto& [text, kind] : kGoals)
        if (name == text) return kind;
    throw std::invalid_argument("unknown goal: " + name);
}

std::string Goal::text() const {
    switch (kind) {
        case Kind::Win: return "Win the fight";
        case Kind::Flawless: return "Lose no round";
        case Kind::Health: return "Finish with " + std::to_string(amount) + "% health";
        case Kind::Time: return "Win within " + std::to_string(amount) + " seconds";
        case Kind::Combo: return counted(amount == 8 ? "Land an " : "Land a ", amount, " hit combo", " hit combo");
        case Kind::Throws: return counted("Land ", amount, " throw", " throws");
        case Kind::NoThrows: return "Use no throws";
        case Kind::Specials: return counted("Land ", amount, " special", " specials");
        case Kind::Launches: return counted("Launch the rival ", amount, " time", " times");
        case Kind::Perfects: return counted("Make ", amount, " perfect block", " perfect blocks");
        case Kind::Counters: return counted("Land ", amount, " counter hit", " counter hits");
        case Kind::NoBlock: return "Win without blocking";
    }
    return "";
}

fight::FightTerms parseTerms(const JsonValue& json) {
    fight::FightTerms t;
    const std::pair<const char*, double*> numbers[] = {
        {"health", &t.health}, {"startHealth", &t.startHealth}, {"deals", &t.deals}, {"takes", &t.takes},
        {"throws", &t.throws}, {"counters", &t.counters}, {"lastStand", &t.lastStand}, {"meter", &t.meter},
        {"regen", &t.regen}, {"drain", &t.drain}, {"leech", &t.leech}, {"chip", &t.chip}, {"grows", &t.grows},
        {"doom", &t.doom}, {"awakens", &t.awakens}};
    for (const std::string& key : json.keys()) {
        const double value = json.at(key).asNumber();
        bool known = false;
        for (const auto& [name, to] : numbers)
            if (key == name) { *to = value; known = true; }
        if (key == "rises") { t.rises = value > 0.0; known = true; }
        if (key == "startMeter") { t.startMeter = static_cast<int>(value); known = true; }
        if (key == "perfectHeal") { t.perfectHeal = static_cast<int>(value); known = true; }
        if (!known) throw std::invalid_argument("unknown term: " + key);
    }
    return t;
}

StoryBook StoryBook::parse(const std::string& json) {
    const JsonValue root = JsonValue::parse(json);
    StoryBook book;
    std::set<std::string> ids;
    for (const JsonValue& c : root.at("chapters").asArray()) {
        Chapter ch;
        ch.id = c.at("id").asString();
        ch.title = c.at("title").asString();
        ch.hero = c.string("hero", "");
        ch.about = c.string("about", "");
        ch.stars = static_cast<int>(c.number("stars", 0));
        ch.chapters = static_cast<int>(c.number("chapters", 0));
        for (const JsonValue& f : c.at("fights").asArray()) {
            ch.fights.push_back(parseFight(f));
            if (!ids.insert(ch.fights.back().id).second) throw std::invalid_argument("two fights called " + ch.fights.back().id);
        }
        book.chapters_.push_back(std::move(ch));
    }
    if (const JsonValue* endings = root.find("endings"))
        for (const JsonValue& e : endings->asArray())
            book.endings_.push_back({e.at("id").asString(), e.at("choice").asString(), e.string("about", ""), e.string("voice", "")});
    return book;
}

StoryBook StoryBook::fromFile(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) throw std::runtime_error("cannot open " + path);
    std::stringstream text;
    text << in.rdbuf();
    return parse(text.str());
}

const Chapter* StoryBook::chapter(const std::string& id) const {
    for (const Chapter& c : chapters_)
        if (c.id == id) return &c;
    return nullptr;
}

const StoryFight* StoryBook::fight(const std::string& id) const {
    for (const Chapter& c : chapters_)
        for (const StoryFight& f : c.fights)
            if (f.id == id) return &f;
    return nullptr;
}

const Chapter* StoryBook::chapterOf(const std::string& fightId) const {
    for (const Chapter& c : chapters_)
        for (const StoryFight& f : c.fights)
            if (f.id == fightId) return &c;
    return nullptr;
}

int StoryBook::starsInAll() const {
    int n = 0;
    for (const Chapter& c : chapters_)
        for (const StoryFight& f : c.fights) n += static_cast<int>(f.goals.size());
    return n;
}

}  // namespace sd::story
