#pragma once
#include <map>
#include <string>
#include <vector>
#include "fight/FightTypes.h"

namespace sd { class JsonValue; }

namespace sd::fight {

// What the fight needs to know about one animation clip, measured from the clip itself
// (unreal/Shadowbound/Tools/measure_clips.py, then make_kombat_clips.py): its length, how far
// the body travels forward, and how far each striking limb is ahead of the body, every frame.
class ClipInfo {
public:
    ClipInfo() = default;
    ClipInfo(double length, std::vector<double> travel, std::map<std::string, std::vector<double>> ahead, double anchor = 0.0,
             std::map<std::string, std::vector<double>> height = {});
    double length() const { return length_; }
    double anchor() const { return anchor_; }   // cm the hips start ahead of the root bone
    double travelAt(double t) const;                          // cm forward of where the clip started
    double aheadAt(const std::string& limb, double t) const;  // cm the limb is ahead of the body; throws for an unknown limb
    // cm off the floor of a limb or "pelvis" / "head" (-1 when the clip wasn't measured for it)
    double heightAt(const std::string& part, double t) const;
private:
    static double sample(const std::vector<double>& v, double t);
    double length_ = 0.0;
    double anchor_ = 0.0;
    std::vector<double> travel_;                       // one value per 1/60 s
    std::map<std::string, std::vector<double>> ahead_;
    std::map<std::string, std::vector<double>> height_;
};

// A stretch of a clip
struct AnimRef {
    std::string clip;
    double from = 0.0;
    double to = 0.0;
    double rate = 1.0;   // playback speed for clips played in real time (walks, idles)
    std::string upper;   // a clip for the upper body (a walk with the guard kept up)
};

// The one blow of an attack
struct HitInfo {
    double time = 0.0;            // clip time of contact
    std::string limb;             // "hand_r", "hand_l", "foot_r", "foot_l"
    Height height = Height::Mid;
    int damage = 0;
    int hitstun = 18;             // frames the defender can't act after being hit
    int blockstun = 10;           // ... after blocking it
    int hitstop = 6;              // frames both fighters freeze on contact
    double pushHit = 20.0;        // cm the defender slides back when hit
    double pushBlock = 25.0;      // ... when blocking
    std::string reaction;         // CharacterData::reactions id; "knockdown" = knocked down
    double launch = 0.0;          // > 0: a launcher, the defender flies up at this speed (cm/s)
    double reach = 0.0;           // cm the limb is ahead of the attacker's body at contact (from the clip)
    double z = -1.0;              // cm off the floor the limb is at contact (from the clip): a body in the
                                  // air is hit only by a blow at its height
    bool groundBounce = false;    // slams the body into the floor and it bounces up (once a kombo)
    bool fromAir = false;         // set by Fight when dealt: the attacker was in the air too (an air kombo)
    bool counter = false;         // set by Fight when dealt: a Kounter (into the other fighter's wind-up)
    std::string air;              // how a body in the air reels from it (Juggle::airReactions id: "arch",
                                  // "flat", "spin", ...); empty = the first one
};

// An attack with Mortal Kombat frame data, fitted onto its clip the way fighting games cut mocap:
// - wind-up (`startup` frames): the slow start of the clip's preparation is cut, and what is left up
//   to the blow plays at most `startupRate` times as fast, so a big wind-up stays readable;
// - the blow (`active` frames) plays a little slower (`activeRate`), so the strike reads;
// - recovery (`recovery` frames): the follow-through plays at `recoveryRate`, holding the extended
//   pose, and the fighter then blends back to its guard instead of fast-forwarding the clip's tail.
struct AttackData {
    std::string id;
    std::string name;
    AnimRef anim;
    int startup = 10;
    int active = 3;
    int recovery = 15;
    double startupRate = 1.5;
    double activeRate = 0.7;
    double recoveryRate = 1.5;
    double travelScale = 1.0;     // how much of the clip's own forward travel the attacker moves
    int hitCancel = -1;           // >= 0: when the blow lands (not blocked), any attack can follow this
                                  // many frames after the live frames (a launcher, to start the juggle)
    HitInfo hit;
    bool special = false;         // a special move (必殺技): from a stick motion; normals cancel into it
    std::string enhanced;         // the attack it becomes when enhanced (擋 during its wind-up, 1 bar)
    bool air = false;             // a jump attack: the body keeps flying while it plays
    std::vector<HitInfo> more;    // further blows of a multi-hit move (each at its own clip time)
    // a short close-up shot on the move's last blow when this is so (MK1 has no Krushing Blows: no
    // extra damage, only the camera): "always", "counter", "punish", "combo", "corner", "lowhp", "air"
    std::string closeup;
    bool invulnStartup = false;   // a wake-up attack: nothing touches it during its wind-up
    // a teleport (MK's vanish): gone from frame vanishFrom to vanishTo of the attack (nothing touches
    // it), then back "behind" the other fighter (turned round) or "above" it
    int vanishFrom = -1;
    int vanishTo = -1;
    std::string reappear;
    bool followJump = false;      // a launcher that lands sends the attacker leaping up after the body
    bool forwardOnly = false;
    bool stopOnHit = false;       // a lunge stops once its (last) blow lands, instead of running on through     // the clip's steps back are left out (a charge that would walk back)
    double dive = 0.0;            // > 0: a jump attack that dives down at this speed (cm/s), e.g. an air special
    int totalFrames() const { return startup + active + recovery; }
    // clip time at frame f of the attack, when it starts at clip time `start` (a string's next
    // attack starts part way into its wind-up; < 0 = from windupStart())
    double clipTimeAt(int frame, double start) const;
    int startupFrom(double start) const;   // wind-up frames when starting at clip time `start`
    double windupStart() const;            // where the clip starts: as late as startupRate allows
};

// One input of a kombo string: the button and direction, the attack it gives, and from which clip
// time of that attack the next input of the string takes over (`cancel`); `start` is where the
// attack's clip begins when it follows the previous one.
struct StringStep {
    std::string input;    // "1", "B1", "D2", ...
    std::string attack;
    double cancel = 1e9;
    double start = -1.0;  // < 0: the attack's own from
};
struct KomboString {
    std::string name;
    std::vector<StringStep> steps;
};

// Knocked down: falls, lies for a while, gets up
struct Knockdown {
    AnimRef fall;
    int fallFrames = 40;
    AnimRef lie;
    int lieFrames = 20;
    AnimRef rise;
    int riseFrames = 40;
};

// Juggled (浮空): the clip plays from `from` up to `air` while the body flies up, holds the `air`
// pose (lying back in the air) until it lands, then plays on from `land` to `to` on the floor, lies
// there for Knockdown::lieFrames and gets up with `rise`.
// A stretch of a clip played over a number of frames
struct TimedAnim {
    AnimRef anim;
    int frames = 12;
};

struct Juggle {
    // the launch (the body folds as it is knocked up), each kind of hit in the air, the fall and the
    // landing. Loaded from "launch", "airReactions", "fall" and "landing"; older data only names a
    // clip with from / air / land / to, and these are made from it.
    TimedAnim launch;
    // the body flying (MK: one soft continuous pose for the whole juggle): played forward as it rises
    // to the apex and on as it falls, each blow a flinch blended over it instead of a new pose
    TimedAnim floating;
    double floatApex = 0.0;       // clip time of the pose at the top of the arc
    bool hasFloat() const { return !floating.anim.clip.empty(); }
    std::map<std::string, TimedAnim> airReactions;
    TimedAnim fall;
    TimedAnim landing;
    std::string clip;
    double from = 0.0;
    double air = 0.5;
    double land = 0.9;
    double to = 1.3;
    int landFrames = 20;
    AnimRef rise;
    int riseFrames = 40;
    double gravity = 1800.0;      // cm/s^2
    double pop = 380.0;           // cm/s up for a hit in the air ...
    double popDecay = 0.85;       // ... times this for each further hit
    double carry = 40.0;          // cm/s away for each hit in the air
    int upFrames = 8;             // a launch goes straight up for this many frames before drifting away
    double relift = 150.0;        // gravity scaling: a hit in the air lifts the hips back up to this ...
    double reliftDrop = 9.0;      // ... less this for each hit before it, until the body can't be reached
    double knockAway = 260.0;     // cm/s a heavy blow or knockdown sends a body in the air flying back
    bool wallBounce = true;       // a body flung into the stage's edge splats and bounces off it
};

// Moving: dashes (F,F / B,B) and jumps (U, UF, UB). A jump clip carries the height itself; it is
// played over `jumpFrames`, off the floor from clip time `takeoff` to `landAt`.
struct Movement {
    AnimRef dash;
    int dashFrames = 20;
    AnimRef backdash;
    int backdashFrames = 22;
    AnimRef jumpUp, jumpForward, jumpBack;
    int jumpFrames = 48;
    double takeoff = 0.2;
    double landAt = 0.8;
    double jumpDistance = 220.0;   // cm a forward or back jump covers
    double jumpSpeed = 850.0;      // cm/s up at takeoff; the height is physics, the clip only the pose
    double jumpGravity = 2400.0;   // cm/s^2
    int landFrames = 4;
};

// A special move: a stick motion (in the fighter's own terms: "B,F", "D,B") then a button
struct Special {
    std::vector<int> motion;      // numpad directions relative to the facing: 6 forward, 4 back, 2 down ...
    std::string button;           // "1" .. "4"
    std::string attack;
};

// A move where both fighters play recorded clips in step (a throw, the fatal blow): the attacker
// plays its clip from `start` for `startup` frames, and if the other fighter is then within
// `range`, the other is put `distance` in front and both play on together; `hits` deal damage at
// those clip times. Out of range, the attacker plays `whiff` instead.
struct Paired {
    AnimRef attacker;
    AnimRef victim;
    double start = 0.0;
    int startup = 7;
    double distance = 130.0;
    double range = 110.0;
    std::vector<std::pair<double, int>> hits;   // clip time, damage
    AnimRef whiff;
    int whiffFrames = 30;
    int vanish = 0;   // the attacker is gone for this many frames first (a kill that drops from the sky)
    bool valid() const { return !attacker.clip.empty(); }
};

class CharacterData {
public:
    std::string id;
    std::string name;
    std::string animFolder;       // where the presenter finds the clips (e.g. /Game/Unleashed_Boxer/Animation/)
    std::string mesh;             // the presenter's character model
    double meshScale = 1.0;       // the presenter draws the model this much bigger or smaller (the fight ignores it)
    std::string base;             // the character whose moves this one borrows ("" = its own moves)
    // parts of the model the presenter leaves out: material names containing any of these words (a
    // hero's own weapon, which the moves it borrows don't use)
    std::vector<std::string> hideMaterials;
    // other looks of the character to pick from (the presenter's; the fight ignores them): another
    // model on the same skeleton, and more of its parts to leave out (its weapon has another name there)
    struct Skin {
        std::string name;
        std::string mesh;
        std::vector<std::string> hideMaterials;   // on top of the character's own
    };
    std::vector<Skin> skins;
    // a model the presenter attaches to the character (a sword in each hand): at a socket of its
    // mesh, with an offset (cm), a turn (pitch, yaw, roll) and a scale
    struct Prop {
        std::string mesh;
        std::string socket;
        double loc[3] = {0, 0, 0};
        double rot[3] = {0, 0, 0};
        double scale = 1.0;
    };
    std::vector<Prop> props;
    int health = 1000;
    double width = 30.0;          // half the pushbox: two fighters never stand closer than the sum
    double hurt = 25.0;           // the body's depth in front of its centre: a blow lands this short of the centre
    double walkForward = 150.0;   // cm/s
    double walkBack = 120.0;
    AnimRef idle, walkF, walkB, crouch, block, crouchBlock;
    std::map<std::string, AttackData> attacks;
    std::map<std::string, std::string> buttons;   // input ("1", "B1", "D2") -> attack id
    std::vector<KomboString> strings;
    std::map<std::string, AnimRef> reactions;     // hit reactions by id: clip played over the hitstun
    Knockdown knockdown;
    Juggle juggle;
    Movement move;
    std::map<std::string, std::string> airButtons;   // "1".."4" -> jump attack id
    std::vector<Special> specials;
    std::vector<Special> airSpecials;                // specials done in the air
    Paired throwForward, throwBack, fatalBlow;
    // the end of a fight (MK): at no health the fighter stands up dazed ("Finish him"); the
    // fatality's input then (a motion + a button, in range) kills; any other blow knocks it out
    Paired fatality;
    std::vector<int> fatalityMotion;
    std::string fatalityButton;
    TimedAnim dazeStart;
    AnimRef dazeLoop;
    TimedAnim koFall;
    // the match's end: the clip the winner plays alone (ISDFightHost::PlayVictoryShot), from `from` to its
    // last pose at `to`, where it slows almost to a stop under "<NAME> WINS" (none: its taunt)
    AnimRef victory;
    std::map<std::string, std::string> airChain;
    std::string wakeupMid, wakeupLow;
    std::string dashAttack;                          // 3 / 4 during a forward dash: a running attack                // attacks out of a knockdown (3/4, down + 3/4)     // in an air kombo after the first hit: "1".."4", "D4" -> attack

    const AttackData* attack(const std::string& id) const;   // nullptr when unknown
    // the attack bound to a button with the stick held a direction ("B1"), falling back to the
    // button alone ("1"); nullptr when the button isn't bound
    const AttackData* attackFor(const std::string& input) const;
};

// "F" -> 6, "B" -> 4, "D" -> 2, "DF" -> 3 ... (numpad notation, facing right); throws std::invalid_argument
int numpad(const std::string& dir);

// Every character, plus the measured clips. Loaded from data/kombat.json (written by hand) and
// data/kombat_clips.json (measured from the clips).
class KombatLibrary {
public:
    static KombatLibrary load(const JsonValue& kombat, const JsonValue& clips);
    static KombatLibrary fromFiles(const std::string& kombatPath, const std::string& clipsPath);

    const CharacterData& character(const std::string& id) const;   // throws std::out_of_range
    const std::map<std::string, CharacterData>& characters() const { return characters_; }
    const ClipInfo& clip(const std::string& name) const;            // throws std::out_of_range
    bool hasClip(const std::string& name) const { return clips_.count(name) != 0; }
    double clipTravel(const AnimRef& a, double from, double to) const;   // forward travel between two clip times
    // problems found in the data (unknown clips or attacks, empty strings); empty when all is well
    std::vector<std::string> validate() const;
private:
    std::map<std::string, ClipInfo> clips_;
    std::map<std::string, CharacterData> characters_;
};

}  // namespace sd::fight
