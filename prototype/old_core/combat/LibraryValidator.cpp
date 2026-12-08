#include "combat/LibraryValidator.h"

#include <algorithm>
#include <cmath>

#include "combat/MoveLibrary.h"

namespace sd {

namespace {

constexpr double kTimeEpsilon = 1e-6;

std::string q(const std::string& s) { return "\"" + s + "\""; }

void checkRange(const MoveLibrary& lib, const ClipRange& r, const std::string& where, std::vector<std::string>& out) {
    if (!lib.clip(r.clip)) out.push_back(where + ": unknown clip " + q(r.clip));
    if (!(r.from >= 0.0)) out.push_back(where + ": \"from\" must be >= 0");
    if (!(r.to > r.from)) out.push_back(where + ": \"to\" must be after \"from\"");
}

void checkLocomotion(const MoveLibrary& lib, const LocomotionData& loco, const std::string& where,
                     std::vector<std::string>& out) {
    if (loco.idles.empty()) out.push_back(where + ": needs at least one idle");
    for (std::size_t i = 0; i < loco.idles.size(); ++i) {
        checkRange(lib, loco.idles[i], where + ".idle[" + std::to_string(i) + "]", out);
    }
    checkRange(lib, loco.forward, where + ".forward", out);
    checkRange(lib, loco.backward, where + ".backward", out);
    if (loco.forwardSpeed <= 0.0 || loco.backwardSpeed <= 0.0) out.push_back(where + ": speeds must be positive");
    if (loco.forwardRate <= 0.0 || loco.backwardRate <= 0.0) out.push_back(where + ": rates must be positive");
}

void checkRootMotion(const std::vector<RootMotionSpan>& spans, const ClipRange& clip, const std::string& where,
                     std::vector<std::string>& out) {
    for (const RootMotionSpan& s : spans) {
        if (!(s.to > s.from && s.from >= clip.from - kTimeEpsilon && s.to <= clip.to + kTimeEpsilon) || s.scale < 0.0) {
            out.push_back(where + ": \"rootMotion\" spans must lie inside the clip window, with a scale of 0 or more");
            return;
        }
    }
}

void checkStaging(const MoveLibrary& lib, const MoveData& m, const std::string& where, std::vector<std::string>& out) {
    const MoveStaging& st = m.staging();
    const auto inside = [&m](double t) { return t >= m.clip().from - kTimeEpsilon && t <= m.clip().to + kTimeEpsilon; };
    // A lift may start before the move (a clip that begins in the air, brought down to the floor
    // and eased up) or run on past its end (a jump cut short in the air): it only has to overlap it.
    if (st.lift.height != 0.0 && !(st.lift.to > st.lift.from && st.lift.from < m.clip().to && st.lift.to > m.clip().from &&
                                   st.lift.ramp >= 0.0)) {
        out.push_back(where + ": \"lift\" must overlap the clip window, with \"to\" after \"from\"");
    }
    if (st.hold) {
        if (m.pairing().mode == Pairing::Mode::None) out.push_back(where + ": only throws can \"hold\" the victim");
        if (!(st.hold->to > st.hold->from && inside(st.hold->from) && inside(st.hold->to))) {
            out.push_back(where + ": \"hold\" must lie inside the clip window, with \"to\" after \"from\"");
        }
        if (st.hold->victimBone.empty() || st.hold->attackerBones.empty()) {
            out.push_back(where + ": \"hold\" needs a victim bone and attacker bones");
        }
        if (st.hold->vertical && st.hold->mover != Hold::Mover::Attacker) {
            out.push_back(where + ": a \"vertical\" hold must move the attacker (a victim on its feet can't be lifted)");
        }
        if (!st.hold->squeeze.empty() && st.hold->squeeze != "legs" && st.hold->squeeze != "arms") {
            out.push_back(where + ": \"squeeze\" must be legs or arms");
        }
    }
    checkRootMotion(st.rootMotion, m.clip(), where, out);
    if (st.recover) {
        checkRange(lib, st.recover->clip, where + " recover", out);
        if (!(st.recover->rate > 0.0) || st.recover->blendIn < 0.0) out.push_back(where + ": bad \"recover\" rate or blendIn");
        if (m.endPose() != Pose::Stand) out.push_back(where + ": a move that recovers onto its feet cannot end lying");
    }
}

}  // namespace

std::vector<std::string> LibraryValidator::check(const MoveLibrary& lib) const {
    std::vector<std::string> out;
    checkClipRefs(lib, out);
    checkMoves(lib, out);
    checkChains(lib, out);
    checkReactions(lib, out);
    checkGuards(lib, out);
    checkMovements(lib, out);
    checkEnergy(lib, out);
    checkStyles(lib, out);
    checkCharacters(lib, out);
    checkWeapons(lib, out);
    return out;
}

// Follow-ups: pressed with an attack button inside the move, into a standing move (no throw: the
// opponent is still reeling from the cut, nobody to grab)
void LibraryValidator::checkChains(const MoveLibrary& lib, std::vector<std::string>& out) const {
    for (const MoveData& m : lib.moves()) {
        for (const ChainLink& c : m.chains()) {
            const std::string where = "move " + q(m.id()) + " chain " + toString(c.button) + " -> " + q(c.into);
            if (!isAttackButton(c.button) && c.button != Button::Super) {
                out.push_back(where + ": only 拳, 腳 and 大招 go on into another move");
            }
            if (!(c.from < c.to) || c.from < m.clip().from || c.to > m.clip().to) {
                out.push_back(where + ": its window must lie inside the move's clip");
            }
            const MoveData* next = lib.move(c.into);
            if (!next) out.push_back(where + ": no such move");
            else if (next->isThrow() || next->startPose() != Pose::Stand) out.push_back(where + ": must go on into a standing strike");
        }
    }
}

void LibraryValidator::checkClipRefs(const MoveLibrary& lib, std::vector<std::string>& out) const {
    for (const ClipInfo& c : lib.clips()) {
        if (c.file.empty()) out.push_back("clip " + q(c.id) + ": empty file path");
    }
    checkLocomotion(lib, lib.locomotion(), "locomotion", out);
    for (const GetupData& g : lib.getups()) {
        checkRange(lib, g.clip, std::string("getups.") + toString(g.from), out);
        if (!(g.rate > 0.0)) out.push_back(std::string("getups.") + toString(g.from) + ": \"rate\" must be positive");
    }
}

void LibraryValidator::checkMoves(const MoveLibrary& lib, std::vector<std::string>& out) const {
    for (const MoveData& m : lib.moves()) {
        const std::string where = "move " + q(m.id());
        checkRange(lib, m.clip(), where, out);
        if (m.hits().empty()) out.push_back(where + ": has no hits");
        const HitData* prev = nullptr;
        for (const HitData& h : m.hits()) {
            if (h.time < m.clip().from - kTimeEpsilon || h.time > m.clip().to + kTimeEpsilon) {
                out.push_back(where + ": hit at " + std::to_string(h.time) + " s is outside the clip window");
            }
            if (h.window <= 0.0) out.push_back(where + ": hit window must be positive");
            if (prev && h.activeStart() < prev->activeEnd()) out.push_back(where + ": hits overlap");
            if (h.damage < 0) out.push_back(where + ": negative damage");
            if (h.knockback < 0.0 || h.pushback < 0.0) out.push_back(where + ": negative knockback or pushback");
            if (h.launch < 0.0) out.push_back(where + ": negative \"launch\"");
            if (h.launch > 0.0) {   // a launcher's reaction goes up into the air first
                const ReactionData* r = lib.reaction(h.onHit);
                if (r && (r->steps().empty() || r->steps().front().endPose != Pose::Air)) {
                    out.push_back(where + ": a launcher's reaction must start by going up into the air (first step ends \"air\")");
                }
            }
            if (h.range < 0.0) out.push_back(where + ": negative \"range\"");
            if (h.isShot() && h.level == AttackLevel::Throw) out.push_back(where + ": a shot can't be a throw");
            if (h.isShot() && h.range < h.reach) out.push_back(where + ": a shot's \"range\" must reach at least its \"reach\"");
            const ReactionData* r = lib.reaction(h.onHit);
            if (!r) {
                out.push_back(where + ": unknown reaction " + q(h.onHit));
            } else if (h.level == AttackLevel::Throw) {
                if (m.pairing().mode == Pairing::Mode::None) out.push_back(where + ": a throw needs \"pairing\"");
                if (!r->isPaired()) {
                    out.push_back(where + ": throw reaction " + q(r->id()) + " must start with a \"sync\" step");
                } else if (m.pairing().mode == Pairing::Mode::SharedSpace &&
                           std::fabs(r->steps().front().range.from - h.time) > 1e-3) {
                    // recorded together: both clips share one timeline. (Clips recorded apart may be
                    // offset in time: the victim's clip then runs from its own "from" in step.)
                    out.push_back(where + ": synced reaction " + q(r->id()) + " must start at the grab time " +
                                  std::to_string(h.time));
                }
            } else if (r->isPaired()) {
                out.push_back(where + ": strike uses the throw reaction " + q(r->id()));
            }
            prev = &h;
        }
        if (m.blendIn() < 0.0 || m.blendOut() < 0.0) out.push_back(where + ": negative blend time");
        if (!(m.rate() > 0.0)) out.push_back(where + ": \"rate\" must be positive");
        double paceEnd = m.clip().from;
        for (const PaceSpan& s : m.pace()) {
            if (!(s.rate > 0.0) || !(s.to > s.from) || s.from < paceEnd - kTimeEpsilon || s.to > m.clip().to + kTimeEpsilon) {
                out.push_back(where + ": \"pace\" spans must lie inside the clip window, in order, apart, with a positive rate");
                break;
            }
            paceEnd = s.to;
        }
        if (m.cost() < 0.0) out.push_back(where + ": negative \"cost\"");
        if (m.endPose() != Pose::Stand && !lib.getup(m.endPose())) {
            out.push_back(where + ": ends " + std::string(toString(m.endPose())) + " but \"getups\" has no way up from it");
        }
        checkStaging(lib, m, where, out);
    }
}

void LibraryValidator::checkReactions(const MoveLibrary& lib, std::vector<std::string>& out) const {
    for (const ReactionData& r : lib.reactions()) {
        const std::string where = "reaction " + q(r.id());
        if (r.steps().empty()) {
            out.push_back(where + ": has no steps");
            continue;
        }
        for (std::size_t i = 0; i < r.steps().size(); ++i) {
            const ReactionStep& s = r.steps()[i];
            checkRange(lib, s.range, where + " step " + std::to_string(i + 1), out);
            if (s.holdEnd < 0.0) out.push_back(where + ": negative holdEnd");
            if (!(s.rate > 0.0)) out.push_back(where + ": step " + std::to_string(i + 1) + " \"rate\" must be positive");
            if (i > 0 && s.syncWithAttacker) out.push_back(where + ": only the first step can be synced");
            if (i > 0 && r.steps()[i - 1].endPose != s.startPose) {
                out.push_back(where + ": step " + std::to_string(i) + " ends " + toString(r.steps()[i - 1].endPose) +
                              " but step " + std::to_string(i + 1) + " starts " + toString(s.startPose));
            }
        }
        if (r.endPose() != Pose::Stand) {
            out.push_back(where + ": must end standing (ends " + std::string(toString(r.endPose())) + ")");
        }
    }
}

void LibraryValidator::checkGuards(const MoveLibrary& lib, std::vector<std::string>& out) const {
    for (const GuardData& g : lib.guards()) {
        const std::string where = "guard " + q(g.id());
        checkRange(lib, g.clip(), where, out);
        if (!(g.clip().from <= g.activeFrom() && g.activeFrom() < g.activeTo() && g.activeTo() <= g.clip().to)) {
            out.push_back(where + ": \"active\" must lie inside [from, to]");
        }
        if (g.blockedLevels().empty()) out.push_back(where + ": blocks nothing");
        if (g.blocks(AttackLevel::Throw)) out.push_back(where + ": throws cannot be blocked");
        if (g.impact()) {
            checkRange(lib, *g.impact(), where + " impact", out);
            if (g.isDodge()) out.push_back(where + ": a dodge is never hit, so it has no \"impact\"");
        }
    }
}

void LibraryValidator::checkMovements(const MoveLibrary& lib, std::vector<std::string>& out) const {
    for (const MovementData& m : lib.movements()) {
        const std::string where = "movement " + q(m.id());
        checkRange(lib, m.clip(), where, out);
        if (!(m.rate() > 0.0)) out.push_back(where + ": \"rate\" must be positive");
        checkRootMotion(m.rootMotion(), m.clip(), where, out);
        if (lib.move(m.id()) || lib.guard(m.id())) out.push_back(where + ": the id is also a move or a guard");
    }
    for (const GuardData& g : lib.guards()) {
        if (lib.move(g.id())) out.push_back("guard " + q(g.id()) + ": the id is also a move");
    }
}

void LibraryValidator::checkEnergy(const MoveLibrary& lib, std::vector<std::string>& out) const {
    // the tempo: every factor speeds up or slows down, and its exceptions name real moves
    const Tempo& t = lib.tempo();
    if (!(t.moves > 0.0) || !(t.movements > 0.0)) out.push_back("tempo: \"moves\" and \"movements\" must be positive");
    for (const auto& [kind, f] : t.byKind) {
        if (!(f > 0.0)) out.push_back("tempo byKind " + q(kind) + ": must be positive");
    }
    for (const auto& [id, f] : t.byMove) {
        if (!(f > 0.0)) out.push_back("tempo byMove " + q(id) + ": must be positive");
        if (!lib.move(id)) out.push_back("tempo byMove " + q(id) + ": no such move");
    }
    const EnergyRules& e = lib.energyRules();
    if (!(e.max > 0.0)) out.push_back("energy: \"max\" must be positive");
    if (e.perDamage < 0.0 || e.block < 0.0 || e.whiffedGuard < 0.0) out.push_back("energy: gains and losses must not be negative");
    for (const MoveData& m : lib.moves()) {
        if (m.cost() > e.max) out.push_back("move " + q(m.id()) + ": costs more energy than a full bar");
    }
}

// Specials and kombo strings: their moves exist and are standing strikes (specials may also be
// command grabs), a string starts with what its first input does on its own, and each step's
// cut lies inside that step's clip.
void LibraryValidator::checkKombat(const MoveLibrary& lib, const FightingStyle& style, const std::string& where,
                                   std::vector<std::string>& out) const {
    for (const SpecialMove& s : style.specials()) {
        const std::string what = where + " special -> " + q(s.moveId);
        const MoveData* m = lib.move(s.moveId);
        if (!m) { out.push_back(what + ": no such move"); continue; }
        if (m->startPose() != Pose::Stand) out.push_back(what + ": a special starts standing");
        if (s.motion.size() < 2) out.push_back(what + ": a motion has at least two directions (\"B,F\")");
        if (!isAttackButton(s.button)) out.push_back(what + ": ends with an attack button");
    }
    for (const KomboString& ks : style.strings()) {
        const std::string what = where + " string " + q(ks.name);
        if (ks.steps.size() < 2) { out.push_back(what + ": a string has at least two steps"); continue; }
        for (std::size_t i = 0; i < ks.steps.size(); ++i) {
            const StringStep& st = ks.steps[i];
            const MoveData* m = lib.move(st.moveId);
            if (!m) { out.push_back(what + " step " + std::to_string(i + 1) + ": no such move " + q(st.moveId)); continue; }
            if (m->startPose() != Pose::Stand || m->isThrow()) out.push_back(what + " step " + std::to_string(i + 1) + ": must be a standing strike");
            if (i + 1 < ks.steps.size() && (st.cut < m->hits().back().time - 1e-9 || st.cut > m->clip().to + 1e-9)) {
                out.push_back(what + " step " + std::to_string(i + 1) + ": \"cut\" must lie between its last blow and the end of its clip");
            }
            if (st.start >= 0.0 && (st.start < m->clip().from - 1e-9 || st.start >= m->hits().front().time)) {
                out.push_back(what + " step " + std::to_string(i + 1) + ": \"start\" must lie between its clip's start and its first blow");
            }
        }
        const StringStep& first = ks.steps.front();
        const std::string* own = style.controls().action(first.input.button, first.input.direction);
        if (!own || *own != first.moveId) out.push_back(what + ": starts with " + q(first.moveId) + " but " + toString(first.input) + " does " + (own ? q(*own) : std::string("nothing")));
    }
}

void LibraryValidator::checkStyles(const MoveLibrary& lib, std::vector<std::string>& out) const {
    // the four-button layout (拳 腳 防 動 + super) or the Mortal Kombat-style one (1 2 3 4 擋 摔 + super)
    static const std::vector<Button> kOld = {Button::Punch, Button::Kick, Button::Guard, Button::Move, Button::Super};
    static const std::vector<Button> kNew = {Button::One, Button::Two, Button::Three, Button::Four, Button::Block, Button::Throw, Button::Super};
    for (const FightingStyle& style : lib.styles()) {
        const std::string where = "style " + q(style.id());
        checkLocomotion(lib, style.locomotion(), where + " locomotion", out);
        const bool kombat = style.controls().action(Button::One, Direction::Neutral) != nullptr;
        for (Button b : kombat ? kNew : kOld) {
            if (!style.controls().action(b, Direction::Neutral)) {
                out.push_back(where + ": " + toString(b) + " has no \"neutral\" binding to fall back on");
            }
        }
        for (const auto& [input, id] : style.controls().bindings()) {
            const std::string what = where + " " + toString(input.first) + "+" + toString(input.second) + " -> " + q(id);
            const MoveData* move = lib.move(id);
            const GuardData* guard = lib.guard(id);
            const MovementData* movement = lib.movement(id);
            if (!move && !guard && !movement) {
                out.push_back(what + ": no such move, guard or movement");
                continue;
            }
            const bool stomp = move && std::any_of(move->hits().begin(), move->hits().end(),
                                                   [](const HitData& h) { return h.hitsDowned; });
            const bool standing = move && move->startPose() == Pose::Stand && !stomp;
            switch (input.first) {
                case Button::Punch:
                case Button::Kick:
                case Button::One:
                case Button::Two:
                case Button::Three:
                case Button::Four:
                    if (!(standing && !move->isSuper() && !move->isThrow())) {
                        out.push_back(what + ": attack buttons do standing strikes (not supers or throws)");
                    }
                    break;
                case Button::Guard:
                case Button::Block:
                    if (!guard) out.push_back(what + ": guard must be a block or a dodge");
                    break;
                case Button::Throw:
                    if (!(standing && move->isThrow())) out.push_back(what + ": throw must be a standing throw");
                    break;
                case Button::Move:
                    if (!movement) out.push_back(what + ": move must be a movement (a roll, flip or jump)");
                    break;
                case Button::Super:
                    if (!(standing && move->isSuper())) out.push_back(what + ": super must be a standing move with a \"cost\"");
                    break;
            }
        }
        checkKombat(lib, style, where, out);
        // the wake-up: a super thrown on the way up (it starts from its own first frame, not from
        // the lying pose like a floor attack), and no throw (nobody to grab from the floor)
        if (style.hasWakeUp()) {
            const std::string what = where + " wakeUp -> " + q(style.wakeUp());
            const MoveData* move = lib.move(style.wakeUp());
            if (!move) out.push_back(what + ": no such move");
            else if (move->startPose() != Pose::Stand || move->isThrow() || !move->isSuper()) {
                out.push_back(what + ": a wake-up must be a super (with a \"cost\") that isn't a throw or a floor attack");
            }
        }
    }
}

void LibraryValidator::checkCharacters(const MoveLibrary& lib, std::vector<std::string>& out) const {
    for (const CharacterData& c : lib.characters()) {
        const std::string where = "character " + q(c.id());
        if (c.name().empty()) out.push_back(where + ": needs a name");
        if (!lib.style(c.styleId())) out.push_back(where + ": unknown style " + q(c.styleId()));
        if (!c.model().empty() && c.model().find('.') == std::string::npos) {
            out.push_back(where + ": \"model\" must be a model file (e.g. characters/Ch15.fbx)");
        }
    }
}

void LibraryValidator::checkWeapons(const MoveLibrary& lib, std::vector<std::string>& out) const {
    for (const WeaponData& w : lib.weapons()) {
        const std::string where = "weapon " + q(w.id());
        if (w.hand() != "RightHand" && w.hand() != "LeftHand") out.push_back(where + ": hand must be RightHand or LeftHand");
        if (w.strikes() && !(w.shape().blade > 0.0 && w.shape().width > 0.0)) out.push_back(where + ": a blade needs a length and a width");
        if (w.kind() == WeaponKind::Shield && !(w.shape().radius > 0.0)) out.push_back(where + ": a shield needs a radius");
        if (w.kind() == WeaponKind::Gun && !(w.shape().barrel > 0.0)) out.push_back(where + ": a gun needs a barrel length");
    }
    for (const MoveData& m : lib.moves()) {
        const std::string where = "move " + q(m.id());
        const WeaponData* w = m.weapon().empty() ? nullptr : lib.weapon(m.weapon());
        if (!m.weapon().empty() && !w) out.push_back(where + ": unknown weapon " + q(m.weapon()));
        const bool bladeHits = std::any_of(m.hits().begin(), m.hits().end(), [](const HitData& h) { return h.limb == "Weapon"; });
        if (bladeHits && (!w || !w->strikes())) out.push_back(where + ": a \"Weapon\" hit needs the move's \"weapon\" to be a blade");
        const bool shots = std::any_of(m.hits().begin(), m.hits().end(), [](const HitData& h) { return h.isShot(); });
        if (shots && (!w || w->kind() != WeaponKind::Gun)) out.push_back(where + ": a shot needs the move's \"weapon\" to be a gun");
    }
    for (const FightingStyle& style : lib.styles()) {
        const std::string where = "style " + q(style.id());
        std::vector<std::string> hands;
        for (const std::string& id : style.weapons()) {
            const WeaponData* w = lib.weapon(id);
            if (!w) { out.push_back(where + ": unknown weapon " + q(id)); continue; }
            if (std::find(hands.begin(), hands.end(), w->hand()) != hands.end()) out.push_back(where + ": two weapons in the " + w->hand());
            hands.push_back(w->hand());
        }
    }
}

}  // namespace sd
