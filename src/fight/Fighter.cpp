#include "fight/Fighter.h"

#include <algorithm>
#include <cmath>

#include "fight/FighterStates.h"

namespace sd::fight {

Fighter::Fighter(const CharacterData& data, const KombatLibrary& lib, double x, int facing)
    : data_(data), lib_(lib), x_(x), facing_(facing >= 0 ? 1 : -1), health_(data.health), maxHealth_(data.health) {
    state_ = std::make_unique<NeutralState>();
    state_->enter(*this);
    applyNext();
}

Fighter::~Fighter() = default;

const char* Fighter::stateName() const { return state_->name(); }
bool Fighter::canAct() const { return state_->canAct(); }
bool Fighter::airborne() const { return state_->airborne(); }
bool Fighter::juggled() const { return state_->juggled(); }
bool Fighter::untouchable() const { return state_->untouchable(*this); }
int Fighter::framesToFall(double height) const { return state_->framesToFall(*this, height); }
int Fighter::framesToNextBlow() const { return state_->framesToNextBlow(); }
double Fighter::travelAhead() const { return state_->travelAhead(*this); }
bool Fighter::pairedVictim() const { return state_->pairedVictim(); }
bool Fighter::crouching() const { return state_->crouching(); }
bool Fighter::linking() const { return state_->linking(); }
void Fighter::keepReeling() { state_->keepReeling(); }
bool Fighter::lying() const { return state_->lying(); }
bool Fighter::onFloor() const { return state_->onFloor(); }
bool Fighter::inCombo() const { return state_->inCombo(); }
bool Fighter::invulnerable() const { return state_->invulnerable(); }
bool Fighter::hidden() const { return state_->hidden(); }
int Fighter::framesToBlow() const { return state_->framesToBlow(); }
double Fighter::bodyHeight() const { return state_->bodyHeight(*this); }
const AttackData* Fighter::liveAttack() const { return state_->liveAttack(); }
const HitInfo* Fighter::liveHit() const { return state_->liveHit(); }
int Fighter::attackPhase() const { return state_->attackPhase(); }
int Fighter::framesToFree() const { return state_->framesToFree(); }

int Fighter::startNormal() {
    normals_ = sinceNormal_ <= lib_.rules().inARow ? normals_ + 1 : 1;
    sinceNormal_ = 0;
    return normals_;
}
const Paired* Fighter::paired() const { return state_->paired(); }
const AttackData* Fighter::currentAttack() const { return state_->currentAttack(); }
double Fighter::connected(bool landed) { return state_->connected(*this, landed); }
bool Fighter::opensJuggle() const { return state_->opensJuggle(); }
const KomboString* Fighter::fullString() const { return state_->fullString(); }
bool Fighter::outCold() const { return health_ <= 0 && opponent_ && (terms_.spared || opponent_->data().executions.empty()); }
bool Fighter::grabbing() const { return state_->grabbing(); }
bool Fighter::canEscape() const { return state_->framesGrabbed(*this) >= 0; }
bool Fighter::escapes() const { return canEscape() && sinceThrow_ <= state_->framesGrabbed(*this) + kEscapeEarly; }

bool Fighter::blocking() const { return state_->blocking(); }
double Fighter::guardKnock() const { return state_->guardKnock(); }

bool Fighter::perfectBlock() const { return blocking() && freshBlock_ && sinceBlock_ < data_.perfectBlock; }

bool Fighter::blocks(Height h) const {
    if (!state_->blocking()) return false;
    if (state_->crouching()) return h == Height::Mid || h == Height::Low;
    return h != Height::Low;
}

bool Fighter::catches(Height h) const { return state_->shielded() && h != Height::Low; }

void Fighter::setState(std::unique_ptr<FighterState> next) { next_ = std::move(next); }

void Fighter::applyNext() {
    while (next_) {
        state_ = std::move(next_);
        state_->enter(*this);
    }
}

void Fighter::play(const std::string& clip, double time, int blend, int most) {
    anim_.clip = clip;
    anim_.time = time;
    anim_.blend = blend;
    anim_.blendMost = std::max(blend, most);
    anim_.anchor = lib_.hasClip(clip) ? lib_.clip(clip).anchor() : 0.0;
    anim_.upper.clear();
    ++anim_.serial;
}

void Fighter::faceTowards(double otherX) {
    if (otherX > x_ + 1.0) facing_ = 1;
    else if (otherX < x_ - 1.0) facing_ = -1;
}

void Fighter::addMeter(int amount) {
    if (terms_.boosts) meter_ = std::clamp(meter_ + static_cast<int>(std::lround(amount * terms_.meter)), 0, kMeterMax);
}

bool Fighter::spendMeter(int amount) {
    if (meter_ < amount) return false;
    meter_ -= amount;
    return true;
}

// the stick's motion, newest last: each element must have been made, in order, in the last
// kMotionFrames frames (other directions may come between, as a thumb rolls the stick)
bool Fighter::motionDone(const std::vector<int>& motion) const {
    if (motion.empty()) return true;
    int need = static_cast<int>(motion.size()) - 1;
    for (auto it = dirs_.rbegin(); it != dirs_.rend(); ++it) {
        if (clock_ - it->first > kMotionFrames) break;
        if (it->second == motion[static_cast<std::size_t>(need)]) {
            if (need == 0) return true;
            --need;
        }
    }
    return false;
}

void Fighter::readInput(const FrameInput& in, bool ageBuffer) {
    ++clock_;
    stickX_ = in.x;
    stickY_ = in.y;
    pressedNow_ = static_cast<std::uint8_t>(in.held & ~held_);
    held_ = in.held;
    if (ageBuffer) {
        ++sinceBlock_;
        ++sincePerfect_;
        ++sinceThrow_;
    }
    if (pressed(kBlock)) {
        freshBlock_ = sinceBlock_ >= kBlockMash;
        sinceBlock_ = 0;
    }
    if (pressed(kThrow)) sinceThrow_ = 0;

    // the stick in numpad terms, relative to the facing (6 = towards the other fighter)
    int fwd = stickForward();
    int dir = 5 + fwd + 3 * stickY_;
    dashTap_ = 0;
    if (dirs_.empty() || dirs_.back().second != dir) {
        // a dash: forward (or back) tapped twice, released in between, within 12 frames
        if ((dir == 6 || dir == 4) && dirs_.size() >= 2) {
            const auto& prev = dirs_[dirs_.size() - 1];
            const auto& first = dirs_[dirs_.size() - 2];
            if (prev.second == 5 && first.second == dir && clock_ - first.first <= 12) dashTap_ = dir == 6 ? 1 : -1;
        }
        dirs_.emplace_back(clock_, dir);
        while (dirs_.size() > 16) dirs_.pop_front();
    }

    if (ageBuffer) {
        for (Press& p : presses_) ++p.age;
        while (!presses_.empty() && presses_.front().age > kBufferFrames) presses_.pop_front();
    }
    static const char* names[] = {"1", "2", "3", "4"};
    for (int b = 0; b < 4; ++b) {
        if (!(pressedNow_ & (1 << b))) continue;
        Press p;
        std::string d;
        if (stickY_ < 0) d = "D";
        else if (stickY_ > 0) d = "U";
        else if (fwd > 0) d = "F";
        else if (fwd < 0) d = "B";
        p.input = d + names[b];
        for (const Special& s : data_.specials)
            if (s.button == names[b] && motionDone(s.motion)) { p.special = data_.attack(s.attack); break; }
        for (const Special& s : data_.airSpecials)
            if (s.button == names[b] && motionDone(s.motion)) { p.airSpecial = data_.attack(s.attack); break; }
        presses_.push_back(p);
    }
}

std::optional<Fighter::Press> Fighter::takePress() {
    if (presses_.empty()) return std::nullopt;
    Press p = presses_.front();
    presses_.pop_front();
    return p;
}

std::optional<Fighter::Press> Fighter::takePressIf(const std::function<bool(const Press&)>& wanted) {
    for (auto it = presses_.begin(); it != presses_.end(); ++it) {
        if (wanted(*it)) {
            Press p = *it;
            presses_.erase(it);
            return p;
        }
    }
    return std::nullopt;
}

bool Fighter::startBoost() {
    if (boost_ >= kMaxBoost || !spendMeter(kBar)) return false;
    ++boost_;
    ++boostCount_;
    boostLeft_ = lib_.rules().boostFrames;
    return true;
}

void Fighter::standReady(double x) {
    x_ = x;
    y_ = 0.0;
    presses_.clear();
    outgoing_.clear();
    clearPairedRequest();
    setState(std::make_unique<NeutralState>());
    applyNext();
}

void Fighter::awaken(double x) {
    standReady(x);
    awake_ = true;
    boost_ = kMaxBoost;
    boostLeft_ = 60 * 60;
    ++boostCount_;
}

bool Fighter::blinks() const {
    return std::any_of(powers_.begin(), powers_.end(), [](const auto& p) { return p->blinks(); });
}

void Fighter::blinked() {
    for (auto& p : powers_) p->blinked();
}

double Fighter::boostPower() const { return 1.0 + lib_.rules().boostPower * boost_; }

void Fighter::update() {
    if (sinceStruck_ < 1000) ++sinceStruck_;
    if (sinceNormal_ < 1000) ++sinceNormal_;
    if (boostLeft_ > 0 && --boostLeft_ == 0) boost_ = 0;
    if (health_ > 0 && opponent_ && opponent_->health() > 0) {
        ++fought_;
        for (auto& p : powers_) p->update();
        healing_ += ((sinceStruck_ >= FightTerms::kCalm ? terms_.regen : 0.0) - terms_.drain) * kFrameTime;
        const int whole = static_cast<int>(healing_);
        healing_ -= whole;
        health_ = std::clamp(health_ + whole, 1, maxHealth_);
        if (poison_ > 0 && --poison_ % kPoisonEvery == 0) takeChip(1);
    }
    state_->update(*this);
    applyNext();
    if (felled_ && state_->canAct()) {
        felled_ = false;
        health_ = maxHealth_;
    }
    // out of health: once back on its feet it stands there dazed, waiting for the execution (or drops, with
    // nobody to execute it)
    if (health_ <= 0 && finish_ == Finish::Alive && state_->canAct()) {
        if (outCold()) collapse();
        else {
            finish_ = Finish::Dazed;
            setState(std::make_unique<FinishHimState>());
        }
        applyNext();
    }
    dazedFrames_ = finish_ == Finish::Dazed ? dazedFrames_ + 1 : 0;
}

void Fighter::collapse() {
    finish_ = Finish::Done;
    setState(std::make_unique<KnockdownState>(data_.koFall.anim, data_.koFall.frames, data_.knockdown.rise,
                                              data_.knockdown.riseFrames, data_.knockdown.lieFrames));
}

void Fighter::riseAgain() {
    collapse();
    finish_ = Finish::Alive;
    health_ = 1;
    felled_ = true;
}

void Fighter::takeDamage(int damage) {
    if (terms_.rises && damage >= health_) felled_ = true;
    const bool kept = terms_.rises || terms_.awakens > 0.0 || (opponent_ && opponent_->terms().doom > 0.0);
    health_ = std::clamp(health_ - damage, kept ? 1 : 0, maxHealth_);   // negative: healed (training mode)
    addMeter(std::max(0, damage) / 6);
}

bool Fighter::wakes() const {
    return terms_.awakens > 0.0 && !awake_ && finish_ == Finish::Alive
        && (health_ <= maxHealth_ * terms_.awakens || fought_ >= FightTerms::kAwakenAfter);
}

void Fighter::heal(int amount) {
    if (health_ > 0) health_ = std::min(health_ + std::max(0, amount), maxHealth_);
}

void Fighter::shock(int frames) {
    if (airborne() || lying() || invulnerable()) return;
    setState(std::make_unique<ShockState>(frames));
    applyNext();
}

void Fighter::stagger(int frames) {
    if (airborne() || lying() || invulnerable()) return;
    setState(std::make_unique<ShockState>(frames, "spent"));
    applyNext();
}

bool Fighter::wards() {
    for (auto& p : powers_)
        if (p->wards()) return true;
    return false;
}

void Fighter::takeChip(int damage) {
    if (health_ > 0) health_ = std::max(1, health_ - std::max(0, damage));
}

void Fighter::setTerms(const FightTerms& terms) {
    terms_ = terms;
    maxHealth_ = std::max(1, static_cast<int>(std::lround(data_.health * terms.health)));
    health_ = std::clamp(static_cast<int>(std::lround(maxHealth_ * terms.startHealth)), 1, maxHealth_);
    meter_ = terms.boosts ? std::clamp(std::max(meter_, terms.startMeter), 0, kMeterMax) : 0;
}

double Fighter::power() const {
    return boostPower() * terms_.deals * (1.0 + terms_.grows * fought_ * kFrameTime) * (health_ < maxHealth_ * FightTerms::kLow ? terms_.lastStand : 1.0);
}

void Fighter::takeHit(const HitInfo& blow) {
    sinceStruck_ = 0;
    takeDamage(blow.damage);
    HitInfo hit = blow;
    if (felled_ && hit.launch <= 0.0) hit.reaction = "knockdown";   // (whatever struck it)
    if (!state_->takeHit(*this, hit)) {
        if (state_->airborne()) {
            // hit out of a jump: knocked out of the air
            setState(std::make_unique<JuggleState>(std::max(hit.launch, JuggleState::kOutOfAirSpeed), state_->bodyHeight(*this), hit));
        } else if (hit.launch > 0.0) {
            setState(std::make_unique<JuggleState>(hit.launch, -1.0, hit));
        } else if (hit.reaction == "knockdown") {
            // the same flight, only lower (a low blow just takes the legs away)
            const double up = hit.height == Height::Low ? JuggleState::kTripSpeed : lib().rules().knockUp;
            setState(std::make_unique<JuggleState>(up, -1.0, hit));
        } else {
            // (a low blow takes the legs, it doesn't throw the body back)
            auto stun = std::make_unique<HitstunState>(data_.reaction(hit.reaction, hit.heavy), hit);
            if (state_->inCombo() && !airborne()) stun->fromReeling();
            setState(std::move(stun));
        }
    }
    applyNext();
}

void Fighter::takeBlock(const HitInfo& hit, bool perfect) {
    sinceStruck_ = 0;
    addMeter(perfect ? 10 : 4);
    if (perfect) sincePerfect_ = 0;
    if (perfect) freshBlock_ = false;   // (one press, one perfect block)
    setState(std::make_unique<BlockstunState>(perfect ? kPerfectStun : std::max(kPerfectStun, hit.blockstun - data_.guardQuick), perfect ? 0.0 : hit.pushBlock * data_.guardPush, state_->crouching()));
    applyNext();
}

const Paired* Fighter::pairedMove(PairedKind k) const {
    switch (k) {
        case PairedKind::ThrowForward: return data_.throwForward.valid() ? &data_.throwForward : nullptr;
        case PairedKind::ThrowBack:
            return data_.throwBack.valid() ? &data_.throwBack : data_.throwForward.valid() ? &data_.throwForward : nullptr;
        case PairedKind::Fatality:
            return data_.executions.empty() ? nullptr
                 : &data_.executions[static_cast<std::size_t>(executionsDone_) % data_.executions.size()];
        case PairedKind::Ender:   // (its string has it: Fight)
        case PairedKind::None: break;
    }
    return nullptr;
}

void Fighter::startPairedAttacker(const Paired& p, PairedKind kind, double t, double off, int settle, double drift) {
    setState(std::make_unique<PairedState>(p, kind, true, t, off, settle, drift));
    applyNext();
}

void Fighter::startPairedVictim(const Paired& p, PairedKind kind, double t, double off, int settle, int attackerFacing, double drift) {
    setFacing(p.fromBehind ? attackerFacing : -attackerFacing);
    y_ = 0.0;
    setState(std::make_unique<PairedState>(p, kind, false, t, off, settle, drift));
    applyNext();
}

void Fighter::pairedWhiff(const Paired& p) {
    setState(std::make_unique<WhiffState>(p.whiff.clip.empty() ? data_.idle : p.whiff, p.whiffFrames));
    applyNext();
}

void Fighter::breakThrow(bool attacker) {
    const ThrowBreak& b = data_.throwBreak;
    const AnimRef& a = attacker ? b.attacker : b.victim;
    pairedRequest_ = PairedKind::None;
    outgoing_.clear();
    setState(std::make_unique<ThrowBreakState>(a.clip.empty() ? data_.block : a, b.frames, b.push));
    applyNext();
}

}  // namespace sd::fight
