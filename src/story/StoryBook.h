#pragma once
#include <string>
#include <vector>

#include "fight/CpuController.h"
#include "fight/FightTerms.h"

namespace sd { class JsonValue; }

namespace sd::story {

// Something to do in a fight besides winning it: each earns a star
struct Goal {
    enum class Kind {
        Win,        // win the fight
        Flawless,   // lose no round
        Health,     // win the last round with this much of the health left (percent)
        Time,       // win within so many seconds of fighting, all rounds together
        Combo,      // a combo of so many hits
        Throws,     // land so many throws
        NoThrows,   // ... none at all
        Specials,   // land so many specials
        Launches,   // send the rival into the air so many times
        Perfects,   // so many perfect blocks
        Counters,   // so many blows into the rival's wind-up or recovery
        NoBlock,    // win without blocking a blow
    };
    Kind kind = Kind::Win;
    int amount = 0;
    std::string text() const;   // as the screens say it ("Land a 6 hit combo")
};
Goal::Kind parseGoal(const std::string& name);   // throws std::invalid_argument

// One thing said before or after a fight. Who: the hero, the rival, or nobody on the stage ("voice")
struct Line {
    enum class Who { Hero, Rival, Voice };
    Who who = Who::Voice;
    std::string text;
};

// One fight of the story
struct StoryFight {
    std::string id;            // "shura_3", what the saved progress goes by: never changed once it is out
    std::string title;
    std::string rival;         // a character id; empty: the hero's own shape
    bool shadow = false;       // the rival is a shadow: black, no face to be seen
    bool heroShadow = false;   // one plays the hero's shadow in this one: as black, and not the hero
    bool king = false;         // ... or the King, in his armour
    std::string stage;
    std::string music;         // what plays while they fight (data/sounds.json; empty: what every fight has)
    double skill = 0.5;        // how well the computer plays (CpuProfile::forSkill)
    int rounds = 2;            // to win
    int seconds = 90;          // a round (0: no clock)
    fight::FightTerms hero;    // what this fight changes for each side ...
    fight::FightTerms foe;
    std::string why;           // what this fight is for, for the player: a sentence before it begins
    std::string rule;          // ... in words, for the player (empty: nothing is changed)
    std::vector<Goal> goals;   // Win first, then two more (none in a fight that cannot be won)
    std::vector<Line> before, after;
    std::string film, afterFilm;   // the films before it and after it (data/cutscenes.json); empty: none
    std::string midFilm;           // ... and in the middle of it, as the hero awakens (FightTerms::awakens)
    std::string as;            // who one plays in this one, when not the chapter's hero
    bool lost = false;         // it cannot be won: the moment the hero falls the story goes on. Never fought twice
    std::string help;          // the King offers his help before it, in these words (empty: he does not) ...
    std::string helpVoice;     // ... and his voice saying them (data/voices.json)
    bool toll = false;         // every help taken on the way costs health here
    std::string path;          // only on this way to the end: an Ending's id (empty: on both)
    bool asks = false;         // ... and won, it asks for the way once more
};

struct Chapter {
    std::string id, title;
    std::string hero;          // who one plays; empty: anyone
    std::string about;         // a sentence on the hero
    int stars = 0;             // open from so many stars on ...
    int chapters = 0;          // ... and so many chapters finished
    std::vector<StoryFight> fights;
};

struct Ending {
    std::string id, choice;    // what the player picks before the last fights, StoryFight::path
    std::string about;         // what the one who offers it says
    std::string voice;         // ... and that voice (data/voices.json)
};

// The whole story, read from data/story.json
class StoryBook {
public:
    static StoryBook parse(const std::string& json);        // throws sd::JsonError, std::invalid_argument
    static StoryBook fromFile(const std::string& path);

    const std::vector<Chapter>& chapters() const { return chapters_; }
    const std::vector<Ending>& endings() const { return endings_; }
    const Chapter* chapter(const std::string& id) const;
    const StoryFight* fight(const std::string& id) const;
    const Chapter* chapterOf(const std::string& fightId) const;
    int starsInAll() const;

private:
    std::vector<Chapter> chapters_;
    std::vector<Ending> endings_;
};

// the terms written in a JSON object ({"health": 1.4, "leech": 0.2}); an unknown name throws
fight::FightTerms parseTerms(const JsonValue& json);

}  // namespace sd::story
