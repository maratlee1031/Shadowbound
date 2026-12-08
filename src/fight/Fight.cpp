#include "fight/Fight.h"

#include <algorithm>
#include <cmath>

namespace sd::fight {

Fight::Fight(const KombatLibrary& lib, const std::string& left, const std::string& right, double distance)
    : lib_(lib) {
    fighters_[0] = std::make_unique<Fighter>(lib.character(left), lib, -distance / 2, 1);
    fighters_[1] = std::make_unique<Fighter>(lib.character(right), lib, distance / 2, -1);
    fighters_[0]->setOpponent(fighters_[1].get());
    fighters_[1]->setOpponent(fighters_[0].get());
}

void Fight::step(const FrameInput& left, const FrameInput& right) {
    events_.clear();
    at(0).readInput(left, hitstop_ == 0);
    at(1).readInput(right, hitstop_ == 0);
    ++frame_;
    if (hitstop_ > 0) {   // frozen on a blow: presses are remembered, nothing moves
        --hitstop_;
        return;
    }
    at(0).update();
    at(1).update();
    resolvePaired();
    dealPairedDamage();
    keepApart();
    for (int i = 0; i < 2; ++i)
        if (at(i).canAct() && !at(i).airborne()) at(i).faceTowards(at(1 - i).x());
    checkHits();
    for (int i = 0; i < 2; ++i)
        if (!at(1 - i).inCombo()) {
            combo_[static_cast<std::size_t>(i)] = 0;
            closeupShown_[static_cast<std::size_t>(i)] = false;
        }
    // the end of the fight: "Finish him", then the knockout (a fatality says so itself)
    for (int i = 0; i < 2; ++i) {
        std::size_t k = static_cast<std::size_t>(i);
        Finish now = at(i).finish();
        if (now != lastFinish_[k]) {
            FightEvent e;
            e.attacker = 1 - i;
            e.x = at(i).x();
            e.z = 120.0;
            if (now == Finish::Dazed) e.type = FightEvent::Type::FinishHim;
            else if (std::string(at(i).stateName()) != "paired_victim") e.type = FightEvent::Type::KO;
            else e.type = FightEvent::Type::Fatality;
            if (e.type != FightEvent::Type::Fatality) emit(e);
            lastFinish_[k] = now;
        }
    }
}

int Fight::winner() const {
    for (int i = 0; i < 2; ++i)
        if (fighters_[static_cast<std::size_t>(i)]->finished()) return 1 - i;
    return -1;
}

// The pushboxes: two fighters on their feet (or in the air) never overlap, and both stay on the
// stage; one against the edge makes the other give way instead.
void Fight::keepApart() {
    Fighter& a = at(0);
    Fighter& b = at(1);
    double lo = -stageHalf_, hi = stageHalf_;
    for (Fighter* f : {&a, &b}) {
        double x = std::clamp(f->x(), lo + f->data().width, hi - f->data().width);
        if (x != f->x()) {   // stopped by a wall
            f->setX(x);
            f->hitWall();
        }
    }
    if (a.lying() || b.lying() || a.invulnerable() || b.invulnerable()) return;
    // one high in the air goes over the other's head (MK: jump over to hit from the other side)
    for (const Fighter* f : {&a, &b})
        if (f->airborne() && f->canAct() == false && f->bodyHeight() > kOverHead) return;
    double gap = a.data().width + b.data().width;
    double dx = b.x() - a.x();
    if (std::abs(dx) >= gap) return;
    double side = dx > 0.0 ? 1.0 : dx < 0.0 ? -1.0 : static_cast<double>(a.facing());
    double overlap = gap - std::abs(dx);
    double ax = a.x() - side * overlap / 2, bx = b.x() + side * overlap / 2;
    // a body reeling from blows on its feet moves only by its own steps back (MK: no sliding); the
    // one stepping in after it is the one held back
    auto reeling = [](const Fighter& f) { return f.inCombo() && !f.airborne() && !f.lying(); };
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

// A throw or the fatal blow asked for the other fighter this frame: it is taken if it stands on the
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
        // (the EXECUTION's fatality takes from anywhere: the body is put where the recording has it)
        bool takes = (dist <= p->range || (kind == PairedKind::Fatality && d.awaitingExecution()))
                     && !d.lying() && !d.airborne() && !d.invulnerable()
                     && (kind != PairedKind::Fatality || d.dazed());
        if (!takes) {
            a.pairedWhiff(*p);
            continue;
        }
        double t = p->start + p->startup * kFrameTime;
        double origin = a.x() - a.facing() * lib_.clipTravel(p->attacker, 0.0, t);
        d.setX(origin + a.facing() * (p->distance - lib_.clipTravel(p->victim, 0.0, t)));
        a.startPairedAttacker(*p);
        d.startPairedVictim(*p, a.facing());
        if (kind == PairedKind::FatalBlow) a.setFatalUsed();
        if (kind == PairedKind::Fatality) d.setFinished();
        FightEvent e;
        e.type = kind == PairedKind::FatalBlow ? FightEvent::Type::FatalBlow
               : kind == PairedKind::Fatality ? FightEvent::Type::Fatality : FightEvent::Type::Throw;
        e.attacker = i;
        e.x = (a.x() + d.x()) / 2;
        e.z = 120.0;
        emit(e);
    }
}

// the hits of a throw or the fatal blow
void Fight::dealPairedDamage() {
    for (int i = 0; i < 2; ++i) {
        std::vector<int>& out = at(i).outgoingDamage();
        for (int damage : out) {
            Fighter& d = at(1 - i);
            d.takeDamage(damage);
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
            e.hitstop = 6;   // each blow of a throw lands heavy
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

void Fight::checkHits() {
    struct Contact { int attacker; const AttackData* attack; const HitInfo* hit; bool blocked; int phase; };
    std::vector<Contact> contacts;
    for (int i = 0; i < 2; ++i) {   // both are checked before either lands, so two blows can trade
        Fighter& a = at(i);
        Fighter& d = at(1 - i);
        const AttackData* atk = a.liveAttack();
        const HitInfo* h = a.liveHit();
        if (!atk || !h || d.lying() || d.invulnerable() || d.awaitingExecution() || !inReach(a, *h, d)) continue;
        contacts.push_back({i, atk, h, !d.airborne() && d.blocks(h->height), d.attackPhase()});
    }
    for (const Contact& c : contacts) {
        Fighter& a = at(c.attacker);
        Fighter& d = at(1 - c.attacker);
        const HitInfo& hit = *c.hit;
        a.connected(!c.blocked, d.airborne());
        FightEvent e;
        e.attacker = c.attacker;
        e.attack = c.attack->id;
        e.height = hit.height;
        e.x = a.x() + a.facing() * std::min(hit.reach, std::abs(d.x() - a.x()));
        e.z = d.airborne() ? d.bodyHeight() + 15.0   // the body's hips (y is only where its root sits)
            : hit.height == Height::Low ? 40.0 : hit.height == Height::Mid ? 110.0 : 150.0;
        std::size_t ai = static_cast<std::size_t>(c.attacker);
        if (d.armored() && !c.blocked) {   // the fatal blow's armour: hurt, not stopped
            d.takeDamage(hit.damage);
            e.type = FightEvent::Type::Armor;
            e.damage = hit.damage;
            e.hitstop = 3;
            hitstop_ = std::max(hitstop_, e.hitstop);
            emit(e);
            continue;
        }
        if (c.blocked) {
            a.addMeter(3);
            d.takeBlock(hit);
            e.type = FightEvent::Type::Block;
            e.hitstop = std::min(2, hit.hitstop);   // MK: a blocked blow barely stops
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
            // a close-up shot: on the move's last blow, its condition met (once a kombo, but "always" always)
            const std::string& k = c.attack->closeup;
            bool last = c.attack->more.empty() ? c.hit == &c.attack->hit : c.hit == &c.attack->more.back();
            bool counterHit = e.counter, punishHit = e.punish;
            e.closeup = !k.empty() && last
                && (k == "always"
                    || (!closeupShown_[ai]
                        && ((k == "counter" && counterHit) || (k == "punish" && punishHit)
                            || (k == "combo" && chained && combo_[ai] > kCloseupCombo)
                            || (k == "corner" && std::abs(d.x()) >= stageHalf_ - d.data().width - kCornerRoom)
                            || (k == "lowhp" && a.health() * 10 < a.data().health * 3)
                            || (k == "air" && d.airborne()))));
            if (e.closeup) closeupShown_[ai] = true;
            // the close-up holds the blow a moment
            int stop = e.closeup ? std::max(hit.hitstop, 10) : hit.hitstop;
            HitInfo dealt = hit;
            dealt.fromAir = a.airborne();
            dealt.counter = e.counter;
            dealt.hitstop = stop;   // the body reeling from it knows how long the fight stands still on it
            dealt.damage = static_cast<int>(std::lround(hit.damage * scale));
            if (e.counter) dealt.hitstun += 8;   // a Kounter leaves it reeling longer
            d.takeHit(dealt);
            a.addMeter(6);
            comboDamage_[ai] += dealt.damage;
            e.type = hit.launch > 0.0 ? FightEvent::Type::Launch
                   : hit.reaction == "knockdown" ? FightEvent::Type::Knockdown : FightEvent::Type::Hit;
            e.damage = dealt.damage;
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
