// Online play's core (src/net): sealed packets, room codes, and two fights on two "computers" joined by a bad line that
// must stay the very same fight.
#include <map>
#include <random>
#include <string>

#include "TestFramework.h"
#include "fight/CpuController.h"
#include "fight/Fight.h"
#include "fight/KombatData.h"
#include "net/Session.h"

using namespace sd::fight;
using namespace sd::net;

namespace {

const KombatLibrary& kombat() {
    static KombatLibrary lib = KombatLibrary::fromFiles(std::string(SD_DATA_DIR) + "/kombat.json",
                                                        std::string(SD_DATA_DIR) + "/kombat_clips.json");
    return lib;
}

const RoomKey& key() {
    static RoomKey k("ABC234");
    return k;
}

// a line that is slow, uneven, loses packets, brings some twice and some out of order
struct Line {
    double delay = 0.0, uneven = 0.0, loss = 0.0;
    std::mt19937 rng{7};
    std::multimap<double, Bytes> way;
    double chance() { return std::uniform_real_distribution<double>(0.0, 1.0)(rng); }
    void put(const Bytes& b, double now) {
        if (chance() < loss) return;
        way.emplace(now + delay + uneven * chance(), b);
        if (chance() < 0.02) way.emplace(now + delay + uneven * chance(), b);
    }
    void deliver(Session& to, double now) {
        while (!way.empty() && way.begin()->first <= now) {
            to.receive(way.begin()->second, now);
            way.erase(way.begin());
        }
    }
};

struct Two {
    double now = 100.0;
    Line toB, toA;
    Session a, b;
    Two(double delay, double uneven, double loss, std::uint32_t dataB = 5)
        : a(key(), true, 5, 11, [this](const Bytes& p) { toB.put(p, now); }),
          b(key(), false, dataB, 22, [this](const Bytes& p) { toA.put(p, now); }) {
        toA.delay = toB.delay = delay;
        toA.uneven = toB.uneven = uneven;
        toA.loss = toB.loss = loss;
        toA.rng.seed(3);
    }
    void run(double seconds) {
        for (const double end = now + seconds; now < end; now += 0.004) tick();
    }
    void tick() {
        toA.deliver(a, now);
        toB.deliver(b, now);
        a.update(now);
        b.update(now);
    }
};

std::uint32_t standing(const Fight& f) { return f.checksum(); }

// one of the two computers: its own copy of the fight, a player that is the CPU, a clock of its own speed
struct Computer {
    bool asksPause = false;
    Session& net;
    Fight fight;
    CpuController player;
    double clock = 0.0, rate;
    int waited = 0;
    Computer(Session& s, const std::string& l, const std::string& r, std::uint32_t seed, double speed)
        : net(s), fight(kombat(), l, r), player(CpuProfile::normal(), seed), rate(speed) {}
    void tick(double dt, double now) {
        clock += dt * rate * net.pace();
        if (clock < 1.0 / 60.0) return;
        if (net.pausedBy() >= 0) {
            clock = 1.0 / 60.0;
            return;
        }
        if (fight.winner() < 0 && net.steps().wants()) {
            net.press(player.nextInput(fight, net.self()), now, asksPause);
            asksPause = false;
        }
        if (!net.roundReady()) {
            ++waited;
            clock = 1.0 / 60.0;
            return;
        }
        clock -= 1.0 / 60.0;
        const auto [left, right] = net.next();
        fight.step(left, right);
        net.stands(net.steps().frame(), standing(fight));
    }
};

}  // namespace

TEST("net: a sealed packet opens with the room's key only, and not when it was damaged") {
    const Bytes plain = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
    const Bytes sealed = key().seal(plain, 99);
    CHECK(sealed.size() == plain.size() + RoomKey::kExtra);
    CHECK(key().open(sealed).value() == plain);
    CHECK(!RoomKey("ABC235").open(sealed));
    Bytes bad = sealed;
    bad[9] ^= 1;
    CHECK(!key().open(bad));
    CHECK(!key().open({1, 2, 3}));
    CHECK(fromHex(toHex(sealed)).value() == sealed);
    CHECK(key().meetingPlace().find("ABC234") == std::string::npos);
}

TEST("net: room codes are read as people type them") {
    for (std::uint64_t i = 0; i < 50; ++i) CHECK(RoomCode::tidy(RoomCode::make(i)) == RoomCode::make(i));
    CHECK(RoomCode::make(1) != RoomCode::make(2));
    CHECK(RoomCode::tidy("ab c-234") == "ABC234");
    CHECK(RoomCode::tidy("ABC23").empty());
    CHECK(RoomCode::tidy("ABC230").empty());
}

TEST("net: a player's name is one short line of plain letters") {
    CHECK(tidyName("  Lee   Yun ") == "Lee Yun");
    CHECK(tidyName("<b>A_b-3.\n") == "bA_b-3.");
    CHECK(tidyName("abcdefghijklmnop") == "abcdefghijkl");
    CHECK(tidyName(" \t ").empty());
}

TEST("net: two in a room see each other's choice, start the same match, and see each other leave") {
    Two t(0.04, 0.02, 0.2);
    t.a.mine().hero = "oni";
    t.a.mine().stage = "temple";
    t.b.mine().hero = "monk";
    t.a.mine().name = "Lee";
    t.b.mine().name = "\x01 Way too long a name";   // (another computer may send anything)
    t.run(2.0);
    CHECK(t.b.theirs().name == "Lee");
    CHECK(t.a.theirs().name == "Way too long");
    CHECK(t.a.state() == Session::State::Together && t.b.state() == Session::State::Together);
    CHECK(t.a.theirs().hero == "monk" && t.b.theirs().hero == "oni" && t.b.theirs().stage == "temple");
    CHECK(t.a.ping() > 0.07 && t.a.ping() < 0.14);
    CHECK(!t.a.mayStart());
    t.a.mine().ready = true;
    t.run(1.0);
    CHECK(!t.a.mayStart() && !t.b.mayStart());
    t.b.mine().ready = true;
    // each starts as soon as it may, whichever is first
    bool started[2] = {false, false};
    for (int i = 0; i < 500; ++i) {
        t.run(0.004);
        if (!started[0] && t.a.mayStart()) { t.a.startMatch(); started[0] = true; }
        if (!started[1] && t.b.mayStart()) { t.b.startMatch(); started[1] = true; }
    }
    CHECK(started[0] && started[1] && t.a.match() == 1 && t.b.match() == 1);
    CHECK(!t.a.mayStart() && !t.b.mayStart());
    t.b.leave(t.now);
    t.run(1.0);
    CHECK(t.a.state() == Session::State::Left);
}

TEST("net: another version of the game, a stranger, and silence are noticed") {
    Two other(0.02, 0.0, 0.0, 6);
    other.run(0.5);
    CHECK(other.a.state() == Session::State::Unlike && other.b.state() == Session::State::Unlike);
    Two t(0.02, 0.0, 0.0);
    t.run(0.5);
    t.a.receive(RoomKey("ZZZ999").seal({1, 2, 3}, 1), t.now);
    CHECK(t.a.state() == Session::State::Together);
    t.toA.loss = 1.0;
    t.run(Session::kLostAfter + 1.0);
    CHECK(t.a.state() == Session::State::Lost);
}

TEST("net: over a bad line two computers fight the very same fight, whatever their clocks") {
    const std::string who[][2] = {{"oni", "monk"}, {"twinblast", "knight"}, {"cyborg", "murdock"}};
    int seed = 0;
    for (const auto& w : who) {
        Two t(0.05, 0.03, 0.1);
        t.run(1.0);
        Computer a(t.a, w[0], w[1], 100 + seed, 1.0), b(t.b, w[0], w[1], 200 + seed, 1.004);
        ++seed;
        t.a.beginRound(1);
        // (one is ready to fight a while after the other)
        for (int i = 0; i < 40000 && (a.fight.winner() < 0 || b.fight.winner() < 0); ++i) {
            if (i == 100) t.b.beginRound(1);
            t.tick();
            a.tick(0.004, t.now);
            if (i >= 100) b.tick(0.004, t.now);
            t.now += 0.004;
        }
        CHECK(a.fight.winner() >= 0 && a.fight.winner() == b.fight.winner());
        CHECK(a.fight.fighter(0).health() == b.fight.fighter(0).health());
        CHECK(a.fight.fighter(1).health() == b.fight.fighter(1).health());
        CHECK(a.fight.fighter(0).x() == b.fight.fighter(0).x());
        CHECK(!t.a.apart() && !t.b.apart());
        // (it ran: few pictures had to wait for the line)
        CHECK(a.waited < a.fight.frame() / 3);
    }
}

TEST("net: two fights that are not the same any more are noticed") {
    Two t(0.02, 0.0, 0.0);
    t.run(0.5);
    Computer a(t.a, "oni", "monk", 1, 1.0), b(t.b, "oni", "monk", 2, 1.0);
    t.a.beginRound(1);
    t.b.beginRound(1);
    b.fight.fighter(0).takeDamage(1);
    for (int i = 0; i < 1000; ++i) {
        t.tick();
        a.tick(0.004, t.now);
        b.tick(0.004, t.now);
        t.now += 0.004;
    }
    CHECK(t.a.apart() && t.b.apart());
}

TEST("net: how long the two stood waiting for FIGHT changes nothing in the round") {
    for (const char* who : {"oni", "monk", "knight", "murdock", "cyborg", "twinblast"}) {
        Fight a(kombat(), who, "oni"), b(kombat(), who, "oni");
        for (int i = 0; i < 20; ++i) a.step({}, {});
        for (int i = 0; i < 77; ++i) b.step({}, {});
        CpuController l(CpuProfile::hard(), 5), r(CpuProfile::hard(), 6);
        bool same = true;
        for (int i = 0; i < 3000; ++i) {
            const FrameInput x = l.nextInput(a, 0), y = r.nextInput(a, 1);
            a.step(x, y);
            b.step(x, y);
            same = same && standing(a) == standing(b);
        }
        CHECK(same);
    }
}

TEST("net: nobody goes on before the other one has come there too, however long it loads") {
    Two t(0.03, 0.02, 0.1);
    t.run(0.5);
    t.a.startMatch();
    t.a.reach(1);
    // (the other one's computer is busy with its stage: it says nothing at all meanwhile)
    for (int i = 0; i < 15000; ++i) {
        t.toB.way.clear();
        t.a.update(t.now);
        t.now += 0.004;
    }
    CHECK(t.a.state() == Session::State::Together && t.a.otherLoads() && !t.a.passed(1));
    t.b.startMatch();
    t.run(0.5);
    CHECK(!t.a.passed(1) && !t.b.passed(1) && t.a.otherLoads());
    t.b.reach(1);
    t.run(0.5);
    CHECK(t.a.passed(1) && t.b.passed(1) && !t.a.otherLoads());
    t.a.skip(1);
    t.run(0.5);
    CHECK(!t.a.skipped(1) && !t.b.skipped(1) && t.b.wantsSkip(1));
    t.b.skip(1);
    t.run(0.5);
    CHECK(t.a.skipped(1) && t.b.skipped(1));
    // the next match starts from nothing again
    t.a.startMatch();
    CHECK(!t.a.passed(1) && !t.a.skipped(1));
}

TEST("net: two votes that differ are drawn for, the same on both computers; two alike stand") {
    int hosts = 0;
    for (int n = 0; n < 40; ++n) {
        Two t(0.01, 0.0, 0.0);
        t.a.mine().stage = "dojo";
        t.b.mine().stage = "garden";
        t.a.mine().rounds = t.b.mine().rounds = 3;
        for (int m = 0; m < n; ++m) t.a.startMatch(), t.b.startMatch();
        t.run(0.3);
        const auto x = t.a.voted(), y = t.b.voted();
        CHECK(x.stage == y.stage && x.rounds == 3 && y.rounds == 3 && x.hostsStage == y.hostsStage);
        CHECK(x.stage == (x.hostsStage ? "dojo" : "garden"));
        hosts += x.hostsStage;
    }
    CHECK(hosts > 8 && hosts < 32);
}

TEST("net: a pause stops both fights on the same frame, and they go on as one") {
    Two t(0.05, 0.03, 0.1);
    t.run(1.0);
    t.a.startMatch();
    t.b.startMatch();
    Computer a(t.a, "oni", "monk", 1, 1.0), b(t.b, "oni", "monk", 2, 1.003);
    const auto play = [&](double seconds) {
        for (const double end = t.now + seconds; t.now < end; t.now += 0.004) {
            t.tick();
            a.tick(0.004, t.now);
            b.tick(0.004, t.now);
        }
    };
    t.a.beginRound(1);
    t.b.beginRound(1);
    play(2.0);
    b.asksPause = true;
    play(1.0);
    CHECK(t.a.pausedBy() == 1 && t.b.pausedBy() == 1);
    CHECK(a.fight.frame() == b.fight.frame() && standing(a.fight) == standing(b.fight));
    const int stopped = a.fight.frame();
    t.a.resume();   // (not its pause)
    play(5.0);
    CHECK(a.fight.frame() == stopped && b.fight.frame() == stopped);
    CHECK(t.a.pauseLeft(t.now) > 50.0 && t.a.goesOnIn(t.now) < 0.0);
    t.b.resume();
    play(1.0);
    CHECK(t.a.goesOnIn(t.now) > 1.0 && t.b.goesOnIn(t.now) > 1.0 && a.fight.frame() == stopped);
    play(4.0);
    CHECK(t.a.pausedBy() < 0 && t.b.pausedBy() < 0 && a.fight.frame() > stopped);
    // the second one ends by itself, and there is no third
    b.asksPause = true;
    play(1.0);
    CHECK(t.a.pausedBy() == 1 && t.b.pausesLeft(1) == 0 && !t.b.mayPause());
    play(Session::kPauseFor + Session::kCountDown + 1.0);
    CHECK(t.a.pausedBy() < 0 && t.b.pausedBy() < 0);
    b.asksPause = true;
    play(2.0);
    CHECK(t.a.pausedBy() < 0 && t.a.pausesLeft(0) == Session::kPauses);
    CHECK(!t.a.apart() && !t.b.apart());
}
