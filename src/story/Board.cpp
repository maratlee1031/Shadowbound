#include "story/Board.h"

#include <algorithm>
#include <cctype>

#include "story/Trophies.h"
#include "util/Json.h"

namespace sd::story {

namespace {

constexpr int kPerWin = 5, kPerExecution = 2, kPerRival = 10;

// letters, digits and a few marks: a name goes into JSON and onto everyone's screen as it is
std::string plain(const std::string& text, std::size_t most) {
    std::string out;
    for (const char c : text) {
        const auto u = static_cast<unsigned char>(c);
        if (out.size() < most && (std::isalnum(u) || c == ' ' || c == '_' || c == '-' || c == '.' || c == '!')) out += c;
    }
    const std::size_t from = out.find_first_not_of(' '), to = out.find_last_not_of(' ');
    return from == std::string::npos ? std::string() : out.substr(from, to - from + 1);
}

int whole(const JsonValue& v, const char* name) {
    const double n = v.number(name, 0.0);
    return n > 0.0 ? static_cast<int>(std::min(n, static_cast<double>(Board::kMost))) : 0;
}

}  // namespace

int BoardLine::winRate() const { return fights ? (100 * wins + fights / 2) / fights : 0; }

std::string BoardLine::toJson() const {
    std::string s = "{\"name\": \"" + plain(name, Board::kName) + "\", \"fighter\": \"" + plain(fighter, Board::kName) + "\"";
    const std::pair<const char*, int> numbers[] = {{"score", score}, {"wins", wins}, {"fights", fights}, {"trophies", trophies}, {"run", run}, {"executions", executions}};
    for (const auto& [key, n] : numbers) s += std::string(", \"") + key + "\": " + std::to_string(n);
    return s + "}";
}

std::string Board::plainName(const std::string& text) { return plain(text, kName); }

int Board::scoreOf(const PlayerRecord& r) {
    return std::min(kMost, trophyPoints(r) + kPerWin * r.all.wins + kPerExecution * r.executions + kPerRival * r.bestRun());
}

BoardLine Board::lineOf(const PlayerRecord& r, const std::string& id, const std::string& name) {
    BoardLine line;
    line.id = plain(id, 64);
    line.name = plain(name, kName);
    line.fighter = r.favourite();
    line.score = scoreOf(r);
    line.wins = r.all.wins, line.fights = r.all.fights;
    line.trophies = trophiesWon(r), line.run = r.bestRun(), line.executions = r.executions;
    return line;
}

Board Board::parse(const std::string& json) {
    Board board;
    const JsonValue root = JsonValue::parse(json);
    if (!root.isObject()) return board;   // (an empty one is "null")
    for (const std::string& id : root.keys()) {
        const JsonValue& v = root.at(id);
        if (!v.isObject()) continue;
        BoardLine line;
        try {
            line.name = plain(v.string("name", ""), kName);
            line.fighter = plain(v.string("fighter", ""), kName);
            line.score = whole(v, "score"), line.wins = whole(v, "wins"), line.fights = std::max(line.wins, whole(v, "fights"));
            line.trophies = std::min(whole(v, "trophies"), static_cast<int>(trophies().size()));
            line.run = whole(v, "run"), line.executions = whole(v, "executions");
        } catch (const JsonError&) {
            continue;
        }
        line.id = plain(id, 64);
        if (!line.id.empty() && !line.name.empty()) board.lines_.push_back(line);
    }
    board.sort();
    return board;
}

void Board::put(const BoardLine& line) {
    lines_.erase(std::remove_if(lines_.begin(), lines_.end(), [&](const BoardLine& l) { return l.id == line.id; }), lines_.end());
    lines_.push_back(line);
    sort();
}

int Board::placeOf(const std::string& id) const {
    for (std::size_t i = 0; i < lines_.size(); ++i)
        if (lines_[i].id == id) return static_cast<int>(i) + 1;
    return 0;
}

void Board::sort() {
    std::sort(lines_.begin(), lines_.end(), [](const BoardLine& a, const BoardLine& b) {
        if (a.score != b.score) return a.score > b.score;
        if (a.wins != b.wins) return a.wins > b.wins;
        return a.id < b.id;
    });
}

}  // namespace sd::story
