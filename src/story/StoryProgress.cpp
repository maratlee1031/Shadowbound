#include "story/StoryProgress.h"

#include <algorithm>

#include "util/Json.h"

namespace sd::story {

StoryProgress StoryProgress::parse(const std::string& json) {
    const JsonValue root = JsonValue::parse(json);
    StoryProgress p;
    if (const JsonValue* stars = root.find("stars"))
        for (const std::string& id : stars->keys()) p.stars_[id] = static_cast<unsigned>(stars->at(id).asNumber());
    if (const JsonValue* endless = root.find("endless"))
        for (const std::string& id : endless->keys()) p.endless_[id] = static_cast<int>(endless->at(id).asNumber());
    for (const auto& [name, set] : {std::pair<const char*, std::set<std::string>*>{"endings", &p.endings}, {"passed", &p.passed_}, {"helped", &p.helped}})
        if (const JsonValue* list = root.find(name))
            for (const JsonValue& e : list->asArray()) set->insert(e.asString());
    p.path = root.string("path", "");
    p.owed = root.string("owed", "");
    p.sawOpening = root.boolean("sawFilm", false);
    return p;
}

// (every name in it is one of our own ids: letters, digits and _)
std::string StoryProgress::toJson() const {
    std::string s = "{\n  \"sawFilm\": ";
    s += sawOpening ? "true" : "false";
    const auto table = [&s](const char* name, const auto& map) {
        s += ",\n  \"" + std::string(name) + "\": {";
        const char* comma = "";
        for (const auto& [id, n] : map) {
            s += comma + ("\"" + id + "\": ") + std::to_string(n);
            comma = ", ";
        }
        s += "}";
    };
    table("stars", stars_);
    table("endless", endless_);
    const auto list = [&s](const char* name, const std::set<std::string>& set) {
        s += ",\n  \"" + std::string(name) + "\": [";
        const char* comma = "";
        for (const std::string& e : set) {
            s += comma + ("\"" + e + "\"");
            comma = ", ";
        }
        s += "]";
    };
    list("endings", endings);
    list("passed", passed_);
    list("helped", helped);
    return s + ",\n  \"path\": \"" + path + "\",\n  \"owed\": \"" + owed + "\"\n}\n";
}

unsigned StoryProgress::starsOf(const std::string& fight) const {
    const auto it = stars_.find(fight);
    return it == stars_.end() ? 0u : it->second;
}

unsigned StoryProgress::addStars(const std::string& fight, unsigned stars) {
    const unsigned fresh = stars & ~starsOf(fight);
    if (fresh) stars_[fight] |= fresh;
    return fresh;
}

int StoryProgress::count(unsigned stars) {
    int n = 0;
    for (; stars; stars &= stars - 1) ++n;
    return n;
}

int StoryProgress::stars() const {
    int n = 0;
    for (const auto& [id, bits] : stars_) n += count(bits);
    return n;
}

// (a chapter whose end parts is finished once either way has been gone to its end)
bool StoryProgress::finished(const Chapter& chapter) const {
    std::map<std::string, bool> ways;
    for (const StoryFight& f : chapter.fights) {
        if (f.path.empty() && !won(f.id)) return false;
        if (!f.path.empty()) ways.emplace(f.path, true).first->second &= won(f.id);
    }
    return ways.empty() || std::any_of(ways.begin(), ways.end(), [](const auto& w) { return w.second; });
}

int StoryProgress::chaptersFinished(const StoryBook& book) const {
    return static_cast<int>(std::count_if(book.chapters().begin(), book.chapters().end(), [this](const Chapter& c) { return finished(c); }));
}

bool StoryProgress::isOpen(const StoryBook& book, const Chapter& chapter) const {
    return stars() >= chapter.stars && chaptersFinished(book) >= chapter.chapters;
}

// the one before it is behind one; past the parting only the way taken, or both once an ending has been seen
bool StoryProgress::isOpen(const StoryBook& book, const std::string& fight) const {
    const Chapter* c = book.chapterOf(fight);
    if (!c || !isOpen(book, *c)) return false;
    const StoryFight& f = *book.fight(fight);
    if (!f.path.empty() && f.path != path && endings.empty()) return false;
    const StoryFight* before = nullptr;
    for (const StoryFight& g : c->fights) {
        if (g.id == fight) break;
        if (g.path.empty() || g.path == f.path) before = &g;
    }
    return !before || won(before->id);
}

bool StoryProgress::isPlayable(const StoryBook& book, const std::string& fight) const {
    return isOpen(book, fight) && !(book.fight(fight)->lost && won(fight));
}

bool StoryProgress::isParting(const StoryBook& book, const std::string& fight) const {
    const Chapter* c = book.chapterOf(fight);
    for (std::size_t i = 0; c && i + 1 < c->fights.size(); ++i)
        if (c->fights[i].id == fight) return c->fights[i].asks || (c->fights[i].path.empty() && !c->fights[i + 1].path.empty());
    return false;
}

const StoryFight* StoryProgress::next(const StoryBook& book, const std::string& fight) const {
    bool past = false;
    std::string way = path;
    for (const Chapter& c : book.chapters())
        for (const StoryFight& f : c.fights) {
            if (past && (f.path.empty() || f.path == way)) return &f;
            if (f.id == fight) {
                past = true;
                if (!f.path.empty() && !f.asks) way = f.path;   // (gone again, whatever was chosen last)
            }
        }
    return nullptr;
}

fight::FightTerms StoryProgress::heroTerms(const StoryFight& f) const {
    fight::FightTerms t = f.hero;
    if (helped.count(f.id)) {
        t.deals *= kHelpDeals;
        t.takes *= kHelpTakes;
    }
    if (f.toll) t.startHealth *= std::max(0.5, 1.0 - kToll * static_cast<double>(helped.size()));
    return t;
}

int StoryProgress::bestOf(const std::string& hero) const {
    const auto it = endless_.find(hero);
    return it == endless_.end() ? 0 : it->second;
}

int StoryProgress::best() const {
    int n = 0;
    for (const auto& [id, wins] : endless_) n = std::max(n, wins);
    return n;
}

bool StoryProgress::endlessOver(const std::string& hero, int wins) {
    if (wins <= bestOf(hero)) return false;
    endless_[hero] = wins;
    return true;
}

}  // namespace sd::story
