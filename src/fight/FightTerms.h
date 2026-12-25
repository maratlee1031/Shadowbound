#pragma once

namespace sd::fight {

// What is different for one fighter in this fight (the story's rules, how strong a rival of the gauntlet is). As it is made,
// nothing is: the fight goes by the character's own numbers.
struct FightTerms {
    double health = 1.0;       // its whole health, times the character's
    double startHealth = 1.0;  // ... and the share of it that it starts with
    double deals = 1.0;        // the damage its blows do
    double takes = 1.0;        // the damage it takes
    double throws = 1.0;       // the damage its throws do (times `deals`)
    double counters = 1.0;     // ... and its blows into the other's wind-up or recovery
    double lastStand = 1.0;    // ... and all its blows while it has less than kLow of its health
    double meter = 1.0;        // how fast its meter fills
    int startMeter = 0;        // the meter it starts with (Fighter::kBar a bar)
    double regen = 0.0;        // health a second it wins back while nothing has struck it for a while
    double drain = 0.0;        // health a second it loses while the fight goes on (never its last)
    double leech = 0.0;        // the share of the damage it does that it wins back
    double chip = 0.0;         // the share of a blow's damage that goes through the other's guard (never its last)
    int perfectHeal = 0;       // health a perfect block gives it
    double grows = 0.0;        // the damage it does goes up by this share every second of the round
    bool rises = false;        // out of health it only falls: it gets up again with all of it, however often
    bool mercy = false;        // not to be executed: struck down when dazed it gets up again as if by `rises`. Left alone
                               // till it falls by itself, it has lost
    double doom = 0.0;         // > 0: the other one is not worn down to its end. At this share of its health, or after
                               // kDoomAfter, this one executes it out of nowhere
    double awakens = 0.0;      // > 0: no blow ends it. At this share of its health, or after kAwakenAfter, it is ready
                               // (Fighter::wakes) for Fight::awaken: its next blow is its execution
    bool boosts = true;        // false: it has no meter, and so no boost (a shadow, whoever has not learned it yet)
    bool spared = false;       // nobody executes it: out of health it goes down, and that is the end

    static constexpr double kLow = 0.3;
    static constexpr int kDoomAfter = 60 * 45, kAwakenAfter = 60 * 60;   // frames both have fought
    static constexpr int kCalm = 120;   // frames without a blow before it wins health back
};

}  // namespace sd::fight
