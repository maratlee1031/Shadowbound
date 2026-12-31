#pragma once
#include <algorithm>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <string>

#include "net/Lockstep.h"
#include "net/Wire.h"

namespace sd::net {

// What a player says of itself in the room, over and over (so nothing has to arrive for certain)
struct LobbyState {
    std::string name;             // what the player calls itself (tidyName; empty: nothing)
    std::string hero;             // character id
    std::string stage;            // its vote (Session::voted says which one it is)
    int rounds = 2;               // its vote: rounds to win ...
    int seconds = 90;             // ... and a round's length
    int chosen = 0;               // how many of its choices stand: the fighter, the stage, the rounds
    bool ready = false;           // wants the match to start
    int match = 0;                // matches begun: goes up by one as this one starts it
    // in the match: places both wait for each other at (the stage loaded, a round's FIGHT ...), counted from 1
    int gate = 0;                 // it has come so far
    int skip = 0;                 // it has seen enough of what is shown after this one
    int resumed = 0;              // the last pause it has ended
};

// The talk between the two computers in a room once they have found each other. It knows nothing of sockets: packets go out
// through `send` and come in through `receive`, sealed with the room's key.
// Time is told to it (seconds, from any start).
class Session {
public:
    using Send = std::function<void(const Bytes&)>;

    // `data`: a hash of the game's data and version; two that differ cannot play together
    Session(const RoomKey& key, bool host, std::uint32_t data, std::uint64_t random, Send send);

    bool receive(const Bytes& sealed, double now);   // false: not a packet of the other one's
    void update(double now);   // call often: sends what is due

    enum class State {
        Meeting,     // nothing heard yet
        Together,    // in the room, or in a match
        Left,        // the other one said goodbye
        Lost,        // nothing heard for too long
        Unlike       // another version of the game
    };
    State state() const { return state_; }
    bool host() const { return host_; }
    int self() const { return host_ ? 0 : 1; }   // which fighter this player is (the host is on the left)
    void leave(double now);

    LobbyState& mine() { return mine_; }
    const LobbyState& mine() const { return mine_; }
    const LobbyState& theirs() const { return theirs_; }
    // both are ready, or the other one has seen that already and started: this player starts too. (Whoever is ready stays
    // ready, with what it chose, until the match starts: so both start the same match)
    bool mayStart() const { return state_ == State::Together && (theirs_.match > mine_.match || (mine_.ready && theirs_.ready && theirs_.match == mine_.match)); }
    void startMatch();
    int match() const { return mine_.match; }
    // What the two votes make: the same on both computers. Two that differ are drawn for
    struct Voted {
        std::string stage;
        int rounds = 2, seconds = 90;
        bool hostsStage = true, hostsRounds = true;   // whose vote it was
    };
    Voted voted() const;
    // the step of the choosing they are in: the last one both have come to (0: the fighters)
    int choosing() const { return std::min(mine_.chosen, theirs_.chosen); }

    // ---- both at the same moment
    // this one is ready to go on from there; both are
    void reach(int gate) { mine_.gate = std::max(mine_.gate, gate); }
    bool passed(int gate) const { return mine_.gate >= gate && sameMatch() && theirs_.gate >= gate; }
    // it need not see the rest of what came after this gate; neither of them does
    void skip(int gate) { mine_.skip = std::max(mine_.skip, gate); }
    bool skipped(int gate) const { return mine_.skip >= gate && sameMatch() && theirs_.skip >= gate; }
    bool wantsSkip(int gate) const { return sameMatch() && theirs_.skip >= gate; }
    // the other one is still loading the match's stage
    bool otherLoads() const { return mine_.match > 0 && (theirs_.match < mine_.match || (sameMatch() && theirs_.gate == 0)); }

    double ping() const { return ping_; }    // seconds there and back (0 while not known)
    int fairDelay() const;                   // frames of delay for this ping
    double silence(double now) const { return now - heardAt_; }

    // The round being fought
    void beginRound(int round);
    const Lockstep& steps() const { return steps_; }
    bool press(const fight::FrameInput& in, double now, bool pause = false);
    bool roundReady() const { return steps_.ready() && steps_.heard(); }
    std::pair<fight::FrameInput, fight::FrameInput> next();   // left's, right's

    // ---- a pause: both stop on the same frame, for whichever of them asked. It lasts till that one ends it, or its time
    // is up; then both count down and go on
    int pausedBy() const { return pausedBy_; }                   // 0 the host, 1 the other one, -1: no pause
    int pausesLeft(int who) const { return kPauses - pauses_[who]; }
    bool mayPause() const { return pausedBy_ < 0 && pausesLeft(self()) > 0; }
    void resume();                                               // whoever paused goes on
    double pauseLeft(double now) const;                          // s of it
    double goesOnIn(double now) const;                           // s of the count down (below 0: not counting yet)

    // how the fight stands after a frame was stepped: told to the other one, which has the same or something is wrong
    void stands(int frame, std::uint32_t check);
    bool apart() const { return apart_; }
    // how much faster or slower this one's clock should run, so that neither has to wait for the other all the time (about 1)
    double pace() const;

    static constexpr double kHelloEvery = 0.1;    // s between packets in the room ...
    static constexpr double kKeepEvery = 0.016;   // ... and in a round
    static constexpr double kLostAfter = 20.0;    // s
    static constexpr double kLostLoading = 90.0;  // ... while one of them loads the stage: nothing is sent meanwhile
    static constexpr int kPauses = 2;             // each one's, in a match
    static constexpr double kPauseFor = 60.0;     // s, each
    static constexpr double kCountDown = 3.0;     // s before the fight goes on
    static constexpr int kPauseApart = 60;        // frames after a pause before the next one
    static constexpr int kLeastDelay = 2, kMostDelay = 12;
    static constexpr int kCheckEvery = 30;        // frames
    static constexpr double kPingsFor = 2.0;      // seconds: the ping is judged by the packets of the last ones

private:
    void send(double now);
    void compare();
    void watchPause(double now);
    bool sameMatch() const { return theirs_.match == mine_.match; }

    RoomKey key_;
    bool host_;
    std::uint32_t data_;
    std::uint64_t me_, other_ = 0;   // each run of the game has its own number
    std::uint64_t nonce_;
    Send send_;
    State state_ = State::Meeting;
    LobbyState mine_, theirs_;
    double heardAt_ = 0.0, sentAt_ = -1.0, startedAt_ = -1.0;
    double ping_ = 0.0, theirPing_ = 0.0;
    std::deque<std::pair<double, double>> pings_;   // when, and how long
    double theirClock_ = 0.0, theirClockAt_ = 0.0;   // to answer with, for its ping
    Lockstep steps_;
    int theirLead_ = 0;              // the other one's waiting()
    std::map<int, std::uint32_t> checks_, theirChecks_;
    int checkFrame_ = -1;
    bool apart_ = false;
    int pausedBy_ = -1;
    int pauses_[2] = {0, 0};
    int pauseNo_ = 0;                // this match's pauses so far
    int pauseFrame_ = -kPauseApart;  // the frame of this round the last one came on
    double pausedAt_ = 0.0, resumedAt_ = -1.0;
    double now_ = 0.0;               // (as last told)
};

}  // namespace sd::net
