#include "story/Voices.h"

#include <cmath>

#include "util/Json.h"

namespace sd::story {

double VoiceLine::loudAt(double second) const {
    const double at = second / kLoudEvery - 0.5;   // (each stands for the middle of its stretch)
    const int before = static_cast<int>(std::floor(at));
    const auto one = [this](int i) { return i >= 0 && i < static_cast<int>(loud.size()) ? loud[i] : 0.0; };
    const double share = at - before;
    return one(before) * (1.0 - share) + one(before + 1) * share;
}

std::string VoiceLine::text() const {
    std::string all;
    for (const SpokenWord& w : words) all += (all.empty() ? "" : " ") + w.text;
    return all;
}

VoiceBook VoiceBook::parse(const std::string& json) {
    const JsonValue root = JsonValue::parse(json);
    const std::string folder = root.at("folder").asString();
    VoiceBook book;
    const JsonValue& lines = root.at("lines");
    for (std::size_t n = 0; n < lines.keys().size(); ++n) {
        const JsonValue& v = lines.valueAt(n);
        VoiceLine& line = book.lines_[lines.keys()[n]];
        line.file = folder + lines.keys()[n];
        line.seconds = v.at("seconds").asNumber();
        for (const char c : v.at("loud").asString()) line.loud.push_back((c - '0') / 9.0);
        for (const JsonValue& w : v.at("words").asArray()) line.words.push_back({w.asArray().at(0).asString(), w.asArray().at(1).asNumber(), w.asArray().at(2).asNumber()});
    }
    return book;
}

const VoiceLine* VoiceBook::line(const std::string& name) const {
    const auto it = lines_.find(name);
    return it == lines_.end() ? nullptr : &it->second;
}

}  // namespace sd::story
