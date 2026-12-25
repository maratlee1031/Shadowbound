// How a face speaks a line (src/story/Speech).
#include <algorithm>
#include <cmath>

#include "TestFramework.h"
#include "story/Speech.h"

using sd::story::Speech;

TEST("speech: open on an a, shut on an m, round on an o") {
    CHECK(Speech("aaaaaa").at(0.2).open > 0.9);
    CHECK(Speech("mmmmmm").at(0.2).open == 0.0);
    CHECK(Speech("oooooo").at(0.2).wide < -0.7);
    CHECK(Speech("eeeeee").at(0.2).wide > 0.6);
}

TEST("speech: still before and after the line") {
    const Speech s("All of them.");
    CHECK(s.at(-1.0).open == 0.0);
    CHECK(s.at(s.seconds() + 0.5).open == 0.0);
    CHECK(Speech().at(0.0).open == 0.0);
}

TEST("speech: it never jumps from one picture to the next") {
    const Speech s("They come for what I keep. All of them. You as well?");
    Speech::Face before = s.at(0.0);
    bool open = false, blinked = false;
    for (int i = 1; i < 60 * 12; ++i) {
        const Speech::Face now = s.at(i / 60.0);
        CHECK(std::abs(now.open - before.open) < 0.25 && std::abs(now.wide - before.wide) < 0.4);
        open |= now.open > 0.5;
        blinked |= now.blink > 0.9;
        before = now;
    }
    CHECK(open && blinked);
}

namespace {

sd::story::VoiceLine spoken() {
    // "Ah. Oh!", with half a second of silence between
    return sd::story::VoiceBook::parse(R"({"folder": "/V/", "lines": {"a": {"seconds": 1.5,
        "loud": "000999999999000000000000000999999999000000000", "words": [["Ah.", 0.1, 0.4], ["Oh!", 0.9, 1.2]]}}})").lines().at("a");
}

}  // namespace

TEST("speech: with a recorded voice the mouth is open when it is heard") {
    const Speech s(spoken());
    CHECK(s.seconds() == 1.5);
    CHECK(s.at(0.2).open > 0.4);
    CHECK(s.at(0.65).open == 0.0 && std::abs(s.at(0.65).wide) < 0.01);   // (silent: shut, whatever letter is next)
    CHECK(s.at(1.0).open > 0.4 && s.at(1.0).wide < -0.2);
    CHECK(s.at(2.0).open == 0.0 && s.at(2.0).nod == 0.0);
}

TEST("speech: the head goes with a recorded voice, gently") {
    const Speech s(spoken());
    double most = 0.0, before = s.at(-1.0).nod;
    CHECK(before == 0.0);
    for (int i = -60; i < 60 * 3; ++i) {
        const double nod = s.at(i / 60.0).nod;
        CHECK(std::abs(nod - before) < 0.12);
        most = std::max(most, nod);
        before = nod;
    }
    CHECK(most > 0.7);
    CHECK(Speech("Ah. Oh!").at(0.1).nod == 0.0);
}
