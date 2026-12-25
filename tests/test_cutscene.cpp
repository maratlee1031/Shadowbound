// The story's films (src/story/Cutscene): data/cutscenes.json as it is, and what runs when.
#include <fstream>
#include <sstream>
#include <string>

#include "TestFramework.h"
#include "fight/KombatData.h"
#include "sound/SoundBook.h"
#include "story/Cutscene.h"
#include "story/StoryBook.h"

using namespace sd::story;

namespace {

std::string read(const std::string& name) {
    std::ifstream in(std::string(SD_DATA_DIR) + "/" + name, std::ios::binary);
    std::stringstream all;
    all << in.rdbuf();
    return all.str();
}

Cutscene small() {
    return Cutscene::parseAll(R"({"note": "x", "a": {"shots": [
        {"for": 2, "fade_in": 1, "words": "One line.", "words_at": 0.5, "cast": [{"who": "oni", "at": [1, 2]}],
         "camera": {"from": [0, 300, 100], "look": [0, 0, 150]}},
        {"for": 1, "cast": [{"who": "monk", "at": [0, 0]}], "camera": {"from": [0, 300, 100], "look": [0, 0, 150]}},
        {"for": 3, "black": true, "title": "END"}]}})").at("a");
}

}  // namespace

TEST("cutscene: the shot that runs now") {
    const Cutscene c = small();
    CHECK(c.seconds() == 6.0);
    CHECK(c.at(0.0).shot == 0 && c.at(1.99).shot == 0);
    CHECK(c.at(2.5).shot == 1 && c.at(2.5).into == 0.5);
    CHECK(c.at(3.0).shot == 2 && c.at(6.0).shot == -1);
}

TEST("cutscene: a line stays over a cut, and goes before the title") {
    const Cutscene c = small();
    CHECK(c.sayingAt(0.4).words.empty());
    CHECK(c.sayingAt(1.5).words == "One line." && c.sayingAt(1.5).shown == 1.0);
    CHECK(c.sayingAt(2.4).words == "One line." && c.sayingAt(2.4).shown == 1.0);
    CHECK(c.sayingAt(3.1).words.empty());
}

TEST("cutscene: several lines in a shot, each with its speaker") {
    const Cutscene c = Cutscene::parseAll(R"({"a": {"things": [{"mesh": "/Game/T", "at": [1, 2, 3], "rot": [0, 90, 5]}], "shots": [
        {"for": 9, "says": [[1, "KING", "Ask."], [5, "SHURA", "No."]], "things": [{"mesh": "/Game/S", "at": [0, 0, 0]}],
         "cast": [{"who": "oni", "at": [1, 2, 30], "by_body": true, "by_angles": [1, 3], "without": ["Katana"], "sheathed": true}], "camera": {"move_from": 2, "from": [0, 300, 100], "look": [0, 0, 150]}}]}})").at("a");
    CHECK(c.sayingAt(0.5).words.empty());
    CHECK(c.sayingAt(2.0).who == "KING" && c.sayingAt(2.0).words == "Ask.");
    CHECK(c.sayingAt(4.5).shown == 0.0);
    CHECK(c.sayingAt(6.0).who == "SHURA" && c.sayingAt(6.0).words == "No.");
    CHECK(c.things().size() == 1 && c.things()[0].yaw == 90.0 && c.things()[0].z == 3.0);
    CHECK(c.shots()[0].things.size() == 1 && c.shots()[0].things[0].scale == 1.0);
    CHECK(c.shots()[0].camera.moveFrom == 2.0 && small().shots()[0].camera.moveFrom < 0.0);
    CHECK(c.shots()[0].cast[0].z == 30.0 && c.shots()[0].cast[0].byBody && c.shots()[0].cast[0].byAngles(1.0) == 0.0 && c.shots()[0].cast[0].byAngles(2.0) == 0.5 && c.shots()[0].cast[0].byAngles(3.0) == 1.0 && c.shots()[0].cast[0].without.size() == 1 && c.shots()[0].cast[0].sheathed);
}

TEST("cutscene: black at its beginning and its end") {
    const Cutscene c = small();
    CHECK(c.blackAt(0.0) == 1.0 && c.blackAt(0.5) == 0.5 && c.blackAt(1.5) == 0.0);
    CHECK(c.blackAt(4.0) == 1.0 && c.blackAt(9.0) == 1.0);
}

TEST("cutscene: a shadow lies on the floor and gets up") {
    const Cutscene c = Cutscene::parseAll(R"({"a": {"shots": [{"for": 9, "music": 0.25, "lamps": [{"at": [0, -200, 300], "to": [0, 0, 80], "power": 40}],
        "cast": [{"who": "oni", "at": [0, 0], "shadow": true, "form": 0.2, "lying": [[1, 2, 0], [3, 3, 0], [7, 1, 1]]}, {"who": "oni", "at": [0, 0]}],
        "camera": {"from": [0, 300, 100], "look": [0, 0, 150]}}]}})").at("a");
    const FilmShot& s = c.shots()[0];
    CHECK(s.lamps.size() == 1 && s.lamps[0].at.y == -200.0 && s.lamps[0].power == 40.0 && s.lamps[0].cone == 20.0);
    const FilmActor& a = s.cast[0];
    CHECK(a.lyingAt(0.0).length == 2.0 && a.lyingAt(0.0).rise == 0.0 && a.lyingAt(2.0).length == 2.5);
    CHECK(a.lyingAt(5.0).rise == 0.5 && a.lyingAt(5.0).length == 2.0 && a.lyingAt(8.0).rise == 1.0);
    CHECK(s.cast[1].lying.empty() && s.cast[1].lyingAt(0.0).rise == 1.0);
    CHECK(s.music == 0.25 && a.form == 0.2 && s.cast[1].form == 0.0);
    bool threw = false;   // (no lamp, no shadow)
    try {
        Cutscene::parseAll(R"({"a": {"shots": [{"for": 1, "cast": [{"who": "oni", "at": [0, 0], "lying": [[0, 1, 0]]}], "camera": {"from": [0, 0, 0], "look": [0, 0, 0]}}]}})");
    } catch (const std::exception&) {
        threw = true;
    }
    CHECK(threw);
}

TEST("cutscene: a camera on nobody is a mistake") {
    bool threw = false;
    try {
        Cutscene::parseAll(R"({"a": {"shots": [{"for": 1, "camera": {"from": [0, 0, 0], "look": [0, 0, 0], "look_who": 0}}]}})");
    } catch (const std::exception&) {
        threw = true;
    }
    CHECK(threw);
}

TEST("cutscene: the game's films only name fighters, sounds and music there are") {
    const auto voices = VoiceBook::parse(read("voices.json"));
    const auto films = Cutscene::parseAll(read("cutscenes.json"), &voices);
    const auto data = sd::fight::KombatLibrary::fromFiles(std::string(SD_DATA_DIR) + "/kombat.json", std::string(SD_DATA_DIR) + "/kombat_clips.json");
    const auto book = sd::sound::SoundBook::parse(read("sounds.json"));
    CHECK(films.count("opening") == 1);
    const auto story = StoryBook::fromFile(std::string(SD_DATA_DIR) + "/story.json");
    for (const Chapter& c : story.chapters())
        for (const StoryFight& f : c.fights) CHECK(f.music.empty() || !book.songs(f.music).empty());
    for (const auto& [name, film] : films) {
        CHECK(film.music().empty() || !book.songs(film.music()).empty());
        if (!film.air().empty()) CHECK(!book.songs(film.air()).empty());
        for (const FilmShot& s : film.shots()) {
            for (const FilmActor& a : s.cast) CHECK(data.characters().count(a.who) == 1);
            for (const FilmLine& line : s.lines) {
                CHECK(line.at < s.seconds);
                // (what is heard is what is read)
                CHECK(line.voice.empty() || (voices.line(line.voice) && voices.line(line.voice)->text() == line.words));
            }
            for (const FilmSound& one : s.sounds) CHECK(book.sound(one.name) != nullptr && one.at < s.seconds);
        }
    }
}

TEST("cutscene: a line with a voice is up as long as it is heard, and one speaks at a time") {
    const auto voices = VoiceBook::parse(R"({"folder": "/V/", "lines": {"long": {"seconds": 5.0, "loud": "99", "words": [["Ah.", 0.0, 4.9]]}}})");
    const auto films = Cutscene::parseAll(R"({"a": {"speakers": {"KING": "knight"}, "shots": [
        {"for": 8, "says": [[1, "KING", "Ah.", "long"]], "cast": [{"who": "knight", "at": [0, 0]}], "camera": {"from": [0, 300, 100], "look": [0, 0, 150]}}]}})", &voices);
    const Cutscene::Saying said = films.at("a").sayingAt(5.9);
    CHECK(said.shown > 0.9 && said.voice == "long" && said.speaker == "knight" && said.from == 1.0);
    CHECK(films.at("a").sayingAt(0.5).speaker.empty());
    // the game's own: nobody is cut off by the next one
    const auto own = VoiceBook::parse(read("voices.json"));
    for (const auto& [name, film] : Cutscene::parseAll(read("cutscenes.json"), &own)) {
        double begin = 0.0, busy = 0.0;
        for (const FilmShot& s : film.shots()) {
            for (const FilmLine& line : s.lines) {
                CHECK(begin + line.at >= busy);
                busy = begin + line.at + line.lasts;
            }
            begin += s.seconds;
        }
        CHECK(busy <= begin);
    }
}

// ---- what the player does in a film ----

namespace {

FilmTask task(FilmTask::Kind kind) {
    FilmTask t;
    t.kind = kind;
    t.button = "front_punch";
    return t;
}

// `every`: a press every so many frames (0: none); held: down all the time. How many frames it took (-1: it isn't done)
int play(FilmTaskRun& run, int frames, int every, bool held = false) {
    for (int f = 1; f <= frames; ++f) {
        const bool pressed = every > 0 && f % every == 0;
        run.update(1.0 / 60.0, pressed, held || pressed);
        if (run.done()) return f;
    }
    return -1;
}

}  // namespace

TEST("a film's task: mash goes on with the presses and slips back") {
    FilmTaskRun fast(task(FilmTask::Kind::Mash), 2.0), slow(task(FilmTask::Kind::Mash), 2.0);
    const int took = play(fast, 600, 8);
    CHECK(took > 60 && took < 200);
    CHECK_NEAR(fast.share(), 1.0, 1e-9);
    CHECK(play(slow, 1200, 40) == -1);   // (slower than it falls)
    CHECK(slow.share() < 0.5);
    const double was = slow.filled();
    play(slow, 60, 0);
    CHECK(slow.filled() < was);
}

TEST("a film's task: mash that cannot be won ends by itself") {
    FilmTask t = task(FilmTask::Kind::Mash);
    t.most = 0.6, t.seconds = 4.0;
    FilmTaskRun run(t, 2.0);
    const int took = play(run, 600, 4);
    CHECK(took >= 239 && took <= 241);
    CHECK(run.filled() < 0.6 && run.filled() > 0.3);
}

TEST("a film's task: hold and let go") {
    FilmTaskRun held(task(FilmTask::Kind::Hold), 2.0), left(task(FilmTask::Kind::LetGo), 2.0), kept(task(FilmTask::Kind::LetGo), 2.0);
    CHECK(play(held, 300, 0, true) > 115);
    CHECK(play(left, 300, 0) > 115);
    CHECK(play(kept, 300, 0, true) == -1);
    CHECK_NEAR(kept.share(), 0.0, 1e-9);
}

TEST("a film's task: moment counts only when it is asked and begins again") {
    FilmTask t = task(FilmTask::Kind::Moment);
    FilmTaskRun never(t, 1.0), right(t, 1.0);
    CHECK(play(never, 600, 0) == -1);
    CHECK(never.misses() >= 2);
    while (!right.asks()) right.update(1.0 / 60.0, false, false);
    CHECK(right.misses() == 0);
    right.update(1.0 / 60.0, true, true);
    CHECK(!right.asks());
    CHECK(play(right, 120, 0) > 0);
    CHECK(right.misses() == 0);
}

TEST("a film's task: is read from its shot") {
    const std::string shot = R"({"a": {"shots": [{"for": 2, "black": true, "task": {"kind": "KIND", "button": "down", "word": "HOLD", "seconds": 3}}]}})";
    const auto with = [&](const std::string& kind) { std::string s = shot; return s.replace(s.find("KIND"), 4, kind); };
    const FilmTask t = Cutscene::parseAll(with("hold")).at("a").shots()[0].task;
    CHECK(t.kind == FilmTask::Kind::Hold);
    CHECK_EQ(t.button, std::string("down"));
    CHECK_NEAR(t.seconds, 3.0, 1e-9);
    bool threw = false;
    try { Cutscene::parseAll(with("dance")); } catch (const std::exception&) { threw = true; }
    CHECK(threw);
    CHECK(FilmTaskRun().done());
}

TEST("a film's task: what is done with all their strength goes on, at its own pace and never back") {
    FilmTaskRun run(task(FilmTask::Kind::Mash), 2.0);
    double was = 0.0;
    for (int f = 1; f <= 600 && !run.done(); ++f) {
        const bool pressed = f < 60 ? f % 6 == 0 : f > 120 && f % 6 == 0;   // (a pause in the middle)
        run.update(1.0 / 60.0, pressed, pressed);
        CHECK(run.share() >= was && run.share() - was <= 1.0 / 120.0 + 1e-9);
        was = run.share();
    }
    CHECK(run.done());
}

TEST("somebody in a film goes through a clip by its beats") {
    const std::string film = R"({"a": {"shots": [{"for": 4, "cast": [{"who": "oni", "at": [0, 0], "clip": "c", "head_cut": 1.5, "head_falls": 2,
        "beats": [[0, 0.2], [1, 1.2], [2, 1.3], [3, 2.3]]}, {"who": "oni", "at": [0, 0], "clip": "c", "from": 1, "speed": 0.5}],
        "camera": {"from": [0, 300, 100], "look": [0, 0, 150]}}]}})";
    const auto cast = Cutscene::parseAll(film).at("a").shots()[0].cast;
    CHECK_NEAR(cast[0].clipAt(0.0), 0.2, 1e-9);
    CHECK_NEAR(cast[0].clipAt(1.0), 1.2, 1e-9);
    CHECK_NEAR(cast[0].clipAt(2.0), 1.3, 1e-9);
    double was = 0.0, pace = 1.0;
    for (int i = 1; i <= 300; ++i) {   // always on, and never a jolt
        const double now = cast[0].clipAt(i / 100.0), p = i == 1 ? pace : (now - was) * 100.0;
        CHECK(i == 1 || now >= was - 1e-12);
        CHECK(i < 3 || std::abs(p - pace) < 0.12);
        was = now, pace = p;
    }
    CHECK_NEAR(cast[0].clipAt(9.0), 2.3, 0.02);
    CHECK_NEAR(cast[1].clipAt(2.0), 2.0, 1e-9);
    CHECK_NEAR(cast[0].headCut, 1.5, 1e-9);
    CHECK_NEAR(cast[0].headFalls, 2.0, 1e-9);
    CHECK(cast[1].headCut < 0.0);
    std::string two = film;
    two.replace(two.find("\"head_cut\""), 0, "\"then\": {\"at\": 2.5, \"clip\": \"d\", \"beats\": [[2.5, 0], [3.5, 1]]}, ");
    two.replace(two.find("\"look\""), 0, "\"look_who\": 1, \"follow\": \"both\", \"roll\": -3, ");
    const FilmShot shot = Cutscene::parseAll(two).at("a").shots()[0];
    CHECK_EQ(shot.cast[0].clipNow(2.4), std::string("c"));
    CHECK_EQ(shot.cast[0].clipNow(2.5), std::string("d"));
    CHECK_NEAR(shot.cast[0].clipAt(2.5), 0.0, 1e-9);
    CHECK_NEAR(shot.cast[0].clipAt(3.5), 1.0, 1e-9);
    CHECK_EQ(shot.camera.follow, std::string("both"));
    CHECK_NEAR(shot.camera.roll, -3.0, 1e-9);
}

TEST("a thing in a film moves along its path") {
    const std::string film = R"({"a": {"shots": [{"for": 2, "black": true, "things": [{"mesh": "m", "at": [1, 2, 3]},
        {"mesh": "m", "at": [0, 0, 0], "path": [[0.5, 0, 0, 0, 0, 0, 0], [1.5, 10, 0, -20, 0, 90, 0]]}]}]}})";
    const auto things = Cutscene::parseAll(film).at("a").shots()[0].things;
    CHECK_NEAR(things[0].at(1.0).z, 3.0, 1e-9);
    CHECK_NEAR(things[1].at(0.2).x, 0.0, 1e-9);
    CHECK_NEAR(things[1].at(1.0).z, -10.0, 1e-9);
    CHECK_NEAR(things[1].at(1.0).yaw, 45.0, 1e-9);
    CHECK_NEAR(things[1].at(9.0).x, 10.0, 1e-9);
    std::string back = film;
    bool threw = false;
    try { Cutscene::parseAll(back.replace(back.find("[1.5"), 4, "[0.4")); } catch (const std::exception&) { threw = true; }
    CHECK(threw);
}

TEST("a card says who somebody is, comes gently and is gone before its shot is") {
    const auto films = Cutscene::parseAll(R"({"a": {"shots": [
        {"for": 6, "black": true, "card": {"at": 1, "name": "STILETTO", "role": "Grew up with SHURA", "place": "right"}},
        {"for": 2, "black": true, "card": {"name": "THE TOOL", "role": "CHAPTER 1", "place": "middle"}},
        {"for": 2, "black": true}]}})");
    const auto& shots = films.at("a").shots();
    CHECK_EQ(shots[0].card.name, std::string("STILETTO"));
    CHECK_EQ(shots[0].card.role, std::string("Grew up with SHURA"));
    CHECK(shots[0].card.place == FilmCard::Place::Right);
    CHECK_NEAR(shots[0].card.shown(1.0, 6), 0.0, 1e-9);
    CHECK_NEAR(shots[0].card.shown(1.25, 6), 0.5, 1e-9);
    CHECK_NEAR(shots[0].card.shown(3, 6), 1.0, 1e-9);
    CHECK_NEAR(shots[0].card.shown(4.5, 6), 0.0, 1e-9);
    CHECK_NEAR(shots[1].card.shown(1.75, 2), 0.5, 1e-9);   // (a short shot: gone with it)
    CHECK_NEAR(shots[2].card.shown(1, 2), 0.0, 1e-9);
    bool threw = false;
    try { Cutscene::parseAll(R"({"a": {"shots": [{"for": 1, "black": true, "card": {"name": "X", "place": "up"}}]}})"); }
    catch (const std::exception&) { threw = true; }
    CHECK(threw);
}

TEST("the second a shot begins is its own, in every film there is") {
    const auto films = Cutscene::parseAll(read("cutscenes.json"));
    for (const auto& [name, film] : films)
        for (int i = 0; i < static_cast<int>(film.shots().size()); ++i) {
            const Cutscene::Moment m = film.at(film.beginOf(i));
            CHECK_EQ(m.shot, i);
            CHECK_NEAR(m.into, 0.0, 1e-12);
        }
}
