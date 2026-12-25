#pragma once

#include <map>
#include <string>
#include <vector>

namespace sd::story {

struct SpokenWord {
    std::string text;
    double from = 0.0, to = 0.0;   // seconds into the recording
};

// A line somebody recorded: where it is, when each word of it is said, and how loud the voice is all the while
struct VoiceLine {
    std::string file;             // "/Game/SD/Sounds/Vo_sample_king_1"
    double seconds = 0.0;         // till the voice is still (what echoes after it is not counted)
    std::vector<double> loud;     // 0..1, kLoudEvery seconds apart
    std::vector<SpokenWord> words;

    static constexpr double kLoudEvery = 1.0 / 30.0;
    double loudAt(double second) const;   // 0 before and after it
    std::string text() const;
};

// All of them, by the names the films call them (data/voices.json)
class VoiceBook {
public:
    static VoiceBook parse(const std::string& json);   // throws sd::JsonError

    const VoiceLine* line(const std::string& name) const;   // nullptr: there is none
    const std::map<std::string, VoiceLine>& lines() const { return lines_; }

private:
    std::map<std::string, VoiceLine> lines_;
};

}  // namespace sd::story
