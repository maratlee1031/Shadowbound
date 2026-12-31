#include "net/Session.h"

#include <algorithm>
#include <cmath>

namespace sd::net {

namespace {
constexpr std::uint8_t kProtocol = 3;
constexpr std::uint8_t kLeaving = 1, kReady = 2, kInRound = 4, kAnswers = 8;

std::uint16_t pack(const Press& p) {
    return static_cast<std::uint16_t>((p.in.x + 1) | (p.in.y + 1) << 2 | (p.pause ? 1 : 0) << 4 | p.in.held << 8);
}
Press unpack(std::uint16_t v) {
    Press p;
    p.in.x = std::clamp((v & 3) - 1, -1, 1);
    p.in.y = std::clamp((v >> 2 & 3) - 1, -1, 1);
    p.pause = (v >> 4 & 1) != 0;
    p.in.held = static_cast<std::uint8_t>(v >> 8);
    return p;
}
std::uint32_t micros(double s) { return static_cast<std::uint32_t>(static_cast<std::uint64_t>(std::max(0.0, s) * 1e6)); }
}  // namespace

Session::Session(const RoomKey& key, bool host, std::uint32_t data, std::uint64_t random, Send send)
    : key_(key), host_(host), data_(data), me_(random | 1), nonce_(random * 0x9E3779B97F4A7C15ULL), send_(std::move(send)) {}

void Session::send(double now) {
    sentAt_ = now;
    ByteWriter w;
    w.u8(kProtocol);
    w.u8(host_ ? 1 : 0);
    w.u32(data_);
    w.u64(me_);
    const bool inRound = steps_.round() >= 0;
    const bool answers = theirClockAt_ > 0.0;
    w.u8(static_cast<std::uint8_t>((state_ == State::Left ? kLeaving : 0) | (mine_.ready ? kReady : 0) | (inRound ? kInRound : 0) | (answers ? kAnswers : 0)));
    // its clock goes back to it, less the time it lay here: the ping
    w.u32(micros(now));
    w.u32(answers ? static_cast<std::uint32_t>(theirClock_) + micros(now - theirClockAt_) : 0);
    w.u16(static_cast<std::uint16_t>(std::min(ping_ * 1000.0, 5000.0)));
    w.text(tidyName(mine_.name));
    w.text(mine_.hero);
    w.text(mine_.stage);
    w.u8(static_cast<std::uint8_t>(mine_.rounds));
    w.u16(static_cast<std::uint16_t>(mine_.seconds));
    w.u16(static_cast<std::uint16_t>(mine_.match));
    w.u8(static_cast<std::uint8_t>(mine_.chosen));
    w.u8(static_cast<std::uint8_t>(mine_.gate));
    w.u8(static_cast<std::uint8_t>(mine_.skip));
    w.u8(static_cast<std::uint8_t>(mine_.resumed));
    if (inRound) {
        int first = 0;
        const auto ins = steps_.unseen(first);
        w.u16(static_cast<std::uint16_t>(mine_.match));
        w.u16(static_cast<std::uint16_t>(steps_.round()));
        w.u32(static_cast<std::uint32_t>(steps_.have()));
        w.u8(static_cast<std::uint8_t>(std::clamp(steps_.waiting() + 100, 0, 255)));
        w.u32(static_cast<std::uint32_t>(checkFrame_ + 1));
        w.u32(checkFrame_ >= 0 ? checks_[checkFrame_] : 0);
        w.u32(static_cast<std::uint32_t>(first));
        w.u8(static_cast<std::uint8_t>(ins.size()));
        for (const auto& in : ins) w.u16(pack(in));
    }
    send_(key_.seal(w.bytes(), ++nonce_));
}

bool Session::receive(const Bytes& sealed, double now) {
    if (state_ == State::Left || state_ == State::Unlike) return false;
    const auto plain = key_.open(sealed);
    if (!plain) return false;
    ByteReader r(*plain);
    if (r.u8() != kProtocol) {
        if (state_ == State::Meeting) state_ = State::Unlike;
        return true;
    }
    const bool host = r.u8() != 0;
    const std::uint32_t data = r.u32();
    const std::uint64_t who = r.u64();
    if (!r.ok() || who == me_ || host == host_) return false;   // (its own packet come back, or a third one at the door)
    if (other_ && who != other_) return false;
    if (data != data_) {
        state_ = State::Unlike;
        return true;
    }
    const std::uint8_t flags = r.u8();
    const std::uint32_t clock = r.u32(), back = r.u32();
    const double theirPing = r.u16() / 1000.0;
    LobbyState s;
    s.name = tidyName(r.text());   // (it comes from another computer)
    s.hero = r.text();
    s.stage = r.text();
    s.rounds = r.u8();
    s.seconds = r.u16();
    s.match = r.u16();
    s.chosen = r.u8();
    s.gate = r.u8();
    s.skip = r.u8();
    s.resumed = r.u8();
    s.ready = (flags & kReady) != 0;
    if (!r.ok()) return false;
    other_ = who;
    heardAt_ = now;
    if (flags & kLeaving) {
        state_ = State::Left;
        return true;
    }
    state_ = State::Together;
    // (packets can overtake each other: an old one doesn't undo a newer)
    if (theirClockAt_ == 0.0 || static_cast<std::int32_t>(clock - static_cast<std::uint32_t>(theirClock_)) > 0) {
        theirs_ = s;
        theirPing_ = theirPing;
        theirClock_ = clock;
        theirClockAt_ = now;
        if (flags & kAnswers) {
            const double p = static_cast<std::int32_t>(micros(now) - back) / 1e6;
            if (p >= 0.0 && p < 5.0) {
                // the quicker ones of the last packets: a computer that was busy (loading a stage) answered late, and that
                // says nothing of the line
                pings_.push_back({now, p});
                while (now - pings_.front().first > kPingsFor) pings_.pop_front();
                std::vector<double> sorted;
                for (const auto& [at, seconds] : pings_) sorted.push_back(seconds);
                std::sort(sorted.begin(), sorted.end());
                ping_ = sorted[sorted.size() * 2 / 5];
            }
        }
    }
    if (flags & kInRound) {
        const int match = r.u16(), round = r.u16(), has = static_cast<int>(r.u32()), lead = r.u8() - 100;
        const int checkFrame = static_cast<int>(r.u32()) - 1;
        const std::uint32_t check = r.u32();
        const int first = static_cast<int>(r.u32());
        std::vector<Press> ins(r.u8());
        for (auto& in : ins) in = unpack(r.u16());
        if (!r.ok() || match != mine_.match || round != steps_.round()) return true;
        steps_.received(round, first, ins, has);
        theirLead_ = lead;
        if (checkFrame >= 0) {
            theirChecks_[checkFrame] = check;
            compare();
        }
    }
    return true;
}

void Session::update(double now) {
    now_ = now;
    if (startedAt_ < 0.0) startedAt_ = heardAt_ = now;
    const bool loading = mine_.match > 0 && (mine_.gate == 0 || otherLoads());
    if (state_ == State::Together && silence(now) > (loading ? kLostLoading : kLostAfter)) state_ = State::Lost;
    watchPause(now);
    if (state_ == State::Left || state_ == State::Lost) return;
    if (now - sentAt_ >= (steps_.round() >= 0 ? kKeepEvery : kHelloEvery)) send(now);
}

void Session::leave(double now) {
    if (state_ == State::Left) return;
    state_ = State::Left;
    for (int i = 0; i < 5; ++i) send(now);   // (some may be lost)
}

void Session::startMatch() {
    // (one that starts second goes to the number the other is at already)
    mine_.match = std::max(mine_.match + 1, theirs_.match);
    mine_.ready = false;
    mine_.gate = mine_.skip = mine_.resumed = 0;
    steps_.begin(-1, 0);
    apart_ = false;
    pausedBy_ = -1;
    pauses_[0] = pauses_[1] = pauseNo_ = 0;
}

Session::Voted Session::voted() const {
    const LobbyState& host = host_ ? mine_ : theirs_;
    const LobbyState& guest = host_ ? theirs_ : mine_;
    // (both know both numbers, and nobody chose them: a coin both see fall the same way)
    std::uint8_t which[2] = {static_cast<std::uint8_t>(mine_.match), 0};
    const auto coin = [&](std::uint8_t what) {
        which[1] = what;
        return (sipHash(me_ ^ other_, 0x766f7465ULL, which, sizeof which) & 1) != 0;
    };
    Voted v;
    v.hostsStage = host.stage == guest.stage || coin(1);
    v.hostsRounds = (host.rounds == guest.rounds && host.seconds == guest.seconds) || coin(2);
    v.stage = (v.hostsStage ? host : guest).stage;
    v.rounds = (v.hostsRounds ? host : guest).rounds;
    v.seconds = (v.hostsRounds ? host : guest).seconds;
    return v;
}

int Session::fairDelay() const {
    // half the way there and back, and two frames for what is not even
    // (it is one line for both: whoever sees it slower was only busy. So both take the same)
    const double p = ping_ > 0.0 && theirPing_ > 0.0 ? std::min(ping_, theirPing_) : std::max(ping_, theirPing_);
    return std::clamp(static_cast<int>(std::ceil(p * 0.5 * 60.0)) + 2, kLeastDelay, kMostDelay);
}

void Session::beginRound(int round) {
    steps_.begin(round, fairDelay());
    checks_.clear();
    theirChecks_.clear();
    checkFrame_ = -1;
    theirLead_ = 0;
    pausedBy_ = -1;
    pauseFrame_ = -kPauseApart;
}

bool Session::press(const fight::FrameInput& in, double now, bool pause) {
    const bool taken = steps_.press({in, pause && mayPause()});
    if (taken) send(now);
    return taken;
}

std::pair<fight::FrameInput, fight::FrameInput> Session::next() {
    auto both = steps_.next();
    if (!host_) std::swap(both.first, both.second);
    // (both asked on the same frame: it is the host's)
    const int who = both.first.pause && pauses_[0] < kPauses ? 0 : both.second.pause && pauses_[1] < kPauses ? 1 : -1;
    if (who >= 0 && steps_.frame() - pauseFrame_ >= kPauseApart) {
        pausedBy_ = who;
        ++pauses_[who];
        ++pauseNo_;
        pauseFrame_ = steps_.frame();
        pausedAt_ = now_;
        resumedAt_ = -1.0;
    }
    return {both.first.in, both.second.in};
}

void Session::resume() {
    if (pausedBy_ == self()) mine_.resumed = pauseNo_;
}

double Session::pauseLeft(double now) const { return pausedBy_ < 0 ? 0.0 : std::max(0.0, kPauseFor - (now - pausedAt_)); }

double Session::goesOnIn(double now) const { return pausedBy_ < 0 || resumedAt_ < 0.0 ? -1.0 : std::max(0.0, kCountDown - (now - resumedAt_)); }

void Session::watchPause(double now) {
    if (pausedBy_ < 0) return;
    if (pauseLeft(now) <= 0.0) resume();
    // (whoever paused has gone quiet with its time long over: the fight waits for its buttons then, and says so)
    const bool over = now - pausedAt_ > kPauseFor + 2.0;
    const LobbyState& his = pausedBy_ == self() ? mine_ : theirs_;
    if (resumedAt_ < 0.0 && ((sameMatch() && his.resumed >= pauseNo_) || over)) resumedAt_ = now;
    if (resumedAt_ >= 0.0 && now - resumedAt_ >= kCountDown) pausedBy_ = -1;
}

void Session::stands(int frame, std::uint32_t check) {
    if (frame % kCheckEvery) return;
    checks_[frame] = check;
    checkFrame_ = frame;
    compare();
}

void Session::compare() {
    for (auto it = theirChecks_.begin(); it != theirChecks_.end();) {
        const auto own = checks_.find(it->first);
        if (own == checks_.end()) {
            ++it;
            continue;
        }
        if (own->second != it->second) apart_ = true;
        it = theirChecks_.erase(it);
    }
}

double Session::pace() const {
    if (!steps_.heard()) return 1.0;
    // it has fewer of our frames in hand than we have of its: we are behind it, or it is ahead of us
    return 1.0 + std::clamp((steps_.waiting() - theirLead_) * 0.005, -0.03, 0.03);
}

}  // namespace sd::net
