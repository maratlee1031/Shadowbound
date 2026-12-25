#pragma once

#include <map>
#include <string>
#include <vector>

#include "story/FilmTask.h"
#include "story/Voices.h"

// The story's films (data/cutscenes.json): which shots, how long, who stands where and what they do, what the camera
// looks at, what is said under it. Nothing here draws: the Unreal layer (ASDCutscene) plays what it is told.
// Places are cm from the middle of the stage, y towards the usual camera; angles: 0 along +x, 90 towards that camera.
namespace sd::story {

struct FilmPoint {
    double x = 0.0, y = 0.0, z = 0.0;
};

// A lamp of its own for a shot: a round pool of light, on the floor and on whoever stands in it
struct FilmLamp {
    FilmPoint at, to;         // where it hangs, and what it shines on
    double power = 0.0;       // cd, whatever is left of the stage's own light
    double cone = 20.0;       // degrees, from its middle to its edge
    double beam = 0.0;        // how much of its light hangs in the air
    double onCast = 1.0;      // how much of it falls on the cast, compared with the floor
};

// How a shadow lies: `length`: as long as that many times the height of who casts it; `rise`: from flat on the floor (0) to
// upright, on its own feet (1)
struct FilmLying {
    double second = 0.0, length = 1.0, rise = 0.0;
};

// How far on in its clip somebody is at a second of the shot: slow motion that comes and goes gently, or a stance taken and kept
struct FilmBeat {
    double second = 0.0, clip = 0.0;
};

// Someone in a shot
struct FilmActor {
    std::string who;
    double x = 0.0, y = 0.0, z = 0.0;
    double turn = 90.0;       // where the face looks ...
    bool byBody = false;      // ... or the body, as its clip begins (a clip made for the film: from shot to shot the same)
    std::string clip;         // what it does (empty: stands quietly), from this second of it on, this fast
    double from = 0.0, speed = 1.0;
    bool loop = false;        // over and over (a walk: its feet as fast as it goes)
    // instead of `speed`: smoothly from one of these to the next. Past the last it keeps still but for its breath, and in a
    // shot with a task it goes on by itself, not with what the player has done
    std::vector<FilmBeat> beats;
    std::string thenClip;     // from this second of the shot on it does this instead, by beats of its own (empty: nothing else)
    double thenAt = 0.0;
    std::vector<FilmBeat> thenBeats;
    const std::string& clipNow(double second) const { return !thenClip.empty() && second >= thenAt ? thenClip : clip; }
    double clipAt(double second) const;
    double headCut = -1.0;    // its head is cut off at this second of the shot (below 0: it is not) ...
    double headFalls = 0.0;   // ... and leaves the neck at this one (below 0: so long before the shot began)
    bool shadow = false;      // black all over
    std::vector<FilmLying> lying;   // a shadow only: thrown on the floor, away from the shot's first lamp; till it gets up
    FilmLying lyingAt(double second) const;
    double form = 0.0;        // how much soft light shows its shape once it is up (0: a flat black)
    // A borrowed body with shorter limbs: its hands and feet at the very places where the clip has them (0: on the arms
    // of a throne), or its joints bent as in the clip (1: it stands with straight legs). Going over from one to the
    // other between these seconds of the shot; anglesTo below 0: never
    double anglesFrom = -1.0, anglesTo = -1.0;
    double byAngles(double second) const;
    int stained = 0;          // how many stretches of the right arm have turned black, from the hand up
    bool eyes = false;        // a shadow only: red light in its eyes, a little smoke off it (as in the fight)
    bool lit = true;          // reached by the lights on the cast (not: a black shape before what is behind it)
    std::vector<std::string> without;   // what it carries that is not there: the meshes with these words in their names
    bool sheathed = false;    // its sword is in the scabbard on its hip
    bool moves = false;       // on its way to (toX, toY), from this second of the shot to its end
    double toX = 0.0, toY = 0.0, moveFrom = 0.0;
};

// Where a thing that moves is at a second of the shot
struct FilmThingAt {
    double second = 0.0;
    double x = 0.0, y = 0.0, z = 0.0;
    double pitch = 0.0, yaw = 0.0, roll = 0.0;
};

// Something that stands or lies there: a throne, a sword on the floor
struct FilmThing {
    std::string mesh;
    double x = 0.0, y = 0.0, z = 0.0;
    double pitch = 0.0, yaw = 0.0, roll = 0.0;   // degrees
    double scale = 1.0;
    std::string look;         // a material of its own (light that hangs in the air) ...
    double glow = 0.0, glowTo = 0.0;   // ... so bright as the shot begins and as it ends, whatever is left of the stage's light
    std::vector<FilmThingAt> path;     // it moves, from one of these to the next (a post falling apart); else empty
    FilmThingAt at(double second) const;
};

// Something said: from `at` (seconds into the shot) on
struct FilmLine {
    double at = 0.0;
    std::string who;          // the speaker's name, as it is written (empty: the story itself speaks)
    std::string words;
    std::string voice;        // its recording (VoiceBook; empty: none) ...
    double lasts = 0.0;       // ... and how long that is, seconds
};

struct FilmCamera {
    FilmPoint from, to;       // where it goes over the shot ...
    FilmPoint look, lookTo;   // ... and what it looks at
    double moveFrom = -1.0;   // it rests till this second of the shot, then goes gently (below 0: evenly, all the time)
    int lookWho = -1;         // all four are cm off this one's head instead, as the shot begins ...
    std::string follow;       // ... or off this bone of theirs, wherever it goes ("both": the middle of the first two in the shot)
    double roll = 0.0;        // degrees
    double fov = 35.0;
    int focusWho = 0;         // whose head is sharp ...
    bool onPoint = false;     // ... or this point (a thing) instead ...
    FilmPoint focusOn;
    int focusTo = -1;         // ... and whose from focusAt (seconds) on
    double focusAt = 0.0;
    double blur = 1.0;        // the bigger, the less is sharp
};

struct FilmSound {
    double at = 0.0;          // seconds into the shot
    std::string name;
};

// Who somebody is, the first time they are seen (their name, and what they are to the hero under it); or, in the
// middle of a black picture, which chapter begins
struct FilmCard {
    double at = 0.0;          // seconds into the shot; it goes before the shot ends
    std::string name;         // (empty: no card)
    std::string role;
    enum class Place { Left, Right, Middle } place = Place::Left;
    double shown(double into, double shotSeconds) const;   // how strongly it shows then (0..1)
};

struct FilmShot {
    double seconds = 1.0;
    std::vector<FilmLine> lines;   // said under the picture, one after another
    std::string title;        // in big letters in the middle
    FilmCard card;
    bool black = false;       // no picture
    double fadeIn = 0.0, fadeOut = 0.0;   // seconds from and to black
    double stage = 1.0;       // how much is left of the stage's own light
    double key = 0.0, rim = 0.0;          // the lights on the cast (cd)
    std::vector<FilmActor> cast;
    std::vector<FilmThing> things;        // in this shot only
    std::vector<FilmLamp> lamps;
    FilmCamera camera;
    std::vector<FilmSound> sounds;
    double music = 1.0;       // how loud the film's music is while it runs
    FilmTask task;            // what the player does in it: it goes on as far as they have brought it
};

class Cutscene {
public:
    // every film in the file, by its name; throws on a mistake in it (a camera on somebody who is not there)
    // (Voices: what is recorded, so that a line stays as long as its voice)
    static std::map<std::string, Cutscene> parseAll(const std::string& json, const VoiceBook* voices = nullptr);

    const std::string& music() const { return music_; }
    const std::string& air() const { return air_; }     // what the place itself sounds like, all the time (wind, water)
    const std::vector<FilmShot>& shots() const { return shots_; }
    const std::vector<FilmThing>& things() const { return things_; }   // there all the time
    double seconds() const;

    // the shot that runs `time` seconds in, and how far into it (shot -1: the film is over)
    struct Moment {
        int shot = -1;
        double into = 0.0;
    };
    Moment at(double time) const;
    double beginOf(int shot) const;   // seconds into the film

    // what is said then, and how strongly it shows (0..1). A line stays long enough to be read, over cuts too, until
    // the next one
    struct Saying {
        std::string who, words;
        double shown = 0.0;
        std::string voice;      // (FilmLine)
        std::string speaker;    // whose mouth it is: a fighter's id (empty: nobody's who is seen)
        double from = 0.0;      // when it began, seconds into the film
    };
    Saying sayingAt(double time) const;
    // how black the picture is then (0..1)
    double blackAt(double time) const;

private:
    std::string music_, air_;
    std::vector<FilmShot> shots_;
    std::vector<FilmThing> things_;
    std::map<std::string, std::string> speakers_;   // a speaker's name -> who plays them
};

}  // namespace sd::story
