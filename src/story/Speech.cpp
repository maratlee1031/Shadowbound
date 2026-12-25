#include "story/Speech.h"

#include <algorithm>
#include <cctype>
#include <cmath>

namespace sd::story {

namespace {

struct Mouth {
    double open, wide;
};

Mouth mouthOf(char c) {
    switch (std::tolower(static_cast<unsigned char>(c))) {
    case 'a': return {1.0, 0.25};
    case 'e': return {0.6, 0.7};
    case 'i': case 'y': return {0.45, 0.8};
    case 'o': return {0.75, -0.8};
    case 'u': case 'w': return {0.35, -1.0};
    case 'm': case 'b': case 'p': return {0.0, 0.0};
    case 'f': case 'v': return {0.1, 0.2};
    case 's': case 'z': case 't': case 'd': case 'c': case 'j': return {0.18, 0.4};
    case 'l': case 'n': case 'r': case 'h': case 'g': case 'k': case 'q': case 'x': return {0.3, 0.0};
    case ' ': return {0.12, 0.0};
    default: return {0.0, 0.0};   // (a comma, a full stop: it closes)
    }
}

// 1 at the middle of something `half` seconds to either side, 0 from there on
double bump(double off, double half) { return std::abs(off) < half ? 0.5 + 0.5 * std::cos(3.14159265358979 * off / half) : 0.0; }

bool endsSentence(char c) { return c == '.' || c == '?' || c == '!'; }

}  // namespace

Speech::Speech(const std::string& line) {
    for (std::size_t i = 0; i < line.size(); ++i) line_.push_back({line[i], i / kLetters, (i + 1) / kLetters});
    seconds_ = line.size() / kLetters;
    findSentences();
}

Speech::Speech(const VoiceLine& voice) : seconds_(voice.seconds), voice_(voice) {
    double before = 0.0;
    for (const SpokenWord& w : voice.words) {
        line_.push_back({' ', before, std::max(before, w.from)});   // (however long it is silent)
        const double each = (w.to - w.from) / std::max<std::size_t>(w.text.size(), 1);
        for (std::size_t i = 0; i < w.text.size(); ++i) line_.push_back({w.text[i], w.from + each * i, w.from + each * (i + 1)});
        before = w.to;
        // the last word of a sentence counts, and every long one a little
        const bool last = endsSentence(w.text.back());
        if (last || w.text.size() > 3) stresses_.push_back({(w.from + w.to) * 0.5, std::max(0.32, (w.to - w.from) * 0.75), last ? 1.0 : 0.6});
    }
    findSentences();
}

void Speech::findSentences() {
    bool begun = false;
    for (const Letter& l : line_) {
        if (!begun && l.c != ' ') begins_.push_back(l.from), begun = true;
        if (endsSentence(l.c)) ends_.push_back(l.to), begun = false;
    }
}

Speech::Face Speech::at(double seconds) const {
    Face f;
    if (line_.empty()) return f;
    // how many letters in: the parts of a letter by its own time
    double now = seconds * kLetters;
    if (seconds >= 0.0) {
        const auto it = std::upper_bound(line_.begin(), line_.end(), seconds, [](double t, const Letter& l) { return t < l.to; });
        now = it == line_.end() ? line_.size() + (seconds - line_.back().to) * kLetters
                                : (it - line_.begin()) + std::clamp((seconds - it->from) / std::max(it->to - it->from, 1e-6), 0.0, 1.0);
    }
    // the letters round this moment, the nearest the most
    constexpr int kReach = 2;
    double all = 0.0;
    for (int i = static_cast<int>(std::floor(now)) - kReach; i <= static_cast<int>(std::floor(now)) + kReach; ++i) {
        const double share = bump(i + 0.5 - now, kReach);
        all += share;
        if (i < 0 || i >= static_cast<int>(line_.size())) continue;
        const Mouth m = mouthOf(line_[i].c);
        f.open += share * m.open;
        f.wide += share * m.wide;
    }
    f.open = std::clamp(f.open / all, 0.0, 1.0);
    f.wide = std::clamp(f.wide / all, -1.0, 1.0);
    if (!voice_.loud.empty()) {
        // as far as the voice is loud, a little ahead of it, as a mouth is
        constexpr double kAhead = 0.04;
        const double loud = voice_.loudAt(seconds + kAhead);
        f.open = std::min(1.0, std::pow(loud, 0.7) * (0.3 + 1.1 * f.open));
        f.wide *= std::min(1.0, loud * 2.0);
        for (const Stress& s : stresses_) f.nod = std::max(f.nod, s.much * bump(seconds - s.at, s.half));
        for (const double from : begins_) f.nod -= 0.35 * bump(seconds - from + 0.12, 0.34);
    }
    // the brows rise as a sentence begins, the eyes shut for a moment as it ends
    for (const double from : begins_) f.brow = std::max(f.brow, bump(seconds - from - 0.45, 0.6));
    for (const double to : ends_) f.blink = std::max(f.blink, bump(seconds - to - 0.1, 0.11));
    // ... and now and then after that
    constexpr double kEvery = 3.1;
    if (seconds > seconds_ + 1.0) f.blink = std::max(f.blink, bump(std::fmod(seconds - seconds_, kEvery) - kEvery * 0.7, 0.11));
    return f;
}

}  // namespace sd::story
