#pragma once

#include <string>
#include <vector>

#include "story/Voices.h"

namespace sd::story {

// How a face speaks a line. The mouth goes by the letters, one after another: wide open on an "a", round on an "o", shut
// on an "m". Without a recorded voice they come at the pace of calm speech; with one, when it says them, and the mouth
// opens as far as the voice is loud. Between the lines it is still.
class Speech {
public:
    explicit Speech(const std::string& line = "");
    explicit Speech(const VoiceLine& voice);

    // all 0: at rest
    struct Face {
        double open = 0.0;    // the jaw, 0..1
        double wide = 0.0;    // the corners of the mouth: -1 round .. 1 drawn apart
        double brow = 0.0;    // raised, 0..1
        double blink = 0.0;   // 1: the eyes are shut
        double nod = 0.0;     // the head goes down with the words that count (1), and up a little before it begins (below 0);
                              // with a recorded voice only
    };
    Face at(double seconds) const;
    double seconds() const { return seconds_; }

private:
    static constexpr double kLetters = 15.0;   // a second

    struct Letter {
        char c;
        double from, to;
    };
    struct Stress {
        double at, half, much;
    };
    std::vector<Letter> line_;
    std::vector<Stress> stresses_;
    std::vector<double> begins_, ends_;   // of its sentences
    double seconds_ = 0.0;
    VoiceLine voice_;                     // (no loudness in it: none was recorded)

    void findSentences();
};

}  // namespace sd::story
