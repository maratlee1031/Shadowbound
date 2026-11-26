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

void checkStaging(const MoveLibrary& lib, const MoveData& m, const std::string& where, std::vector<std::string>& out) {
    const MoveStaging& st = m.staging();
    const auto inside = [&m](double t) { return t >= m.clip().from - kTimeEpsilon && t <= m.clip().to + kTimeEpsilon; };
    if (st.lift.height != 0.0 && !(st.lift.to > st.lift.from && inside(st.lift.from) && inside(st.lift.to) && st.lift.ramp >= 0.0)) {
        out.push_back(where + ": \"lift\" must lie inside the clip window, with \"to\" after \"from\"");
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
    checkReactions(lib, out);
    checkGuards(lib, out);
    checkStyles(lib, out);
    checkWeapons(lib, out);
    return out;
}

void LibraryValidator::checkClipRefs(const MoveLibrary& lib, std::vector<std::string>& out) const {
    for (const ClipInfo& c : lib.clips()) {
        if (c.file.empty()) out.push_back("clip " + q(c.id) + ": empty file path");
    }
    checkLocomotion(lib, lib.locomotion(), "locomotion", out);
    for (const auto& [pose, range] : lib.getups()) checkRange(lib, range, std::string("getups.") + toString(pose), out);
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
    }
}

void LibraryValidator::checkStyles(const MoveLibrary& lib, std::vector<std::string>& out) const {
    static constexpr Button kButtons[] = {Button::Punch, Button::Kick, Button::Dodge, Button::Guard};
    for (const FightingStyle& style : lib.styles()) {
        const std::string where = "style " + q(style.id());
        checkLocomotion(lib, style.locomotion(), where + " locomotion", out);
        for (Button b : kButtons) {
            if (!style.controls().action(b, Direction::Neutral)) {
                out.push_back(where + ": " + toString(b) + " has no \"neutral\" binding to fall back on");
            }
        }
        for (const auto& [input, id] : style.controls().bindings()) {
            const std::string what = where + " " + toString(input.first) + "+" + toString(input.second) + " -> " + q(id);
            const MoveData* move = lib.move(id);
            const GuardData* guard = lib.guard(id);
            if (!move && !guard) {
                out.push_back(what + ": no such move or guard");
                continue;
            }
            const bool stomp = move && std::any_of(move->hits().begin(), move->hits().end(),
                                                   [](const HitData& h) { return h.hitsDowned; });
            const bool standingStrike = move && !move->isThrow() && move->startPose() == Pose::Stand && !stomp;
            switch (input.first) {
                case Button::Punch:
                case Button::Kick:
                    if (!standingStrike) out.push_back(what + ": punch and kick do standing strikes");
                    break;
                case Button::Dodge:
                    if (!guard || guard->kind() != GuardKind::Dodge) out.push_back(what + ": dodge must be a dodge");
                    break;
                case Button::Guard:
                    if (!(guard && guard->kind() == GuardKind::Block) && !(move && move->isThrow())) {
                        out.push_back(what + ": guard must be a block or a throw");
                    }
                    break;
            }
        }
    }
}

void LibraryValidator::checkWeapons(const MoveLibrary& lib, std::vector<std::string>& out) const {
    for (const WeaponData& w : lib.weapons()) {
        const std::string where = "weapon " + q(w.id());
        if (w.hand() != "RightHand" && w.hand() != "LeftHand") out.push_back(where + ": hand must be RightHand or LeftHand");
        if (w.strikes() && !(w.shape().blade > 0.0 && w.shape().width > 0.0)) out.push_back(where + ": a blade needs a length and a width");
        if (w.kind() == WeaponKind::Shield && !(w.shape().radius > 0.0)) out.push_back(where + ": a shield needs a radius");
    }
    for (const MoveData& m : lib.moves()) {
        const std::string where = "move " + q(m.id());
        const WeaponData* w = m.weapon().empty() ? nullptr : lib.weapon(m.weapon());
        if (!m.weapon().empty() && !w) out.push_back(where + ": unknown weapon " + q(m.weapon()));
        const bool bladeHits = std::any_of(m.hits().begin(), m.hits().end(), [](const HitData& h) { return h.limb == "Weapon"; });
        if (bladeHits && (!w || !w->strikes())) out.push_back(where + ": a \"Weapon\" hit needs the move's \"weapon\" to be a blade");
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
