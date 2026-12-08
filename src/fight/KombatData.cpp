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

// ---------------------------------------------------------------- AttackData

double AttackData::windupStart() const {
    return std::clamp(hit.time - startup * kFrameTime * startupRate, anim.from, hit.time);
}

int AttackData::startupFrom(double start) const {
    double from = windupStart();
    if (start < 0.0 || start <= from) return startup;
    double part = std::clamp((hit.time - start) / std::max(1e-6, hit.time - from), 0.0, 1.0);
    return std::max(1, static_cast<int>(std::lround(startup * part)));
}

double AttackData::clipTimeAt(int frame, double start) const {
    double from = std::max(start, windupStart());
    int s = startupFrom(start);
    if (frame < s) return from + (hit.time - from) * frame / s;
    frame -= s;
    if (frame < active) return hit.time + frame * kFrameTime * activeRate;
    frame -= active;
    double activeEnd = hit.time + active * kFrameTime * activeRate;
    return std::min(anim.to, activeEnd + frame * kFrameTime * recoveryRate);
}

// ---------------------------------------------------------------- CharacterData

const AttackData* CharacterData::attack(const std::string& attackId) const {
    auto it = attacks.find(attackId);
    return it == attacks.end() ? nullptr : &it->second;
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

// a character's other looks ([] when missing)
static std::vector<CharacterData::Skin> skins(const JsonValue* v) {
    std::vector<CharacterData::Skin> out;
    if (v) for (const JsonValue& j : v->asArray()) {
        CharacterData::Skin skin;
        skin.mesh = j.at("mesh").asString();
        skin.name = j.string("name", "");
        skin.hideMaterials = strings(j.find("hideMaterials"));
        out.push_back(skin);
    }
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
        ch.meshScale = j.number("meshScale", 1.0);
        ch.hideMaterials = strings(j.find("hideMaterials"));
        ch.skins = skins(j.find("skins"));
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
                prop.scale = p.number("scale", 1.0);
                ch.props.push_back(prop);
            }
        }
        ch.health = static_cast<int>(j.number("health", 1000));
        ch.width = j.number("width", 30.0);
        ch.hurt = j.number("hurt", 25.0);
        const JsonValue& walk = j.at("walk");
        ch.walkForward = walk.number("forward", 150.0);
        ch.walkBack = walk.number("back", 120.0);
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
            at.anim = animRef(a, lib.clips_);
            const JsonValue& fr = a.at("frames");   // [startup, active, recovery]
            at.startup = std::max(1, static_cast<int>(fr.asArray().at(0).asNumber()));
            at.active = std::max(1, static_cast<int>(fr.asArray().at(1).asNumber()));
            at.recovery = std::max(0, static_cast<int>(fr.asArray().at(2).asNumber()));
            at.travelScale = a.number("travel", 1.0);
            at.startupRate = a.number("startupRate", 1.5);
            at.activeRate = a.number("activeRate", 0.7);
            at.recoveryRate = a.number("recoveryRate", 0.9);
            at.hitCancel = static_cast<int>(a.number("hitCancel", -1));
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
            }
            at.special = a.boolean("special", false);
            at.enhanced = a.string("enhanced", "");
            at.air = a.boolean("air", false);
            at.dive = a.number("dive", 0.0);
            at.forwardOnly = a.boolean("forwardOnly", false);
            at.stopOnHit = a.boolean("stopOnHit", false);
            at.followJump = a.boolean("followJump", false);
            hit.groundBounce = h.boolean("groundBounce", false);
            hit.air = h.string("air", "");
            at.closeup = a.string("closeup", "");
            at.invulnStartup = a.boolean("invulnStartup", false);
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
                    x.air = m.string("air", hit.air);
                    x.hitstop = static_cast<int>(m.number("hitstop", hit.hitstop));
                    x.pushHit = m.number("push", 8.0);   // the blows in between barely push: the rest must land
                    x.groundBounce = m.boolean("groundBounce", false);
                    if (ci != lib.clips_.end()) {
                        // a little more reach: the body reels while the move goes on
                        x.reach = m.number("reach", ci->second.aheadAt(x.limb, x.time) + 30.0);
                        x.z = ci->second.heightAt(x.limb, x.time);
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
                for (const JsonValue& st : s.at("steps").asArray()) {
                    StringStep step;
                    step.input = st.at("input").asString();
                    step.attack = st.at("attack").asString();
                    step.cancel = st.number("cancel", 1e9);
                    step.start = st.number("start", -1.0);
                    ks.steps.push_back(step);
                }
                ch.strings.push_back(ks);
            }
        }

        const JsonValue& re = j.at("reactions");
        for (std::size_t k = 0; k < re.keys().size(); ++k) ch.reactions[re.keys()[k]] = animRef(re.valueAt(k), lib.clips_);

        const JsonValue& kd = j.at("knockdown");
        ch.knockdown.fall = animRef(kd.at("fall"), lib.clips_);
        ch.knockdown.fallFrames = static_cast<int>(kd.at("fall").number("frames", 40));
        ch.knockdown.lie = animRef(kd.at("lie"), lib.clips_);
        ch.knockdown.lieFrames = static_cast<int>(kd.at("lie").number("frames", 20));
        ch.knockdown.rise = animRef(kd.at("rise"), lib.clips_);
        ch.knockdown.riseFrames = static_cast<int>(kd.at("rise").number("frames", 40));

        const JsonValue& ju = j.at("juggle");
        Juggle& jg = ch.juggle;
        jg.clip = ju.at("clip").asString();
        jg.from = ju.number("from", 0.0);
        jg.air = ju.number("air", 0.5);
        jg.land = ju.number("land", 0.9);
        jg.to = ju.number("to", 1.3);
        jg.landFrames = static_cast<int>(ju.number("landFrames", 20));
        jg.rise = animRef(ju.at("rise"), lib.clips_);
        jg.riseFrames = static_cast<int>(ju.at("rise").number("frames", 40));
        jg.gravity = ju.number("gravity", 1800.0);
        jg.pop = ju.number("pop", 380.0);
        jg.popDecay = ju.number("popDecay", 0.85);
        jg.carry = ju.number("carry", 40.0);
        jg.upFrames = static_cast<int>(ju.number("upFrames", 8));
        jg.relift = ju.number("relift", 150.0);
        jg.reliftDrop = ju.number("reliftDrop", 9.0);
        jg.knockAway = ju.number("knockAway", 260.0);
        jg.wallBounce = ju.boolean("wallBounce", true);
        auto timed = [&](const JsonValue& v, TimedAnim& out) {
            out.anim = animRef(v, lib.clips_);
            out.frames = static_cast<int>(v.number("frames", 12));
        };
        if (const JsonValue* v = ju.find("launch")) timed(*v, jg.launch);
        if (const JsonValue* v = ju.find("float")) {
            timed(*v, jg.floating);
            jg.floatApex = v->number("apex", 0.5 * (jg.floating.anim.from + jg.floating.anim.to));
        }
        else jg.launch = {AnimRef{jg.clip, jg.from, jg.air, 1.0, {}}, 14};
        if (const JsonValue* v = ju.find("airReactions")) {
            for (std::size_t k = 0; k < v->keys().size(); ++k) timed(v->valueAt(k), jg.airReactions[v->keys()[k]]);
        } else {
            jg.airReactions["arch"] = {AnimRef{jg.clip, std::max(jg.from, jg.air - 0.08), jg.air, 1.0, {}}, 8};
        }
        if (const JsonValue* v = ju.find("fall")) timed(*v, jg.fall);
        else jg.fall = {AnimRef{jg.clip, jg.air, jg.air, 1.0, {}}, 1};
        if (const JsonValue* v = ju.find("landing")) timed(*v, jg.landing);
        else jg.landing = {AnimRef{jg.clip, jg.land, jg.to, 1.0, {}}, jg.landFrames};

        if (const JsonValue* mv = j.find("move")) {
            Movement& m = ch.move;
            auto ref = [&](const char* key, AnimRef& out) { if (const JsonValue* v = mv->find(key)) out = animRef(*v, lib.clips_); };
            ref("dash", m.dash);
            ref("backdash", m.backdash);
            ref("jump_up", m.jumpUp);
            ref("jump_forward", m.jumpForward);
            ref("jump_back", m.jumpBack);
            m.dashFrames = static_cast<int>(mv->number("dashFrames", 20));
            m.backdashFrames = static_cast<int>(mv->number("backdashFrames", 22));
            m.jumpFrames = static_cast<int>(mv->number("jumpFrames", 48));
            m.takeoff = mv->number("takeoff", 0.2);
            m.landAt = mv->number("landAt", 0.8);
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
            const JsonValue* v = j.find(key);
            if (!v) return;
            p.attacker = animRef(v->at("attacker"), lib.clips_);
            p.victim = animRef(v->at("victim"), lib.clips_);
            p.start = v->number("start", 0.0);
            p.startup = static_cast<int>(v->number("startup", 7));
            p.distance = v->number("distance", 130.0);
            p.range = v->number("range", 110.0);
            for (const JsonValue& h : v->at("hits").asArray())
                p.hits.emplace_back(h.asArray().at(0).asNumber(), static_cast<int>(h.asArray().at(1).asNumber()));
            if (const JsonValue* w = v->find("whiff")) p.whiff = animRef(*w, lib.clips_);
            p.whiffFrames = static_cast<int>(v->number("whiffFrames", 30));
            p.vanish = static_cast<int>(v->number("vanish", 0));
        };
        paired("throw_forward", ch.throwForward);
        paired("throw_back", ch.throwBack);
        paired("fatal_blow", ch.fatalBlow);
        paired("fatality", ch.fatality);
        if (const JsonValue* fa = j.find("fatality")) {
            for (const std::string& d : splitMotion(fa->string("motion", ""))) ch.fatalityMotion.push_back(numpad(d));
            ch.fatalityButton = fa->string("button", "");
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
        if (const JsonValue* v = j.find("victory")) ch.victory = animRef(*v, lib.clips_);
        ch.dashAttack = j.string("dashAttack", "");
        if (const JsonValue* wk = j.find("wakeup")) {
            ch.wakeupMid = wk->string("mid", "");
            ch.wakeupLow = wk->string("low", "");
        }
        if (const JsonValue* ac = j.find("airChain"))
            for (std::size_t k = 0; k < ac->keys().size(); ++k) ch.airChain[ac->keys()[k]] = ac->valueAt(k).asString();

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
        ch.meshScale = j.number("meshScale", 1.0);
        ch.hideMaterials = strings(j.find("hideMaterials"));
        ch.skins = skins(j.find("skins"));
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
                                 &ch.knockdown.fall, &ch.knockdown.lie, &ch.knockdown.rise})
            needClip(cid, a->clip);
        needClip(cid + " juggle", ch.juggle.clip);
        for (const auto& [rid, r] : ch.reactions) needClip(cid + " reaction " + rid, r.clip);
        for (const auto& [aid, a] : ch.attacks) {
            needClip(cid + " attack " + aid, a.anim.clip);
            if (a.hit.time < a.anim.from || a.hit.time > a.anim.to)
                problems.push_back(cid + " attack " + aid + ": the blow lies outside the clip range");
            if (a.hit.reaction != "knockdown" && !ch.reactions.count(a.hit.reaction))
                problems.push_back(cid + " attack " + aid + ": unknown reaction \"" + a.hit.reaction + "\"");
        }
        for (const AnimRef* a : {&ch.move.dash, &ch.move.backdash, &ch.move.jumpUp, &ch.move.jumpForward, &ch.move.jumpBack})
            if (!a->clip.empty()) needClip(cid + " move", a->clip);
        for (const auto* list : {&ch.specials, &ch.airSpecials})
            for (const Special& s : *list)
                if (!ch.attack(s.attack)) problems.push_back(cid + " special: unknown attack \"" + s.attack + "\"");
        for (const auto& [aid, a] : ch.attacks)
            if (!a.hit.air.empty() && !ch.juggle.airReactions.count(a.hit.air))
                problems.push_back(cid + " attack " + aid + ": unknown air reaction \"" + a.hit.air + "\"");
        for (const auto& [input, aid] : ch.airButtons)
            if (!ch.attack(aid)) problems.push_back(cid + " air button " + input + ": unknown attack \"" + aid + "\"");
        for (const auto& [aid, a] : ch.attacks)
            if (!a.enhanced.empty() && !ch.attack(a.enhanced)) problems.push_back(cid + " attack " + aid + ": unknown enhanced form");
        for (const Paired* p : {&ch.throwForward, &ch.throwBack, &ch.fatalBlow}) {
            if (!p->valid()) continue;
            needClip(cid + " paired", p->attacker.clip);
            needClip(cid + " paired", p->victim.clip);
        }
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
                if (i + 1 < s.steps.size() && st.cancel <= a->hit.time)
                    problems.push_back(cid + " string " + s.name + ": step " + std::to_string(i + 1) + " is cancelled before its blow");
                if (st.start >= 0.0 && st.start >= a->hit.time)
                    problems.push_back(cid + " string " + s.name + ": step " + std::to_string(i + 1) + " starts after its blow");
            }
        }
    }
    return problems;
}

}  // namespace sd::fight
