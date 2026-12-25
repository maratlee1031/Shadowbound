#pragma once
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace sd::sound {

// One sound of the game (a light blow, a step): recordings to choose from, so it never sounds the same twice
struct Sound {
    std::vector<std::string> files;   // where they are ("/Game/SD/Sounds/HitLight1")
    double volume = 1.0;
    double pitch = 0.0;               // up to this share higher or lower each time
    double gap = 0.03;                // seconds before it may be heard again: two at once are only louder
    std::string words;                // what is said in it (a line somebody speaks): shown while it is heard
};

struct Song {
    std::string file;
    double volume = 1.0;
};

// What the game sounds like (data/sounds.json): its sounds by name, and the music
class SoundBook {
public:
    static SoundBook parse(const std::string& json);   // throws sd::JsonError

    const Sound* sound(const std::string& name) const;                           // nullptr: there is none
    const std::vector<Song>& songs(const std::string& place) const;              // "menu", "fight" ... (empty: silence)
    std::vector<std::string> soundFiles() const;                                 // everything but the music
    std::vector<std::string> allFiles() const;

private:
    std::map<std::string, Sound> sounds_;
    std::map<std::string, std::vector<Song>> music_;
};

// Which recording, how loud and how high
struct Take {
    const std::string* file = nullptr;
    double volume = 1.0;
    double pitch = 1.0;
};

// Chooses the takes: never the one before again, and nothing sooner than the sound's gap
class TakePicker {
public:
    // now: seconds, never going back; chance, bend: 0 .. 1, by luck
    std::optional<Take> pick(const Sound& sound, double now, double chance, double bend);

private:
    struct Last {
        double at = -1000.0;
        int file = -1;
    };
    std::map<const Sound*, Last> last_;
};

}  // namespace sd::sound
