#include "fight/MoveGuide.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <utility>

#include "fight/Fight.h"
#include "fight/KombatData.h"

namespace sd::fight {

namespace {

// the pace of a lesson's moments, in fight frames (a special's motion must be made within
// Fighter::kMotionFrames, an enhancing 擋 within AttackState::kEnhanceWindow of the wind-up)
constexpr int kLead = 10;        // let go before the move starts
constexpr int kDirection = 6;    // each direction of a motion
constexpr int kPress = 7;        // a button held
constexpr int kHeld = 45;        // a guard or a crouch held
constexpr int kTail = 40;        // let go after the last press, while the move plays out
constexpr int kJustNow = 10;     // a boost counts as just done for so many frames
constexpr int kKomboFrames = 600;   // a string played in a fight to find its beat gives up after this

std::uint8_t buttonBit(char b) {
    switch (b) {
    case '1': return kButton1;
    case '2': return kButton2;
    case '3': return kButton3;
    case '4': return kButton4;
    default: return 0;
    }
}

// a button input of the data ("1", "F2", "D4") as a press: its direction and its button
PressPart partFor(const std::string& input) {
    PressPart p;
    if (input.empty()) return p;
    p.buttons = buttonBit(input.back());
    const std::string dir = input.substr(0, input.size() - 1);
    p.dir = dir.empty() ? 5 : numpad(dir);
    return p;
}

// the stick and buttons in screen terms, for a fighter facing `facing`
FrameInput toInput(int dir, std::uint8_t held, int facing) {
    FrameInput in;
    const int col = (dir - 1) % 3;   // 0 back, 1 neither, 2 forward
    const int row = (dir - 1) / 3;   // 0 down, 1 neither, 2 up
    in.x = (col - 1) * (facing >= 0 ? 1 : -1);
    in.y = row - 1;
    in.held = held;
    return in;
}

// ---- what each kind of lesson looks for

class AttackGoal : public LessonGoal {
public:
    explicit AttackGoal(std::string id) : id_(std::move(id)) {}
    bool reachedBy(const Fighter& f) const override {
        const AttackData* a = f.currentAttack();
        return a && a->id == id_;
    }
private:
    std::string id_;
};

// doing something that is a state of its own ("jump", "dash")
class StateGoal : public LessonGoal {
public:
    explicit StateGoal(std::string state) : state_(std::move(state)) {}
    bool reachedBy(const Fighter& f) const override { return f.stateName() == state_; }
private:
    std::string state_;
};

// going forward or back on its feet
class WalkGoal : public LessonGoal {
public:
    explicit WalkGoal(bool back) : back_(back) {}
    bool reachedBy(const Fighter& f) const override {
        return f.canAct() && !f.crouching() && !f.airborne() && f.stickForward() == (back_ ? -1 : 1);
    }
private:
    bool back_;
};

class CrouchGoal : public LessonGoal {
public:
    bool reachedBy(const Fighter& f) const override { return f.canAct() && f.crouching() && !f.blocking(); }
};

// a blow caught on the guard, standing or crouched
class GuardGoal : public LessonGoal {
public:
    explicit GuardGoal(bool low) : low_(low) {}
    bool reachedBy(const Fighter& f) const override { return f.blocking() && !f.canAct() && f.crouching() == low_; }
private:
    bool low_;
};

// a blow caught on a guard that went up only just before it
class PerfectGoal : public LessonGoal {
public:
    bool reachedBy(const Fighter& f) const override { return f.sincePerfect() < kJustNow; }
};

class ThrowGoal : public LessonGoal {
public:
    explicit ThrowGoal(bool back) : back_(back) {}
    bool reachedBy(const Fighter& f) const override {
        return std::strcmp(f.stateName(), "throw") == 0 && (f.stickForward() < 0) == back_;
    }
private:
    bool back_;
};

class ExecutionGoal : public LessonGoal {
public:
    explicit ExecutionGoal(std::size_t which) : which_(which) {}
    bool reachedBy(const Fighter& f) const override {
        const Paired* p = f.paired();
        return p && p->attacker.clip == f.data().executions[which_].attacker.clip && f.opponent() && f.opponent()->pairedVictim();
    }
private:
    std::size_t which_;
};

class BoostGoal : public LessonGoal {
public:
    bool reachedBy(const Fighter& f) const override {
        return f.boostStacks() > 0 && f.boostLeft() > f.lib().rules().boostFrames - kJustNow;
    }
};

}  // namespace

// ---------------------------------------------------------------- MoveLesson

int MoveLesson::frames() const {
    int n = 0;
    for (const PressMoment& m : moments) n += m.frames;
    return n;
}

int MoveLesson::pressFrames() const {
    int n = 0, end = 0;
    for (const PressMoment& m : moments) {
        n += m.frames;
        if (m.part >= 0 || m.held != 0 || m.dir != 5) end = n;
    }
    return end;
}

const PressMoment* MoveLesson::momentAt(int frame) const {
    if (frame < 0) return nullptr;
    for (const PressMoment& m : moments) {
        if (frame < m.frames) return &m;
        frame -= m.frames;
    }
    return nullptr;
}

FrameInput MoveLesson::inputAt(int frame, int facing) const {
    const PressMoment* m = momentAt(frame);
    return m ? toInput(m->dir, m->held, facing) : FrameInput{};
}

const char* MoveLesson::heading(Kind kind) {
    switch (kind) {
    case Kind::Movement: return "Movement";
    case Kind::Defence: return "Defence";
    case Kind::Boost: return "Power Up";
    case Kind::Execution: return "Executions";
    case Kind::Special: return "Specials";
    case Kind::Kombo: return "Kombos";
    case Kind::Throw: return "Throws";
    case Kind::Dash: return "Dash Attack";
    case Kind::Jump: return "Jump Attacks";
    case Kind::Basic: return "Attacks";
    }
    return "";
}

// ---------------------------------------------------------------- MoveGuide

MoveGuide::MoveGuide(const KombatLibrary& lib, const std::string& character)
    : lib_(lib), ch_(lib.character(character)), id_(character) {
    addMovement();
    addDefence();
    addBasics();
    addPaired();
    addJumps();
    addDash();
    addKombos();
    addSpecials();
    addBoost();
    addExecutions();
}

MoveLesson& MoveGuide::add(MoveLesson::Kind kind, const std::string& title, std::shared_ptr<const LessonGoal> goal) {
    MoveLesson l;
    l.kind = kind;
    l.title = title;
    l.goal_ = std::move(goal);
    l.moments.push_back({5, 0, kLead, -1});
    lessons_.push_back(l);
    return lessons_.back();
}

MoveLesson& MoveGuide::addPress(MoveLesson::Kind kind, const std::string& title, std::shared_ptr<const LessonGoal> goal, PressPart press, int frames) {
    MoveLesson& l = add(kind, title, std::move(goal));
    l.notation.push_back(press);
    l.moments.push_back({press.dir, press.buttons, frames, 0});
    l.moments.push_back({5, 0, kTail, -1});
    return l;
}

MoveLesson MoveGuide::walking(bool back) {
    MoveLesson l;
    l.kind = MoveLesson::Kind::Movement;
    l.title = back ? "Walk Back" : "Walk Forward";
    l.goal_ = std::make_shared<WalkGoal>(back);
    const int dir = back ? 4 : 6;
    l.notation.push_back({dir, 0});
    l.moments.push_back({dir, 0, kHeld, 0});
    l.moments.push_back({5, 0, kTail, -1});
    return l;
}

const MoveLesson* MoveGuide::lesson(MoveLesson::Kind kind, const std::string& title) const {
    for (const MoveLesson& l : lessons_)
        if (l.kind == kind && (title.empty() || l.title == title)) return &l;
    return nullptr;
}

std::vector<CourseStep> MoveGuide::course() const {
    using Kind = MoveLesson::Kind;
    std::vector<CourseStep> steps;
    steps.push_back({walking(false), 1, "Go to your opponent: your blows only reach from close up"});
    steps.push_back({walking(true), 1, "Get out of reach"});
    auto take = [&](Kind kind, const char* title, int times, const char* why, const char* name = nullptr) {
        if (const MoveLesson* l = lesson(kind, title)) {
            steps.push_back({*l, times, why});
            if (name) steps.back().lesson.title = name;
        }
    };
    take(Kind::Movement, "Jump", 1, "Straight up, over low blows");
    take(Kind::Movement, "Jump Forward", 2, "Up and forward at the same time: over your opponent");
    take(Kind::Movement, "Crouch", 1, "Hold it down: high blows go over your head");
    take(Kind::Movement, "Dash Forward", 1, "Twice, quickly: the fastest way in");
    // the plain punch and kick, whatever this character calls them
    for (const std::uint8_t button : {kButton1, kButton3})
        for (const MoveLesson& l : lessons_)
            if (l.kind == Kind::Basic && l.notation.size() == 1 && l.notation[0].dir == 5 && l.notation[0].buttons == button) {
                steps.push_back({l, 2, button == kButton1 ? "Quick, and safe to try first" : "Slower than a punch, but it reaches further"});
                steps.back().lesson.title = button == kButton1 ? "Punch" : "Kick";
                break;
            }
    take(Kind::Defence, "Block", 2, "Your opponent attacks now. Hold the button: a blocked blow hardly hurts");
    take(Kind::Defence, "Crouch Block", 2, "Low blows get under a standing guard: crouch and hold it");
    take(Kind::Throw, "Throw", 1, "Up close. It goes through any guard: for those who only block");
    return steps;
}

void MoveGuide::addMovement() {
    using Kind = MoveLesson::Kind;
    addPress(Kind::Movement, "Jump", std::make_shared<StateGoal>("jump"), {8, 0}, kDirection);
    addPress(Kind::Movement, "Jump Forward", std::make_shared<StateGoal>("jump"), {9, 0}, kDirection);
    addPress(Kind::Movement, "Crouch", std::make_shared<CrouchGoal>(), {2, 0}, kHeld);
    for (const bool back : {false, true}) {
        if ((back ? ch_.move.backdash : ch_.move.dash).clip.empty()) continue;
        // the stick the same way twice, let go between
        MoveLesson& l = add(Kind::Movement, back ? "Dash Back" : "Dash Forward", std::make_shared<StateGoal>(back ? "backdash" : "dash"));
        const int dir = back ? 4 : 6;
        l.notation = {{dir, 0}, {dir, 0}};
        l.moments.push_back({dir, 0, 4, 0});
        l.moments.push_back({5, 0, 3, -1});
        l.moments.push_back({dir, 0, kDirection, 1});
        l.moments.push_back({5, 0, kTail, -1});
    }
}

void MoveGuide::addDefence() {
    for (const bool low : {false, true}) {
        MoveLesson& l = addPress(MoveLesson::Kind::Defence, low ? "Crouch Block" : "Block", std::make_shared<GuardGoal>(low), {low ? 2 : 5, kBlock}, kHeld);
        l.needs.blow = low ? "D3" : "1";
    }
    using When = MoveLesson::Needs::When;
    auto timed = [this](const std::string& title, std::shared_ptr<const LessonGoal> goal, PressPart press, const char* blow, When when) {
        MoveLesson& l = addPress(MoveLesson::Kind::Defence, title, std::move(goal), press, kPress);
        l.needs.blow = blow;
        l.needs.when = when;
    };
    timed("Perfect Block", std::make_shared<PerfectGoal>(), {5, kBlock}, "1", When::BlowComes);
    timed("Throw Escape", std::make_shared<StateGoal>("throw_break"), {5, kThrow}, "T", When::Grabbed);
    // up from the floor with a blow, in place of only getting up
    if (ch_.attack(ch_.wakeupMid)) timed("Wake-Up Attack", std::make_shared<AttackGoal>(ch_.wakeupMid), {5, kButton3}, "D4", When::Down);
    if (ch_.attack(ch_.wakeupLow)) timed("Low Wake-Up Attack", std::make_shared<AttackGoal>(ch_.wakeupLow), {2, kButton3}, "D4", When::Down);
}

void MoveGuide::addExecutions() {
    for (std::size_t i = 0; i < ch_.executions.size(); ++i) {
        MoveLesson& l = add(MoveLesson::Kind::Execution, "Execution " + std::to_string(i + 1), std::make_shared<ExecutionGoal>(i));
        l.needs.execution = static_cast<int>(i);
        l.notation.push_back({5, Fighter::kExecutionButton});
        l.moments.push_back({5, Fighter::kExecutionButton, kPress, 0});
        l.moments.push_back({5, 0, kTail, -1});
    }
}

void MoveGuide::addBoost() {
    addPress(MoveLesson::Kind::Boost, "Power Up", std::make_shared<BoostGoal>(), {5, kSuper}, kPress).needs.meter = true;
}

void MoveGuide::addSpecials() {
    std::vector<Special> specials(ch_.specials.begin(), ch_.specials.end());
    std::stable_sort(specials.begin(), specials.end(), [](const Special& a, const Special& b) { return a.motion.size() < b.motion.size(); });
    for (const Special& s : specials) {
        const AttackData* a = ch_.attack(s.attack);
        if (!a || s.motion.empty()) continue;
        // the motion, a direction at a time, then the button with the stick still on the last of it
        auto motion = [&](MoveLesson& l) {
            const std::vector<int>& dirs = s.motion;
            for (std::size_t i = 0; i < dirs.size(); ++i) {
                l.notation.push_back({dirs[i], 0});
                l.moments.push_back({dirs[i], 0, kDirection, static_cast<int>(i)});
            }
            l.notation.push_back({5, buttonBit(s.button.empty() ? '0' : s.button[0])});
            return dirs.back();
        };
        MoveLesson& plain = add(MoveLesson::Kind::Special, titleFor(a->id, s.button), std::make_shared<AttackGoal>(a->id));
        const int last = motion(plain);
        plain.moments.push_back({last, plain.notation.back().buttons, kPress, static_cast<int>(plain.notation.size()) - 1});
        plain.moments.push_back({5, 0, kTail, -1});
    }
}

void MoveGuide::addKombos() {
    // the short ones first, and numbered so
    std::vector<KomboString> strings(ch_.strings.begin(), ch_.strings.end());
    std::stable_sort(strings.begin(), strings.end(), [](const KomboString& a, const KomboString& b) { return a.steps.size() < b.steps.size(); });
    int n = 0;
    for (const KomboString& s : strings) {
        ++n;
        if (s.steps.empty()) continue;
        const std::vector<int> beats = komboBeats(s);
        if (beats.size() < s.steps.size()) continue;   // it doesn't come out as written: not taught
        MoveLesson& l = add(MoveLesson::Kind::Kombo, "Kombo " + std::to_string(n), std::make_shared<AttackGoal>(s.steps.back().attack));
        int at = kLead;   // the frame the moments so far end on (add() let go for kLead, the first beat)
        for (std::size_t i = 0; i < s.steps.size(); ++i) {
            const PressPart p = partFor(s.steps[i].input);
            l.notation.push_back(p);
            if (beats[i] > at) l.moments.push_back({5, 0, beats[i] - at, -1});
            const int until = i + 1 < s.steps.size() ? beats[i + 1] - 1 : beats[i] + kPress;
            const int held = std::max(1, std::min(kPress, until - beats[i]));
            l.moments.push_back({p.dir, p.buttons, held, static_cast<int>(i)});
            at = beats[i] + held;
        }
        l.moments.push_back({5, 0, kTail, -1});
    }
}

// the string played in a fight: its first button on frame kLead, each next one as the attack before it
// comes out (a press before then would wait in the buffer, and could be gone by the time it is wanted)
std::vector<int> MoveGuide::komboBeats(const KomboString& s) const {
    Fight fight(lib_, id_, id_, kDistance);
    std::vector<int> beats{kLead};
    for (int frame = 0; frame < kKomboFrames; ++frame) {
        const std::size_t step = beats.size() - 1;
        FrameInput in;
        if (frame >= beats[step] && frame < beats[step] + kPress) {
            const PressPart p = partFor(s.steps[step].input);
            in = toInput(p.dir, p.buttons, fight.fighter(0).facing());
        }
        fight.step(in, FrameInput{});
        const AttackData* a = fight.fighter(0).currentAttack();
        if (frame > beats[step] && a && a->id == s.steps[step].attack) {
            if (step + 1 == s.steps.size()) return beats;
            // its own button let go first, so the next one is a fresh press
            beats.push_back(std::max(frame + 2, beats[step] + kPress + 1));
        }
    }
    beats.pop_back();
    return beats;
}

void MoveGuide::addPaired() {
    for (bool back : {false, true}) {
        if (!(back ? ch_.throwBack : ch_.throwForward).valid()) continue;
        MoveLesson& l = add(MoveLesson::Kind::Throw, back ? "Back Throw" : "Throw", std::make_shared<ThrowGoal>(back));
        l.needs.close = true;
        if (back) l.moments.push_back({4, 0, kDirection, 0});
        l.notation.push_back({back ? 4 : 5, kThrow});
        l.moments.push_back({back ? 4 : 5, kThrow, kPress, 0});
        l.moments.push_back({5, 0, kTail, -1});
    }
}

void MoveGuide::addDash() {
    const AttackData* a = ch_.attack(ch_.dashAttack);
    if (!a) return;
    // forward twice, let go between, then a kick while it runs
    MoveLesson& l = add(MoveLesson::Kind::Dash, titleFor(a->id, "3"), std::make_shared<AttackGoal>(a->id));
    l.notation = {{6, 0}, {6, 0}, {5, kButton3}};
    l.moments.push_back({6, 0, 4, 0});
    l.moments.push_back({5, 0, 3, -1});
    l.moments.push_back({6, 0, kDirection, 1});
    l.moments.push_back({5, kButton3, kPress, 2});
    l.moments.push_back({5, 0, kTail, -1});
}

void MoveGuide::addJumps() {
    // one lesson an attack (the buttons often share one): up, then the button near the top of the jump
    std::vector<std::string> taught;
    for (const auto& [button, id] : ch_.airButtons) {
        const AttackData* a = ch_.attack(id);
        if (!a || std::find(taught.begin(), taught.end(), id) != taught.end()) continue;
        taught.push_back(id);
        MoveLesson& l = add(MoveLesson::Kind::Jump, titleFor(id, button), std::make_shared<AttackGoal>(id));
        l.notation = {{8, 0}, {5, buttonBit(button.back())}};
        l.moments.push_back({8, 0, kDirection, 0});
        l.moments.push_back({5, 0, 12, -1});
        l.moments.push_back({5, buttonBit(button.back()), kPress, 1});
        l.moments.push_back({5, 0, kTail, -1});
    }
}

void MoveGuide::addBasics() {
    // the plain buttons first, then down, forward and back with them
    auto order = [](const std::string& input) {
        const std::string dir = input.substr(0, input.size() - 1);
        const int rank = dir.empty() ? 0 : dir == "D" ? 1 : dir == "F" ? 2 : 3;
        return rank * 10 + (input.back() - '0');
    };
    std::vector<std::pair<std::string, std::string>> buttons(ch_.buttons.begin(), ch_.buttons.end());
    std::sort(buttons.begin(), buttons.end(), [&](const auto& a, const auto& b) { return order(a.first) < order(b.first); });
    for (const auto& [input, id] : buttons) {
        const AttackData* a = ch_.attack(id);
        if (!a || input.empty()) continue;
        MoveLesson& l = add(MoveLesson::Kind::Basic, titleFor(id, input), std::make_shared<AttackGoal>(id));
        const PressPart p = partFor(input);
        l.notation.push_back(p);
        if (p.dir != 5) l.moments.push_back({p.dir, 0, 4, 0});   // the stick a moment before the button
        l.moments.push_back({p.dir, p.buttons, kPress, 0});
        l.moments.push_back({5, 0, kTail, -1});
    }
}

std::string MoveGuide::titleFor(const std::string& attack, const std::string& input) {
    // the id's words, without a trailing number ("cut_1") or a pack's prefix ("bx_")
    std::string stem = attack;
    const std::size_t last = stem.rfind('_');
    if (last != std::string::npos && last + 1 < stem.size() &&
        std::all_of(stem.begin() + static_cast<std::ptrdiff_t>(last + 1), stem.end(), [](unsigned char c) { return std::isdigit(c) != 0; }))
        stem.erase(last);
    if (stem.rfind("bx_", 0) == 0) stem.erase(0, 3);
    // only a code ("c7", "ds1"): the button's name instead
    const bool code = stem.size() <= 4 && std::any_of(stem.begin(), stem.end(), [](unsigned char c) { return std::isdigit(c) != 0; });
    if (code || stem.empty()) {
        static const char* names[] = {"Front Punch", "Back Punch", "Front Kick", "Back Kick"};
        const char b = input.empty() ? '1' : input.back();
        std::string name = (b >= '1' && b <= '4') ? names[b - '1'] : "Attack";
        const std::string dir = input.size() > 1 ? input.substr(0, input.size() - 1) : "";
        if (dir == "D") return "Down + " + name;
        if (dir == "F") return "Forward + " + name;
        if (dir == "B") return "Back + " + name;
        return name;
    }
    std::string title;
    bool upper = true;
    for (char c : stem) {
        if (c == '_') {
            title += ' ';
            upper = true;
        } else {
            title += upper ? static_cast<char>(std::toupper(static_cast<unsigned char>(c))) : c;
            upper = false;
        }
    }
    return title;
}

// ---------------------------------------------------------------- LessonPlayback

void LessonPlayback::start(const MoveLesson* lesson) {
    lesson_ = lesson;
    time_ = 0.0;
}

double LessonPlayback::passSeconds() const {
    if (!lesson_) return 0.0;
    return (lesson_->pressFrames() + kHold) * kFrameTime / kPace;
}

void LessonPlayback::advance(double seconds) {
    if (!lesson_ || lesson_->pressFrames() <= 0) return;
    time_ += seconds;
    while (time_ >= passSeconds() + kRest) {
        time_ -= passSeconds() + kRest;
    }
}

const PressMoment* LessonPlayback::moment() const {
    if (!lesson_ || time_ >= passSeconds()) return nullptr;
    const int frame = static_cast<int>(std::floor(time_ / kFrameTime * kPace));
    return lesson_->momentAt(frame);
}

// ---------------------------------------------------------------- LessonPartner, LessonDrill

void LessonPartner::choose(const std::string& blow) {
    blow_ = blow == "T" ? PressPart{5, kThrow} : partFor(blow);
    waited_ = 0;
}

FrameInput LessonPartner::nextInput(const Fight& fight, int self) {
    const Fighter& me = fight.fighter(self);
    ++waited_;
    if (!me.canAct() || waited_ < kRest) return FrameInput{};
    const Fighter& player = fight.fighter(1 - self);
    if (player.lying() || player.invulnerable()) return FrameInput{};   // (till it is up again)
    if (std::abs(me.x() - player.x()) > (blow_.buttons == kThrow ? kGrabs : kReach)) return toInput(6, 0, me.facing());
    // the stick a frame before the button, so that the two are read together
    if (blow_.dir != 5 && !leaned_) {
        leaned_ = true;
        return toInput(blow_.dir, 0, me.facing());
    }
    leaned_ = false;
    waited_ = 0;
    return toInput(blow_.dir, blow_.buttons, me.facing());
}

void LessonDrill::choose(const MoveLesson* lesson) {
    lesson_ = lesson;
    partner_.choose(lesson ? lesson->needs.blow : "");
}

bool LessonDrill::isNow(const Fight& fight) const {
    if (!lesson_) return false;
    const Fighter& player = fight.fighter(0);
    const Fighter& other = fight.fighter(1);
    switch (lesson_->needs.when) {
    case MoveLesson::Needs::When::BlowComes: {
        const int left = other.framesToBlow();
        return left >= 0 && left < player.data().perfectBlock - 1;
    }
    case MoveLesson::Needs::When::Grabbed: return player.canEscape();
    case MoveLesson::Needs::When::Down: return player.onFloor();
    default: return false;
    }
}

bool LessonDrill::keepReady(Fight& fight) {
    Fighter& player = fight.fighter(0);
    Fighter& other = fight.fighter(1);
    if (lesson_ && lesson_->needs.meter && player.meter() < Fighter::kBar) player.addMeter(Fighter::kBar - player.meter());
    // learning to guard costs health: given back before it runs out
    if (partner() && player.canAct() && player.health() < player.data().health / 2) player.takeDamage(player.health() - player.data().health);
    if (!finishing()) {
        over_ = 0;
        return other.dazed() || other.finished();
    }
    if (!other.finished()) {
        over_ = 0;
        player.setExecutionsDone(lesson_->needs.execution);
        if (other.health() > 0 && other.canAct()) other.takeDamage(other.health());
        return false;
    }
    if (player.paired() || ++over_ < kAfter) return false;
    over_ = 0;
    return true;
}

}  // namespace sd::fight
