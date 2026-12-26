// The player's friends (src/story/Friends): who counts as one, and that nothing another computer sends does any harm.
#include "TestFramework.h"
#include "story/Friends.h"
#include "util/Json.h"

using namespace sd::story;

TEST("friends: a code is eight letters nobody mistakes for others, however it is typed") {
    const std::string c = code::made(0x123456789abcdefULL);
    CHECK_EQ(c.size(), code::kLength);
    CHECK_EQ(code::tidy(c), c);
    CHECK_EQ(code::tidy(code::shown(c)), c);
    CHECK_EQ(code::tidy("k7qm-2xpa"), std::string("K7QM2XPA"));
    CHECK_EQ(code::shown("K7QM2XPA"), std::string("K7QM-2XPA"));
    CHECK_EQ(code::tidy("K7QM2XP"), std::string());      // too short
    CHECK_EQ(code::tidy("K7QM2XPO"), std::string());     // (no O: it would be read as a zero)
    CHECK_EQ(code::tidy("K7QM/../"), std::string());
    CHECK(code::made(1) != code::made(2));
}

TEST("friends: only who has been added on both sides is one") {
    Friends f;
    f.keep({"AAAA2222", "BBBB2222", "AAAA2222", "not one", "MMMM2222"}, "MMMM2222");
    CHECK_EQ(f.added().size(), std::size_t(2));          // (once each, nobody themself)
    CHECK(!f.add("mmmm-2222"));
    CHECK(!f.add("aaaa-2222"));
    f.hearLinks("{\"AAAA2222\": \"Ann\", \"CCCC2222\": \"Cat\", \"MMMM2222\": \"Me\", \"../x\": \"Bad\"}");
    CHECK_EQ(f.asking(), 1);
    const auto all = f.list(1000.0);
    CHECK_EQ(all.size(), std::size_t(3));
    CHECK_EQ(all[0].code, std::string("CCCC2222"));
    CHECK(all[0].state == Friend::State::Asks);
    CHECK_EQ(all[0].line.name, std::string("Cat"));
    CHECK(all[1].state == Friend::State::Friends);
    CHECK(all[2].state == Friend::State::Asked);
    CHECK(f.add("CCCC-2222"));                           // (yes, them too)
    CHECK_EQ(f.asking(), 0);
    f.remove("CCCC2222");
    CHECK_EQ(f.list(1000.0).size(), std::size_t(2));
}

TEST("friends: who is here, and the room they wait in, is for their friends") {
    Friends f;
    f.keep({"AAAA2222", "BBBB2222"}, "MMMM2222");
    f.hearLinks("{\"AAAA2222\": \"Ann\"}");
    for (const char* c : {"AAAA2222", "BBBB2222"}) {
        f.hearHere(c, "{\"t\": 1000000, \"room\": \"ABC234\"}");
        f.hearLine(c, "{\"name\": \"Zed\", \"score\": 70, \"wins\": 4, \"fights\": 8}");
    }
    auto all = f.list(1060.0);
    CHECK(all[0].isHere(1060.0));
    CHECK_EQ(all[0].room, std::string("ABC234"));
    CHECK_EQ(all[0].line.score, 70);
    CHECK(!all[1].isHere(1060.0));                       // (has not answered)
    CHECK_EQ(all[1].room, std::string());
    all = f.list(1000.0 + Friend::kHere + 1.0);
    CHECK(!all[0].isHere(1000.0 + Friend::kHere + 1.0));
    CHECK_EQ(all[0].room, std::string());                // (a room nobody waits in any more)
}

TEST("friends: what others send is not believed") {
    Friends f;
    f.keep({"AAAA2222"}, "MMMM2222");
    f.hearLinks("null");
    f.hearLinks("[1, 2]");
    f.hearLinks("{\"AAAA2222\": {\"name\": 3}, \"BBBB2222\": \"<b>\\\"Bob\\\"</b> with a very long name indeed\"}");
    for (const Friend& one : f.list(0.0)) CHECK(one.line.name.size() <= Board::kName && one.line.name.find('<') == std::string::npos);
    f.hearHere("AAAA2222", "null");
    f.hearHere("AAAA2222", "{\"t\": \"soon\", \"room\": 5}");
    f.hearHere("AAAA2222", "{\"t\": 5000, \"room\": \"../../x\"}");
    const auto all = f.list(6.0);
    CHECK_EQ(all[0].code, std::string("BBBB2222"));
    CHECK_EQ(all[1].room, std::string());
    f.hearLine("AAAA2222", "null");
    f.hearLine("AAAA2222", "{\"name\": 7}");
    std::string many = "{";
    for (int i = 0; i < 200; ++i) many += (i ? ", \"" : "\"") + code::made(static_cast<std::uint64_t>(i) * 977 + 5) + "\": \"x\"";
    f.hearLinks(many + "}");
    CHECK(f.list(0.0).size() <= 2 * Friends::kMost);
    bool threw = false;
    try { f.hearLinks("{oh"); } catch (const sd::JsonError&) { threw = true; }
    CHECK(threw);
}
