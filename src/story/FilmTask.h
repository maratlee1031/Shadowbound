#pragma once

#include <string>

namespace sd::story {

// What the player does in a shot of a film: a button is in the picture, and the shot goes on as far as the player has
// brought it. Nobody loses here: what goes wrong is done again, or the story goes on with it.
struct FilmTask {
    enum class Kind {
        None,
        Mash,     // pressed again and again: every press brings it on, and it slips back in between
        Hold,     // kept down
        LetGo,    // left alone: a press brings it back
        Moment,   // pressed once, at the right time; too late: the shot begins again
    };
    Kind kind = Kind::None;
    std::string button;      // an action by its name in the settings ("light", "down")
    std::string word;        // beside it ("CHARGE")
    double presses = 12.0;   // Mash: so many without a pause
    double seconds = 2.0;    // Hold, LetGo: so long. Mash with `most` below 1: it is over after so long
    double falls = 0.2;      // how much of it is lost in a second
    double most = 1.0;       // Mash: it never gets further than this, however fast (a fight that can't be won)
    double from = 0.4, until = 0.8;   // Moment: the part of the shot in which the press counts ...
    double slow = 0.25;      // ... and how fast the film runs meanwhile
};

// One shot's task while it is being done
class FilmTaskRun {
public:
    FilmTaskRun() = default;
    FilmTaskRun(const FilmTask& task, double shotSeconds);

    // pressed: just now; held: still down
    void update(double dt, bool pressed, bool held);

    double filled() const { return full_; }     // the bar (0..1)
    double share() const { return share_; }     // how much of the shot is to be seen (0..1): it follows the bar softly, a Mash only on
    bool asks() const;                          // the button is in the picture
    bool done() const { return done_; }
    int misses() const { return misses_; }

private:
    void follow(double dt);

    FilmTask task_;
    double shot_ = 1.0;
    double full_ = 0.0, share_ = 0.0, time_ = 0.0;
    bool hit_ = false, done_ = true;
    int misses_ = 0;
};

}  // namespace sd::story
