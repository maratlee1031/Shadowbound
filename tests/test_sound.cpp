// The sounds' core (src/sound): data/sounds.json as it is, and how the takes are chosen.
#include <fstream>
#include <iterator>
#include <set>
#include <sstream>
#include <string>

#include "TestFramework.h"
#include "sound/SoundBook.h"
#include "util/Json.h"

using namespace sd::sound;

namespace {

const SoundBook& book() {
    static SoundBook b = [] {
        std::ifstream in(std::string(SD_DATA_DIR) + "/sounds.json", std::ios::binary);
        std::stringstream all;
        all << in.rdbuf();
        return SoundBook::parse(all.str());
    }();
    return b;
}

}  // namespace

TEST("sounds: all there, none too loud") {
    for (const char* name : {"hit_light", "hit_heavy", "cut_light", "cut_heavy", "block", "block_blade", "perfect", "swing_light", "swing_heavy", "swing_blade",
                             "land", "step", "fall", "grab", "tech", "gore", "crack", "sheathe", "draw", "boom", "round", "fight", "execution", "finish", "win",
                             "time", "clash", "rush", "heart", "boost", "vanish", "thunder", "spark", "leech", "blink", "ui_move", "ui_confirm", "ui_back", "ui_tab", "ui_pick", "ui_page", "temple_bell",
                             "chains", "iron_door", "breath", "sword_down"}) {
        const Sound* s = book().sound(name);
        CHECK(s != nullptr);
        CHECK(!s->files.empty());
        CHECK(s->volume > 0.0 && s->volume <= 2.0);
        CHECK(s->pitch < 0.2);
    }
    CHECK(book().sound("nothing") == nullptr);
    CHECK_EQ(book().sound("hit_light")->files[0], std::string("/Game/SD/Sounds/HitLight1"));
}

TEST("sounds: music for every place") {
    for (const char* place : {"menu", "shadow", "king", "air_canal", "air_forest", "air_cell", "air_garden"}) CHECK(!book().songs(place).empty());
    for (const char* stage : {"stage_dojo", "stage_dungeon", "stage_canal", "stage_lotus"}) CHECK_EQ(book().songs(stage).size(), std::size_t(1));
    CHECK(book().songs("nowhere").empty());
}

TEST("sounds: a fight wants every sound, once, and no music") {
    const auto files = book().soundFiles();
    const std::set<std::string> all(files.begin(), files.end());
    CHECK_EQ(all.size(), files.size());
    CHECK(all.count(book().sound("hit_heavy")->files[0]) == 1);
    CHECK(all.count(book().songs("menu")[0].file) == 0);
    CHECK(book().allFiles().size() > files.size());
}

TEST("sounds: the killer says something of its own over each execution") {
    std::ifstream in(std::string(SD_DATA_DIR) + "/films.json");
    const sd::JsonValue films = sd::JsonValue::parse(std::string(std::istreambuf_iterator<char>(in), {}));
    std::set<std::string> said;
    for (const std::string& name : films.keys()) {
        const sd::JsonValue& film = films.at(name);
        if (name == "default" || name.find('@') != std::string::npos) continue;
        int lines = 0;
        for (const sd::JsonValue& s : film.at("sounds").asArray()) {
            const std::string play = s.at("play").asString();
            if (play == "last_blow") continue;   // (no sound of its own: the last blow's, when the film shows it)
            CHECK(book().sound(play) != nullptr);
            if (play.rfind("say_", 0) == 0) {
                ++lines, said.insert(play);
                CHECK(!book().sound(play)->words.empty());   // (written at the foot of the picture while it is heard)
            }
        }
        CHECK_EQ(lines, 1);
    }
    CHECK_EQ(said.size(), std::size_t(12));
}

TEST("sounds: never the same take twice, nor too soon") {
    Sound s;
    s.files = {"a", "b", "c"};
    s.volume = 0.5;
    s.pitch = 0.1;
    s.gap = 0.05;
    TakePicker picker;
    std::string last;
    std::set<std::string> heard;
    for (int i = 0; i < 60; ++i) {
        const auto take = picker.pick(s, i * 0.1, (i * 37 % 100) / 100.0, (i * 53 % 101) / 100.0);
        CHECK(take.has_value());
        CHECK(*take->file != last);
        CHECK(take->pitch >= 0.9 - 1e-9 && take->pitch <= 1.1 + 1e-9);
        CHECK_NEAR(take->volume, 0.5, 1e-9);
        CHECK(!picker.pick(s, i * 0.1 + 0.02, 0.5, 0.5).has_value());
        last = *take->file;
        heard.insert(last);
    }
    CHECK_EQ(heard.size(), std::size_t(3));
    // a chance of 1 is still one of them; one file alone is always that one; none: silence
    CHECK(picker.pick(s, 100.0, 1.0, 1.0).has_value());
    Sound one;
    one.files = {"a"};
    CHECK(picker.pick(one, 1.0, 0.9, 0.5).has_value());
    CHECK(picker.pick(one, 2.0, 0.9, 0.5).has_value());
    CHECK(!picker.pick(Sound{}, 3.0, 0.0, 0.0).has_value());
}
