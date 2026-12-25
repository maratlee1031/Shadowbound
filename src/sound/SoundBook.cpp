#include "sound/SoundBook.h"

#include <algorithm>

#include "util/Json.h"

namespace sd::sound {

namespace {

std::vector<Song> readSongs(const JsonValue& v, const std::string& folder) {
    std::vector<Song> all;
    for (const JsonValue& one : v.asArray()) all.push_back({folder + one.at("file").asString(), one.number("volume", 1.0)});
    return all;
}

}  // namespace

SoundBook SoundBook::parse(const std::string& json) {
    const JsonValue root = JsonValue::parse(json);
    const std::string folder = root.at("folder").asString();
    SoundBook book;
    const JsonValue& sounds = root.at("sounds");
    for (std::size_t n = 0; n < sounds.keys().size(); ++n) {
        const JsonValue& v = sounds.valueAt(n);
        Sound s;
        const int count = static_cast<int>(v.number("count", 1.0));
        for (int i = 1; i <= count; ++i) s.files.push_back(folder + v.at("files").asString() + std::to_string(i));
        s.volume = v.number("volume", 1.0);
        s.pitch = v.number("pitch", 0.0);
        s.gap = v.number("gap", s.gap);
        if (const JsonValue* words = v.find("words")) s.words = words->asString();
        book.sounds_[sounds.keys()[n]] = s;
    }
    const JsonValue& music = root.at("music");
    for (std::size_t n = 0; n < music.keys().size(); ++n) book.music_[music.keys()[n]] = readSongs(music.valueAt(n), folder);
    return book;
}

const Sound* SoundBook::sound(const std::string& name) const {
    const auto it = sounds_.find(name);
    return it == sounds_.end() ? nullptr : &it->second;
}

const std::vector<Song>& SoundBook::songs(const std::string& place) const {
    static const std::vector<Song> none;
    const auto it = music_.find(place);
    return it == music_.end() ? none : it->second;
}

std::vector<std::string> SoundBook::soundFiles() const {
    std::vector<std::string> all;
    for (const auto& [name, s] : sounds_) all.insert(all.end(), s.files.begin(), s.files.end());
    std::sort(all.begin(), all.end());
    all.erase(std::unique(all.begin(), all.end()), all.end());
    return all;
}

std::vector<std::string> SoundBook::allFiles() const {
    std::vector<std::string> all = soundFiles();
    for (const auto& [place, songs] : music_)
        for (const Song& song : songs) all.push_back(song.file);
    std::sort(all.begin(), all.end());
    all.erase(std::unique(all.begin(), all.end()), all.end());
    return all;
}

std::optional<Take> TakePicker::pick(const Sound& sound, double now, double chance, double bend) {
    const int count = static_cast<int>(sound.files.size());
    Last& last = last_[&sound];
    if (count == 0 || now - last.at < sound.gap) return std::nullopt;
    // one of the others: the last one is left out
    const int others = last.file < 0 || count == 1 ? count : count - 1;
    int file = std::clamp(static_cast<int>(chance * others), 0, others - 1);
    if (others < count && file >= last.file) ++file;
    last = {now, file};
    return Take{&sound.files[static_cast<std::size_t>(file)], sound.volume, 1.0 + sound.pitch * (2.0 * bend - 1.0)};
}

}  // namespace sd::sound
