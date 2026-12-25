// The move lessons of training (src/fight/MoveGuide): every playable character's moves are taught, in a
// move list's order, and each lesson's presses, played into a fight as the pad's picture shows them, do
// the move.
#include <cstdio>
#include <string>

#include "TestFramework.h"
#include "fight/Fight.h"
#include "fight/KombatData.h"
#include "fight/MoveGuide.h"

using namespace sd::fight;

namespace {

const KombatLibrary& kombat() {
    static KombatLibrary lib = KombatLibrary::fromFiles(std::string(SD_DATA_DIR) + "/kombat.json",
                                                        std::string(SD_DATA_DIR) + "/kombat_clips.json");
    return lib;
}

// the lesson's presses played into a fight on the left, the other fighter standing: it did the move
bool plays(const std::string& id, const MoveLesson& lesson) {
    Fight fight(kombat(), id, id, lesson.needs.close ? 100.0 : MoveGuide::kDistance);
    if (lesson.needs.meter) fight.fighter(0).addMeter(Fighter::kMeterMax);
    if (lesson.needs.execution >= 0) {   // the other one dazed, and the wait before the button counts over
        fight.fighter(0).setExecutionsDone(lesson.needs.execution);
        fight.fighter(1).takeDamage(fight.fighter(1).health());
        for (int i = 0; i < 200 && !fight.fighter(1).executionOpen(); ++i) fight.step({}, {});
    }
    LessonDrill drill;
    drill.choose(&lesson);
    // a guard: the lesson round and round, till the other one's blow meets it
    const bool attacked = drill.partner() != nullptr;
    const int lead = lesson.moments[0].frames;   // (let go before its first press)
    int now = 0;
    for (int frame = 0; frame < (attacked ? 1200 : lesson.frames() + 60); ++frame) {
        const FrameInput other = attacked ? drill.partner()->nextInput(fight, 1) : FrameInput{};
        // (one that has its moment: pressed when the lesson says so, not by luck)
        if (lesson.needs.when != MoveLesson::Needs::When::Any) {
            now = drill.isNow(fight) ? now + 1 : 0;
            FrameInput in = now ? lesson.inputAt(lead, fight.fighter(0).facing()) : FrameInput{};
            if (now == 1 && lesson.moments[1].dir != 5) in.held = 0;   // the stick first
            fight.step(in, other);
            if (lesson.doneBy(fight.fighter(0))) return true;
            continue;
        }
        fight.step(lesson.inputAt(attacked ? frame % lesson.frames() : frame, fight.fighter(0).facing()), other);
        if (lesson.doneBy(fight.fighter(0))) return true;
    }
    return false;
}

int count(const MoveGuide& g, MoveLesson::Kind kind) {
    int n = 0;
    for (const MoveLesson& l : g.lessons()) n += l.kind == kind;
    return n;
}

const MoveLesson* find(const MoveGuide& g, const std::string& title) {
    for (const MoveLesson& l : g.lessons())
        if (l.title == title) return &l;
    return nullptr;
}

}  // namespace

TEST("move guide: every playable character's moves are taught, a kind at a time, the easiest first") {
    int characters = 0;
    for (const auto& [id, ch] : kombat().characters()) {
        if (!ch.selectable) continue;
        ++characters;
        const MoveGuide g(kombat(), id);
        CHECK_EQ(count(g, MoveLesson::Kind::Special), static_cast<int>(ch.specials.size()));
        CHECK_EQ(count(g, MoveLesson::Kind::Kombo), static_cast<int>(ch.strings.size()));   // every string comes out as written
        CHECK_EQ(count(g, MoveLesson::Kind::Basic), static_cast<int>(ch.buttons.size()));
        CHECK(count(g, MoveLesson::Kind::Jump) >= 1);
        CHECK_EQ(count(g, MoveLesson::Kind::Movement), 5);   // jump, jump forward, crouch, dash forward, dash back
        // the guard standing and crouched, the perfect block, out of a throw, up from the floor with a blow, mid and low
        CHECK_EQ(count(g, MoveLesson::Kind::Defence), 6);
        CHECK_EQ(count(g, MoveLesson::Kind::Boost), 1);
        CHECK_EQ(count(g, MoveLesson::Kind::Dash), ch.dashAttack.empty() ? 0 : 1);
        int kind = 0;
        std::size_t presses = 0;
        for (const MoveLesson& l : g.lessons()) {
            // grouped, in order
            const int rank = static_cast<int>(l.kind);
            CHECK(rank >= kind);
            kind = rank;
            if (l.kind == MoveLesson::Kind::Kombo) {
                CHECK(l.notation.size() >= presses);   // the short ones first
                presses = l.notation.size();
            }
            CHECK(!l.title.empty());
            CHECK(!l.notation.empty());
            CHECK(l.frames() > 0);
            // each part of the notation is lit by a moment, and no moment points past it
            std::vector<bool> shown(l.notation.size(), false);
            for (const PressMoment& m : l.moments) {
                CHECK(m.frames > 0);
                CHECK(m.part < static_cast<int>(l.notation.size()));
                if (m.part >= 0) shown[static_cast<std::size_t>(m.part)] = true;
            }
            for (bool s : shown) CHECK(s);
        }
    }
    CHECK(characters >= 6);
}

TEST("move guide: each lesson's presses, played into a fight, do the move") {
    int lessons = 0;
    for (const auto& [id, ch] : kombat().characters()) {
        if (!ch.selectable) continue;
        const MoveGuide g(kombat(), id);
        for (const MoveLesson& l : g.lessons()) {
            ++lessons;
            const bool done = plays(id, l);
            if (!done) std::printf("    %s: \"%s\" did not come out\n", id.c_str(), l.title.c_str());
            CHECK(done);
        }
    }
    CHECK(lessons >= 7 * 20);
}

TEST("move guide: names come from the attack ids, or from the button when an id is only a code") {
    const MoveGuide knight(kombat(), "knight");
    CHECK(find(knight, "Great Cut") != nullptr);       // great_cut: a special
    CHECK(find(knight, "Kombo 5") != nullptr);
    CHECK(find(knight, "Crouch Cut") != nullptr);      // D1: crouch_cut
    const MoveGuide twinblast(kombat(), "twinblast");
    CHECK(find(twinblast, "Front Punch") != nullptr);  // 1: c1_1
    CHECK(find(twinblast, "Forward + Front Punch") != nullptr);   // F1: c7_1
    const MoveGuide murdock(kombat(), "murdock");
    CHECK(find(murdock, "Back Jab") != nullptr);       // B1: bx_back_jab
    CHECK(find(murdock, "Back Throw") != nullptr);
}

TEST("move guide: a special's notation is its motion then its button, and turns with the fighter") {
    const MoveGuide knight(kombat(), "knight");
    const MoveLesson* l = find(knight, "Great Cut");   // B, F, 2
    CHECK(l != nullptr);
    CHECK_EQ(l->notation.size(), std::size_t(3));
    CHECK_EQ(l->notation[0].dir, 4);
    CHECK_EQ(l->notation[1].dir, 6);
    CHECK_EQ(static_cast<int>(l->notation[2].buttons), static_cast<int>(kButton2));
    // the first moment after the lead is back: left for a fighter facing right, right for one facing left
    const int lead = l->moments[0].frames;
    CHECK_EQ(l->inputAt(lead, 1).x, -1);
    CHECK_EQ(l->inputAt(lead, -1).x, 1);
    CHECK(l->momentAt(l->frames()) == nullptr);
}

TEST("move guide: the playback shows the presses at one slow pace, rests, then the same again") {
    const MoveGuide knight(kombat(), "knight");
    const MoveLesson* l = find(knight, "Great Cut");
    LessonPlayback p;
    p.start(l);
    CHECK(p.moment() != nullptr);
    CHECK(l->pressFrames() < l->frames());   // (the move playing out after its last press is not shown)
    const double pass = (l->pressFrames() + LessonPlayback::kHold) * kFrameTime / LessonPlayback::kPace;
    for (int round = 0; round < 3; ++round) {   // each pass takes as long as the one before
        p.advance(pass - 0.01);
        CHECK(p.moment() != nullptr);
        p.advance(0.02);
        CHECK(p.moment() == nullptr);   // the rest
        p.advance(LessonPlayback::kRest - 0.01);
    }
}

TEST("move guide: training stays ready for the lesson: a bar for the boost, the other fighter dazed for an execution, again and again") {
    const MoveGuide g(kombat(), "knight");
    LessonDrill drill;
    const MoveLesson* boost = find(g, "Power Up");
    const MoveLesson* second = find(g, "Execution 2");
    CHECK(boost && second && find(g, "Execution 1"));
    Fight fight(kombat(), "knight", "oni", 150);
    drill.choose(boost);
    CHECK(!drill.keepReady(fight));
    CHECK(fight.fighter(0).meter() >= Fighter::kBar);
    // from a plain lesson to an execution: the other one is dazed, killed the way the lesson says, and then a new fight
    drill.choose(second);
    CHECK(drill.finishing());
    bool killed = false, afresh = false;
    for (int frame = 0; frame < 3000 && !afresh; ++frame) {
        FrameInput in;
        if (fight.fighter(1).executionOpen() && frame % 2) in.held = Fighter::kExecutionButton;
        afresh = drill.keepReady(fight);
        fight.step(in, {});
        killed |= second->doneBy(fight.fighter(0));
    }
    CHECK(killed);
    CHECK(afresh);
    // back to another lesson while the other one is still dazed: a new fight as well
    Fight again(kombat(), "knight", "oni", 150);
    for (int frame = 0; frame < 60; ++frame) {
        CHECK(!drill.keepReady(again));
        again.step({}, {});
    }
    CHECK(again.fighter(1).dazed());
    drill.choose(boost);
    CHECK(drill.keepReady(again));
}

TEST("move guide: the guard's partner attacks only for a guard, and a player who does nothing is hit by it") {
    const MoveGuide g(kombat(), "oni");
    const MoveLesson* block = find(g, "Block");
    const MoveLesson* jump = find(g, "Jump");
    CHECK(block && jump);
    LessonDrill drill;
    drill.choose(jump);
    CHECK(drill.partner() == nullptr);
    drill.choose(block);
    CHECK(drill.partner() != nullptr);
    Fight fight(kombat(), "oni", "murdock", 300);   // from far off: it walks up first
    const int health = fight.fighter(0).health();
    for (int frame = 0; frame < 600; ++frame) fight.step({}, drill.partner()->nextInput(fight, 1));
    CHECK(fight.fighter(0).health() < health);
    CHECK(!block->doneBy(fight.fighter(0)));
}

TEST("move guide: a defence that has its moment is not done by a player who does nothing, or who only holds the guard") {
    for (const char* id : {"murdock", "monk", "oni", "knight", "twinblast", "cyborg"}) {
        const MoveGuide g(kombat(), id);
        for (const char* title : {"Perfect Block", "Throw Escape", "Wake-Up Attack", "Low Wake-Up Attack"}) {
            const MoveLesson* l = find(g, title);
            CHECK(l != nullptr);
            if (!l) continue;
            for (const bool holds : {false, true}) {
                LessonDrill drill;
                drill.choose(l);
                Fight fight(kombat(), id, "oni", 200);
                int moments = 0;
                bool was = false;
                for (int frame = 0; frame < 1200; ++frame) {
                    CHECK(!drill.keepReady(fight));   // (its health comes back)
                    FrameInput in;
                    if (holds) in.held = kBlock;
                    fight.step(in, drill.partner()->nextInput(fight, 1));
                    CHECK(!l->doneBy(fight.fighter(0)));
                    const bool now = drill.isNow(fight);
                    moments += now && !was;
                    was = now;
                }
                if (!holds) CHECK(moments >= 3);   // the chance comes again and again
            }
        }
    }
}

TEST("move guide: the beginners' course teaches everybody the same basics, and each step can be done") {
    for (const char* id : {"murdock", "monk", "oni", "knight", "twinblast", "cyborg"}) {
        const std::vector<CourseStep> steps = MoveGuide(kombat(), id).course();
        CHECK_EQ(steps.size(), std::size_t{11});
        for (const CourseStep& s : steps) {
            CHECK(!s.why.empty() && s.times > 0);
            CHECK(s.lesson.kind != MoveLesson::Kind::Kombo && s.lesson.kind != MoveLesson::Kind::Special);
            CHECK(plays(id, s.lesson));
        }
    }
}
