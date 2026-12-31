#include "story/Trophies.h"

#include <algorithm>
#include <initializer_list>

#include "story/Duels.h"

namespace sd::story {

namespace {

using P = const PlayerRecord&;

constexpr int kFighters = 6;
constexpr int kExecutions = 12;

int seen(P p, std::initializer_list<const char*> clips) {   // how often any of these executions was done
    int n = 0;
    for (const char* clip : clips) {
        const auto it = p.finales.find(clip);
        n += it == p.finales.end() ? 0 : it->second;
    }
    return n;
}

int most(P p) {
    int n = 0;
    for (const auto& [name, score] : p.fighters) n = std::max(n, score.fights);
    return n;
}

int wonWith(P p) {
    return static_cast<int>(std::count_if(p.fighters.begin(), p.fighters.end(), [](const auto& f) { return f.second.wins > 0; }));
}

int beatThemAll(P p) {
    return static_cast<int>(std::count_if(p.runs.begin(), p.runs.end(), [](const auto& r) { return r.second >= DuelsRun::kRivals; }));
}

int others(P p);   // how many of the rest are won

const std::vector<Trophy> kAll = {
    // ---- matches
    {"first", "You Found The Start Button", "Finish a match.", TrophyRank::Bronze, 1, [](P p) { return p.all.fights; }},
    {"win", "Beginner's Luck", "Win a match.", TrophyRank::Bronze, 1, [](P p) { return p.all.wins; }},
    {"win10", "Rent Is Due", "Win 10 matches.", TrophyRank::Bronze, 10, [](P p) { return p.all.wins; }},
    {"win50", "Landlord Of The Dojo", "Win 50 matches.", TrophyRank::Silver, 50, [](P p) { return p.all.wins; }},
    {"win200", "Nobody Invites You Anymore", "Win 200 matches.", TrophyRank::Gold, 200, [](P p) { return p.all.wins; }},
    {"streak3", "Hat Trick, No Hat", "Win 3 matches in a row.", TrophyRank::Bronze, 3, [](P p) { return p.bestStreak; }},
    {"streak10", "Let Someone Else Play", "Win 10 matches in a row.", TrophyRank::Gold, 10, [](P p) { return p.bestStreak; }},
    {"lose5", "It Builds Character", "Lose 5 matches in a row. It happens.", TrophyRank::Bronze, 5, [](P p) { return p.worstStreak; }},
    {"plot", "Plot Armour", "Win right after losing 3 in a row.", TrophyRank::Silver, 1, [](P p) { return p.turnarounds; }},
    {"behind", "All Part Of The Plan", "Win a match after losing a round.", TrophyRank::Bronze, 1, [](P p) { return p.comebacks; }},
    // ---- in the fight
    {"combo8", "Is This Legal?", "Land an 8-hit combo.", TrophyRank::Bronze, 8, [](P p) { return p.longest; }},
    {"combo15", "Put Them Down, Please", "Land a 15-hit combo.", TrophyRank::Silver, 15, [](P p) { return p.longest; }},
    {"combo25", "My Thumbs Have A Union", "Land a 25-hit combo.", TrophyRank::Gold, 25, [](P p) { return p.longest; }},
    {"flawless", "New Shirt, No Stains", "Win a round without being hit.", TrophyRank::Gold, 1, [](P p) { return p.flawless; }},
    {"hair", "One Hair Left", "Win a round with 5% health or less.", TrophyRank::Silver, 1, [](P p) { return p.narrow; }},
    {"quick", "Speed Dating", "Win a round in under 20 seconds.", TrophyRank::Silver, 1, [](P p) { return p.quickest > 0 && p.quickest < 20 * 60 ? 1 : 0; }},
    {"perfect", "Nope.", "Make a perfect block.", TrophyRank::Bronze, 1, [](P p) { return p.perfects; }},
    {"perfect5", "Talk To The Hand", "Make 5 perfect blocks in one match.", TrophyRank::Silver, 5, [](P p) { return p.mostPerfects; }},
    {"perfect100", "The Wall Has Feelings", "Make 100 perfect blocks.", TrophyRank::Gold, 100, [](P p) { return p.perfects; }},
    {"kounter", "Interrupting Is Rude", "Hit 50 fighters in their wind-up.", TrophyRank::Silver, 50, [](P p) { return p.counters; }},
    {"punish", "You Blinked", "Punish 50 missed attacks.", TrophyRank::Silver, 50, [](P p) { return p.punishes; }},
    {"launch", "Gravity Checks Out", "Knock them into the air 100 times.", TrophyRank::Silver, 100, [](P p) { return p.launches; }},
    {"throw", "Frequent Flyer", "Throw 50 fighters.", TrophyRank::Silver, 50, [](P p) { return p.throws; }},
    {"escape", "Personal Space", "Break out of 10 throws.", TrophyRank::Silver, 10, [](P p) { return p.escapes; }},
    // ---- executions
    {"kill", "Finish What You Started", "Execute somebody.", TrophyRank::Bronze, 1, [](P p) { return p.executions; }},
    {"kill25", "The Floor Was White", "Execute 25 fighters.", TrophyRank::Silver, 25, [](P p) { return p.executions; }},
    {"kill100", "Employee Of The Month", "Execute 100 fighters.", TrophyRank::Gold, 100, [](P p) { return p.executions; }},
    {"head", "A Little Off The Top", "Take a head off with SHURA or AEGIS.", TrophyRank::Silver, 1,
        [](P p) { return seen(p, {"C_Frank_Damage_Critical_Katana", "C_Frank_Damage_Critical_Warrior"}); }},
    {"burst", "Splitting Headache", "Burst a head with GAUNTLET or VAJRA.", TrophyRank::Silver, 1, [](P p) { return seen(p, {"PA_F10", "PA_F09"}); }},
    {"half", "Now At Half Price", "Cut somebody in two with SHURA.", TrophyRank::Silver, 1, [](P p) { return seen(p, {"PA_Sword2_Skill03"}); }},
    {"allkills", "The Director's Cut", "Do all 12 executions.", TrophyRank::Gold, kExecutions, [](P p) { return static_cast<int>(p.finales.size()); }},
    // ---- who, where and when
    {"everyone", "Commitment Issues", "Win with all 6 fighters.", TrophyRank::Silver, kFighters, wonWith},
    {"loyal", "Married To The Job", "Play 50 matches with one fighter.", TrophyRank::Silver, 50, most},
    {"mirror", "Identity Crisis", "Beat your own fighter.", TrophyRank::Bronze, 1, [](P p) { return p.mirrors; }},
    {"night", "Go To Bed", "Finish a match between 2 and 5 at night.", TrophyRank::Bronze, 1, [](P p) { return p.nights; }},
    {"guest", "Still Friends?", "Beat a guest on your own couch.", TrophyRank::Bronze, 1, [](P p) { return p.in("versus").wins; }},
    {"online", "Somewhere, Someone Is Upset", "Win a match online.", TrophyRank::Silver, 1, [](P p) { return p.in("online").wins; }},
    {"run5", "Halfway To Nowhere", "Beat 3 rivals in one run of Duels.", TrophyRank::Silver, 3, [](P p) { return p.bestRun(); }},
    {"run", "Crown Not Included", "Beat all 5 rivals in one run of Duels.", TrophyRank::Gold, 1, beatThemAll},
    {"run3", "Same Throne, New Face", "Beat all 5 rivals with 3 of the fighters.", TrophyRank::Gold, 3, beatThemAll},
    // ---- and all of them
    {"all", "Now Touch Some Grass", "Win every other trophy.", TrophyRank::Crown, 40, others},
};

int others(P p) {
    int n = 0;
    for (const Trophy& t : kAll) n += t.done != &others && t.won(p) ? 1 : 0;
    return n;
}

}  // namespace

int Trophy::progress(const PlayerRecord& p) const { return std::clamp(done(p), 0, goal); }

const std::vector<Trophy>& trophies() { return kAll; }

int trophiesWon(const PlayerRecord& p) {
    return static_cast<int>(std::count_if(kAll.begin(), kAll.end(), [&](const Trophy& t) { return t.won(p); }));
}

std::vector<const Trophy*> newTrophies(const PlayerRecord& before, const PlayerRecord& after) {
    std::vector<const Trophy*> out;
    for (const Trophy& t : kAll)
        if (t.won(after) && !t.won(before)) out.push_back(&t);
    return out;
}

int trophyPoints(const PlayerRecord& p) {
    constexpr int kWorth[] = {10, 25, 60, 200};
    int n = 0;
    for (const Trophy& t : kAll) n += t.won(p) ? kWorth[static_cast<int>(t.rank)] : 0;
    return n;
}

}  // namespace sd::story
