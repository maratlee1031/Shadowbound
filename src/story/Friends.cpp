#include "story/Friends.h"

#include <algorithm>
#include <cctype>
#include <cstring>

#include "util/Json.h"

namespace sd::story {

namespace code {

std::string made(std::uint64_t random) {
    std::string out;
    for (std::size_t i = 0; i < kLength; ++i, random >>= 5) out += kLetters[random & 31];
    return out;
}

std::string tidy(const std::string& typed) {
    std::string out;
    for (const char c : typed) {
        const char up = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        if (c == '-' || c == ' ') continue;
        if (up == '\0' || !std::strchr(kLetters, up)) return "";
        out += up;
    }
    return out.size() == kLength ? out : "";
}

std::string shown(const std::string& code) { return code.size() == kLength ? code.substr(0, 4) + "-" + code.substr(4) : code; }

}  // namespace code

void Friends::keep(const std::vector<std::string>& codes, const std::string& mine) {
    mine_ = mine;
    added_.clear();
    for (const std::string& c : codes) add(c);
}

bool Friends::add(const std::string& typed) {
    const std::string c = code::tidy(typed);
    if (c.empty() || c == mine_ || added_.size() >= kMost || std::find(added_.begin(), added_.end(), c) != added_.end()) return false;
    added_.push_back(c);
    return true;
}

void Friends::remove(const std::string& code) {
    added_.erase(std::remove(added_.begin(), added_.end(), code), added_.end());
    links_.erase(code);
    known_.erase(code);
}

void Friends::hearLinks(const std::string& json) {
    const JsonValue root = JsonValue::parse(json);
    links_.clear();
    if (!root.isObject()) return;   // (nobody: "null")
    for (const std::string& key : root.keys()) {
        if (code::tidy(key) != key || key == mine_ || links_.size() >= kMost) continue;
        const JsonValue& v = root.at(key);
        links_[key] = v.isString() ? Board::plainName(v.asString()) : "";
    }
}

void Friends::hearLine(const std::string& code, const std::string& json) {
    // (one line is read as a board of one)
    const Board one = Board::parse("{\"" + code + "\": " + json + "}");
    if (!one.lines().empty()) known_[code].line = one.lines().front();
}

void Friends::hearHere(const std::string& code, const std::string& json) {
    const JsonValue v = JsonValue::parse(json);
    Known& k = known_[code];
    k.seen = 0.0, k.room.clear();
    if (!v.isObject()) return;
    try {
        k.seen = std::max(0.0, v.number("t", 0.0) / 1000.0);
        const std::string room = v.string("room", "");
        const bool plain = room.size() <= 8 && std::all_of(room.begin(), room.end(), [](unsigned char c) { return std::isalnum(c); });
        k.room = plain ? room : "";
    } catch (const JsonError&) {
        k.seen = 0.0;
    }
}

std::vector<std::string> Friends::codes() const {
    std::vector<std::string> all = added_;
    for (const auto& [code, name] : links_)
        if (std::find(all.begin(), all.end(), code) == all.end()) all.push_back(code);
    return all;
}

std::vector<Friend> Friends::list(double now) const {
    std::vector<Friend> all;
    for (const std::string& c : codes()) {
        Friend f;
        f.code = c;
        const bool mine = std::find(added_.begin(), added_.end(), c) != added_.end();
        const auto link = links_.find(c);
        f.state = mine && link != links_.end() ? Friend::State::Friends : mine ? Friend::State::Asked : Friend::State::Asks;
        if (const auto k = known_.find(c); k != known_.end()) {
            f.line = k->second.line;
            // (how somebody is doing is for their friends only)
            if (f.state == Friend::State::Friends) f.seen = k->second.seen, f.room = k->second.room;
        }
        if (f.line.name.empty() && link != links_.end()) f.line.name = link->second;
        if (!f.isHere(now)) f.room.clear();
        all.push_back(f);
    }
    const auto rank = [now](const Friend& f) { return f.state == Friend::State::Asks ? 0 : f.state == Friend::State::Asked ? 3 : f.isHere(now) ? 1 : 2; };
    std::stable_sort(all.begin(), all.end(), [&](const Friend& a, const Friend& b) {
        if (rank(a) != rank(b)) return rank(a) < rank(b);
        return a.line.name != b.line.name ? a.line.name < b.line.name : a.code < b.code;
    });
    return all;
}

int Friends::asking() const {
    int n = 0;
    for (const auto& [code, name] : links_) n += std::find(added_.begin(), added_.end(), code) == added_.end() ? 1 : 0;
    return n;
}

}  // namespace sd::story
