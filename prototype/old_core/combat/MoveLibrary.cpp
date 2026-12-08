#include "combat/MoveLibrary.h"

#include <fstream>
#include <sstream>
#include <utility>

#include "util/Json.h"

namespace sd {

namespace {

template <class T>
const T* findById(const std::vector<T>& items, std::string_view id) {
    for (const T& item : items) {
        if (item.id() == id) return &item;
    }
    return nullptr;
}

const ClipInfo* findClip(const std::vector<ClipInfo>& clips, std::string_view id) {
    for (const ClipInfo& c : clips) {
        if (c.id == id) return &c;
    }
    return nullptr;
}

// Runs `read` and prefixes any error with where in the file it happened, e.g. moves[3] ("jab").
template <class F>
auto withContext(const std::string& where, const JsonValue& v, F read) -> decltype(read(v)) {
    try {
        return read(v);
    } catch (const std::exception& e) {
        std::string label = where;
        if (v.isObject()) {
            if (const JsonValue* id = v.find("id"); id && id->isString()) label += " (\"" + id->asString() + "\")";
        }
        throw LibraryLoadError(label + ": " + e.what());
    }
}

}  // namespace

ClipRange MoveLibrary::readRange(const JsonValue& v) {
    ClipRange r;
    r.clip = v.at("clip").asString();
    r.from = v.at("from").asNumber();
    r.to = v.at("to").asNumber();
    return r;
}

MoveData MoveLibrary::readMove(const JsonValue& v) {
    std::vector<HitData> hits;
    for (const JsonValue& h : v.at("hits").asArray()) {
        HitData hit;
        hit.time = h.at("time").asNumber();
        hit.window = h.number("window", hit.window);
        hit.limb = h.string("limb", "");
        hit.level = parseAttackLevel(h.at("level").asString());
        hit.damage = static_cast<int>(h.number("damage", 0));
        hit.reach = h.number("reach", 0.0);
        hit.onHit = h.at("onHit").asString();
        hit.mirrorReaction = h.boolean("mirror", false);
        hit.knockback = h.number("knockback", hit.knockback);
        hit.blockstun = h.number("blockstun", hit.blockstun);
        hit.pushback = h.number("pushback", hit.pushback);
        hit.hitsDowned = h.boolean("hitsDowned", false);
        hit.range = h.number("range", 0.0);
        hit.launch = h.number("launch", 0.0);
        hits.push_back(std::move(hit));
    }
    Pairing pairing;
    if (const JsonValue* p = v.find("pairing")) {
        const std::string mode = p->at("mode").asString();
        if (mode == "shared") pairing.mode = Pairing::Mode::SharedSpace;
        else if (mode == "offset") pairing.mode = Pairing::Mode::Offset;
        else throw std::invalid_argument("unknown pairing mode \"" + mode + "\" (expected shared or offset)");
        pairing.distance = p->number("distance", 0.0);
        pairing.lateral = p->number("lateral", 0.0);
        pairing.yaw = p->number("yaw", 0.0);
    }
    MoveData move(v.at("id").asString(), v.string("name", ""), v.string("kind", ""), readRange(v),
                  std::move(hits), pairing, v.number("blendIn", 0.1), v.number("blendOut", 0.15),
                  parsePose(v.string("startPose", "stand")), v.number("rate", 1.0),
                  parsePose(v.string("endPose", "stand")));
    move.setStaging(readStaging(v));
    move.setWeapon(v.string("weapon", ""));
    move.setCost(v.number("cost", 0.0));
    // "chains": [ {button, into, window: [from, to]}, ... ]
    if (const JsonValue* c = v.find("chains")) {
        std::vector<ChainLink> links;
        for (const JsonValue& l : c->asArray()) {
            const auto& w = l.at("window").asArray();
            if (w.size() != 2) throw std::invalid_argument("a chain's \"window\" is [from, to]");
            links.push_back({parseButton(l.at("button").asString()), l.at("into").asString(), w[0].asNumber(), w[1].asNumber()});
        }
        move.setChains(std::move(links));
    }
    // "pace": [ {from, to, rate}, ... ]
    if (const JsonValue* p = v.find("pace")) {
        std::vector<PaceSpan> spans;
        for (const JsonValue& s : p->asArray()) spans.push_back({s.at("from").asNumber(), s.at("to").asNumber(), s.at("rate").asNumber()});
        move.setPace(std::move(spans));
    }
    return move;
}

// "rootMotion": [ {from, to, scale, shift}, ... ] (absent: none)
std::vector<RootMotionSpan> MoveLibrary::readRootMotion(const JsonValue& v) {
    std::vector<RootMotionSpan> spans;
    if (const JsonValue* r = v.find("rootMotion")) {
        for (const JsonValue& s : r->asArray()) {
            spans.push_back({s.at("from").asNumber(), s.at("to").asNumber(), s.number("scale", 1.0), s.number("shift", 0.0)});
        }
    }
    return spans;
}

// "movements": [ {id, name, clip, from, to, rate, rootMotion} ]
MovementData MoveLibrary::readMovement(const JsonValue& v) {
    MovementData m(v.at("id").asString(), v.string("name", ""), readRange(v), v.number("rate", 1.0));
    m.setRootMotion(readRootMotion(v));
    return m;
}

// "tempo": {moves, movements, byKind: {kind: factor}, byMove: {id: factor}}
Tempo MoveLibrary::readTempo(const JsonValue& v) {
    Tempo t;
    t.moves = v.number("moves", t.moves);
    t.movements = v.number("movements", t.movements);
    for (const auto& [key, table] : {std::pair{"byKind", &t.byKind}, std::pair{"byMove", &t.byMove}}) {
        if (const JsonValue* k = v.find(key)) {
            for (std::size_t i = 0; i < k->keys().size(); ++i) (*table)[k->keys()[i]] = k->valueAt(i).asNumber();
        }
    }
    return t;
}

// "energy": {max, perDamage, block, whiffedGuard}
EnergyRules MoveLibrary::readEnergy(const JsonValue& v) {
    EnergyRules r;
    r.max = v.number("max", r.max);
    r.perDamage = v.number("perDamage", r.perDamage);
    r.block = v.number("block", r.block);
    r.whiffedGuard = v.number("whiffedGuard", r.whiffedGuard);
    return r;
}

// "weapons": [ {id, name, kind: blade|shield|gun, hand, twoHanded, reverse, blade, width, guardAt, grip, guard, curve,
//                ring, radius, barrel} ]
WeaponData MoveLibrary::readWeapon(const JsonValue& v) {
    WeaponShape s;
    s.blade = v.number("blade", s.blade);
    s.width = v.number("width", s.width);
    s.guardAt = v.number("guardAt", s.guardAt);
    s.grip = v.number("grip", s.grip);
    s.guard = v.number("guard", s.guard);
    s.radius = v.number("radius", s.radius);
    s.twoHanded = v.boolean("twoHanded", false);
    s.reverseGrip = v.boolean("reverse", false);
    s.curve = v.number("curve", s.curve);
    s.ring = v.boolean("ring", false);
    s.barrel = v.number("barrel", s.barrel);
    return WeaponData(v.at("id").asString(), v.string("name", ""), parseWeaponKind(v.string("kind", "blade")),
                      v.string("hand", "RightHand"), s);
}

// "lift": {from, to, dy, ramp},
// "hold": {from, to, victim, attacker: [...], offset, vertical, mover, squeeze},
// "recover": {clip, from, to, blendIn, rate},
// "rootMotion": [ {from, to, scale, shift} ]
MoveStaging MoveLibrary::readStaging(const JsonValue& v) {
    MoveStaging s;
    s.rootMotion = readRootMotion(v);
    s.mirror = v.boolean("mirror", false);
    if (const JsonValue* l = v.find("lift")) {
        s.lift.from = l->at("from").asNumber();
        s.lift.to = l->at("to").asNumber();
        s.lift.height = l->at("dy").asNumber();
        s.lift.ramp = l->number("ramp", s.lift.ramp);
    }
    if (const JsonValue* h = v.find("hold")) {
        Hold hold;
        hold.from = h->at("from").asNumber();
        hold.to = h->at("to").asNumber();
        hold.victimBone = h->at("victim").asString();
        for (const JsonValue& b : h->at("attacker").asArray()) hold.attackerBones.push_back(b.asString());
        if (const JsonValue* o = h->find("offset")) hold.offset = o->asNumber();
        hold.vertical = h->boolean("vertical", false);
        hold.mover = parseHoldMover(h->string("mover", "victim"));
        hold.squeeze = h->string("squeeze", "");
        s.hold = std::move(hold);
    }
    if (const JsonValue* r = v.find("recover")) {
        Recovery rec;
        rec.clip = readRange(*r);
        rec.blendIn = r->number("blendIn", rec.blendIn);
        rec.rate = r->number("rate", rec.rate);
        s.recover = std::move(rec);
    }
    return s;
}

ReactionData MoveLibrary::readReaction(const JsonValue& v) {
    std::vector<ReactionStep> steps;
    for (const JsonValue& s : v.at("steps").asArray()) {
        ReactionStep step;
        step.range = readRange(s);
        step.startPose = parsePose(s.string("start", "stand"));
        step.endPose = parsePose(s.string("end", "stand"));
        step.holdEnd = s.number("holdEnd", 0.0);
        step.syncWithAttacker = s.boolean("sync", false);
        step.blendIn = s.number("blendIn", -1.0);
        step.rate = s.number("rate", 1.0);
        step.keepOnFloor = s.boolean("ground", false);
        steps.push_back(std::move(step));
    }
    return ReactionData(v.at("id").asString(), v.string("name", ""), std::move(steps));
}

GuardData MoveLibrary::readGuard(const JsonValue& v) {
    std::set<AttackLevel> blocks;
    for (const JsonValue& b : v.at("blocks").asArray()) blocks.insert(parseAttackLevel(b.asString()));
    const JsonValue& active = v.at("active");
    if (active.asArray().size() != 2) throw std::invalid_argument("\"active\" must be [from, to]");
    const std::string type = v.string("type", "block");
    if (type != "block" && type != "dodge") throw std::invalid_argument("unknown guard type \"" + type + "\" (expected block or dodge)");
    GuardData guard(v.at("id").asString(), v.string("name", ""), readRange(v), active.asArray()[0].asNumber(),
                    active.asArray()[1].asNumber(), std::move(blocks), type == "dodge" ? GuardKind::Dodge : GuardKind::Block);
    if (const JsonValue* impact = v.find("impact")) guard.setImpact(readRange(*impact));
    return guard;
}

// "controls": { "punch": { "neutral": "jab", "forward": "cross", ... }, "kick": { ... }, ... }
ControlScheme MoveLibrary::readControls(const JsonValue& v) {
    ControlScheme c;
    for (std::size_t i = 0; i < v.keys().size(); ++i) {
        const Button button = parseButton(v.keys()[i]);
        const JsonValue& dirs = v.valueAt(i);
        for (std::size_t j = 0; j < dirs.keys().size(); ++j) {
            c.bind(button, parseDirection(dirs.keys()[j]), dirs.valueAt(j).asString());
        }
    }
    return c;
}

LocomotionData MoveLibrary::readLocomotion(const JsonValue& v) {
    LocomotionData l;
    const JsonValue& idle = v.at("idle");
    if (idle.isArray()) {   // several variations
        for (std::size_t i = 0; i < idle.asArray().size(); ++i) {
            l.idles.push_back(withContext("locomotion.idle[" + std::to_string(i) + "]", idle.asArray()[i], readRange));
        }
    } else {
        l.idles.push_back(withContext("locomotion.idle", idle, readRange));
    }
    l.forward = withContext("locomotion.forward", v.at("forward"), readRange);
    l.backward = withContext("locomotion.backward", v.at("backward"), readRange);
    l.forwardRate = v.at("forward").number("rate", l.forwardRate);
    l.backwardRate = v.at("backward").number("rate", l.backwardRate);
    l.forwardSpeed = v.at("forward").number("speed", l.forwardSpeed);
    l.backwardSpeed = v.at("backward").number("speed", l.backwardSpeed);
    return l;
}

MoveLibrary MoveLibrary::fromJsonText(std::string_view text) {
    JsonValue root;
    try {
        root = JsonValue::parse(text);
    } catch (const JsonError& e) {
        throw LibraryLoadError(std::string("invalid JSON: ") + e.what());
    }
    MoveLibrary lib;
    try {
        const JsonValue& clips = root.at("clips");
        for (std::size_t i = 0; i < clips.keys().size(); ++i) {
            lib.addClip({clips.keys()[i], clips.valueAt(i).at("file").asString()});
        }
        lib.setLocomotion(withContext("locomotion", root.at("locomotion"), readLocomotion));
        if (const JsonValue* getups = root.find("getups")) {
            for (std::size_t i = 0; i < getups->keys().size(); ++i) {
                const std::string& pose = getups->keys()[i];
                const JsonValue& g = getups->valueAt(i);
                lib.setGetup(parsePose(pose), withContext("getups." + pose, g, readRange), g.number("rate", 1.0));
            }
        }
        const auto& reactions = root.at("reactions").asArray();
        for (std::size_t i = 0; i < reactions.size(); ++i) {
            lib.addReaction(withContext("reactions[" + std::to_string(i) + "]", reactions[i], readReaction));
        }
        const auto& guards = root.at("guards").asArray();
        for (std::size_t i = 0; i < guards.size(); ++i) {
            lib.addGuard(withContext("guards[" + std::to_string(i) + "]", guards[i], readGuard));
        }
        if (const JsonValue* tempo = root.find("tempo")) lib.setTempo(withContext("tempo", *tempo, readTempo));
        if (const JsonValue* movements = root.find("movements")) {
            for (std::size_t i = 0; i < movements->asArray().size(); ++i) {
                MovementData m = withContext("movements[" + std::to_string(i) + "]", movements->asArray()[i], readMovement);
                m.scaleSpeed(lib.tempo().movements);
                lib.addMovement(std::move(m));
            }
        }
        if (const JsonValue* energy = root.find("energy")) lib.setEnergyRules(withContext("energy", *energy, readEnergy));
        if (const JsonValue* weapons = root.find("weapons")) {
            for (std::size_t i = 0; i < weapons->asArray().size(); ++i) {
                lib.addWeapon(withContext("weapons[" + std::to_string(i) + "]", weapons->asArray()[i], readWeapon));
            }
        }
        const auto& moves = root.at("moves").asArray();
        for (std::size_t i = 0; i < moves.size(); ++i) {
            MoveData m = withContext("moves[" + std::to_string(i) + "]", moves[i], readMove);
            m.scaleSpeed(lib.tempo().forMove(m.id(), m.kind()));
            lib.addMove(std::move(m));
        }
        // styles: each has its own controls, and its own way of standing and walking if it says so
        if (const JsonValue* styles = root.find("styles")) {
            for (std::size_t i = 0; i < styles->asArray().size(); ++i) {
                const JsonValue& s = styles->asArray()[i];
                lib.addStyle(withContext("styles[" + std::to_string(i) + "]", s, [&lib](const JsonValue& v) {
                    LocomotionData loco = v.has("locomotion") ? readLocomotion(v.at("locomotion")) : lib.locomotion();
                    std::vector<std::string> weapons;
                    if (const JsonValue* w = v.find("weapons")) {
                        for (const JsonValue& id : w->asArray()) weapons.push_back(id.asString());
                    }
                    FightingStyle style(v.at("id").asString(), v.string("name", ""), std::move(loco),
                                        readControls(v.at("controls")), std::move(weapons));
                    style.setWakeUp(v.string("wakeUp", ""));
                    // "specials": [{ "motion": "B,F", "input": "2", "move": "..." }]
                    if (const JsonValue* sp = v.find("specials")) {
                        std::vector<SpecialMove> specials;
                        for (const JsonValue& s : sp->asArray()) {
                            const Input in = parseInput(s.at("input").asString());
                            specials.push_back({parseMotion(s.at("motion").asString()), in.button, s.at("move").asString()});
                        }
                        style.setSpecials(std::move(specials));
                    }
                    // "strings": [{ "name": "...", "steps": [{ "input": "1", "move": "jab", "cut": 0.6 }, ...] }]
                    if (const JsonValue* st = v.find("strings")) {
                        std::vector<KomboString> strings;
                        for (const JsonValue& s : st->asArray()) {
                            KomboString ks{s.string("name", ""), {}};
                            for (const JsonValue& step : s.at("steps").asArray()) {
                                ks.steps.push_back({parseInput(step.at("input").asString()), step.at("move").asString(), step.number("cut", 0.0), step.number("start", -1.0)});
                            }
                            strings.push_back(std::move(ks));
                        }
                        style.setStrings(std::move(strings));
                    }
                    return style;
                }));
            }
        }
        // characters: who plays each style (name, title, bio, model)
        if (const JsonValue* chars = root.find("characters")) {
            for (std::size_t i = 0; i < chars->asArray().size(); ++i) {
                lib.addCharacter(withContext("characters[" + std::to_string(i) + "]", chars->asArray()[i], [](const JsonValue& v) {
                    return CharacterData(v.at("id").asString(), v.string("name", ""), v.at("style").asString(),
                                         v.string("title", ""), v.string("bio", ""), v.string("model", ""));
                }));
            }
        }
    } catch (const LibraryLoadError&) {
        throw;
    } catch (const std::exception& e) {
        throw LibraryLoadError(e.what());
    }
    return lib;
}

MoveLibrary MoveLibrary::fromFile(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) throw LibraryLoadError("cannot open " + path);
    std::ostringstream text;
    text << in.rdbuf();
    try {
        return fromJsonText(text.str());
    } catch (const LibraryLoadError& e) {
        throw LibraryLoadError(path + ": " + e.what());
    }
}

void MoveLibrary::addClip(ClipInfo clip) {
    if (findClip(clips_, clip.id)) throw std::invalid_argument("duplicate clip id \"" + clip.id + "\"");
    clips_.push_back(std::move(clip));
}

void MoveLibrary::addMove(MoveData move) {
    if (findById(moves_, move.id())) throw std::invalid_argument("duplicate move id \"" + move.id() + "\"");
    moves_.push_back(std::move(move));
}

void MoveLibrary::addReaction(ReactionData reaction) {
    if (findById(reactions_, reaction.id())) throw std::invalid_argument("duplicate reaction id \"" + reaction.id() + "\"");
    reactions_.push_back(std::move(reaction));
}

void MoveLibrary::addGuard(GuardData guard) {
    if (findById(guards_, guard.id())) throw std::invalid_argument("duplicate guard id \"" + guard.id() + "\"");
    guards_.push_back(std::move(guard));
}

void MoveLibrary::addCharacter(CharacterData character) {
    if (findById(characters_, character.id())) throw std::invalid_argument("duplicate character id \"" + character.id() + "\"");
    characters_.push_back(std::move(character));
}

const CharacterData* MoveLibrary::character(std::string_view id) const { return findById(characters_, id); }

void MoveLibrary::addStyle(FightingStyle style) {
    if (findById(styles_, style.id())) throw std::invalid_argument("duplicate style id \"" + style.id() + "\"");
    styles_.push_back(std::move(style));
}

const FightingStyle* MoveLibrary::style(std::string_view id) const { return findById(styles_, id); }

void MoveLibrary::addWeapon(WeaponData weapon) {
    if (findById(weapons_, weapon.id())) throw std::invalid_argument("duplicate weapon id \"" + weapon.id() + "\"");
    weapons_.push_back(std::move(weapon));
}

const WeaponData* MoveLibrary::weapon(std::string_view id) const { return findById(weapons_, id); }

void MoveLibrary::addMovement(MovementData movement) {
    if (findById(movements_, movement.id())) throw std::invalid_argument("duplicate movement id \"" + movement.id() + "\"");
    movements_.push_back(std::move(movement));
}

const MovementData* MoveLibrary::movement(std::string_view id) const { return findById(movements_, id); }

void MoveLibrary::setGetup(Pose from, ClipRange clip, double rate) {
    for (auto& g : getups_) {
        if (g.from == from) { g.clip = std::move(clip); g.rate = rate; return; }
    }
    getups_.push_back({from, std::move(clip), rate});
}

const ClipRange* MoveLibrary::getup(Pose from) const {
    for (const auto& g : getups_) {
        if (g.from == from) return &g.clip;
    }
    return nullptr;
}

double MoveLibrary::getupRate(Pose from) const {
    for (const auto& g : getups_) {
        if (g.from == from) return g.rate;
    }
    return 1.0;
}

const ClipInfo* MoveLibrary::clip(std::string_view id) const { return findClip(clips_, id); }
const MoveData* MoveLibrary::move(std::string_view id) const { return findById(moves_, id); }
const ReactionData* MoveLibrary::reaction(std::string_view id) const { return findById(reactions_, id); }
const GuardData* MoveLibrary::guard(std::string_view id) const { return findById(guards_, id); }

}  // namespace sd
