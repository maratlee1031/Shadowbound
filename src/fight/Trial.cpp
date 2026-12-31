#include "fight/Trial.h"

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

#include "fight/Fight.h"

namespace sd::fight {

const Trial::Info* Trial::find(const std::string& rival) {
    static const std::vector<Info> all{
        {"knight", "SHIELD", "While his shield is up, your hits do nothing.", "{THROW}  Throw him. It breaks.",
         "Below half his health it grows back.", "ward"},
        {"oni", "THUNDER", "His sword glows, then one blow paralyses you.", "{BLOCK}  Block that blow. He is paralysed instead.",
         "Below half his health he strikes twice in a row.", "paralyse"},
        {"murdock", "QUAKE", "His stamp throws you down. You cannot block it.", "{JUMP}  Jump just before his foot comes down.",
         "Below half his health he stamps twice in a row.", "quake"},
        {"cyborg", "BLOOD", "Leave her alone and she drinks your blood to heal.", "Keep hitting her. Any hit breaks it off.",
         "Below half her health she begins sooner and drinks faster.", "blood", "her"},
        {"monk", "POISON", "Poison hangs round him. Inside it you lose health.", "Step back till it is gone. Then hit him.",
         "Below half his health it reaches further.", "venom"},
        {"twinblast", "HEAT", "He strikes faster and faster, and no hit stops him.", "{BLOCK}  Hold block till he smokes. Then hit him.",
         "Below half his health he lasts longer, but burns out worse.", "heat"},
    };
    for (const Info& i : all)
        if (i.rival == rival) return &i;
    return nullptr;
}

std::unique_ptr<Trial> Trial::make(const std::string& rival, int help) {
    if (rival == "knight") return std::make_unique<ShieldTrial>(help);
    if (rival == "oni") return std::make_unique<ThunderTrial>(help);
    if (rival == "murdock") return std::make_unique<QuakeTrial>(help);
    if (rival == "cyborg") return std::make_unique<BloodTrial>(help);
    if (rival == "monk") return std::make_unique<PoisonTrial>(help);
    if (rival == "twinblast") return std::make_unique<HeatTrial>(help);
    return nullptr;
}

Trial::News Trial::takeNews() { return std::exchange(news_, News::None); }

void Trial::tell(News n) {
    news_ = n;
    rights_ += n == News::Right ? 1 : 0;
    wrongs_ += n == News::Wrong ? 1 : 0;
}

bool Trial::crossesHalf(const Fight& fight, int self) {
    const Fighter& f = fight.fighter(self);
    if (harder_ || f.health() <= 0 || f.health() * 2 > f.maxHealth() || !f.canAct()) return false;
    harder_ = true;
    return true;
}

// ---- AEGIS

void ShieldTrial::update(Fight& fight, int self) {
    const Fighter& f = fight.fighter(self);
    if (f.health() <= 0) {   // (the end is not to be stopped)
        up_ = false;
        return;
    }
    const bool now = crossesHalf(fight, self);
    if (f.canAct()) held_ = false;
    if (!up_ && harder()) ++down_;
    if (now || (!up_ && down_ >= back_ && f.canAct())) {
        up_ = true;
        down_ = 0;
        tell(now ? News::Harder : News::Warns);
    }
}

bool ShieldTrial::stops(const HitInfo&) {
    if (up_) tell(News::Wrong);
    return up_;
}

void ShieldTrial::thrown() {
    if (!up_) return;
    up_ = false;
    held_ = true;
    down_ = 0;
    tell(News::Right);
}

double ShieldTrial::left() const { return up_ || !harder() ? -1.0 : std::max(0.0, 1.0 - static_cast<double>(down_) / back_); }

std::string ShieldTrial::whyLost() const {
    if (wrongs() == 0) return "NO HIT GETS THROUGH HIS SHIELD.  {THROW}  THROW HIM FIRST.";
    return std::to_string(wrongs()) + (wrongs() == 1 ? " HIT" : " HITS") + " LOST TO HIS SHIELD.  {THROW}  THROW HIM.";
}

// ---- SHURA

void ThunderTrial::calm() {
    step_ = Step::Calm;
    frame_ = 0;
    wait_ = harder() ? kRestHarder : kRest;
    second_ = again_ = false;
}

void ThunderTrial::update(Fight& fight, int self) {
    Fighter& f = fight.fighter(self);
    const Fighter& other = fight.fighter(1 - self);
    if (open_ > 0) --open_;
    if (f.health() <= 0 || other.health() <= 0) {
        calm();
        open_ = 0;
        return;
    }
    if (crossesHalf(fight, self)) {
        tell(News::Harder);
        if (step_ == Step::Calm) wait_ = std::min(wait_, 40);
    }
    const double apart = std::abs(other.x() - f.x());
    ++frame_;
    switch (step_) {
        case Step::Calm:
            if (wait_ > 0) --wait_;
            if (wait_ > 0 || !f.canAct() || f.airborne() || other.inCombo() || other.lying() || other.invulnerable()) return;
            step_ = Step::Charge;
            frame_ = 0;
            whole_ = second_ ? kAgain : charge_;
            again_ = harder() && !second_;
            tell(News::Warns);
            return;
        case Step::Charge:
            if (frame_ >= whole_) {
                step_ = Step::Rush;
                frame_ = 0;
            }
            return;
        case Step::Rush: {
            if (f.currentAttack()) {
                step_ = Step::Strike;
                frame_ = 0;
            } else if (frame_ > kRush) {
                calm();
            } else if (f.canAct() && apart > 170.0) {
                f.moveForward(5.0);
            }
            return;
        }
        case Step::Strike:
            if (!f.currentAttack()) calm();   // (it met nothing)
            return;
    }
}

void ThunderTrial::drive(const Fight& fight, int self, FrameInput& in) {
    if (step_ == Step::Calm) return;
    const Fighter& f = fight.fighter(self);
    const Fighter& other = fight.fighter(1 - self);
    in = {};
    if (step_ != Step::Rush) return;
    const int toward = other.x() >= f.x() ? 1 : -1;
    const double apart = std::abs(other.x() - f.x());
    if (apart > 190.0) {
        // forward, let go, forward: he dashes in
        const int beat = frame_ % 24;
        in.x = beat % 4 < 2 && beat < 6 ? toward : beat >= 6 ? toward : 0;
        return;
    }
    in.x = toward;
    in.held = frame_ % 6 < 3 ? kButton2 : 0;
}

void ThunderTrial::landed(Fight& fight, int self) {
    if (!charged()) return;
    tell(News::Wrong);
    fight.fighter(1 - self).shock(kShock);
    calm();
}

void ThunderTrial::blocked(Fight& fight, int self) {
    if (!charged()) return;
    if (again_) {   // the first of two: another follows at once
        calm();
        second_ = true;
        wait_ = 1;
        return;
    }
    tell(News::Right);
    fight.fighter(self).shock(kShockHim);
    calm();
    wait_ += kShockHim;
    open_ = kShockHim;
}

void ThunderTrial::thrown() {
    if (step_ != Step::Calm) calm();
}

Trial::Mood ThunderTrial::mood() const { return step_ != Step::Calm || second_ ? Mood::Danger : open_ > 0 ? Mood::Open : Mood::Calm; }

std::string ThunderTrial::says() const {
    if (second_) return "AND AGAIN - BLOCK";
    if (step_ != Step::Calm) return harder() ? "HIS SWORD IS CHARGED - TWO BLOWS" : "HIS SWORD IS CHARGED";
    return open_ > 0 ? "PARALYSED - HIT HIM NOW" : "";
}

double ThunderTrial::left() const {
    if (step_ == Step::Charge) return std::max(0.0, 1.0 - static_cast<double>(frame_) / whole_);
    return open_ > 0 ? static_cast<double>(open_) / kShockHim : -1.0;
}

std::string ThunderTrial::whyLost() const {
    if (wrongs() == 0) return "HE LIES OPEN ONCE YOU BLOCK HIS THUNDER.  {BLOCK}  WAIT FOR THE GLOW.";
    return "HIS THUNDER HIT YOU " + (wrongs() == 1 ? std::string("ONCE") : std::to_string(wrongs()) + " TIMES") + ".  {BLOCK}  BLOCK WHEN HIS SWORD GLOWS.";
}

namespace {

// nothing may begin while one of them is down, held, in the air or reeling
bool canBegin(const Fighter& f, const Fighter& other) {
    return f.canAct() && !f.airborne() && !other.inCombo() && !other.lying() && !other.invulnerable();
}
bool over(const Fighter& f, const Fighter& other) { return f.health() <= 0 || other.health() <= 0; }
std::string times(int n) { return n == 1 ? "ONCE" : std::to_string(n) + " TIMES"; }

}  // namespace

// ---- GAUNTLET

void QuakeTrial::calm() {
    step_ = Step::Calm;
    frame_ = 0;
    toCome_ = arrives_ = 1000;
    wait_ = harder() ? kRestHarder : kRest;
    told_ = second_ = again_ = false;
}

void QuakeTrial::update(Fight& fight, int self) {
    Fighter& f = fight.fighter(self);
    const Fighter& other = fight.fighter(1 - self);
    if (open_ > 0) --open_;
    if (over(f, other)) {
        calm();
        open_ = 0;
        return;
    }
    if (crossesHalf(fight, self)) {
        tell(News::Harder);
        if (step_ == Step::Calm) wait_ = std::min(wait_, 40);
    }
    ++frame_;
    const double apart = std::abs(other.x() - f.x());
    jumps_ = other.airborne();
    if (step_ == Step::Charge || step_ == Step::Stamp) {
        --toCome_;
        arrives_ = std::max(0, toCome_) + static_cast<int>(apart / kWave);
    } else if (step_ == Step::Wave) {
        --arrives_;
    }
    if (step_ != Step::Calm && !told_ && now()) {
        told_ = true;
        tell(News::Warns);
    }
    switch (step_) {
        case Step::Calm:
            if (wait_ > 0) --wait_;
            if (wait_ > 0 || (!second_ && !canBegin(f, other)) || !f.canAct() || f.airborne()) return;
            step_ = Step::Charge;
            frame_ = 0;
            whole_ = second_ ? kAgain : charge_;
            if (const AttackData* a = f.data().attackFor(std::string("F") + kBlow)) toCome_ = whole_ + a->startup;
            again_ = harder() && !second_;
            told_ = false;
            return;
        case Step::Charge:
            if (f.currentAttack()) {
                step_ = Step::Stamp;
                frame_ = 0;
            } else if (frame_ > whole_ + 40) {
                calm();   // (something kept him from it)
            }
            return;
        case Step::Stamp:
            if (f.attackPhase() == 2 || f.attackPhase() == 3) {   // his heel is down
                step_ = Step::Wave;
                frame_ = 0;
                wave_ = 0.0;
                jumped_ = true;
                toCome_ = 0;
                ++stamps_;
            } else if (!f.currentAttack()) {
                calm();
            }
            return;
        case Step::Wave: {
            const double before = wave_;
            wave_ += kWave;
            if (before < apart && wave_ >= apart && fight.quake(self, kHarm)) {
                jumped_ = false;
                tell(News::Wrong);
            }
            if (f.currentAttack() || wave_ < 1200.0 * 0.5) return;
            if (!jumped_) {
                calm();
            } else if (again_) {
                calm();
                second_ = true;
                wait_ = 1;
            } else {
                tell(News::Right);
                calm();
                wait_ += kOpen;
                open_ = kOpen;
                f.stagger(kOpen);
            }
            return;
        }
    }
}

void QuakeTrial::drive(const Fight& fight, int self, FrameInput& in) {
    if (step_ == Step::Calm && !second_) return;
    const Fighter& f = fight.fighter(self);
    in = {};
    if (step_ != Step::Charge || frame_ < whole_ || f.currentAttack()) return;
    in.x = fight.fighter(1 - self).x() >= f.x() ? 1 : -1;
    in.held = (frame_ - whole_) % 6 < 3 ? kButton4 : 0;
}

std::string QuakeTrial::says() const {
    if (step_ == Step::Wave) return "THE GROUND SHAKES";
    if (step_ != Step::Calm || second_) return second_ ? "AND AGAIN" : harder() ? "HE STAMPS TWICE" : "HE IS ABOUT TO STAMP";
    return open_ > 0 ? "OFF HIS BALANCE - HIT HIM NOW" : "";
}

double QuakeTrial::left() const {
    if (step_ == Step::Charge || step_ == Step::Stamp) return std::clamp(static_cast<double>(toCome_) / (whole_ + 18), 0.0, 1.0);
    return open_ > 0 && step_ == Step::Calm ? static_cast<double>(open_) / kOpen : -1.0;
}

std::string QuakeTrial::helps() const {
    if (step_ == Step::Calm || arrives_ < 0 || jumps_) return "";
    return now() ? "{JUMP}  JUMP NOW" : "GET READY TO JUMP";
}

std::string QuakeTrial::whyLost() const {
    if (wrongs() == 0) return "JUMP OVER HIS STAMP AND HE LIES OPEN.  {JUMP}  WAIT FOR THE WORD.";
    return "THE GROUND THREW YOU DOWN " + times(wrongs()) + ".  {JUMP}  JUMP JUST BEFORE HIS FOOT COMES DOWN.";
}

// ---- STILETTO

void BloodTrial::update(Fight& fight, int self) {
    Fighter& f = fight.fighter(self);
    Fighter& other = fight.fighter(1 - self);
    if (open_ > 0) --open_;
    if (over(f, other)) {
        drinks_ = false;
        open_ = 0;
        return;
    }
    if (crossesHalf(fight, self)) {
        tell(News::Harder);
        patience_ = std::min(patience_, kPatienceHarder);
    }
    const bool struck = f.sinceStruck() < 2 || f.inCombo() || f.lying() || f.invulnerable();
    if (drinks_) {
        if (struck) {
            drinks_ = false;
            alone_ = 0;
            tell(News::Right);
            open_ = kOpen;
            f.stagger(kOpen);
            return;
        }
        if (other.health() <= 1) {   // nothing left to drink: she comes and ends it by hand
            drinks_ = false;
            alone_ = 0;
            return;
        }
        if (other.invulnerable() || ++frame_ % kEvery != 0) return;
        const int sip = harder() ? 2 : 1;
        other.takeChip(sip);
        f.heal(sip * kGains);
        drunk_ += sip;
        if ((sip_ += sip) >= 40) {
            sip_ = 0;
            tell(News::Wrong);
        }
        return;
    }
    // (while she holds the other one, or it lies there, it is not its doing that nothing strikes her)
    alone_ = struck || open_ > 0 ? 0 : other.canAct() || other.airborne() ? alone_ + 1 : alone_;
    if (alone_ >= patience_ && f.canAct() && !f.airborne() && !other.inCombo() && !other.lying() && other.health() > 1) {
        drinks_ = true;
        frame_ = sip_ = 0;
        tell(News::Warns);
    }
}

void BloodTrial::drive(const Fight& fight, int self, FrameInput& in) {
    if (open_ > 0) in = {};   // (choking: no guard, no blow)
    if (!drinks_) return;
    // she draws back from it, a few steps at a time
    in = {};
    if (frame_ % 50 < 26) in.x = fight.fighter(1 - self).x() >= fight.fighter(self).x() ? -1 : 1;
}

std::string BloodTrial::whyLost() const {
    if (drunk_ == 0) return "NEVER LEAVE HER ALONE.  KEEP HITTING HER.";
    return "SHE DRANK " + std::to_string(drunk_) + " OF YOUR HEALTH.  KEEP HITTING HER.";
}

// ---- VAJRA

void PoisonTrial::update(Fight& fight, int self) {
    Fighter& f = fight.fighter(self);
    Fighter& other = fight.fighter(1 - self);
    inside_ = false;
    near_ = std::abs(other.x() - f.x()) < reach() + 10.0;
    if (open_ > 0) --open_;
    if (over(f, other)) {
        step_ = Step::Calm;
        open_ = 0;
        return;
    }
    if (crossesHalf(fight, self)) {
        tell(News::Harder);
        if (step_ == Step::Calm) wait_ = std::min(wait_, 40);
    }
    ++frame_;
    switch (step_) {
        case Step::Calm:
            if (wait_ > 0) --wait_;
            makesRoom_ = wait_ <= 0 && !hasRoom(fight, self);
            if (wait_ > 0 || makesRoom_ || !canBegin(f, other)) return;
            step_ = Step::Gather;
            frame_ = 0;
            whole_ = gather_;
            tell(News::Warns);
            return;
        case Step::Gather:
            if (frame_ < whole_) return;
            step_ = Step::Cloud;
            frame_ = lost_ = 0;
            return;
        case Step::Cloud:
            inside_ = std::abs(other.x() - f.x()) < reach();
            if (inside_ && !other.invulnerable()) {
                const int before = lost_;
                other.takeChip(kHarm);
                all_ += kHarm;
                lost_ += kHarm;
                if (lost_ / kSting > before / kSting) tell(News::Wrong);
            }
            if (frame_ < kCloud) return;
            step_ = Step::Calm;
            wait_ = (harder() ? kRestHarder : kRest) + kOpen;
            open_ = lost_ < kSting ? kOpen : kOpenFed;
            if (lost_ < kSting) tell(News::Right);
            f.stagger(open_);
            return;
    }
}

// (the other one has to have somewhere to go: not with his back to the wall)
bool PoisonTrial::hasRoom(const Fight& fight, int self) const {
    const double x = fight.fighter(self).x();
    const double behind = fight.fighter(1 - self).x() < x ? x + fight.stageHalfWidth() : fight.stageHalfWidth() - x;
    return behind >= reach() + kRoom;
}
void PoisonTrial::drive(const Fight& fight, int self, FrameInput& in) {
    if (step_ != Step::Calm || open_ > 0 || makesRoom_) in = {};   // (out of breath: no guard, no blow)
    if (makesRoom_) in.x = fight.fighter(1 - self).x() < fight.fighter(self).x() ? 1 : -1;
}

std::string PoisonTrial::says() const {
    if (step_ == Step::Gather) return "POISON GATHERS ROUND HIM";
    if (step_ == Step::Cloud) return inside_ ? "YOU ARE IN HIS POISON" : "HIS POISON HANGS THERE";
    return open_ > 0 ? "OUT OF BREATH - HIT HIM NOW" : "";
}

double PoisonTrial::left() const {
    if (step_ == Step::Cloud) return std::max(0.0, 1.0 - static_cast<double>(frame_) / kCloud);
    return step_ == Step::Calm && open_ > 0 ? static_cast<double>(open_) / kOpen : -1.0;
}

std::string PoisonTrial::helps() const {
    if (step_ == Step::Calm) return "";
    return near_ ? "STEP BACK, OUT OF IT" : "WAIT TILL IT IS GONE";
}

std::string PoisonTrial::whyLost() const {
    if (all_ < kSting) return "STEP BACK FROM HIS POISON.  HIT HIM WHEN IT IS GONE.";
    return "HIS POISON TOOK " + std::to_string(all_) + " OF YOUR HEALTH.  STEP BACK TILL IT IS GONE.";
}

// ---- GEMINI

void HeatTrial::update(Fight& fight, int self) {
    Fighter& f = fight.fighter(self);
    const Fighter& other = fight.fighter(1 - self);
    if (open_ > 0) --open_;
    if (over(f, other)) {
        step_ = Step::Calm;
        open_ = 0;
        return;
    }
    if (crossesHalf(fight, self)) {
        tell(News::Harder);
        if (step_ == Step::Calm) wait_ = std::min(wait_, 40);
    }
    ++frame_;
    switch (step_) {
        case Step::Calm:
            if (wait_ > 0) --wait_;
            if (wait_ > 0 || !canBegin(f, other)) return;
            step_ = Step::Warm;
            frame_ = guarded_ = 0;
            whole_ = warm_;
            tell(News::Warns);
            return;
        case Step::Warm:
            if (frame_ < whole_) return;
            step_ = Step::Fury;
            frame_ = 0;
            return;
        case Step::Fury: {
            const bool spent = guarded_ >= (harder() ? kBlowsHarder : kBlows);
            if ((!spent && frame_ < kLongest) || other.invulnerable() || f.invulnerable() || f.airborne() || f.lying()) return;
            if (spent) tell(News::Right);
            step_ = Step::Calm;
            wait_ = (harder() ? kRestHarder : kRest) + kOpen;
            open_ = kOpen;
            f.stagger(kOpen);
            return;
        }
    }
}

void HeatTrial::drive(const Fight& fight, int self, FrameInput& in) {
    if (step_ == Step::Calm) return;
    const Fighter& f = fight.fighter(self);
    const Fighter& other = fight.fighter(1 - self);
    in = {};
    if (step_ != Step::Fury) return;
    if (std::abs(other.x() - f.x()) > 120.0 && !f.currentAttack()) {
        in.x = other.x() >= f.x() ? 1 : -1;
        return;
    }
    // slow at first, then as fast as his hands go
    const int beat = std::max(6, 26 - 3 * guarded_ - frame_ / 30);
    in.held = frame_ % beat < 3 ? kButton1 : 0;
}

void HeatTrial::landed(Fight&, int) {
    if (step_ == Step::Fury) tell(News::Wrong);
}

void HeatTrial::blocked(Fight&, int) {
    if (step_ == Step::Fury) ++guarded_;
}

double HeatTrial::strength() const {
    if (step_ == Step::Warm) return 0.35 * frame_ / whole_;
    if (step_ == Step::Fury) return std::min(1.0, 0.35 + 0.65 * std::max(static_cast<double>(guarded_) / (harder() ? kBlowsHarder : kBlows), static_cast<double>(frame_) / kLongest));
    return 0.0;
}

std::string HeatTrial::says() const {
    if (step_ != Step::Calm) return strength() > 0.7 ? "HE IS BURNING UP" : "HE RUNS HOT";
    return open_ > 0 ? "BURNT OUT - HIT HIM NOW" : "";
}

double HeatTrial::left() const {
    if (step_ != Step::Calm) return 1.0 - strength();
    return open_ > 0 ? static_cast<double>(open_) / kOpen : -1.0;
}

std::string HeatTrial::whyLost() const {
    if (wrongs() == 0) return "HE BURNS OUT ON YOUR GUARD.  {BLOCK}  HOLD BLOCK, THEN HIT HIM.";
    return std::to_string(wrongs()) + (wrongs() == 1 ? " HIT" : " HITS") + " GOT THROUGH WHILE HE RAN HOT.  {BLOCK}  HOLD BLOCK.";
}

}  // namespace sd::fight
