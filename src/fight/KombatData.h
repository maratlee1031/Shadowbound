#pragma once
#include <cstdint>
#include <map>
#include <set>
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
    bool measures(const std::string& part) const { return ahead_.count(part) != 0; }   // aheadAt knows it
    // cm off the floor of a limb or "pelvis" / "head" (-1 when the clip wasn't measured for it)
    double heightAt(const std::string& part, double t) const;
    // The swing that strikes with `limb` at clip time `blow`: where it sets off (`from`; `blow` itself when not
    // measured) and the share of its path the limb has gone every 1/60 s from there (0 ... 1 at the blow)
    struct Swing {
        double blow = 0.0;
        double from = 0.0;
        std::vector<double> path;
    };
    const Swing* swing(const std::string& limb, double blow) const;
    using Swings = std::map<std::string, std::vector<Swing>>;
    void setSwings(Swings swings) { swings_ = std::move(swings); }
    // When the blow struck with `limb` at clip time `blow` first touches a body standing d cm ahead (middle to
    // middle): `at[i]` for d = near + i * step (KombatLibrary::touchNear, touchStep), < 0 where it never does
    struct Touch {
        double blow = 0.0;
        std::vector<double> at;
    };
    const Touch* touch(const std::string& limb, double blow) const;
    using Touches = std::map<std::string, std::vector<Touch>>;
    void setTouches(Touches touches) { touches_ = std::move(touches); }
private:
    static double sample(const std::vector<double>& v, double t);
    double length_ = 0.0;
    double anchor_ = 0.0;
    std::vector<double> travel_;                       // one value per 1/60 s
    std::map<std::string, std::vector<double>> ahead_;
    std::map<std::string, std::vector<double>> height_;
    Swings swings_;
    Touches touches_;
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
    double setsOff = -1.0;        // clip time the limb sets off for it (< 0: not known) ...
    std::vector<double> path;     // ... and the share of the way it has gone every 1/60 s from there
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
    double reach = 0.0;           // cm the limb is ahead of the attacker's body at contact (from the clip): it
                                  // touches a body whose middle is `reach` + its `hurt` away
    // when the limb touches a body standing d cm away: clip times for d = touchNear + i * touchStep (< 0: never)
    std::vector<double> touchAt;
    double touchNear = 0.0, touchStep = 0.0;
    // the clip time it touches a body `dist` cm away: `time` itself when it isn't measured, or doesn't then
    double touchTime(double dist) const;
    double z = -1.0;              // cm off the floor the limb is at contact (from the clip): a body in the
                                  // air is hit only by a blow at its height
    // cm off the floor where it lands on a body on its feet (where its blood and sparks go): where the limb is,
    // at the attacker's size `scale` and `lift` cm up in a jump, kept on the part of the body the blow's height
    // goes for, and no higher than a crouching body's head
    double landsAt(double scale, double lift, bool crouching) const;
    static constexpr double kCrouchTop = 100.0;
    // the reaction to it when it lands `at` cm off the floor: only a blow that reaches the head snaps the head
    // back, one on the chest or the belly folds the body, whichever way the attack's own `reaction` says
    std::string reactionAt(double at, bool crouching) const;
    static constexpr double kHeadFrom = 125.0;         // cm off the floor: from here up it is the head's
    static constexpr double kCrouchHeadFrom = 85.0;    // ... of a crouching body
    bool counter = false;         // set by Fight when dealt: a Kounter (into the other fighter's wind-up)
    int nextIn = 0;               // set by Fight when dealt: frames till the same attack's next blow (0: its last)
    std::uint32_t swing = 0;      // set by Fight when dealt: the attack it belongs to (a multi-hit one's blows share it)
    bool heavy = false;           // set by Fight when dealt: a heavy blow (a string's last, a special's, a launcher,
                                  // a knockdown, a big one): held longer, the body thrown its whole way
    double drive = -1.0;          // set by Fight when dealt: cm the striking limb went on into the body as it
                                  // struck home, on the contact frame (< 0: not known)
    bool opens = false;           // set by Fight when dealt: other attacks can follow the body it launches
                                  // (FightRules::juggleHits)
    bool faceDown = false;        // how the body flies from it (MK: each move has its own): face up, thrown back,
                                  // or face down, folded over the blow or its legs taken away (Juggle::flight)
};

// An attack with Mortal Kombat frame data, fitted onto its clip the way fighting games cut mocap:
// - wind-up (`startup` frames): the slow start of the clip's preparation is cut, and what is left up
//   to the blow plays at most `startupRate` times as fast (the swing itself: see paced());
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
    HitInfo hit;
    bool special = false;         // a special move (必殺技): from a stick motion; normals cancel into it
    bool air = false;             // a jump attack: the body keeps flying while it plays
    std::vector<HitInfo> more;    // further blows of a multi-hit move (each at its own clip time)
    bool closeup = false;         // its last blow gets a short close-up shot (an enhanced special; a string that lands whole always does)
    bool invulnStartup = false;   // a wake-up attack: nothing touches it during its wind-up
    bool guardStartup = false;    // a shield held out during its wind-up: a blow a standing guard would block is
                                  // blocked on it, and the attack goes on (a low one still gets through)
    // a teleport (MK's vanish): gone from frame vanishFrom to vanishTo of the attack (nothing touches
    // it), then back "behind" the other fighter (turned round) or "above" it
    int vanishFrom = -1;
    int vanishTo = -1;
    std::string reappear;
    bool forwardOnly = false;     // the clip's steps back are left out (a charge that would walk back)
    bool stopOnHit = false;       // a lunge stops once its (last) blow lands, instead of running on through
    double dive = 0.0;            // > 0: a jump attack that dives down at this speed (cm/s), e.g. an air special
    int totalFrames() const { return startup + active + recovery; }
    // clip time at frame f of the attack, when it starts at clip time `start` (a string's next
    // attack starts part way into its wind-up; < 0 = from windupStart())
    double clipTimeAt(int frame, double start) const;
    // wind-up frames when starting at clip time `start`: what is left of the clip up to the blow, at its
    // own pace, but kLeastSwing at least (a piece that starts right at its blow is played slower)
    int startupFrom(double start) const;
    static constexpr int kLeastSwing = 10;
    // A blade crosses its whole arc in a frame or two of many a clip, faster than an eye follows. Here the
    // swing gets kSwingFrames, gathering speed into the blow (the share of its path gone after a part u of
    // its frames: u^kSnap), the time taken from the pose drawn back before it, so no blow comes a frame
    // later. `t`: clip time at an even pace; the wind-up: `frames` from clip time `from`
    double paced(double t, double from, int frames) const;
    static constexpr int kSwingFrames = 4;
    static constexpr double kSnap = 2.0;
    static constexpr double kStrikeRate = 1.85;    // any swing is played this much faster than the clip's own, the
                                                  // pose drawn back before it held the longer (it reads as power)
    static constexpr double kSwingShare = 0.75;   // ... but never more than this share of the time since the last blow
    static constexpr double kDrawRate = 2.0;      // ... nor the drawing back played faster than this, unless that leaves
    static constexpr int kLeastFrames = 3;        //     the swing fewer frames than these (with the blur, 3 still read as one move)
    double windupStart() const;            // where the clip starts: as late as startupRate allows
    // A body that stands nearer than the limb's full reach is touched before the clip's blow (a thrust's tip
    // gets there early, a sweep crosses it on the way): the blow is shown landing there, this much clip time
    // before `hit.time` (kMostLead at most: before that it is the wind-up)
    double touchLead(double dist) const;
    static constexpr double kMostLead = 0.15;
    // A blade's blow measured landing low on a body (a clip made for a smaller foe, or a deep lunge) is aimed
    // higher: the upper body turns up about the waist this many degrees at clip time `t`, so the blade reaches
    // the part of the body its height goes for. It grows over the swing into the blow, holds a moment, and goes
    // as the move winds down. 0 for a fist or a foot, a low or an overhead blow, a jump's, or one high enough
    double aimAt(double t) const;
    double stature = 1.0;                        // the attacker's (CharacterData::stature)
    static constexpr double kMostAim = 20.0;     // degrees
    static constexpr double kAimWaist = 90.0;    // cm off the floor the upper body turns about
    static constexpr double kAimMid = 110.0;     // cm off the floor a mid blow's blade is aimed at
    static constexpr double kAimHigh = 130.0;    // ... and a high one's
private:
    double evenTimeAt(int frame) const;    // clip time `frame` frames after the blow, at an even pace
};

// Down on the floor: lies for a while, gets up (the way down is the flight, see Juggle)
struct Knockdown {
    AnimRef lie;
    int lieFrames = 20;
    AnimRef rise;
    int riseFrames = 40;
};

// A stretch of a clip played over a number of frames
struct TimedAnim {
    AnimRef anim;
    int frames = 12;
};

// How a body knocked off its feet flies, lands and gets up again (MK): on the way up the hips lead and the
// head and the limbs hang behind them, an upside-down U; on the way down they trail above the hips, a U, and
// the hips touch the floor first. It never turns over. Off the floor at clip time `from`, down at `land`; a
// low, short flight comes into the clip later (it has no time to hang), a long one is slowed down to fit
struct BodyFlight {
    std::string clip;
    double from = 0.0;
    double land = 0.9;
    AnimRef landing;              // on the floor: the rest of that clip, up to `to`, or a clip of its own
    int landFrames = 20;
    AnimRef rise;
    int riseFrames = 40;
};

struct Juggle {
    BodyFlight faceUp, faceDown;
    const BodyFlight& flight(bool down) const { return down ? faceDown : faceUp; }
    double gravity = 1800.0;      // cm/s^2
    double knockAway = 400.0;     // cm/s it flies back at most (how far: FightRules::landApart)
};

// A jump's clip: off the floor from clip time `takeoff` to `landAt`. A flip (MK's forward and back jumps) turns over
// evenly all the way; any other is shown by how high the body is.
struct JumpClip : AnimRef {
    double takeoff = 0.2;
    double landAt = 0.8;
    bool flip = false;
};

// Moving: dashes (F,F / B,B) and jumps (U, UF, UB). A jump clip carries the height itself; it is
// played over `jumpFrames`.
struct Movement {
    AnimRef dash;
    int dashFrames = 20;
    AnimRef backdash;
    int backdashFrames = 22;
    JumpClip jumpUp, jumpForward, jumpBack;
    int jumpFrames = 48;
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

// A move where both fighters play recorded clips in step (a throw, an execution): the attacker
// plays its clip from `start` for `startup` frames, and if the other fighter is then within
// `range`, the other is put `distance` in front and both play on together; `hits` deal damage at
// those clip times. Out of range, the attacker plays `whiff` instead.
struct Paired {
    AnimRef attacker;
    AnimRef victim;
    AnimRef reach;                // what the attacker does until the grab, when not its own clip from `start` on: all
                                  // who blink behind the other set off alike, so the blur they leave looks the same
    double start = 0.0;
    int startup = 7;
    double distance = 130.0;
    double range = 110.0;
    std::vector<std::pair<double, int>> hits;   // clip time, damage
    std::vector<bool> cuts;       // each of them: dealt with a blade, for certain (else it is seen from what moves)
    AnimRef whiff;                // (none needed for a string's ender: it never misses)
    int whiffFrames = 30;
    int vanish = 0;   // the attacker is gone for this many frames first (a kill that drops from the sky)
    bool fromBehind = false;   // recorded on the victim's back: it stands turned away from the attacker
    double behindAt = -1.0;    // >= 0: once it takes, the attacker is gone for `vanish` frames and then stands behind
                               // the victim, which never turned round, its clip at this time
    double fling = 1.0;        // the victim's way along the floor from clip time `flingFrom` on, times this: a body
    double flingFrom = 0.0;    // the recording throws across the whole stage lands nearer
    double flingStill = -1.0;  // till this clip time it stays where it is (a recording may have it far off from one frame to the next)
    std::vector<std::pair<double, int>> whips;   // {clip time, frames}: the recording has the victim in another pose from one
                                                 // frame to the next there; it is thrown round into it instead, in so many
    bool twoHanded = false;    // the attacker's shield is put away for it: both hands on the sword
    bool valid() const { return !attacker.clip.empty(); }
    double flung(double t) const { return t < flingFrom ? 1.0 : t < flingStill ? 0.0 : fling; }   // how much of its recorded way the victim goes then
    int framesFrom(double t) const;   // what is left of it at clip time t, till both are done with it
};

// One input of a kombo string: the button and direction, the attack it gives; `start` is where the
// attack's clip begins when it follows the previous one. (When it follows: FightRules::stringHold.) Left
// out, it is FightRules::stringSwing frames before the blow.
struct StringStep {
    std::string input;    // "1", "B1", "D2", ...
    std::string attack;
    double start = -1.0;  // (the first step's stays < 0: the attack from its windupStart)
};
// What a string gives when the whole of it lands, once a round each: a close-up shot of its last blow, or
// an ender, a move for two that its last blow goes on into
struct KomboString {
    std::string name;
    std::vector<StringStep> steps;
    bool closeup = false;
    Paired ender;
};

// A throw broken off by the one it took hold of: each plays its own clip, and both are pushed apart
struct ThrowBreak {
    AnimRef attacker, victim;     // (no clip: the guard)
    int frames = 30;
    double push = 60.0;           // cm each goes back
};

class CharacterData {
public:
    std::string id;
    std::string name;
    std::string animFolder;       // where the presenter finds the clips (e.g. /Game/Unleashed_Boxer/Animation/)
    std::string mesh;             // the presenter's character model
    // a model on other bones (the UE5 mannequin's) the presenter shows in place of `mesh`, which then plays the
    // clips unseen: posed from it through the IK retargeter at `retargeter` ("" = `mesh` shows itself)
    std::string model;
    std::string retargeter;
    double stature = 1.0;         // how tall the model stands in a clip, against the body the clips were measured on:
                                  // a shorter one's blade comes lower, and is aimed up more (AttackData::aimAt)
    double meshScale = 1.0;       // the presenter draws the model this much bigger or smaller (the fight ignores it)
    bool cloth = false;           // the presenter lets the model's loose cloth (a coat) swing by itself
    std::string base;             // the character whose moves this one borrows ("" = its own moves)
    // parts of the model the presenter leaves out: material names containing any of these words (a
    // hero's own weapon, which the moves it borrows don't use)
    std::vector<std::string> hideMaterials;
    // models worn over the body, which move with its bones (hair, a hat: a body sold in pieces)
    std::vector<std::string> wear;
    bool selectable = true;       // false: the select screen leaves the character out
    // a model the presenter attaches to the character (a sword in each hand): at a socket of its
    // mesh, with an offset (cm), a turn (pitch, yaw, roll) and a scale. With `material` it is drawn in
    // the character's own material whose name contains one of these words (a shield of the sword's ice), or
    // in the one at this path ("/Game/...")
    struct Prop {
        std::string mesh;
        std::string socket;
        double loc[3] = {0, 0, 0};
        double rot[3] = {0, 0, 0};
        double scale = 1.0;
        std::vector<std::string> material;
        std::string hold;      // "fist": in the fist of the hand `socket` names, its +X out past the thumb, its +Z the
                               // way the knuckles point; "forearm": strapped on the forearm `socket` names, its +X
                               // towards the wrist, its +Z out of the back of the arm. Worked out from the model's
                               // own hand, whatever its bones' axes; loc and rot then move it from there
        // a weapon for both hands: its grip's two ends on the model, the pommel's and the guard's (both zero: one hand)
        double pommel[3] = {0, 0, 0};
        double guard[3] = {0, 0, 0};
        // one for one hand, but for the clips that hold it in both (Paired::twoHanded): it is then moved so far (cm) down
        // through the right fist, and so much of its grip is below that fist, for the left one
        double down = 0.0;
        double below = 0.0;
    };
    std::vector<Prop> props;
    int health = 1000;
    double width = 30.0;          // half the pushbox: two fighters never stand closer than the sum
    double hurt = 25.0;           // the body's depth in front of its centre: a blow lands this short of the centre
    double walkForward = 150.0;   // cm/s
    double walkBack = 120.0;
    // what it is better at than the others: a guard that is hard to move (the share of a blocked blow's push it takes)
    // and easy to time (FightRules::perfectBlock, its own), hands back sooner (FightRules::stringRecovery, its own)
    double guardPush = 1.0;
    int guardQuick = 0;           // ... and frames a blocked blow holds it less
    int perfectBlock = 6;
    int stringRecovery = 18;
    double lunge = 0.0;           // cm its attacks step in over their wind-up (FightRules::lunge, or its own)
    AnimRef idle, walkF, walkB, crouch, block, crouchBlock;
    std::map<std::string, AttackData> attacks;
    std::map<std::string, std::string> buttons;   // input ("1", "B1", "D2") -> attack id
    std::vector<KomboString> strings;
    // hit reactions by id: clip played over the hitstun. "side_l" / "side_r": a blow to the head's left /
    // right, which throws it to the other side; "body_l" / "body_r": one to the ribs on that side;
    // "low_l" / "low_r": the leg on that side gives way
    std::map<std::string, AnimRef> reactions;
    Knockdown knockdown;
    Juggle juggle;
    Movement move;
    std::map<std::string, std::string> airButtons;   // "1".."4" -> jump attack id
    std::vector<Special> specials;
    std::vector<Special> airSpecials;                // specials done in the air
    Paired throwForward, throwBack;
    ThrowBreak throwBreak;
    // the end of a round: at no health the fighter stands up dazed, and the other one executes it (button 3),
    // with another of its executions each time in a match. One who has none just knocks the other out
    std::vector<Paired> executions;
    TimedAnim dazeStart;
    AnimRef dazeLoop;
    TimedAnim koFall;
    std::string wakeupMid, wakeupLow;                // attacks out of a knockdown (3 / 4, down + 3 / 4)
    std::string dashAttack;                          // 3 / 4 during a forward dash: a running attack

    const AttackData* attack(const std::string& id) const;   // nullptr when unknown
    // how this body takes a blow: its own reaction to it, or a plainer one where it has none (the blow is
    // the other fighter's, and names the reaction it was made for)
    // A light blow (not HitInfo::heavy) takes the plainer "<id>_light" where the body has one.
    const AnimRef& reaction(const std::string& id, bool heavy = true) const;
    // the attack bound to a button with the stick held a direction ("B1"), falling back to the
    // button alone ("1"); nullptr when the button isn't bound
    const AttackData* attackFor(const std::string& input) const;
    // every clip a fight of its can play, its own and those it puts the other fighter through (a presenter has them
    // all ready before the fight: one read from the disk as it is first played holds the picture up)
    std::set<std::string> clips() const;
};

// "F" -> 6, "B" -> 4, "D" -> 2, "DF" -> 3 ... (numpad notation, facing right); throws std::invalid_argument
int numpad(const std::string& dir);

// What the whole fight allows ("rules" in kombat.json)
struct FightRules {
    // MK11's juggles: a launched body can be hit again as it comes down, by attacks from the ground, but by
    // `juggleHits` of them at most: the last one knocks it down. And not every launcher allows it: only one
    // that cost something does, the last blow of a string or an enhanced special (AttackState::opensJuggle).
    // After any other the body can't be touched till it is up again. 0: a launcher only knocks down.
    // A blow in a juggle comes when the body is down at the attacker's head (MK1: about every 30 frames); it
    // arches the body again and carries it for `juggleBeat` frames.
    int juggleHits = 3;
    // a boost (a bar of meter): so much more damage dealt for each stack (two at most), for so many frames
    double boostPower = 0.10;
    int boostFrames = 600;
    int juggleBeat = 32;
    // a perfect block: the block pressed (afresh, not mashed) this many frames or fewer before the blow lands.
    // It pushes nobody back, and the one who blocked is free at once
    int perfectBlock = 6;
    // a throw can be broken off this many frames after the grab, by pressing throw as well
    int throwEscape = 12;
    // the beat of a kombo, as MK1 has it (measured frame by frame on Kenshi's and Liu Kang's move lists:
    // blows 22-28 frames apart, up to 45 for a big one): the blow is held out for `stringHold` frames
    // (its hit stop included), where the eye reads it, and then the next attack comes round in one movement,
    // up to `stringSwing` frames of it at the clip's own pace (`stringLast` for the string's last blow, the
    // heavy one). Nothing stands still in the wind-up;
    // `stringCoil` (`specialCoil` before a special) would be frames to wait there.
    int stringHold = 12;
    int stringSwing = 12;
    int stringLast = 16;
    int stringCoil = 0;
    int specialCoil = 0;
    // a blow a string goes on from recovers, and holds a blocking fighter, no sooner than this (MK1's jab:
    // 18 frames of recovery)
    int stringRecovery = 18;
    // a body knocked off its feet comes down `landApart` cm from the attacker, wherever the attacker's
    // own move still carries it: within reach of a step and a blow. It always flies `leastFlight` cm back.
    // One that no blow can follow is knocked right away, as MK11's are: it comes down `knockApart` cm off (not one
    // whose legs were swept away), and flies up at `knockUp` cm/s if the blow has no `launch` of its own
    double landApart = 165.0;
    double leastFlight = 50.0;
    double knockApart = 300.0;
    double knockUp = 760.0;
    // how far a blow moves the two of them, as MK11 has it (measured on its matches, the camera's own movement
    // taken out: the body is driven back 50-90 cm by every blow of a string, the attacker comes 60-90 cm forward).
    // A blow drives the body back `knockBase` cm and `knockShare` of the push it is written with;
    // one that is written to push next to nothing (the first blows of a multi-hit move) stays as it is
    double knockBase = 0.0;
    double knockShare = 1.0;
    double knocked(const HitInfo& hit) const;
    // an attack comes `lunge` cm further forward than its clip over its wind-up, fast at first, up to where its
    // blow reaches the other fighter
    // (a character's own `lunge` instead: one with no weapon steps in further)
    double lunge = 0.0;
    // MK: a blow leaves its attacker free only this many frames before the body it hit, fewer than any attack
    // takes to land. So nothing but a string, a special or a juggle goes on from a blow; the same press
    // again and again can always be guarded. (A Kounter gives its extra frames on top.)
    int hitAdvantage = 5;
    // for this many frames after a blow no new attack comes forward: the knockback of blow after blow adds up,
    // till they fall short
    int lungeAgain = 40;
    // three attacks pressed one after the other (a new one no later than `inARow` frames after the last) leave the
    // fighter stiff: the third is over this many frames later, unless its string goes on
    int stiffAfterThree = 0;
    int inARow = 14;
};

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
    const FightRules& rules() const { return rules_; }
    double clipTravel(const AnimRef& a, double from, double to) const;   // forward travel between two clip times
    // problems found in the data (unknown clips or attacks, empty strings); empty when all is well
    std::vector<std::string> validate() const;
private:
    // gives the blow its touch times; returns how far (middle to middle) it touches a body at most (0: not measured)
    double touchOf(HitInfo& hit, const ClipInfo::Touch* touch) const;
    std::map<std::string, ClipInfo> clips_;
    std::map<std::string, CharacterData> characters_;
    FightRules rules_;
    double touchNear_ = 20.0, touchStep_ = 5.0;   // the distances the touch times are measured for (cm) ...
    double touchBody_ = 24.0;                      // ... and how near its middle a body is touched
};

}  // namespace sd::fight
