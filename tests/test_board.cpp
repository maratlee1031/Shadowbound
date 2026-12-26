// The leaderboard (src/story/Board): its order, and that a line somebody else sent cannot do any harm.
#include "TestFramework.h"
#include "story/Board.h"
#include "util/Json.h"

using namespace sd::story;

TEST("board: the best first, and each computer once") {
    Board b = Board::parse("{\"a\": {\"name\": \"Ann\", \"score\": 40, \"wins\": 3, \"fights\": 4}, \"b\": {\"name\": \"Bob\", \"score\": 90}, \"c\": {\"name\": \"Cat\", \"score\": 40, \"wins\": 5}}");
    CHECK_EQ(b.lines().size(), std::size_t(3));
    CHECK_EQ(b.lines()[0].name, std::string("Bob"));
    CHECK_EQ(b.lines()[1].name, std::string("Cat"));   // (as many points, more wins)
    CHECK_EQ(b.lines()[2].winRate(), 75);
    PlayerRecord mine;
    for (int i = 0; i < 20; ++i) mine.add({"oni", "monk", "cpu", true, 3, 1, 0, 0});
    b.put(Board::lineOf(mine, "a", "Ann"));
    CHECK_EQ(b.lines().size(), std::size_t(3));
    CHECK_EQ(b.placeOf("a"), 1);
    CHECK_EQ(b.lines()[0].fighter, std::string("oni"));
    CHECK_EQ(b.placeOf("nobody"), 0);
}

TEST("board: a line goes out and comes back the same") {
    PlayerRecord mine;
    mine.add({"knight", "monk", "cpu", true, 9, 1, 2, 0});
    const BoardLine out = Board::lineOf(mine, "x1", "  Mr. Ten-Letters Too Long ");
    const Board back = Board::parse("{\"x1\": " + out.toJson() + "}");
    CHECK_EQ(back.lines().size(), std::size_t(1));
    CHECK_EQ(back.lines()[0].toJson(), out.toJson());
    CHECK(out.name.size() <= Board::kName);
}

TEST("board: what others send is not believed") {
    const Board b = Board::parse("{\"a\": 5, \"b\": {\"name\": \"\"}, \"c\": {\"name\": \"<b>\\\"x\\\"\\n{}</b>\", \"score\": -8, \"wins\": 1e30, \"trophies\": 5000}, \"d\": {\"name\": 7}}");
    CHECK_EQ(b.lines().size(), std::size_t(1));
    CHECK_EQ(b.lines()[0].name, std::string("bxb"));
    CHECK_EQ(b.lines()[0].score, 0);
    CHECK_EQ(b.lines()[0].wins, Board::kMost);
    CHECK(b.lines()[0].trophies < 100);
    CHECK(Board::parse("null").lines().empty());
}
