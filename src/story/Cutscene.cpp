#include "story/Cutscene.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "util/Json.h"

namespace sd::story {

namespace {

constexpr double kWordsFade = 0.35;       // seconds
constexpr double kReadLeast = 2.4;        // a line is shown at least so long ...
constexpr double kReadLetter = 0.075;     // ... and a long one so long a letter

double clamp01(double v) { return std::clamp(v, 0.0, 1.0); }

FilmPoint readPoint(const JsonValue& v) {
    const auto& n = v.asArray();
    if (n.size() != 3) throw std::runtime_error("cutscene: a point has three numbers");
    return {n[0].asNumber(), n[1].asNumber(), n[2].asNumber()};
}

std::vector<FilmThing> readThings(const JsonValue& v) {
    std::vector<FilmThing> all;
    const JsonValue* things = v.find("things");
    if (!things) return all;
    for (const JsonValue& one : things->asArray()) {
        FilmThing t;
        t.mesh = one.at("mesh").asString();
        const FilmPoint at = readPoint(one.at("at"));
        t.x = at.x, t.y = at.y, t.z = at.z;
        if (const JsonValue* rot = one.find("rot")) {
            const FilmPoint r = readPoint(*rot);
            t.pitch = r.x, t.yaw = r.y, t.roll = r.z;
        }
        t.scale = one.number("scale", 1.0);
        t.look = one.string("look", "");
        if (const JsonValue* glow = one.find("glow")) {   // [from, to]
            t.glow = glow->asArray().at(0).asNumber();
            t.glowTo = glow->asArray().at(1).asNumber();
        }
        if (const JsonValue* path = one.find("path"))   // [[second, x, y, z, pitch, yaw, roll], ...]
            for (const JsonValue& key : path->asArray()) {
                const auto& k = key.asArray();
                t.path.push_back({k.at(0).asNumber(), k.at(1).asNumber(), k.at(2).asNumber(), k.at(3).asNumber(), k.at(4).asNumber(), k.at(5).asNumber(),
                                  k.at(6).asNumber()});
                if (t.path.size() > 1 && t.path.back().second <= t.path[t.path.size() - 2].second) throw std::runtime_error("cutscene: a thing moves on in time");
            }
        all.push_back(t);
    }
    return all;
}

std::vector<FilmBeat> readBeats(const JsonValue& v) {
    std::vector<FilmBeat> all;
    if (const JsonValue* beats = v.find("beats"))   // [second, second of the clip], ...
        for (const JsonValue& one : beats->asArray()) {
            const FilmBeat k{one.asArray().at(0).asNumber(), one.asArray().at(1).asNumber()};
            if (!all.empty() && (k.second <= all.back().second || k.clip < all.back().clip)) throw std::runtime_error("cutscene: a clip goes on in time");
            all.push_back(k);
        }
    return all;
}

FilmActor readActor(const JsonValue& v) {
    FilmActor a;
    a.who = v.at("who").asString();
    const auto& at = v.at("at").asArray();
    a.x = at.at(0).asNumber();
    a.y = at.at(1).asNumber();
    if (at.size() > 2) a.z = at.at(2).asNumber();
    a.turn = v.number("turn", a.turn);
    a.byBody = v.boolean("by_body", false);
    if (const JsonValue* angles = v.find("by_angles")) {   // true, or [from, to]
        const bool goesOver = angles->isArray();
        a.anglesFrom = goesOver ? angles->asArray().at(0).asNumber() : 0.0;
        a.anglesTo = goesOver ? angles->asArray().at(1).asNumber() : angles->asBool() ? 0.0 : -1.0;
    }
    a.clip = v.string("clip", "");
    a.from = v.number("from", 0.0);
    a.speed = v.number("speed", 1.0);
    a.loop = v.boolean("loop", false);
    a.beats = readBeats(v);
    if (const JsonValue* then = v.find("then")) {
        a.thenClip = then->at("clip").asString();
        a.thenAt = then->at("at").asNumber();
        a.thenBeats = readBeats(*then);
        if (a.beats.empty() || a.thenBeats.empty()) throw std::runtime_error("cutscene: one clip after another goes by beats");
    }
    if (const JsonValue* cut = v.find("head_cut")) {
        a.headCut = cut->asNumber();
        a.headFalls = v.number("head_falls", a.headCut);
        if (a.headCut < 0.0) throw std::runtime_error("cutscene: a head is cut off while the shot is on");
    }
    a.shadow = v.boolean("shadow", false);
    a.lit = v.boolean("lit", true);
    a.eyes = v.boolean("eyes", false);
    a.stained = static_cast<int>(v.number("stained", 0));
    a.form = v.number("form", 0.0);
    if (const JsonValue* lying = v.find("lying"))   // [second, length, rise], ...
        for (const JsonValue& one : lying->asArray()) {
            const FilmPoint k = readPoint(one);
            if (!a.lying.empty() && k.x <= a.lying.back().second) throw std::runtime_error("cutscene: a shadow lies first this way, then that");
            a.lying.push_back({k.x, k.y, k.z});
        }
    if (const JsonValue* without = v.find("without"))
        for (const JsonValue& word : without->asArray()) a.without.push_back(word.asString());
    a.sheathed = v.boolean("sheathed", false);
    if (const JsonValue* to = v.find("move")) {
        a.moves = true;
        a.toX = to->asArray().at(0).asNumber();
        a.toY = to->asArray().at(1).asNumber();
        a.moveFrom = v.number("move_from", 0.0);
    }
    return a;
}

FilmCamera readCamera(const JsonValue& v, int cast) {
    FilmCamera c;
    c.from = readPoint(v.at("from"));
    c.to = v.find("to") ? readPoint(v.at("to")) : c.from;
    c.look = readPoint(v.at("look"));
    c.lookTo = v.find("look_to") ? readPoint(v.at("look_to")) : c.look;
    c.lookWho = static_cast<int>(v.number("look_who", c.lookWho));
    c.follow = v.string("follow", "");
    c.roll = v.number("roll", 0.0);
    if (!c.follow.empty() && (c.lookWho < 0 || (c.follow == "both" && cast < 2))) throw std::runtime_error("cutscene: the camera follows nobody");
    c.moveFrom = v.number("move_from", c.moveFrom);
    c.fov = v.number("fov", c.fov);
    c.focusWho = static_cast<int>(v.number("focus_who", c.focusWho));
    if (const JsonValue* on = v.find("focus_on")) c.onPoint = true, c.focusOn = readPoint(*on);
    c.focusTo = static_cast<int>(v.number("focus_to", c.focusTo));
    c.focusAt = v.number("focus_at", 0.0);
    c.blur = v.number("blur", c.blur);
    if (c.onPoint && cast == 0) c.focusWho = -1;   // (an empty place)
    if (c.lookWho >= cast || c.focusWho >= cast || c.focusTo >= cast) throw std::runtime_error("cutscene: the camera is on somebody who is not in the shot");
    return c;
}

std::vector<FilmLamp> readLamps(const JsonValue& v) {
    std::vector<FilmLamp> all;
    if (const JsonValue* lamps = v.find("lamps"))
        for (const JsonValue& one : lamps->asArray())
            all.push_back({readPoint(one.at("at")), readPoint(one.at("to")), one.number("power", 0.0), one.number("cone", 20.0), one.number("beam", 0.0), one.number("on_cast", 1.0)});
    return all;
}

FilmTask readTask(const JsonValue& v) {
    static const std::map<std::string, FilmTask::Kind> kinds = {{"mash", FilmTask::Kind::Mash}, {"hold", FilmTask::Kind::Hold},
                                                                {"let_go", FilmTask::Kind::LetGo}, {"moment", FilmTask::Kind::Moment}};
    const auto kind = kinds.find(v.at("kind").asString());
    if (kind == kinds.end()) throw std::runtime_error("cutscene: a task is to mash, hold, let_go or a moment");
    FilmTask t;
    t.kind = kind->second;
    t.button = v.at("button").asString();
    t.word = v.string("word", "");
    t.presses = v.number("presses", t.presses);
    t.seconds = v.number("seconds", t.seconds);
    t.falls = v.number("falls", t.falls);
    t.most = v.number("most", t.most);
    t.from = v.number("from", t.from);
    t.until = v.number("until", t.until);
    t.slow = v.number("slow", t.slow);
    if (t.seconds <= 0.0 || t.presses < 1.0 || t.slow <= 0.0 || t.from >= t.until || t.until > 1.0) throw std::runtime_error("cutscene: a task that can't be done");
    return t;
}

FilmCard readCard(const JsonValue& v) {
    static const std::map<std::string, FilmCard::Place> places = {{"left", FilmCard::Place::Left}, {"right", FilmCard::Place::Right},
                                                                  {"middle", FilmCard::Place::Middle}};
    const auto place = places.find(v.string("place", "left"));
    if (place == places.end()) throw std::runtime_error("cutscene: a card is on the left, on the right or in the middle");
    return {v.number("at", 0.0), v.at("name").asString(), v.string("role", ""), place->second};
}

FilmShot readShot(const JsonValue& v) {
    FilmShot s;
    s.seconds = v.at("for").asNumber();
    if (const std::string words = v.string("words", ""); !words.empty()) s.lines.push_back({v.number("words_at", 0.0), "", words, v.string("voice", "")});
    if (const JsonValue* says = v.find("says"))
        for (const JsonValue& one : says->asArray()) {
            const auto& part = one.asArray();
            s.lines.push_back({part.at(0).asNumber(), part.at(1).asString(), part.at(2).asString(), part.size() > 3 ? part[3].asString() : ""});
        }
    s.title = v.string("title", "");
    if (const JsonValue* card = v.find("card")) s.card = readCard(*card);
    s.black = v.boolean("black", false);
    s.fadeIn = v.number("fade_in", 0.0);
    s.fadeOut = v.number("fade_out", 0.0);
    s.stage = v.number("stage", s.stage);
    s.key = v.number("key", 0.0);
    s.rim = v.number("rim", 0.0);
    s.music = v.number("music", 1.0);
    if (const JsonValue* cast = v.find("cast"))
        for (const JsonValue& a : cast->asArray()) s.cast.push_back(readActor(a));
    s.things = readThings(v);
    s.lamps = readLamps(v);
    for (const FilmActor& a : s.cast)
        for (const FilmLying& l : a.lying)   // (one that stands all the time needs none)
            if (l.rise < 1.0 && s.lamps.empty()) throw std::runtime_error("cutscene: no shadow without a lamp");
    if (!s.black) s.camera = readCamera(v.at("camera"), static_cast<int>(s.cast.size()));
    if (const JsonValue* sounds = v.find("sound"))
        for (const JsonValue& one : sounds->asArray()) s.sounds.push_back({one.asArray().at(0).asNumber(), one.asArray().at(1).asString()});
    if (const JsonValue* task = v.find("task")) {
        s.task = readTask(*task);
        if (!s.lines.empty()) throw std::runtime_error("cutscene: nobody speaks while the player is busy");
    }
    if (s.seconds <= 0.0) throw std::runtime_error("cutscene: a shot takes some time");
    return s;
}

}  // namespace

double FilmCard::shown(double into, double shotSeconds) const {
    constexpr double kComes = 0.5, kStays = 3.4;
    const double end = std::min(at + kStays, shotSeconds);
    if (name.empty() || into <= at || into >= end) return 0.0;
    return std::min({1.0, (into - at) / kComes, (end - into) / kComes});
}

FilmThingAt FilmThing::at(double second) const {
    if (path.empty()) return {second, x, y, z, pitch, yaw, roll};
    if (second <= path.front().second) return path.front();
    for (std::size_t i = 1; i < path.size(); ++i) {
        const FilmThingAt &a = path[i - 1], &b = path[i];
        if (second >= b.second) continue;
        const double part = (second - a.second) / (b.second - a.second);
        const auto mix = [part](double from, double to) { return from + (to - from) * part; };
        return {second, mix(a.x, b.x), mix(a.y, b.y), mix(a.z, b.z), mix(a.pitch, b.pitch), mix(a.yaw, b.yaw), mix(a.roll, b.roll)};
    }
    return path.back();
}

std::map<std::string, Cutscene> Cutscene::parseAll(const std::string& json, const VoiceBook* voices) {
    const JsonValue root = JsonValue::parse(json);
    std::map<std::string, Cutscene> all;
    const auto& names = root.keys();
    for (std::size_t n = 0; n < names.size(); ++n) {
        if (names[n] == "note") continue;
        const JsonValue& v = root.valueAt(n);
        Cutscene film;
        film.music_ = v.string("music", "");
        film.air_ = v.string("air", "");
        film.things_ = readThings(v);
        for (const JsonValue& s : v.at("shots").asArray()) film.shots_.push_back(readShot(s));
        for (FilmShot& s : film.shots_)
            for (FilmLine& line : s.lines)
                if (const VoiceLine* said = voices ? voices->line(line.voice) : nullptr) line.lasts = said->seconds;
        if (const JsonValue* speakers = v.find("speakers"))
            for (std::size_t i = 0; i < speakers->keys().size(); ++i) film.speakers_[speakers->keys()[i]] = speakers->valueAt(i).asString();
        all[names[n]] = film;
    }
    return all;
}

double Cutscene::seconds() const {
    double t = 0.0;
    for (const FilmShot& s : shots_) t += s.seconds;
    return t;
}

Cutscene::Moment Cutscene::at(double time) const {
    // (summed up just as beginOf does it: the very second a shot begins must not count as the last one's, or a shot that
    // waits for the player there would go to and fro for ever)
    const double t = std::max(time, 0.0);
    double begin = 0.0;
    for (std::size_t i = 0; i < shots_.size(); ++i) {
        const double end = begin + shots_[i].seconds;
        if (t < end) return {static_cast<int>(i), t - begin};
        begin = end;
    }
    return {};
}

double Cutscene::beginOf(int shot) const {
    double t = 0.0;
    for (int i = 0; i < shot && i < static_cast<int>(shots_.size()); ++i) t += shots_[i].seconds;
    return t;
}

FilmLying FilmActor::lyingAt(double second) const {
    if (lying.empty()) return {second, 1.0, 1.0};
    for (std::size_t i = 1; i < lying.size(); ++i) {
        const FilmLying &a = lying[i - 1], &b = lying[i];
        if (second >= b.second) continue;
        const double t = clamp01((second - a.second) / (b.second - a.second)), u = t * t * (3.0 - 2.0 * t);
        return {second, a.length + (b.length - a.length) * u, a.rise + (b.rise - a.rise) * u};
    }
    return {second, lying.back().length, lying.back().rise};
}

double FilmActor::clipAt(double second) const {
    if (this->beats.empty()) return from + second * speed;
    const std::vector<FilmBeat>& beats = !thenClip.empty() && second >= thenAt ? thenBeats : this->beats;
    constexpr double kBreath = 0.014, kBreathsAt = 2.6;   // seconds of the clip, and how fast (1/s, in radians)
    const std::size_t n = beats.size();
    if (second <= beats.front().second) return beats.front().clip;
    if (second >= beats.back().second) {
        const double since = second - beats.back().second;
        return std::max(0.0, beats.back().clip - kBreath * std::min(since, 1.0) * std::sin(since * kBreathsAt));
    }
    // (a curve that never goes back and has no corner: the pace at each beat is the mean of the two beside it, held down)
    const auto pace = [&beats](std::size_t i) { return (beats[i + 1].clip - beats[i].clip) / (beats[i + 1].second - beats[i].second); };
    const auto at = [&](std::size_t i) {
        if (i == 0) return pace(0);
        if (i + 1 == n) return 0.0;
        const double a = pace(i - 1), b = pace(i);
        return a * b <= 0.0 ? 0.0 : 2.0 * a * b / (a + b);
    };
    std::size_t i = 1;
    while (second >= beats[i].second) ++i;
    const FilmBeat &a = beats[i - 1], &b = beats[i];
    const double h = b.second - a.second, t = (second - a.second) / h, t2 = t * t, t3 = t2 * t;
    return a.clip * (2 * t3 - 3 * t2 + 1) + b.clip * (3 * t2 - 2 * t3) + h * (at(i - 1) * (t3 - 2 * t2 + t) + at(i) * (t3 - t2));
}

double FilmActor::byAngles(double second) const {
    if (anglesTo < 0.0) return 0.0;
    const double u = anglesTo > anglesFrom ? clamp01((second - anglesFrom) / (anglesTo - anglesFrom)) : 1.0;
    return u * u * (3.0 - 2.0 * u);
}

Cutscene::Saying Cutscene::sayingAt(double time) const {
    Saying now;
    double begin = 0.0;
    for (const FilmShot& s : shots_) {
        if (s.black && begin <= time) now = {};   // (nothing is said over the title)
        for (const FilmLine& line : s.lines) {
            const double from = begin + line.at;
            if (from > time) break;
            const double until = from + std::max({kReadLeast, line.words.size() * kReadLetter, line.lasts + kWordsFade});
            const auto speaker = speakers_.find(line.who);
            now = {line.who, line.words, std::min(clamp01((time - from) / kWordsFade), clamp01((until - time) / kWordsFade)),
                   line.voice, speaker == speakers_.end() ? "" : speaker->second, from};
        }
        begin += s.seconds;
    }
    return now;
}

double Cutscene::blackAt(double time) const {
    const Moment m = at(time);
    if (m.shot < 0) return 1.0;
    const FilmShot& s = shots_[m.shot];
    if (s.black) return 1.0;
    const double in = s.fadeIn > 0.0 ? 1.0 - clamp01(m.into / s.fadeIn) : 0.0;
    const double out = s.fadeOut > 0.0 ? 1.0 - clamp01((s.seconds - m.into) / s.fadeOut) : 0.0;
    return std::max(in, out);
}

}  // namespace sd::story
