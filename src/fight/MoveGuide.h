#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "fight/FightTypes.h"
#include "fight/InputSource.h"

// The move lessons of training: how to do each of a character's moves on the controls, as a list of
// moments a picture of the pad can play (which buttons light up, where the stick goes), and how to tell
// the player has just done it.
namespace sd::fight {

class Fight;
class Fighter;
class KombatLibrary;
class CharacterData;
struct KomboString;

// One press as a move list writes it: the stick (numpad, relative to the facing: 6 towards the other
// fighter, 4 away, 2 down, 8 up, 5 let go) and the buttons pressed with it (Button bits)
struct PressPart {
    int dir = 5;
    std::uint8_t buttons = 0;
};

// One moment of doing a move: where the stick is and which buttons are held, for `frames` fight frames,
// and the part of the notation it is doing (-1: none, the controls let go between two)
struct PressMoment {
    int dir = 5;
    std::uint8_t held = 0;
    int frames = 1;
    int part = -1;
};

// What shows that the player has done a lesson: the one kind of question every lesson asks, answered in its own way
// by each kind of move (an attack has come out, a throw is reached for, a blow was caught on the guard ...)
class LessonGoal {
public:
    virtual ~LessonGoal() = default;
    virtual bool reachedBy(const Fighter& f) const = 0;
};

// One of a character's moves taught: its name, how a move list writes it, and the moments that do it at
// the pace the fight reads them
class MoveLesson {
public:
    enum class Kind { Movement, Defence, Basic, Throw, Jump, Dash, Kombo, Special, Boost, Execution };   // from the first thing to learn on
    // what the fight must be like for the move to come out
    struct Needs {
        bool close = false;       // a throw: the other fighter within reach
        bool meter = false;       // a boost: a bar of meter
        int execution = -1;       // an execution: the other fighter dazed, and which of them comes next (0: the first)
        std::string blow;         // a defence: the button of what the other fighter does to it, again and again ("T": its throw)
        // a defence that has its moment: just before the blow lands, as it is grabbed, while it lies on the floor
        enum class When { Any, BlowComes, Grabbed, Down } when = When::Any;
    };

    Kind kind = Kind::Basic;
    std::string title;                // "Great Cut", "Kombo 3"
    std::vector<PressPart> notation;  // "B, F, 2": {4}, {6}, {5, kButton2}
    std::vector<PressMoment> moments;
    Needs needs;

    int frames() const;                              // all its moments
    int pressFrames() const;                         // ... up to the end of its last press
    const PressMoment* momentAt(int frame) const;    // nullptr past the end
    // the controls at that frame in screen terms, for a fighter facing `facing` (+1: the other one is to
    // its right)
    FrameInput inputAt(int frame, int facing) const;
    // the fighter is doing this move now
    bool doneBy(const Fighter& f) const { return goal_ && goal_->reachedBy(f); }
    // the heading a move list puts it under
    static const char* heading(Kind kind);

private:
    friend class MoveGuide;
    std::shared_ptr<const LessonGoal> goal_;
};

// One step of the beginners' course: a lesson, how often it has to be done, and what it is for, in a line
struct CourseStep {
    MoveLesson lesson;
    int times = 1;
    std::string why;
};

// A character's moves as lessons, the easiest first: getting about, the guard, the plain buttons, the throws, the jump
// attacks, the dash attack, the kombo strings (the short ones first), the specials, the boost and the executions.
// A kombo's beat is found by playing it in a fight, each button pressed as the attack before it comes out, so its lesson
// keeps the rhythm the fight wants.
class MoveGuide {
public:
    MoveGuide(const KombatLibrary& lib, const std::string& character);
    const std::vector<MoveLesson>& lessons() const { return lessons_; }
    // the course for one who has never played a fighting game: getting about, a punch, a kick, the guards, a throw. No
    // strings, no specials
    std::vector<CourseStep> course() const;

    // how far apart the fighters stand while a kombo's beat is found (and in the guide's tests)
    static constexpr double kDistance = 110.0;

private:
    static MoveLesson walking(bool back);
    const MoveLesson* lesson(MoveLesson::Kind kind, const std::string& title) const;   // nullptr: this one hasn't got it
    void addMovement();
    void addDefence();
    void addBoost();
    void addExecutions();
    void addSpecials();
    void addKombos();
    void addPaired();
    void addDash();
    void addJumps();
    void addBasics();
    MoveLesson& add(MoveLesson::Kind kind, const std::string& title, std::shared_ptr<const LessonGoal> goal);
    // a lesson of one press: the stick and the buttons held for `frames`
    MoveLesson& addPress(MoveLesson::Kind kind, const std::string& title, std::shared_ptr<const LessonGoal> goal, PressPart press, int frames);
    // the frame each step of a string is pressed on, played in a fight (fewer than its steps: it broke)
    std::vector<int> komboBeats(const KomboString& s) const;
    // a name to show for an attack: its id in words ("great_cut": "Great Cut"), or, when the id is only a
    // code ("c7_1"), the button's name with its direction ("F1": "Forward + Front Punch")
    static std::string titleFor(const std::string& attack, const std::string& input);

    const KombatLibrary& lib_;
    const CharacterData& ch_;
    std::string id_;
    std::vector<MoveLesson> lessons_;
};

// Plays a lesson's presses round and round for the picture of the pad, always at one pace, slow enough to read (two
// paces in turn looked like two different moves to a beginner): held a moment after the last press, then a rest
class LessonPlayback {
public:
    static constexpr double kPace = 0.45;    // times the fight's own
    static constexpr int kHold = 10;         // frames (at that pace) after the last press
    static constexpr double kRest = 0.6;     // seconds between two passes

    void start(const MoveLesson* lesson);
    void advance(double seconds);
    const PressMoment* moment() const;       // nullptr in the rest (or with no lesson)

private:
    double passSeconds() const;

    const MoveLesson* lesson_ = nullptr;
    double time_ = 0.0;   // seconds into the current pass and its rest
};

// The other fighter while a defence is taught: walks up to the player, does the lesson's blow (or throw), rests, and again
class LessonPartner : public InputSource {
public:
    static constexpr int kRest = 70;          // frames it stands between two blows
    static constexpr double kReach = 105.0;   // cm from the player: near enough to throw it
    static constexpr double kGrabs = 90.0;    // ... and to grab

    void choose(const std::string& blow);     // a button as the data writes it ("1")
    FrameInput nextInput(const Fight& fight, int self) override;
    void reset() override { waited_ = 0; }

private:
    PressPart blow_;
    int waited_ = 0;      // frames since its last blow
    bool leaned_ = false; // the stick is already where the blow wants it
};

// Keeps a training fight ready for the lesson being tried: a bar of meter for a boost; for an execution the other
// fighter out of health and dazed, and that execution the one that comes next;
// for a guard a partner that attacks
class LessonDrill {
public:
    static constexpr int kAfter = 60;        // frames an execution's last picture stays before the fight starts afresh

    void choose(const MoveLesson* lesson);
    // who moves the other fighter for this lesson (nullptr: it needs nothing of it)
    InputSource* partner() { return lesson_ && !lesson_->needs.blow.empty() ? &partner_ : nullptr; }
    // the moment to press for a defence that has one (MoveLesson::Needs::when) is now
    bool isNow(const Fight& fight) const;
    // the fight is about an execution now: nobody gives the other fighter its health back
    bool finishing() const { return lesson_ && lesson_->needs.execution >= 0; }
    // before each frame of it. True: start it afresh (the other fighter is done for, or still dazed from another lesson)
    bool keepReady(Fight& fight);

private:
    const MoveLesson* lesson_ = nullptr;
    LessonPartner partner_;
    int over_ = 0;       // frames since it was done for
};

}  // namespace sd::fight
