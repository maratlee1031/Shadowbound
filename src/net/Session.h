#pragma once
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
    std::string stage;            // the host's choice counts
    int rounds = 2;               // ... and here: rounds to win
    int seconds = 90;             // ... a round's length
    bool ready = false;           // wants the match to start
    int match = 0;                // matches begun: goes up by one as this one starts it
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
    // of the match: chosen by the host, the same on both computers
    const LobbyState& rules() const { return host_ ? mine_ : theirs_; }

    double ping() const { return ping_; }    // seconds there and back (0 while not known)
    int fairDelay() const;                   // frames of delay for this ping
    double silence(double now) const { return now - heardAt_; }

    // The round being fought
    void beginRound(int round);
    const Lockstep& steps() const { return steps_; }
    bool press(const fight::FrameInput& in, double now);
    bool roundReady() const { return steps_.ready() && steps_.heard(); }
    std::pair<fight::FrameInput, fight::FrameInput> next();   // left's, right's
    // how the fight stands after a frame was stepped: told to the other one, which has the same or something is wrong
    void stands(int frame, std::uint32_t check);
    bool apart() const { return apart_; }
    // how much faster or slower this one's clock should run, so that neither has to wait for the other all the time (about 1)
    double pace() const;

    static constexpr double kHelloEvery = 0.1;    // s between packets in the room ...
    static constexpr double kKeepEvery = 0.016;   // ... and in a round
    static constexpr double kLostAfter = 20.0;    // s (a slow computer may take long to load the stage)
    static constexpr int kLeastDelay = 2, kMostDelay = 12;
    static constexpr int kCheckEvery = 30;        // frames
    static constexpr double kPingsFor = 2.0;      // seconds: the ping is judged by the packets of the last ones

private:
    void send(double now);
    void compare();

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
};

}  // namespace sd::net
