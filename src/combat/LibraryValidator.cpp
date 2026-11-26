#include "combat/LibraryValidator.h"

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

}  // namespace

std::vector<std::string> LibraryValidator::check(const MoveLibrary& lib) const {
    std::vector<std::string> out;
    checkClipRefs(lib, out);
    checkMoves(lib, out);
    checkReactions(lib, out);
    checkGuards(lib, out);
    return out;
}

void LibraryValidator::checkClipRefs(const MoveLibrary& lib, std::vector<std::string>& out) const {
    for (const ClipInfo& c : lib.clips()) {
        if (c.file.empty()) out.push_back("clip " + q(c.id) + ": empty file path");
    }
    const LocomotionData& loco = lib.locomotion();
    if (loco.idles.empty()) out.push_back("locomotion: needs at least one idle");
    for (std::size_t i = 0; i < loco.idles.size(); ++i) {
        checkRange(lib, loco.idles[i], "locomotion.idle[" + std::to_string(i) + "]", out);
    }
    checkRange(lib, loco.forward, "locomotion.forward", out);
    checkRange(lib, loco.backward, "locomotion.backward", out);
    if (loco.forwardSpeed <= 0.0 || loco.backwardSpeed <= 0.0) out.push_back("locomotion: speeds must be positive");
    if (loco.forwardRate <= 0.0 || loco.backwardRate <= 0.0) out.push_back("locomotion: rates must be positive");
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

}  // namespace sd
