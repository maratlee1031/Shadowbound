#include "fight/Fighter.h"

#include <algorithm>

#include "fight/FighterStates.h"

namespace sd::fight {

Fighter::Fighter(const CharacterData& data, const KombatLibrary& lib, double x, int facing)
    : data_(data), lib_(lib), x_(x), facing_(facing >= 0 ? 1 : -1), health_(data.health) {
    state_ = std::make_unique<NeutralState>();
    state_->enter(*this);
    applyNext();
}

Fighter::~Fighter() = default;

const char* Fighter::stateName() const { return state_->name(); }
bool Fighter::canAct() const { return state_->canAct(); }
bool Fighter::airborne() const { return state_->airborne(); }
bool Fighter::juggled() const { return state_->juggled(); }
bool Fighter::pairedVictim() const { return state_->pairedVictim(); }
bool Fighter::crouching() const { return state_->crouching(); }
bool Fighter::lying() const { return state_->lying(); }
bool Fighter::inCombo() const { return state_->inCombo(); }
bool Fighter::armored() const { return state_->armored(); }
bool Fighter::invulnerable() const { return state_->invulnerable(); }
bool Fighter::hidden() const { return state_->hidden(); }
double Fighter::bodyHeight() const { return state_->bodyHeight(*this); }
double Fighter::apex() const { return state_->apex(*this); }
const AttackData* Fighter::liveAttack() const { return state_->liveAttack(); }
const HitInfo* Fighter::liveHit() const { return state_->liveHit(); }
int Fighter::attackPhase() const { return state_->attackPhase(); }
const AttackData* Fighter::currentAttack() const { return state_->currentAttack(); }
void Fighter::connected(bool landed, bool inAir) { state_->connected(landed, inAir); }

bool Fighter::fatalBlowReady() const {
    return data_.fatalBlow.valid() && !fatalUsed_ && health_ > 0 && health_ * 10 < data_.health * 3;
}

bool Fighter::blocking() const { return state_->blocking(); }

bool Fighter::blocks(Height h) const {
    if (!state_->blocking()) return false;
    if (state_->crouching()) return h == Height::Mid || h == Height::Low;
    return h != Height::Low;
}

void Fighter::setState(std::unique_ptr<FighterState> next) { next_ = std::move(next); }

void Fighter::applyNext() {
    while (next_) {
        state_ = std::move(next_);
        state_->enter(*this);
    }
}

void Fighter::play(const std::string& clip, double time, int blend) {
    anim_.clip = clip;
    anim_.time = time;
    anim_.blend = blend;
    anim_.anchor = lib_.hasClip(clip) ? lib_.clip(clip).anchor() : 0.0;
    anim_.upper.clear();
    anim_.layer.clear();
    anim_.layerWeight = 0.0;
    ++anim_.serial;
}

void Fighter::faceTowards(double otherX) {
    if (otherX > x_ + 1.0) facing_ = 1;
    else if (otherX < x_ - 1.0) facing_ = -1;
}

void Fighter::addMeter(int amount) { meter_ = std::clamp(meter_ + amount, 0, kMeterMax); }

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

int Fighter::recentUp(int frames) const {
    for (auto it = dirs_.rbegin(); it != dirs_.rend(); ++it) {
        if (it->second >= 7) return it->second - 8;   // 7, 8, 9: up-back, up, up-forward
        if (clock_ - it->first > frames) break;        // this direction began before the window
    }
    return -2;
}

void Fighter::readInput(const FrameInput& in, bool ageBuffer) {
    ++clock_;
    stickX_ = in.x;
    stickY_ = in.y;
    pressedNow_ = static_cast<std::uint8_t>(in.held & ~held_);
    held_ = in.held;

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
        p.fatality = data_.fatality.valid() && data_.fatalityButton == names[b];   // (EXECUTION: the button alone)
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

void Fighter::update() {
    state_->update(*this);
    applyNext();
    if (!state_->inCombo() && !state_->lying()) wallBounced_ = groundBounced_ = false;
    // out of health: once back on its feet it stands there dazed, waiting for the finish
    if (health_ <= 0 && finish_ == Finish::Alive && state_->canAct()) {
        finish_ = Finish::Dazed;
        setState(std::make_unique<FinishHimState>());
        applyNext();
    }
    dazedFrames_ = finish_ == Finish::Dazed ? dazedFrames_ + 1 : 0;
}

void Fighter::hitWall() {
    if (!data_.juggle.wallBounce) return;   // MK1: the edge is an invisible boundary
    state_->hitWall(*this);
    applyNext();
}

void Fighter::takeDamage(int damage) {
    health_ = std::clamp(health_ - damage, 0, data_.health);   // negative: healed (training mode)
    addMeter(std::max(0, damage) / 6);
}

void Fighter::takeHit(const HitInfo& hit) {
    takeDamage(hit.damage);
    if (finish_ == Finish::Dazed) {   // finished with a blow: knocked out
        finish_ = Finish::Done;
        setState(std::make_unique<KnockdownState>(data_.koFall.anim, data_.koFall.frames, data_.knockdown.rise,
                                                  data_.knockdown.riseFrames, data_.knockdown.lieFrames));
        applyNext();
        return;
    }
    if (!state_->takeHit(*this, hit)) {
        if (hit.groundBounce && !groundBounced_) {
            // slammed into the floor: it bounces up into a juggle
            groundBounced_ = true;
            setState(std::make_unique<JuggleState>(JuggleState::kBounceSpeed, JuggleState::kFromFloor, std::string("bound")));
        } else if (state_->airborne()) {
            // hit out of a jump: knocked out of the air
            setState(std::make_unique<JuggleState>(std::max(hit.launch, 150.0), state_->bodyHeight(*this), hit.air));
        } else if (hit.launch > 0.0) {
            setState(std::make_unique<JuggleState>(hit.launch, -1.0, std::string()));
        } else if (hit.reaction == "knockdown") {
            const Knockdown& k = data_.knockdown;
            setState(std::make_unique<KnockdownState>(k.fall, k.fallFrames, k.rise, k.riseFrames, k.lieFrames));
        } else {
            auto it = data_.reactions.find(hit.reaction);
            const AnimRef& r = it != data_.reactions.end() ? it->second : data_.reactions.begin()->second;
            setState(std::make_unique<HitstunState>(r, hit.hitstun, hit.pushHit, hit.hitstop, hit.counter));
        }
    }
    applyNext();
}

void Fighter::takeBlock(const HitInfo& hit) {
    addMeter(4);
    setState(std::make_unique<BlockstunState>(hit.blockstun, hit.pushBlock, state_->crouching()));
    applyNext();
}

const Paired* Fighter::pairedMove(PairedKind k) const {
    switch (k) {
        case PairedKind::ThrowForward: return data_.throwForward.valid() ? &data_.throwForward : nullptr;
        case PairedKind::ThrowBack:
            return data_.throwBack.valid() ? &data_.throwBack : data_.throwForward.valid() ? &data_.throwForward : nullptr;
        case PairedKind::FatalBlow: return data_.fatalBlow.valid() ? &data_.fatalBlow : nullptr;
        case PairedKind::Fatality: return data_.fatality.valid() ? &data_.fatality : nullptr;
        case PairedKind::None: break;
    }
    return nullptr;
}

void Fighter::startPairedAttacker(const Paired& p) {
    setState(std::make_unique<PairedState>(p, true, p.start + p.startup * kFrameTime));
    applyNext();
}

void Fighter::startPairedVictim(const Paired& p, int attackerFacing) {
    setFacing(-attackerFacing);
    y_ = 0.0;
    setState(std::make_unique<PairedState>(p, false, p.start + p.startup * kFrameTime));
    applyNext();
}

void Fighter::pairedWhiff(const Paired& p) {
    setState(std::make_unique<WhiffState>(p.whiff.clip.empty() ? data_.idle : p.whiff, p.whiffFrames));
    applyNext();
}

}  // namespace sd::fight
