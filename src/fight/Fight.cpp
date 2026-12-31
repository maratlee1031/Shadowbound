#include "fight/Fight.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace sd::fight {

Fight::Fight(const KombatLibrary& lib, const std::string& left, const std::string& right, double distance)
    : lib_(lib) {
    fighters_[0] = std::make_unique<Fighter>(lib.character(left), lib, -distance / 2, 1);
    fighters_[1] = std::make_unique<Fighter>(lib.character(right), lib, distance / 2, -1);
    fighters_[0]->setOpponent(fighters_[1].get());
    fighters_[1]->setOpponent(fighters_[0].get());
    lastX_ = {fighters_[0]->x(), fighters_[1]->x()};
}

void Fight::step(const FrameInput& left, const FrameInput& right) {
    events_.clear();
    FrameInput hands[2] = {left, right};
    for (int i = 0; i < 2; ++i)
        if (Trial* t = trial(i)) t->drive(*this, i, hands[i]);
    at(0).readInput(awake_[1] < 0 ? hands[0] : FrameInput{}, hitstop_ == 0);
    at(1).readInput(awake_[0] < 0 ? hands[1] : FrameInput{}, hitstop_ == 0);
    ++frame_;
    if (hitstop_ > 0) {   // frozen on a blow: presses are remembered, nothing moves
        --hitstop_;
        return;
    }
    for (int i = 0; i < 2; ++i)
        if (at(i).linking()) at(1 - i).keepReeling();   // a kombo goes on: the body waits for its next blow
    for (int i = 0; i < 2; ++i)   // one that is not to be executed: the blow only sends it down to get up again
        if (at(1 - i).terms().mercy && at(1 - i).executionOpen() && at(i).pressed(kAttackButtons)) at(1 - i).riseAgain();
    resolveDoom();
    at(0).update();
    at(1).update();
    for (int i = 0; i < 2; ++i)
        if (Trial* t = trial(i)) t->update(*this, i);
    resolveBlinks();
    resolveLandings();
    resolvePaired();
    resolveEnders();
    resolveEscapes();
    dealPairedDamage();
    keepApart();
    keepInPicture();
    for (int i = 0; i < 2; ++i)
        if (at(i).canAct() && !at(i).airborne()) at(i).faceTowards(at(1 - i).x());
    checkHits();
    for (int i = 0; i < 2; ++i)
        if (!at(1 - i).inCombo()) combo_[static_cast<std::size_t>(i)] = 0;
    // the end of the round: dazed, then the knockout (a fatality says so itself)
    for (int i = 0; i < 2; ++i) {
        std::size_t k = static_cast<std::size_t>(i);
        Finish now = at(i).finish();
        if (now != lastFinish_[k] && now == Finish::Alive) lastFinish_[k] = now;   // (Fighter::riseAgain)
        if (now != lastFinish_[k]) {
            FightEvent e;
            e.attacker = 1 - i;
            e.x = at(i).x();
            e.z = 120.0;
            if (now == Finish::Dazed) e.type = FightEvent::Type::FinishHim;
            else if (!at(i).pairedVictim()) e.type = FightEvent::Type::KO;
            else e.type = FightEvent::Type::Fatality;
            if (e.type != FightEvent::Type::Fatality) emit(e);
            lastFinish_[k] = now;
        }
    }
}

std::uint32_t Fight::checksum() const {
    std::uint32_t h = 2166136261u;
    const auto add = [&h](std::int64_t v) {
        for (int i = 0; i < 8; ++i) h = (h ^ static_cast<std::uint8_t>(v >> (8 * i))) * 16777619u;
    };
    add(hitstop_);
    for (const auto& f : fighters_) {
        add(std::llround(f->x() * 1000.0));
        add(std::llround(f->y() * 1000.0));
        add(f->facing());
        add(f->health());
        add(f->meter());
        for (const char* c = f->stateName(); *c; ++c) add(*c);
    }
    return h;
}

int Fight::winner() const {
    for (int i = 0; i < 2; ++i)
        if (fighters_[static_cast<std::size_t>(i)]->finished()) return 1 - i;
    return -1;
}

void Fight::setStageHalfWidth(double half) {
    stageHalf_ = std::max(half, at(0).data().width + at(1).data().width);   // (room for the two of them at least)
    keepApart();
}

// The pushboxes: two fighters on their feet (or in the air) never overlap, and both stay on the
// stage; one against the edge makes the other give way instead. Whoever walks or lunges into the other
// is stopped dead; two already in one another (one came down on the other) part over a few frames.
void Fight::keepApart() {
    Fighter& a = at(0);
    Fighter& b = at(1);
    double lo = -stageHalf_, hi = stageHalf_;
    if (a.pairedVictim() || b.pairedVictim()) {
        // in a move for two the wall that stops one stops both: they stay where the recording has them to one another
        double back = 0.0;
        for (const Fighter* f : {&a, &b}) {
            const double off = std::clamp(f->x(), lo + f->data().width, hi - f->data().width) - f->x();
            if (std::abs(off) > std::abs(back)) back = off;
        }
        a.setX(a.x() + back);
        b.setX(b.x() + back);
    }
    for (int i = 0; i < 2; ++i) {
        Fighter& f = at(i);
        Fighter& other = at(1 - i);
        const double x = std::clamp(f.x(), lo + f.data().width, hi - f.data().width);
        const double past = f.x() - x;   // driven into the wall
        f.setX(x);
        // MK: what the wall doesn't let a struck body give way, the one who struck it is driven back instead
        if (past != 0.0 && f.sinceStruck() < kWallPush && !f.airborne() && !other.airborne() && !f.pairedVictim()
            && !other.invulnerable() && past * (f.x() - other.x()) > 0.0)
            other.setX(std::clamp(other.x() - past, lo + other.data().width, hi - other.data().width));
    }
    if (a.invulnerable() || b.invulnerable() || a.pairedVictim() || b.pairedVictim()) return;
    const double wasApart = std::abs(lastX_[1] - lastX_[0]);
    if (a.lying() || b.lying()) {
        if (!b.lying()) keepOffFloored(a, b, wasApart);
        else if (!a.lying()) keepOffFloored(b, a, wasApart);
        return;
    }
    // under a juggled body the attacker keeps its distance, as far as its blow still reaches: the legs
    // hang down towards it
    for (int i = 0; i < 2; ++i) {
        Fighter& under = at(i);
        const Fighter& body = at(1 - i);
        if (!body.juggled() || under.airborne()) continue;
        double keep = a.data().width + b.data().width + kJuggleRoom;
        if (const AttackData* blow = under.currentAttack())
            keep = std::min(keep, blow->hit.reach + body.data().hurt - 6.0);
        const double room = keep - std::abs(b.x() - a.x());
        const double in = wasApart - std::abs(b.x() - a.x());   // this frame's own step in: only that is taken back
        if (room > 0.0 && in > 0.0) under.setX(under.x() - (body.x() >= under.x() ? 1.0 : -1.0) * std::min(room, in));
    }
    // one high in the air goes over the other's head (MK: jump over to hit from the other side)
    for (const Fighter* f : {&a, &b})
        if (f->airborne() && f->canAct() == false && f->bodyHeight() > kOverHead) return;
    double gap = a.data().width + b.data().width;
    double dx = b.x() - a.x();
    // a lunge too long for one frame does not go through the other body on the floor: it is stopped at it
    // (a teleport comes out on the other side turned round to it)
    const double wasDx = lastX_[1] - lastX_[0];
    if (!a.airborne() && !b.airborne() && wasDx * dx < 0.0) {
        const bool aWent = std::abs(a.x() - lastX_[0]) >= std::abs(b.x() - lastX_[1]);
        Fighter& went = aWent ? a : b;
        const Fighter& stood = aWent ? b : a;
        if (went.facing() * (stood.x() - went.x()) < 0.0) {
            went.setX(stood.x() + (aWent ? -1.0 : 1.0) * (wasDx > 0.0 ? 1.0 : -1.0) * gap);
            dx = b.x() - a.x();
        }
    }
    if (std::abs(dx) >= gap) return;
    double side = dx > 0.0 ? 1.0 : dx < 0.0 ? -1.0 : static_cast<double>(a.facing());
    const double nearer = std::max(0.0, wasApart - std::abs(dx));   // this frame's own step in
    const double overlap = std::min(gap - std::abs(dx), nearer + kPartStep);
    gap = std::abs(dx) + overlap;   // how far apart they are now
    double ax = a.x() - side * overlap / 2, bx = b.x() + side * overlap / 2;
    // a body reeling from blows on its feet moves only by its own steps back (MK: no sliding); the
    // one stepping in after it is the one held back. A body juggled in the air is not shoved along either
    auto reeling = [](const Fighter& f) { return f.inCombo() && (!f.airborne() || f.juggled()) && !f.lying(); };
    if (reeling(b) && !reeling(a)) { ax = a.x() - side * overlap; bx = b.x(); }
    else if (reeling(a) && !reeling(b)) { bx = b.x() + side * overlap; ax = a.x(); }
    // against an edge: the other one takes the whole push
    if (ax < lo + a.data().width || ax > hi - a.data().width) {
        ax = std::clamp(ax, lo + a.data().width, hi - a.data().width);
        bx = ax + side * gap;
    } else if (bx < lo + b.data().width || bx > hi - b.data().width) {
        bx = std::clamp(bx, lo + b.data().width, hi - b.data().width);
        ax = bx - side * gap;
    }
    a.setX(ax);
    b.setX(bx);
}

// A body on the floor is in the way as well: nobody walks onto it (it would get up inside them), and
// one who is over it already steps off.
void Fight::keepOffFloored(const Fighter& body, Fighter& other, double wasApart) {
    if (other.airborne()) return;
    const double gap = body.data().width + other.data().width;
    const double dx = other.x() - body.x();
    if (std::abs(dx) >= gap) return;
    double side = dx > 0.0 ? 1.0 : dx < 0.0 ? -1.0 : -static_cast<double>(other.facing());
    const double edge = stageHalf_ - other.data().width;
    if (std::abs(body.x() + side * gap) > edge) side = -side;   // no room between the body and the wall
    const double nearer = std::max(0.0, wasApart - std::abs(dx));
    const double far = std::abs(body.x() + side * gap - other.x());
    other.setX(other.x() + side * std::min(far, nearer + kStepOff));
}

// The picture follows the two of them, and its edges stop them like walls (as in every fighting game
// seen from the side, MK's too): whoever moves away from the other past kMaxApart is held back.
void Fight::keepInPicture() {
    Fighter& a = at(0);
    Fighter& b = at(1);
    const double side = b.x() >= a.x() ? 1.0 : -1.0;
    const double over = std::abs(b.x() - a.x()) - kMaxApart;
    if (over > 0.0) {
        const double awayA = std::max(0.0, -side * (a.x() - lastX_[0]));
        const double awayB = std::max(0.0, side * (b.x() - lastX_[1]));
        if (awayA + awayB > 0.0) {
            const double share = std::min(1.0, over / (awayA + awayB));
            a.setX(a.x() + side * awayA * share);
            b.setX(b.x() - side * awayB * share);
        }
    }
    lastX_ = {a.x(), b.x()};
}

// A throw or an execution asked for the other fighter this frame: it is taken if it stands on the
// floor within range (it is put where the recording has it), otherwise the attacker misses.
void Fight::resolvePaired() {
    for (int i = 0; i < 2; ++i) {
        Fighter& a = at(i);
        PairedKind kind = a.pairedRequest();
        if (kind == PairedKind::None) continue;
        a.clearPairedRequest();
        Fighter& d = at(1 - i);
        const Paired* p = a.pairedMove(kind);
        if (!p) continue;
        double dist = std::abs(d.x() - a.x());
        // (an execution takes from anywhere: the body is put where the recording has it)
        bool takes = kind == PairedKind::Fatality ? d.dazed()
                   : dist <= p->range && !d.lying() && !d.airborne() && !d.invulnerable();
        if (!takes) {
            a.pairedWhiff(*p);
            continue;
        }
        if (isThrow(kind) && d.grabbing()) {   // both reached for a throw: neither gets it
            breakThrow(i);
            continue;
        }
        if (kind == PairedKind::Fatality) {
            execute(i, *p);
            continue;
        }
        const double t = p->behindAt >= 0.0 ? std::max(0.0, p->behindAt - p->vanish * kFrameTime)
                                            : p->start + p->startup * kFrameTime;
        takeHold(i, *p, kind, t, "");
    }
}

// Back from a blink: behind the other one, turned round to it. With no room there, between it and the wall, that one is
// pushed off the wall
void Fight::resolveBlinks() {
    for (int i = 0; i < 2; ++i) {
        Fighter& a = at(i);
        Fighter& d = at(1 - i);
        if (!a.takeComeback()) continue;
        const int side = d.x() >= a.x() ? 1 : -1;   // the one it comes out on
        const double apart = a.data().width + d.data().width + kBlinkApart;
        const double most = stageHalf_ - a.data().width - apart;
        if (d.x() * side > most) d.setX(side * most);
        a.setX(d.x() + side * apart);
        a.setFacing(-side);
        lastX_ = {at(0).x(), at(1).x()};
    }
}

// The one last kill, from wherever the two stand
void Fight::execute(int attacker, const Paired& p) {
    at(1 - attacker).setFinished();
    at(attacker).setExecutionsDone(at(attacker).executionsDone() + 1);
    const double t = p.behindAt >= 0.0 ? std::max(0.0, p.behindAt - p.vanish * kFrameTime) : p.start + p.startup * kFrameTime;
    takeHold(attacker, p, PairedKind::Fatality, t, "");
}

void Fight::awaken(int who) {
    Fighter& a = at(who);
    Fighter& d = at(1 - who);
    const double side = a.x() <= d.x() ? -1.0 : 1.0;
    a.awaken(side * kAwakeApart / 2);
    d.standReady(-side * kAwakeApart / 2);
    a.faceTowards(d.x());
    d.faceTowards(a.x());
    lastX_ = {at(0).x(), at(1).x()};
    hitstop_ = 0;
    ender_ = {};
    awake_[static_cast<std::size_t>(who)] = 0;
}

// An execution nobody was dazed for (FightTerms::doom, awakens): as soon as the one who does it has its hands free and
// both are on the floor
void Fight::resolveDoom() {
    for (int i = 0; i < 2; ++i) {
        Fighter& a = at(i);
        Fighter& d = at(1 - i);
        int& since = awake_[static_cast<std::size_t>(i)];
        if (a.finish() != Finish::Alive || d.finish() != Finish::Alive || a.pairedVictim() || d.pairedVictim()) continue;
        bool now = a.terms().doom > 0.0 && (d.health() <= d.maxHealth() * a.terms().doom || d.fought() >= FightTerms::kDoomAfter);
        if (since >= 0) {
            since = a.pressed(kAttackButtons) ? kPatience : since + 1;
            now |= since >= kPatience;
        }
        const Paired* p = now ? a.pairedMove(PairedKind::Fatality) : nullptr;
        if (p && a.canAct() && !a.airborne() && !d.airborne()) {
            execute(i, *p);
            return;
        }
    }
}

// How far both are moved along the stage for the move to have room between the walls, from clip time t till `last`
// (`stand`: and for the attacker to stand that far on its own side of the victim afterwards. Without that room it would step
// over the body on the floor, back to the side it came from)
double Fight::roomFor(const Paired& p, double t, double last, double origin, int facing, double width, bool centred, double stand) const {
    const double edge = stageHalf_ - width;
    double lo = 1e9, hi = -1e9;
    auto within = [&](double x) { lo = std::min(lo, x); hi = std::max(hi, x); };
    double victim = p.distance + (p.fromBehind ? 1 : -1) * lib_.clipTravel(p.victim, 0.0, t);
    constexpr double kLook = 0.1;   // s between two looks
    for (double at = t;; at += kLook) {
        within(origin + facing * lib_.clipTravel(p.attacker, 0.0, std::min(at, p.attacker.to)));
        within(origin + facing * victim);
        if (at >= last) break;
        victim += (p.fromBehind ? 1 : -1) * p.flung(at) * lib_.clipTravel(p.victim, std::min(at, p.victim.to), std::min(at + kLook, p.victim.to));
    }
    if (stand > 0.0) within(origin + facing * (victim - stand));
    if (centred || hi - lo > 2 * edge) return -(hi + lo) / 2;   // (an execution, or too long for the stage: in the middle of it)
    return lo < -edge ? -edge - lo : hi > edge ? edge - hi : 0.0;
}

// Both go into the move at clip time t, the victim to where the recording has it from the attacker
void Fight::takeHold(int attacker, const Paired& p, PairedKind kind, double t, const std::string& name) {
    Fighter& a = at(attacker);
    Fighter& d = at(1 - attacker);
    const double moved = lib_.clipTravel(p.victim, 0.0, t);   // the victim's way forward: to the attacker, or away
    const double ahead = p.distance + (p.fromBehind ? moved : -moved);
    const double come = lib_.clipTravel(p.attacker, 0.0, t);
    const bool behind = p.behindAt >= 0.0;   // gone, and back behind the other one, which still looks the way it did
    if (behind) a.setFacing(-a.facing());
    // where the attacker's recording begins. (Behind one that stands in the corner that is past the wall: both
    // are moved out of it, the victim pushed off the wall so that there is room behind its back)
    const double origin = behind ? d.x() - a.facing() * ahead : a.x() - a.facing() * come;
    const double place = origin + a.facing() * ahead;
    // an execution, which cuts to its own camera, is in the middle of the stage at once. A throw is seen to begin where they
    // stood: only what its first picture needs, and the rest little by little until its last blow
    const double end = std::max(p.attacker.to, p.victim.to);
    const double whole = roomFor(p, t, end, origin, a.facing(), d.data().width, kind == PairedKind::Fatality,
        kind == PairedKind::Fatality ? 0.0 : a.data().width + d.data().width + 8.0);
    const double back = kind == PairedKind::Fatality ? whole : roomFor(p, t, t, origin, a.facing(), d.data().width);
    const int settle = kind == PairedKind::Fatality ? 0 : kind == PairedKind::Ender ? kEnderSettle : kThrowSettle;
    const double off = place + back - d.x();
    if (behind) a.setX(origin + a.facing() * come + back);   // (unseen: there at once)
    if (Trial* rule = trial(1 - attacker); rule && isThrow(kind)) rule->thrown();
    a.startPairedAttacker(p, kind, t, behind ? 0.0 : back, settle, whole - back);
    d.startPairedVictim(p, kind, t, off, settle, a.facing(), whole - back);
    FightEvent e;
    e.type = kind == PairedKind::Fatality ? FightEvent::Type::Fatality : FightEvent::Type::Throw;
    e.attacker = attacker;
    e.attack = name;
    e.x = (a.x() + (behind ? 0.0 : back) + place + back) / 2;
    e.z = 120.0;
    e.frames = p.framesFrom(t);
    emit(e);
}

// A string landed whole: its ender goes on from the last blow once that has been seen
void Fight::resolveEnders() {
    for (int i = 0; i < 2; ++i) {
        NextEnder& next = ender_[static_cast<std::size_t>(i)];
        if (!next.string || --next.in > 0) continue;
        const KomboString& s = *next.string;
        next.string = nullptr;
        if (!at(1 - i).inCombo() || at(1 - i).airborne()) continue;
        takeHold(i, s.ender, PairedKind::Ender, s.ender.start, s.name);
    }
}

// one just grabbed who presses throw as well breaks it off
void Fight::resolveEscapes() {
    for (int i = 0; i < 2; ++i)
        if (const Trial* rule = trial(1 - i); at(1 - i).escapes() && !(rule && rule->held())) breakThrow(i);
}

void Fight::breakThrow(int attacker) {
    Fighter& a = at(attacker);
    Fighter& d = at(1 - attacker);
    a.breakThrow(true);
    d.breakThrow(false);
    FightEvent e;
    e.type = FightEvent::Type::ThrowEscape;
    e.attacker = attacker;
    e.x = (a.x() + d.x()) / 2;
    e.z = 120.0;
    emit(e);
}

// the hits of a throw or an execution
void Fight::dealPairedDamage() {
    for (int i = 0; i < 2; ++i) {
        std::vector<PairedBlow>& out = at(i).outgoingBlows();
        for (const auto& [planned, quick, last, cut] : out) {
            Fighter& d = at(1 - i);
            Strike blow;
            blow.damage = static_cast<int>(std::lround(planned * at(i).terms().deals * at(i).terms().throws * d.terms().takes));
            blow.paired = true;
            if (d.health() > 0) at(i).strengthen(blow);   // (not an execution's)
            const int damage = blow.damage;
            d.takeDamage(damage);
            at(i).heal(static_cast<int>(damage * at(i).terms().leech) + blow.heals);
            at(i).addMeter(5);
            std::size_t ai = static_cast<std::size_t>(i);
            combo_[ai] += 1;
            comboDamage_[ai] += damage;
            FightEvent e;
            e.type = FightEvent::Type::Hit;
            e.attacker = i;
            e.damage = damage;
            e.combo = combo_[ai];
            e.x = d.x();
            e.z = 110.0;
            e.paired = true;
            e.last = last;
            e.cut = cut;
            e.powers = std::move(blow.uses);
            e.hitstop = quick ? 2 : 6;   // each blow of a throw lands heavy, but for those of a flurry
            hitstop_ = std::max(hitstop_, e.hitstop);
            emit(e);
        }
        out.clear();
    }
}

// Does a live blow reach the other fighter? Along the floor: the limb reaches its body. A body in
// the air (juggled, jumping) is also only hit by a limb at its height.
bool Fight::inReach(const Fighter& a, const HitInfo& hit, const Fighter& d) const {
    double dist = (d.x() - a.x()) * a.facing();
    if (dist < -d.data().hurt || dist > hit.reach + d.data().hurt) return false;
    if (d.airborne()) {
        double limb = (hit.z >= 0.0 ? hit.z : 120.0) + a.y();
        return std::abs(limb - d.bodyHeight()) <= kAirReach;
    }
    if (hit.height == Height::High && d.crouching()) return false;   // over the head
    if (a.airborne() && hit.z >= 0.0) {   // a jump attack reaches a body on the floor only once it comes down to it
        double top = d.crouching() ? 125.0 : 185.0;
        if (hit.z + a.y() > top) return false;
    }
    return true;
}

void Fight::continueFrom(const Fight& lastRound) {
    for (int i = 0; i < 2; ++i) {
        at(i).addMeter(lastRound.fighter(i).meter());
        at(i).setExecutionsDone(lastRound.fighter(i).executionsDone());
    }
}

bool Fight::quake(int attacker, int damage) {
    Fighter& a = at(attacker);
    Fighter& d = at(1 - attacker);
    if (d.airborne() || d.lying() || d.invulnerable() || d.untouchable() || d.health() <= 0) return false;
    HitInfo blow;
    blow.height = Height::Low;
    blow.damage = std::max(1, static_cast<int>(std::lround(damage * a.power() * d.terms().takes)));
    blow.reaction = "knockdown";
    blow.hitstop = kHeavyStop;
    blow.heavy = true;
    const std::size_t i = static_cast<std::size_t>(attacker);
    combo_[i] = d.inCombo() ? combo_[i] + 1 : 1;
    comboDamage_[i] = (combo_[i] > 1 ? comboDamage_[i] : 0) + blow.damage;
    d.takeHit(blow);
    FightEvent e;
    e.type = FightEvent::Type::Knockdown;
    e.attacker = attacker;
    e.height = blow.height;
    e.x = d.x();
    e.z = 20.0;
    e.damage = blow.damage;
    e.combo = combo_[i];
    e.heavy = true;
    e.hitstop = blow.hitstop;
    e.powers.push_back({"quake", blow.damage});
    hitstop_ = std::max(hitstop_, e.hitstop);
    emit(e);
    return true;
}

// one back on the floor from a jump of its own: its power may shake it
void Fight::resolveLandings() {
    for (int i = 0; i < 2; ++i) {
        bool& up = up_[static_cast<std::size_t>(i)];
        const bool was = std::exchange(up, at(i).airborne() && !at(i).juggled());
        const Fighter& other = at(1 - i);
        if (!was || up || at(i).lying() || at(i).inCombo() || at(i).invulnerable()) continue;
        if (other.airborne() || other.lying() || other.invulnerable() || other.health() <= 0) continue;
        for (const auto& p : at(i).powers())
            if (const int harm = p->lands(std::abs(other.x() - at(i).x())); harm > 0) quake(i, harm);
    }
}

void Fight::checkHits() {
    struct Contact { int attacker; const AttackData* attack; const HitInfo* hit; bool blocked; bool caught; int phase; };
    std::vector<Contact> contacts;
    for (int i = 0; i < 2; ++i) {   // both are checked before either lands, so two blows can trade
        Fighter& a = at(i);
        Fighter& d = at(1 - i);
        const AttackData* atk = a.liveAttack();
        const HitInfo* h = a.liveHit();
        if (const Trial* own = trial(i); own && own->intoGround()) continue;
        if (!atk || !h || d.lying() || d.invulnerable() || d.dazed() || !inReach(a, *h, d)) continue;
        if (d.untouchable()) continue;   // knocked away: out of reach till it is up again
        contacts.push_back({i, atk, h, !d.airborne() && d.blocks(h->height), d.catches(h->height), d.attackPhase()});
    }
    for (const Contact& c : contacts) {
        Fighter& a = at(c.attacker);
        Fighter& d = at(1 - c.attacker);
        const HitInfo& hit = *c.hit;
        const std::uint32_t swing = a.anim().serial;
        const bool opens = hit.launch > 0.0 && a.opensJuggle();
        const double drive = a.connected(!c.blocked && !c.caught);
        FightEvent e;
        e.attacker = c.attacker;
        e.attack = c.attack->id;
        e.height = hit.height;
        e.x = a.x() + a.facing() * std::min(hit.reach, std::abs(d.x() - a.x()));
        e.z = d.airborne() ? d.bodyHeight() + 15.0   // the body's hips (y is only where its root sits)
                           : hit.landsAt(a.data().meshScale, a.y(), d.crouching());   // at the blow's limb
        std::size_t ai = static_cast<std::size_t>(c.attacker);
        if (c.caught) {   // on the shield held out: no harm done, and its own attack goes on
            e.type = FightEvent::Type::Block;
            e.z = 100.0;   // (where it is held)
            e.hitstop = kPerfectStop;
            a.addMeter(3);
            d.addMeter(10);
            hitstop_ = std::max(hitstop_, e.hitstop);
            emit(e);
            continue;
        }
        Trial* const his = trial(1 - c.attacker);
        Trial* const own = trial(c.attacker);
        const bool charged = own && own->charged();
        if (!c.blocked && ((his && his->stops(hit)) || (!charged && d.wards()))) {   // a power took it: as on a guard, but nobody guards
            e.type = FightEvent::Type::Block;
            e.stopped = his ? "shield" : "ward";
            e.hitstop = kPerfectStop;
            hitstop_ = std::max(hitstop_, e.hitstop);
            emit(e);
            continue;
        }
        if (c.blocked) {
            e.type = FightEvent::Type::Block;
            e.perfect = d.perfectBlock();
            e.hitstop = e.perfect ? kPerfectStop : std::min(2, hit.hitstop);   // MK: a blocked blow barely stops
            a.addMeter(3);
            d.takeBlock(hit, e.perfect);
            if (e.perfect) d.heal(d.terms().perfectHeal);
            else d.takeChip(static_cast<int>(std::lround(hit.damage * a.terms().chip * a.power() * d.terms().takes)));
            if (own) own->blocked(*this, c.attacker);
        } else {
            bool chained = d.inCombo();
            combo_[ai] = chained ? combo_[ai] + 1 : 1;
            if (!chained) comboDamage_[ai] = 0;
            double scale = std::max(kMinScaling, 1.0 - kComboScaling * (combo_[ai] - 1));
            // MK: a blow into the other fighter's wind-up is a Kounter, into its recovery a Punish
            e.counter = !chained && c.phase == 1;
            e.punish = !chained && c.phase == 3;
            if (e.counter) scale *= 1.2;
            else if (e.punish) scale *= 1.1;
            if (e.counter || e.punish) scale *= a.terms().counters;
            scale *= a.power() * d.terms().takes * (his ? his->takes() : 1.0);
            // the last blow of a string that landed whole, or of an enhanced special: a close-up shot every time
            // (a combo that worked), or the string's ender, once a round
            const bool last = c.attack->more.empty() ? c.hit == &c.attack->hit : c.hit == &c.attack->more.back();
            const KomboString* string = last ? a.fullString() : nullptr;
            Strike blow;
            blow.damage = static_cast<int>(std::lround(hit.damage * scale));
            a.strengthen(blow);
            if (charged) blow.damage += own->bolt();
            const int damage = blow.damage;
            if (his && his->shrugs() && damage < d.health()) {   // it goes on as if nothing had struck it
                d.takeDamage(damage);
                comboDamage_[ai] += damage;
                e.damage = damage;
                e.combo = combo_[ai];
                e.shrugged = true;
                e.hitstop = 2;
                hitstop_ = std::max(hitstop_, e.hitstop);
                emit(e);
                continue;
            }
            const bool ender = !charged && blow.shock == 0 && string && string->ender.valid() && !d.airborne() && d.health() > damage
                && shown_[ai].insert(string->name).second;
            e.closeup = last && !ender && (string || c.attack->closeup);
            // a heavy blow: a string's last, a special's, a launcher, a knockdown or a big one. The fight stands
            // still on it longer and the body is thrown its whole way; the blows before it only rock the body
            const bool heavy = (last && (string || c.attack->special)) || hit.launch > 0.0 || hit.reaction == "knockdown"
                || hit.reaction == "heavy" || hit.damage >= kHeavyDamage;
            // the close-up holds the blow a moment
            const int stop = e.closeup ? std::max(hit.hitstop, kCloseupStop) : heavy ? std::max(hit.hitstop, kHeavyStop) : hit.hitstop;
            HitInfo dealt = hit;
            dealt.pushHit = a.lib().rules().knocked(hit);
            if (!d.airborne()) dealt.reaction = hit.reactionAt(e.z, d.crouching());
            if (ender) {   // it stays on its feet, to be taken hold of
                ender_[ai] = {string, kEnderAfter};
                dealt.launch = 0.0;
                if (dealt.reaction == "knockdown") dealt.reaction = "heavy";
                dealt.hitstun = std::max(dealt.hitstun, 2 * kEnderAfter);
                dealt.pushHit = 0.0;
            }
            if (charged || (blow.shock > 0 && !d.airborne())) {   // it has to stay on its feet
                dealt.launch = 0.0;
                if (dealt.reaction == "knockdown") dealt.reaction = "heavy";
            }
            dealt.counter = e.counter;
            dealt.opens = opens;
            dealt.swing = swing;
            dealt.drive = drive;
            dealt.heavy = heavy;
            e.heavy = heavy;
            dealt.hitstop = stop;   // the body reeling from it knows how long the fight stands still on it
            dealt.damage = damage;
            dealt.nextIn = a.framesToNextBlow();
            // (a launched body falls as long as it falls, and one still to be hit by the same attack has to wait for it)
            const int free = a.framesToFree();
            if (!ender && !d.airborne() && dealt.launch <= 0.0 && dealt.nextIn == 0 && free > 0)
                dealt.hitstun = std::min(dealt.hitstun, free + a.lib().rules().hitAdvantage);
            if (e.counter) dealt.hitstun += 8;   // a Kounter leaves it reeling longer
            dealt.hitstun += blow.stun;
            d.takeHit(dealt);
            if (blow.shock > 0) d.shock(blow.shock);
            if (blow.poison > 0) d.poison(blow.poison);
            if (own) own->landed(*this, c.attacker);
            a.heal(static_cast<int>(dealt.damage * a.terms().leech) + blow.heals);
            a.addMeter(6);
            comboDamage_[ai] += dealt.damage;
            e.type = dealt.launch > 0.0 ? FightEvent::Type::Launch
                   : dealt.reaction == "knockdown" ? FightEvent::Type::Knockdown : FightEvent::Type::Hit;
            e.damage = dealt.damage;
            e.powers = std::move(blow.uses);
            e.combo = combo_[ai];
            e.hitstop = stop;
        }
        hitstop_ = std::max(hitstop_, e.hitstop);
        emit(e);
    }
}

void Fight::emit(const FightEvent& e) {
    events_.push_back(e);
    for (FightListener* l : listeners_) l->onFightEvent(e);
}

}  // namespace sd::fight
