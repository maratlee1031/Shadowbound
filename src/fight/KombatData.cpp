#include "fight/KombatData.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>
#include <stdexcept>

#include "util/Json.h"

namespace sd::fight {

Height parseHeight(const std::string& text) {
    if (text == "high") return Height::High;
    if (text == "mid") return Height::Mid;
    if (text == "low") return Height::Low;
    if (text == "overhead") return Height::Overhead;
    throw std::invalid_argument("unknown height \"" + text + "\" (expected high, mid, low or overhead)");
}

namespace {
// "flight": "face_up" or "face_down"; `usual` where a blow doesn't say
bool faceDown(const JsonValue& blow, bool usual) {
    const std::string way = blow.string("flight", usual ? "face_down" : "face_up");
    if (way != "face_up" && way != "face_down")
        throw std::invalid_argument("unknown flight \"" + way + "\" (expected face_up or face_down)");
    return way == "face_down";
}
}  // namespace

const char* toString(Height height) {
    switch (height) {
        case Height::High: return "high";
        case Height::Mid: return "mid";
        case Height::Low: return "low";
        case Height::Overhead: return "overhead";
    }
    return "?";
}

// ---------------------------------------------------------------- ClipInfo

ClipInfo::ClipInfo(double length, std::vector<double> travel, std::map<std::string, std::vector<double>> ahead, double anchor,
                   std::map<std::string, std::vector<double>> height)
    : length_(length), anchor_(anchor), travel_(std::move(travel)), ahead_(std::move(ahead)), height_(std::move(height)) {}

double ClipInfo::heightAt(const std::string& part, double t) const {
    auto it = height_.find(part);
    return it == height_.end() ? -1.0 : sample(it->second, t);
}

double ClipInfo::sample(const std::vector<double>& v, double t) {
    if (v.empty()) return 0.0;
    double f = std::max(0.0, t) * kFps;
    std::size_t i = static_cast<std::size_t>(f);
    if (i + 1 >= v.size()) return v.back();
    double u = f - static_cast<double>(i);
    return v[i] + (v[i + 1] - v[i]) * u;
}

double ClipInfo::travelAt(double t) const { return sample(travel_, t); }

double ClipInfo::aheadAt(const std::string& limb, double t) const {
    auto it = ahead_.find(limb);
    if (it == ahead_.end()) throw std::out_of_range("no limb \"" + limb + "\" in the clip measurements");
    return sample(it->second, t);
}

const ClipInfo::Swing* ClipInfo::swing(const std::string& limb, double blow) const {
    auto it = swings_.find(limb);
    if (it == swings_.end()) return nullptr;
    for (const Swing& s : it->second)
        if (std::abs(s.blow - blow) < 0.5 * kFrameTime && s.from < blow) return &s;
    return nullptr;
}

const ClipInfo::Touch* ClipInfo::touch(const std::string& limb, double blow) const {
    auto it = touches_.find(limb);
    if (it == touches_.end()) return nullptr;
    for (const Touch& t : it->second)
        if (std::abs(t.blow - blow) < 0.5 * kFrameTime) return &t;
    return nullptr;
}

// ---------------------------------------------------------------- HitInfo

double HitInfo::touchTime(double dist) const {
    if (touchAt.empty() || touchStep <= 0.0) return time;
    const long last = static_cast<long>(touchAt.size()) - 1;
    const double x = std::clamp((dist - touchNear) / touchStep, 0.0, static_cast<double>(last));
    const long i = std::min(static_cast<long>(x), last), j = std::min(i + 1, last);
    const double a = touchAt[static_cast<std::size_t>(i)], b = touchAt[static_cast<std::size_t>(j)];
    double at = a >= 0.0 && b >= 0.0 ? a + (b - a) * (x - static_cast<double>(i))   // between two that touch
                                     : touchAt[static_cast<std::size_t>(x - static_cast<double>(i) < 0.5 ? i : j)];
    return at < 0.0 ? time : std::min(at, time);
}

double AttackData::aimAt(double t) const {
    if (air || hit.z < 0.0 || hit.limb.rfind("blade", 0) != 0 || (hit.height != Height::Mid && hit.height != Height::High)) {
        return 0.0;
    }
    // the turn that lifts the blade's tip, `reach` ahead of the waist, from where it is to the height aimed at
    constexpr double kDegrees = 180.0 / 3.14159265358979323846;
    const double target = hit.height == Height::High ? kAimHigh : kAimMid;
    const double ahead = std::max(hit.reach, 60.0) * stature;
    const double waist = kAimWaist * stature;
    const double need = (std::atan2(target - waist, ahead) - std::atan2(hit.z * stature - waist, ahead)) * kDegrees;
    if (need <= 0.0) {
        return 0.0;
    }
    // up over the swing's second half, held a third of the way on from the blow, down by the clip's end
    const double start = windupStart();
    const double end = anim.to > hit.time ? anim.to : hit.time + 0.4;
    const double rise = start + 0.5 * (hit.time - start);
    const double hold = hit.time + 0.33 * (end - hit.time);
    const auto ease = [](double u) { u = std::clamp(u, 0.0, 1.0); return u * u * (3.0 - 2.0 * u); };
    double share = 0.0;
    if (t <= hit.time) {
        share = hit.time > rise ? ease((t - rise) / (hit.time - rise)) : 1.0;
    } else if (t <= hold) {
        share = 1.0;
    } else {
        share = end > hold ? 1.0 - ease((t - hold) / (end - hold)) : 0.0;
    }
    return std::min(need, kMostAim) * share;
}

double HitInfo::landsAt(double scale, double lift, bool crouching) const {
    // per height (High, Mid, Low, Overhead): the lowest and the highest it lands, and where when the limb's
    // height isn't measured
    static constexpr double kBand[4][3] = {{115.0, 165.0, 150.0}, {75.0, 135.0, 110.0}, {20.0, 75.0, 40.0}, {100.0, 165.0, 150.0}};
    const double* band = kBand[static_cast<int>(height)];
    const double at = z >= 0.0 ? std::clamp(z * scale + lift, band[0], band[1]) : band[2];
    return crouching ? std::min(at, kCrouchTop) : at;
}

std::string HitInfo::reactionAt(double at, bool crouching) const {
    const bool head = height != Height::Mid && at >= (crouching ? kCrouchHeadFrom : kHeadFrom);
    if (head) return reaction;
    if (reaction == "head") return "body";
    if (reaction == "stagger_head") return "stagger_body";
    if (reaction.rfind("side_", 0) == 0) return "body_" + reaction.substr(5);
    return reaction;
}

double FightRules::knocked(const HitInfo& hit) const {
    static constexpr double kMeant = 10.0;   // cm: one written to push less than this is meant to
    if (hit.pushHit < kMeant || hit.launch > 0.0 || hit.reaction == "knockdown") return hit.pushHit;
    // (a low blow takes the legs: it drives the body back half as far)
    return (hit.height == Height::Low ? 0.5 : 1.0) * knockBase + knockShare * hit.pushHit;
}

double KombatLibrary::touchOf(HitInfo& hit, const ClipInfo::Touch* touch) const {
    if (!touch) return 0.0;
    hit.touchAt = touch->at;
    hit.touchNear = touchNear_;
    hit.touchStep = touchStep_;
    double far = 0.0;
    for (std::size_t i = 0; i < touch->at.size(); ++i)
        if (touch->at[i] >= 0.0) far = touchNear_ + touchStep_ * static_cast<double>(i);
    return far;
}

// ---------------------------------------------------------------- Paired

int Paired::framesFrom(double t) const {
    return static_cast<int>(std::ceil(std::max(0.0, std::max(attacker.to, victim.to) - t) / kFrameTime));
}

// ---------------------------------------------------------------- AttackData

double AttackData::touchLead(double dist) const {
    return std::clamp(hit.time - hit.touchTime(dist), 0.0, kMostLead);
}

double AttackData::windupStart() const {
    return std::clamp(hit.time - startup * kFrameTime * startupRate, anim.from, hit.time);
}

int AttackData::startupFrom(double start) const {
    if (start < 0.0) return startup;
    const double left = std::max(0.0, hit.time - std::max(start, anim.from));
    return std::max(kLeastSwing, static_cast<int>(std::lround(left / (kFrameTime * startupRate))));
}

double AttackData::clipTimeAt(int frame, double start) const {
    double from = start < 0.0 ? windupStart() : std::clamp(start, anim.from, hit.time);
    int s = startupFrom(start);
    if (frame < s) return paced(from + (hit.time - from) * frame / s, from, s);
    if (!more.empty() && frame >= s + active) return paced(evenTimeAt(frame - s), from, s);
    return evenTimeAt(frame - s);
}

double AttackData::paced(double t, double from, int frames) const {
    // the stretch of the clip between two blows (or the start and the first): [a, b]
    double a = from;
    const HitInfo* next = &hit;
    for (std::size_t i = 0; t >= next->time; ++i) {
        a = next->time + (next == &hit ? active * kFrameTime * activeRate : 0.0);
        if (i >= more.size()) return t;
        next = &more[i];
    }
    const double b = next->time, swing = next->setsOff;
    if (swing <= a || swing >= b || t <= a) return t;
    // the pace there: the clip seconds one frame takes
    const double pace = next == &hit ? (b - a) / std::max(1, frames) : kFrameTime * recoveryRate;
    const double most = std::min(kSwingFrames * pace, kSwingShare * (b - a));
    const double drawn = (b - a) - (swing - a) * pace / (kDrawRate * kFrameTime);   // what a quick draw leaves
    const double least = std::max(std::min(most, drawn), std::min(kLeastFrames * pace, most));
    // (sped up, but never to fewer than kLeastFrames)
    const double want = std::max(least, std::min(b - swing, std::max((b - swing) / kStrikeRate, kLeastFrames * pace)));
    if (std::abs((b - swing) - want) < 1e-9) return t;   // (its own pace)
    const double set = b - want;   // at this even time the swing sets off
    if (t < set) return a + (swing - a) * (t - a) / (set - a);
    // the clip time at which the limb has gone this share of its path: slow off, quickest at the blow
    const double u = std::pow((t - set) / want, kSnap);
    const std::vector<double>& path = next->path;
    if (path.size() < 2) return swing + (b - swing) * u;
    for (std::size_t i = 1; i < path.size(); ++i) {
        if (path[i] < u) continue;
        const double k = path[i] > path[i - 1] ? (u - path[i - 1]) / (path[i] - path[i - 1]) : 1.0;
        return std::min(b, swing + (static_cast<double>(i - 1) + k) * (b - swing) / static_cast<double>(path.size() - 1));
    }
    return b;
}

double AttackData::evenTimeAt(int frame) const {
    if (frame < active) return hit.time + frame * kFrameTime * activeRate;
    frame -= active;
    double activeEnd = hit.time + active * kFrameTime * activeRate;
    const double left = std::max(0.0, anim.to - activeEnd), pace = kFrameTime * recoveryRate;
    if (frame >= recovery) return std::min(anim.to, activeEnd + frame * pace);
    if (recovery * pace <= left) return activeEnd + frame * pace;
    if (left <= 0.0) return anim.to;
    // the clip stops before the recovery is over: it settles into that pose, it doesn't freeze in mid-swing
    return anim.to - left * std::pow(1.0 - static_cast<double>(frame) / recovery, recovery * pace / left);
}

// ---------------------------------------------------------------- CharacterData

const AttackData* CharacterData::attack(const std::string& attackId) const {
    auto it = attacks.find(attackId);
    return it == attacks.end() ? nullptr : &it->second;
}

const AnimRef& CharacterData::reaction(const std::string& id, bool heavy) const {
    if (!heavy) {
        auto light = reactions.find(id + "_light");
        if (light != reactions.end()) return light->second;
    }
    auto it = reactions.find(id);
    if (it == reactions.end() && id.rfind("low_", 0) == 0) it = reactions.find("low");
    if (it == reactions.end()) it = reactions.find(id.rfind("side", 0) == 0 || id == "stagger_head" ? "head" : "body");
    return it == reactions.end() ? reactions.begin()->second : it->second;
}

std::set<std::string> CharacterData::clips() const {
    std::set<std::string> all;
    auto add = [&](const AnimRef& a) {
        for (const std::string& clip : {a.clip, a.upper})
            if (!clip.empty()) all.insert(clip);
    };
    auto pair = [&](const Paired& p) {
        for (const AnimRef* a : {&p.attacker, &p.victim, &p.whiff, &p.reach}) add(*a);
    };
    for (const AnimRef* a : {&idle, &walkF, &walkB, &crouch, &block, &crouchBlock, &knockdown.lie, &knockdown.rise, &throwBreak.attacker,
                             &throwBreak.victim, &dazeStart.anim, &dazeLoop, &koFall.anim, &move.dash, &move.backdash})
        add(*a);
    for (const JumpClip* a : {&move.jumpUp, &move.jumpForward, &move.jumpBack}) add(*a);
    for (const BodyFlight* b : {&juggle.faceUp, &juggle.faceDown}) {
        if (!b->clip.empty()) all.insert(b->clip);
        add(b->landing);
        add(b->rise);
    }
    for (const auto& [id, a] : attacks) add(a.anim);
    for (const auto& [id, a] : reactions) add(a);
    for (const KomboString& s : strings) pair(s.ender);
    for (const Paired& p : executions) pair(p);
    pair(throwForward);
    pair(throwBack);
    return all;
}

const AttackData* CharacterData::attackFor(const std::string& input) const {
    auto it = buttons.find(input);
    if (it == buttons.end() && input.size() > 1) it = buttons.find(input.substr(input.size() - 1));
    return it == buttons.end() ? nullptr : attack(it->second);
}

// ---------------------------------------------------------------- loading

namespace {

std::vector<double> numbers(const JsonValue& v) {
    std::vector<double> out;
    for (const JsonValue& n : v.asArray()) out.push_back(n.asNumber());
    return out;
}

AnimRef animRef(const JsonValue& v, const std::map<std::string, ClipInfo>& clips) {
    AnimRef a;
    a.clip = v.at("clip").asString();
    auto it = clips.find(a.clip);
    double length = it == clips.end() ? 0.0 : it->second.length();
    a.from = v.number("from", 0.0);
    a.to = v.number("to", length);
    a.rate = v.number("rate", 1.0);
    a.upper = v.string("upper", "");
    return a;
}

Paired pairedMove(const JsonValue& v, const std::map<std::string, ClipInfo>& clips) {
    Paired p;
    p.attacker = animRef(v.at("attacker"), clips);
    p.victim = animRef(v.at("victim"), clips);
    p.start = v.number("start", 0.0);
    p.startup = static_cast<int>(v.number("startup", 7));
    p.distance = v.number("distance", 130.0);
    p.range = v.number("range", 110.0);
    for (const JsonValue& h : v.at("hits").asArray()) {   // [clip time, damage] or [clip time, damage, "cut"]
        p.hits.emplace_back(h.asArray().at(0).asNumber(), static_cast<int>(h.asArray().at(1).asNumber()));
        p.cuts.push_back(h.asArray().size() > 2 && h.asArray().at(2).asString() == "cut");
    }
    if (const JsonValue* w = v.find("whiff")) p.whiff = animRef(*w, clips);
    if (const JsonValue* r = v.find("reach")) p.reach = animRef(*r, clips);
    p.whiffFrames = static_cast<int>(v.number("whiffFrames", 30));
    p.vanish = static_cast<int>(v.number("vanish", 0));
    p.behindAt = v.number("behindAt", -1.0);
    p.fromBehind = v.boolean("fromBehind", p.behindAt >= 0.0);
    if (const JsonValue* fl = v.find("fling")) {   // [from this clip time, times this, standing still till then]
        p.flingFrom = fl->asArray().at(0).asNumber();
        p.fling = fl->asArray().at(1).asNumber();
        if (fl->asArray().size() > 2) p.flingStill = fl->asArray().at(2).asNumber();
    }
    if (const JsonValue* w = v.find("whips"))
        for (const JsonValue& one : w->asArray()) p.whips.emplace_back(one.asArray().at(0).asNumber(), static_cast<int>(one.asArray().at(1).asNumber()));
    p.twoHanded = v.boolean("twoHanded", false);
    return p;
}

std::vector<std::string> splitMotion(const std::string& s) {
    std::vector<std::string> out;
    std::string cur;
    for (char c : s) {
        if (c == ',') { out.push_back(cur); cur.clear(); }
        else if (c != ' ') cur += c;
    }
    if (!cur.empty()) out.push_back(cur);
    return out;
}

}  // namespace

int numpad(const std::string& dir) {
    if (dir == "F") return 6;
    if (dir == "B") return 4;
    if (dir == "D") return 2;
    if (dir == "U") return 8;
    if (dir == "DF") return 3;
    if (dir == "DB") return 1;
    if (dir == "UF") return 9;
    if (dir == "UB") return 7;
    if (dir == "N") return 5;
    throw std::invalid_argument("unknown direction \"" + dir + "\" in a special's motion");
}

// a list of words ([] when missing)
static std::vector<std::string> strings(const JsonValue* v) {
    std::vector<std::string> out;
    if (v) for (const JsonValue& s : v->asArray()) out.push_back(s.asString());
    return out;
}

KombatLibrary KombatLibrary::load(const JsonValue& kombat, const JsonValue& clipsJson) {
    KombatLibrary lib;
    const JsonValue& clipObj = clipsJson.at("clips");
    for (std::size_t i = 0; i < clipObj.keys().size(); ++i) {
        const JsonValue& c = clipObj.valueAt(i);
        std::map<std::string, std::vector<double>> ahead;
        const JsonValue& a = c.at("ahead");
        for (std::size_t k = 0; k < a.keys().size(); ++k) ahead[a.keys()[k]] = numbers(a.valueAt(k));
        std::map<std::string, std::vector<double>> height;
        if (const JsonValue* h = c.find("height"))
            for (std::size_t k = 0; k < h->keys().size(); ++k) height[h->keys()[k]] = numbers(h->valueAt(k));
        lib.clips_[clipObj.keys()[i]] = ClipInfo(c.at("length").asNumber(), numbers(c.at("travel")), std::move(ahead),
                                                 c.number("anchor", 0.0), std::move(height));
        if (const JsonValue* sw = c.find("swings")) {
            ClipInfo::Swings swings;
            for (const std::string& limb : sw->keys())
                for (const JsonValue& s : sw->at(limb).asArray()) {
                    const auto& v = s.asArray();
                    swings[limb].push_back({v.at(0).asNumber(), v.at(1).asNumber(), v.size() > 2 ? numbers(v.at(2)) : std::vector<double>{}});
                }
            lib.clips_[clipObj.keys()[i]].setSwings(std::move(swings));
        }
        if (const JsonValue* to = c.find("touches")) {
            ClipInfo::Touches touches;
            for (const std::string& limb : to->keys())
                for (const JsonValue& s : to->at(limb).asArray())
                    touches[limb].push_back({s.asArray().at(0).asNumber(), numbers(s.asArray().at(1))});
            lib.clips_[clipObj.keys()[i]].setTouches(std::move(touches));
        }
    }
    if (const JsonValue* t = clipsJson.find("touch")) {
        lib.touchNear_ = t->number("near", lib.touchNear_);
        lib.touchStep_ = t->number("step", lib.touchStep_);
        lib.touchBody_ = t->number("body", lib.touchBody_);
    }

    if (const JsonValue* r = kombat.find("rules")) {
        auto frames = [r](const char* key, int& v) { v = std::max(0, static_cast<int>(r->number(key, v))); };
        frames("stringHold", lib.rules_.stringHold);
        frames("stringSwing", lib.rules_.stringSwing);
        frames("stringLast", lib.rules_.stringLast);
        frames("stringCoil", lib.rules_.stringCoil);
        frames("specialCoil", lib.rules_.specialCoil);
        frames("stringRecovery", lib.rules_.stringRecovery);
        frames("juggleBeat", lib.rules_.juggleBeat);
        frames("juggleHits", lib.rules_.juggleHits);
        frames("boostFrames", lib.rules_.boostFrames);
        lib.rules_.boostPower = r->number("boostPower", lib.rules_.boostPower);
        frames("perfectBlock", lib.rules_.perfectBlock);
        frames("throwEscape", lib.rules_.throwEscape);
        lib.rules_.landApart = r->number("landApart", lib.rules_.landApart);
        lib.rules_.leastFlight = r->number("leastFlight", lib.rules_.leastFlight);
        lib.rules_.knockApart = r->number("knockApart", lib.rules_.knockApart);
        lib.rules_.knockUp = r->number("knockUp", lib.rules_.knockUp);
        lib.rules_.knockBase = r->number("knockBase", lib.rules_.knockBase);
        lib.rules_.knockShare = r->number("knockShare", lib.rules_.knockShare);
        lib.rules_.lunge = r->number("lunge", lib.rules_.lunge);
        lib.rules_.hitAdvantage = static_cast<int>(r->number("hitAdvantage", lib.rules_.hitAdvantage));
        lib.rules_.lungeAgain = static_cast<int>(r->number("lungeAgain", lib.rules_.lungeAgain));
        frames("stiffAfterThree", lib.rules_.stiffAfterThree);
        frames("inARow", lib.rules_.inARow);
    }

    const JsonValue& chars = kombat.at("characters");
    std::vector<std::size_t> borrowers;   // characters with "base": read once every base is in
    for (std::size_t i = 0; i < chars.keys().size(); ++i) {
        const JsonValue& j = chars.valueAt(i);
        if (j.find("base")) {
            borrowers.push_back(i);
            continue;
        }
        CharacterData ch;
        ch.id = chars.keys()[i];
        ch.name = j.string("name", ch.id);
        ch.animFolder = j.string("animFolder", "");
        ch.mesh = j.string("mesh", "");
        ch.model = j.string("model", "");
        ch.retargeter = j.string("retargeter", "");
        ch.stature = j.number("stature", 1.0);
        ch.meshScale = j.number("meshScale", 1.0);
        ch.hideMaterials = strings(j.find("hideMaterials"));
        ch.wear = strings(j.find("wear"));
        ch.cloth = j.boolean("cloth", false);
        ch.selectable = j.boolean("selectable", true);
        if (const JsonValue* ps = j.find("props")) {
            for (const JsonValue& p : ps->asArray()) {
                CharacterData::Prop prop;
                prop.mesh = p.at("mesh").asString();
                prop.socket = p.string("socket", "");
                auto triple = [&](const char* key, double* out) {
                    if (const JsonValue* v = p.find(key))
                        for (std::size_t k = 0; k < 3 && k < v->asArray().size(); ++k) out[k] = v->asArray()[k].asNumber();
                };
                triple("loc", prop.loc);
                triple("rot", prop.rot);
                triple("pommel", prop.pommel);
                triple("guard", prop.guard);
                prop.down = p.number("down", 0.0);
                prop.below = p.number("below", 0.0);
                prop.scale = p.number("scale", 1.0);
                prop.material = strings(p.find("material"));
                prop.hold = p.string("hold", "");
                ch.props.push_back(prop);
            }
        }
        ch.health = static_cast<int>(j.number("health", 1000));
        ch.width = j.number("width", 30.0);
        ch.hurt = j.number("hurt", 25.0);
        const JsonValue& walk = j.at("walk");
        ch.walkForward = walk.number("forward", 150.0);
        ch.walkBack = walk.number("back", 120.0);
        ch.lunge = j.number("lunge", lib.rules_.lunge);
        ch.guardPush = j.number("guardPush", 1.0);
        ch.guardQuick = static_cast<int>(j.number("guardQuick", 0));
        ch.perfectBlock = static_cast<int>(j.number("perfectBlock", lib.rules_.perfectBlock));
        ch.stringRecovery = static_cast<int>(j.number("stringRecovery", lib.rules_.stringRecovery));
        const JsonValue& an = j.at("anims");
        ch.idle = animRef(an.at("idle"), lib.clips_);
        ch.walkF = animRef(an.at("walk_forward"), lib.clips_);
        ch.walkB = animRef(an.at("walk_back"), lib.clips_);
        ch.crouch = animRef(an.at("crouch"), lib.clips_);
        ch.block = animRef(an.at("block"), lib.clips_);
        ch.crouchBlock = animRef(an.at("crouch_block"), lib.clips_);

        const JsonValue& atks = j.at("attacks");
        for (std::size_t k = 0; k < atks.keys().size(); ++k) {
            const JsonValue& a = atks.valueAt(k);
            AttackData at;
            at.id = atks.keys()[k];
            at.name = a.string("name", at.id);
            at.stature = ch.stature;
            at.anim = animRef(a, lib.clips_);
            const JsonValue& fr = a.at("frames");   // [startup, active, recovery]
            at.startup = std::max(1, static_cast<int>(fr.asArray().at(0).asNumber()));
            at.active = std::max(1, static_cast<int>(fr.asArray().at(1).asNumber()));
            at.recovery = std::max(0, static_cast<int>(fr.asArray().at(2).asNumber()));
            at.travelScale = a.number("travel", 1.0);
            at.startupRate = a.number("startupRate", 1.5);
            at.activeRate = a.number("activeRate", 0.7);
            at.recoveryRate = a.number("recoveryRate", 0.9);
            const JsonValue& h = a.at("hit");
            HitInfo& hit = at.hit;
            hit.time = h.at("time").asNumber();
            hit.limb = h.at("limb").asString();
            hit.height = parseHeight(h.string("height", "mid"));
            hit.damage = static_cast<int>(h.number("damage", 30));
            hit.hitstun = static_cast<int>(h.number("hitstun", 18));
            hit.blockstun = static_cast<int>(h.number("blockstun", 10));
            hit.hitstop = static_cast<int>(h.number("hitstop", 6));
            hit.pushHit = h.number("push", 20.0);
            hit.pushBlock = h.number("pushBlock", 25.0);
            hit.reaction = h.string("reaction", "head");
            hit.launch = h.number("launch", 0.0);
            auto ci = lib.clips_.find(at.anim.clip);
            if (ci != lib.clips_.end()) {
                hit.reach = h.number("reach", ci->second.aheadAt(hit.limb, hit.time));
                hit.z = ci->second.heightAt(hit.limb, hit.time);
                if (const ClipInfo::Swing* s = ci->second.swing(hit.limb, hit.time)) hit.setsOff = s->from, hit.path = s->path;
                // as far as it really touches a body standing up
                const double far = lib.touchOf(hit, ci->second.touch(hit.limb, hit.time));
                if (far > 0.0 && !h.find("reach")) hit.reach = far - lib.touchBody_;
            }
            at.special = a.boolean("special", false);
            // (an "enhanced" form in the data is no longer read: a bar of meter is spent on a boost instead)
            at.air = a.boolean("air", false);
            at.dive = a.number("dive", 0.0);
            at.forwardOnly = a.boolean("forwardOnly", false);
            at.stopOnHit = a.boolean("stopOnHit", false);
            hit.faceDown = faceDown(h, false);
            at.closeup = a.boolean("closeup", false);
            at.invulnStartup = a.boolean("invulnStartup", false);
            at.guardStartup = a.boolean("guardStartup", false);
            if (const JsonValue* v = a.find("vanish")) {
                at.vanishFrom = static_cast<int>(v->asArray().at(0).asNumber());
                at.vanishTo = static_cast<int>(v->asArray().at(1).asNumber());
                at.reappear = a.string("reappear", "behind");
            }
            // a multi-hit move: each further blow is the first one with its own time (and anything else
            // it names), its reach and height measured from the clip at that time
            if (const JsonValue* more = a.find("more")) {
                for (const JsonValue& m : more->asArray()) {
                    HitInfo x = hit;
                    x.time = m.at("time").asNumber();
                    x.limb = m.string("limb", hit.limb);
                    x.damage = static_cast<int>(m.number("damage", hit.damage));
                    x.height = parseHeight(m.string("height", toString(hit.height)));
                    x.reaction = m.string("reaction", hit.reaction);
                    x.launch = m.number("launch", 0.0);
                    x.faceDown = faceDown(m, hit.faceDown);
                    x.hitstop = static_cast<int>(m.number("hitstop", hit.hitstop));
                    x.pushHit = m.number("push", 8.0);   // the blows in between barely push: the rest must land
                    if (ci != lib.clips_.end()) {
                        // a little more reach: the body reels while the move goes on
                        x.reach = m.number("reach", ci->second.aheadAt(x.limb, x.time) + 30.0);
                        x.z = ci->second.heightAt(x.limb, x.time);
                        x.setsOff = -1.0, x.path.clear();
                        if (const ClipInfo::Swing* s = ci->second.swing(x.limb, x.time)) x.setsOff = s->from, x.path = s->path;
                        // (the reach is left wide: the body it follows up on was just pushed back by the blow before)
                        x.touchAt.clear();
                        lib.touchOf(x, ci->second.touch(x.limb, x.time));
                    }
                    at.more.push_back(x);
                }
                // each blow keeps the body reeling until the next one comes
                for (std::size_t m = 0; m < at.more.size(); ++m) {
                    HitInfo& prev = m == 0 ? hit : at.more[m - 1];
                    int gap = static_cast<int>(std::ceil((at.more[m].time - prev.time) / kFrameTime));
                    prev.hitstun = std::max(prev.hitstun, gap + 12);
                }
                // the follow-through plays at the clip's own pace and lasts past the last blow
                double last = 0.0;
                for (const HitInfo& x : at.more) last = std::max(last, x.time);
                double activeEnd = hit.time + at.active * kFrameTime * at.activeRate;
                at.recoveryRate = std::max(at.recoveryRate, 1.0);
                at.recovery += static_cast<int>(std::ceil(std::max(0.0, last - activeEnd) / (kFrameTime * at.recoveryRate)));
            }
            ch.attacks[at.id] = at;
        }

        const JsonValue& btn = j.at("buttons");
        for (std::size_t k = 0; k < btn.keys().size(); ++k) ch.buttons[btn.keys()[k]] = btn.valueAt(k).asString();

        if (const JsonValue* strs = j.find("strings")) {
            for (const JsonValue& s : strs->asArray()) {
                KomboString ks;
                ks.name = s.string("name", "");
                ks.closeup = s.boolean("closeup", false);
                if (const JsonValue* e = s.find("ender")) ks.ender = pairedMove(*e, lib.clips_);
                for (const JsonValue& st : s.at("steps").asArray()) {
                    StringStep step;
                    step.input = st.at("input").asString();
                    step.attack = st.at("attack").asString();
                    step.start = st.number("start", -1.0);
                    ks.steps.push_back(step);
                }
                // the next blow comes round from stringSwing frames before it, but not from before the blow
                // it follows, where the two are out of one clip
                for (std::size_t i = 1; i < ks.steps.size(); ++i) {
                    auto a = ch.attacks.find(ks.steps[i].attack), p = ch.attacks.find(ks.steps[i - 1].attack);
                    if (a == ch.attacks.end() || ks.steps[i].start >= 0.0) continue;
                    const AttackData& at = a->second;
                    const int swing = i + 1 == ks.steps.size() ? lib.rules_.stringLast : lib.rules_.stringSwing;
                    double from = std::max(at.anim.from, at.hit.time - swing * kFrameTime * at.startupRate);
                    if (p != ch.attacks.end() && p->second.anim.clip == at.anim.clip && p->second.hit.time < at.hit.time)
                        from = std::max(from, p->second.hit.time + p->second.active * kFrameTime * p->second.activeRate);
                    ks.steps[i].start = std::min(from, at.hit.time);
                }
                ch.strings.push_back(ks);
            }
            const int least = lib.rules_.stringRecovery;
            for (const KomboString& ks : ch.strings) {
                for (std::size_t i = 0; i + 1 < ks.steps.size(); ++i) {
                    auto at = ch.attacks.find(ks.steps[i].attack);
                    if (at == ch.attacks.end()) continue;
                    at->second.recovery = std::max(at->second.recovery - (least - ch.stringRecovery), ch.stringRecovery);
                    at->second.hit.blockstun = std::max(at->second.hit.blockstun, least);
                }
            }
        }

        const JsonValue& re = j.at("reactions");
        for (std::size_t k = 0; k < re.keys().size(); ++k) ch.reactions[re.keys()[k]] = animRef(re.valueAt(k), lib.clips_);

        const JsonValue& kd = j.at("knockdown");
        ch.knockdown.lie = animRef(kd.at("lie"), lib.clips_);
        ch.knockdown.lieFrames = static_cast<int>(kd.at("lie").number("frames", 20));
        ch.knockdown.rise = animRef(kd.at("rise"), lib.clips_);
        ch.knockdown.riseFrames = static_cast<int>(kd.at("rise").number("frames", 40));

        const JsonValue& ju = j.at("juggle");
        Juggle& jg = ch.juggle;
        auto flight = [&](const JsonValue& v, BodyFlight& out) {
            out.clip = v.at("clip").asString();
            out.from = v.number("from", 0.0);
            out.land = v.number("land", 0.9);
            out.landing = AnimRef{out.clip, out.land, v.number("to", 1.3), 1.0, {}};
            if (const JsonValue* l = v.find("landing")) out.landing = animRef(*l, lib.clips_);
            out.landFrames = static_cast<int>(v.number("landFrames", 20));
            out.rise = animRef(v.at("rise"), lib.clips_);
            out.riseFrames = static_cast<int>(v.at("rise").number("frames", 40));
        };
        flight(ju.at("faceUp"), jg.faceUp);
        flight(ju.at("faceDown"), jg.faceDown);
        jg.gravity = ju.number("gravity", 1800.0);
        jg.knockAway = ju.number("knockAway", 400.0);

        if (const JsonValue* mv = j.find("move")) {
            Movement& m = ch.move;
            auto ref = [&](const char* key, AnimRef& out) { if (const JsonValue* v = mv->find(key)) out = animRef(*v, lib.clips_); };
            ref("dash", m.dash);
            ref("backdash", m.backdash);
            auto jump = [&](const char* key, JumpClip& out) {   // (its own times, or the character's)
                ref(key, out);
                const JsonValue* v = mv->find(key);
                out.takeoff = v ? v->number("takeoff", mv->number("takeoff", 0.2)) : 0.2;
                out.landAt = v ? v->number("landAt", mv->number("landAt", 0.8)) : 0.8;
                out.flip = v && v->number("flip", 0.0) > 0.0;
            };
            jump("jump_up", m.jumpUp);
            jump("jump_forward", m.jumpForward);
            jump("jump_back", m.jumpBack);
            m.dashFrames = static_cast<int>(mv->number("dashFrames", 20));
            m.backdashFrames = static_cast<int>(mv->number("backdashFrames", 22));
            m.jumpFrames = static_cast<int>(mv->number("jumpFrames", 48));
            m.jumpDistance = mv->number("jumpDistance", 220.0);
            m.jumpSpeed = mv->number("jumpSpeed", 850.0);
            m.jumpGravity = mv->number("jumpGravity", 2400.0);
            m.landFrames = static_cast<int>(mv->number("landFrames", 4));
        }
        if (const JsonValue* ab = j.find("airButtons"))
            for (std::size_t k = 0; k < ab->keys().size(); ++k) ch.airButtons[ab->keys()[k]] = ab->valueAt(k).asString();
        auto specials = [&](const char* key, std::vector<Special>& out) {
            const JsonValue* sp = j.find(key);
            if (!sp) return;
            for (const JsonValue& s : sp->asArray()) {
                Special special;
                for (const std::string& d : splitMotion(s.at("motion").asString())) special.motion.push_back(numpad(d));
                special.button = s.at("button").asString();
                special.attack = s.at("attack").asString();
                out.push_back(special);
            }
        };
        specials("specials", ch.specials);
        specials("airSpecials", ch.airSpecials);
        auto paired = [&](const char* key, Paired& p) {
            if (const JsonValue* v = j.find(key)) p = pairedMove(*v, lib.clips_);
        };
        paired("throw_forward", ch.throwForward);
        paired("throw_back", ch.throwBack);
        if (const JsonValue* list = j.find("executions"))
            for (const JsonValue& v : list->asArray()) ch.executions.push_back(pairedMove(v, lib.clips_));
        if (const JsonValue* v = j.find("throw_break")) {
            ch.throwBreak.attacker = animRef(v->at("attacker"), lib.clips_);
            ch.throwBreak.victim = animRef(v->at("victim"), lib.clips_);
            ch.throwBreak.frames = static_cast<int>(v->number("frames", 30));
            ch.throwBreak.push = v->number("push", 60.0);
        }
        if (const JsonValue* fh = j.find("finishHim")) {
            auto timedOf = [&](const JsonValue& v, TimedAnim& out) {
                out.anim = animRef(v, lib.clips_);
                out.frames = static_cast<int>(v.number("frames", 30));
            };
            if (const JsonValue* v = fh->find("start")) timedOf(*v, ch.dazeStart);
            if (const JsonValue* v = fh->find("loop")) ch.dazeLoop = animRef(*v, lib.clips_);
            if (const JsonValue* v = fh->find("ko")) timedOf(*v, ch.koFall);
        }
        if (ch.dazeLoop.clip.empty()) ch.dazeLoop = ch.idle;
        if (ch.koFall.anim.clip.empty()) ch.koFall.anim = ch.knockdown.lie;
        ch.dashAttack = j.string("dashAttack", "");
        if (const JsonValue* wk = j.find("wakeup")) {
            ch.wakeupMid = wk->string("mid", "");
            ch.wakeupLow = wk->string("low", "");
        }

        lib.characters_[ch.id] = std::move(ch);
    }
    // another body on a base character's moves (a hero model playing Frank's clips): a copy of the
    // base with its own id, name, model and size
    for (std::size_t i : borrowers) {
        const JsonValue& j = chars.valueAt(i);
        const std::string baseId = j.at("base").asString();
        auto base = lib.characters_.find(baseId);
        if (base == lib.characters_.end() || !base->second.base.empty())
            throw std::invalid_argument("character \"" + chars.keys()[i] + "\": no base character \"" + baseId + "\"");
        CharacterData ch = base->second;
        ch.id = chars.keys()[i];
        ch.base = baseId;
        ch.name = j.string("name", ch.id);
        ch.mesh = j.string("mesh", ch.mesh);
        ch.model = j.string("model", j.has("mesh") ? "" : ch.model);
        ch.retargeter = j.string("retargeter", j.has("mesh") ? "" : ch.retargeter);
        ch.meshScale = j.number("meshScale", 1.0);
        ch.hideMaterials = strings(j.find("hideMaterials"));
        ch.wear = strings(j.find("wear"));
        ch.cloth = j.boolean("cloth", false);
        ch.selectable = j.boolean("selectable", true);
        ch.props.clear();   // the base's props were placed on the base's body
        lib.characters_[ch.id] = std::move(ch);
    }
    return lib;
}

static std::string readFile(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) throw std::runtime_error("cannot open " + path);
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

KombatLibrary KombatLibrary::fromFiles(const std::string& kombatPath, const std::string& clipsPath) {
    return load(JsonValue::parse(readFile(kombatPath)), JsonValue::parse(readFile(clipsPath)));
}

const CharacterData& KombatLibrary::character(const std::string& charId) const {
    auto it = characters_.find(charId);
    if (it == characters_.end()) throw std::out_of_range("no character \"" + charId + "\"");
    return it->second;
}

const ClipInfo& KombatLibrary::clip(const std::string& name) const {
    auto it = clips_.find(name);
    if (it == clips_.end()) throw std::out_of_range("no clip \"" + name + "\" in kombat_clips.json");
    return it->second;
}

double KombatLibrary::clipTravel(const AnimRef& a, double from, double to) const {
    auto it = clips_.find(a.clip);
    if (it == clips_.end()) return 0.0;
    return it->second.travelAt(to) - it->second.travelAt(from);
}

std::vector<std::string> KombatLibrary::validate() const {
    std::vector<std::string> problems;
    auto needClip = [&](const std::string& who, const std::string& clip) {
        if (!hasClip(clip)) problems.push_back(who + ": clip \"" + clip + "\" was not measured");
    };
    for (const auto& [cid, ch] : characters_) {
        for (const AnimRef* a : {&ch.idle, &ch.walkF, &ch.walkB, &ch.crouch, &ch.block, &ch.crouchBlock,
                                 &ch.knockdown.lie, &ch.knockdown.rise})
            needClip(cid, a->clip);
        for (const BodyFlight* f : {&ch.juggle.faceUp, &ch.juggle.faceDown}) {
            needClip(cid + " flight", f->clip);
            needClip(cid + " flight", f->landing.clip);
            needClip(cid + " flight", f->rise.clip);
        }
        for (const auto& [rid, r] : ch.reactions) needClip(cid + " reaction " + rid, r.clip);
        for (const auto& [aid, a] : ch.attacks) {
            needClip(cid + " attack " + aid, a.anim.clip);
            if (a.hit.time < a.anim.from || a.hit.time > a.anim.to)
                problems.push_back(cid + " attack " + aid + ": the blow lies outside the clip range");
            if (a.hit.reaction != "knockdown" && !ch.reactions.count(a.hit.reaction))
                problems.push_back(cid + " attack " + aid + ": unknown reaction \"" + a.hit.reaction + "\"");
        }
        for (const AnimRef* a : std::initializer_list<const AnimRef*>{&ch.move.dash, &ch.move.backdash, &ch.move.jumpUp, &ch.move.jumpForward, &ch.move.jumpBack})
            if (!a->clip.empty()) needClip(cid + " move", a->clip);
        for (const auto* list : {&ch.specials, &ch.airSpecials})
            for (const Special& s : *list)
                if (!ch.attack(s.attack)) problems.push_back(cid + " special: unknown attack \"" + s.attack + "\"");
        for (const auto& [input, aid] : ch.airButtons)
            if (!ch.attack(aid)) problems.push_back(cid + " air button " + input + ": unknown attack \"" + aid + "\"");
        std::vector<const Paired*> forTwo{&ch.throwForward, &ch.throwBack};
        for (const Paired& p : ch.executions) forTwo.push_back(&p);
        for (const KomboString& s : ch.strings) forTwo.push_back(&s.ender);
        for (const Paired* p : forTwo) {
            if (!p->valid()) continue;
            needClip(cid + " paired", p->attacker.clip);
            needClip(cid + " paired", p->victim.clip);
        }
        for (const AnimRef* a : {&ch.throwBreak.attacker, &ch.throwBreak.victim})
            if (!a->clip.empty()) needClip(cid + " throw break", a->clip);
        for (const auto& [input, aid] : ch.buttons)
            if (!ch.attack(aid)) problems.push_back(cid + " button " + input + ": unknown attack \"" + aid + "\"");
        for (const KomboString& s : ch.strings) {
            if (s.steps.size() < 2) problems.push_back(cid + " string " + s.name + ": fewer than two steps");
            for (std::size_t i = 0; i < s.steps.size(); ++i) {
                const StringStep& st = s.steps[i];
                const AttackData* a = ch.attack(st.attack);
                if (!a) { problems.push_back(cid + " string " + s.name + ": unknown attack \"" + st.attack + "\""); continue; }
                if (i == 0 && ch.attackFor(st.input) != a)
                    problems.push_back(cid + " string " + s.name + ": its first input doesn't give its first attack");
                if (st.start >= 0.0 && st.start >= a->hit.time)
                    problems.push_back(cid + " string " + s.name + ": step " + std::to_string(i + 1) + " starts after its blow");
            }
        }
    }
    return problems;
}

}  // namespace sd::fight
