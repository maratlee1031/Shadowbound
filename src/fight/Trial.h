#pragma once
#include <memory>
#include <string>

#include "fight/FightTypes.h"

namespace sd::fight {

class Fight;
struct HitInfo;

// A rival's own rule in a duel: a power that one plain move answers, and that comes back harder at half its health. The
// fight asks it what becomes of a blow (the Strategy pattern): a new rival is a new class here and a line in make().
// It says at any moment what is going on and what helps, so that a screen can always tell the player.
class Trial {
public:
    // what a player has to know of one before the fight
    struct Info {
        std::string rival, name;
        std::string does, answer, harder;   // ({BLOCK}, {THROW}, {JUMP}: the player's own button)
        std::string prize;                  // the power it leaves to who beats it (Power)
        std::string his = "his";            // ("her")
    };
    static const Info* find(const std::string& rival);   // (nullptr: that one has no rule yet)
    // help: 0, or more for a player who has lost to it before: everything is shown earlier and longer
    static std::unique_ptr<Trial> make(const std::string& rival, int help);

    enum class Mood { Calm, Danger, Open };   // nothing now; its power is on; it is open to be hit
    enum class News { None, Wrong, Right, Warns, Harder };   // what just happened, for the player who faces it

    virtual ~Trial() = default;

    virtual void update(Fight& fight, int self) = 0;                      // a frame of the fight goes by
    virtual void drive(const Fight&, int, FrameInput&) {}                 // ... and its hands are the rule's, not the computer's
    virtual bool stops(const HitInfo&) { return false; }                  // a blow on its body does nothing at all
    virtual bool shrugs() const { return false; }                         // ... does harm but does not move it
    virtual double takes() const { return 1.0; }                          // the harm blows on it do, times this
    virtual bool charged() const { return false; }                        // its own blow now carries the power ...
    virtual int bolt() const { return 0; }                                // ... and does so much more harm for it
    virtual bool intoGround() const { return false; }                     // its own blow is not for the other one
    virtual void landed(Fight&, int) {}                                   // a blow of its own hit
    virtual void blocked(Fight&, int) {}                                  // ... or was blocked
    virtual void thrown() {}                                              // the player's throw has it
    virtual bool held() const { return false; }                           // ... and it cannot break that off

    virtual Mood mood() const = 0;
    virtual std::string says() const = 0;       // under its health bar, as it is now ("" : nothing)
    virtual double left() const { return -1.0; }   // how much of this is left (1 .. 0; below 0: it does not end by itself)
    virtual std::string helps() const = 0;      // what to do about it, in a few words
    virtual std::string whyLost() const = 0;    // after a lost fight: what cost it, and what would have helped
    // for whoever draws it: how strong it is just now (0 .. 1), how far it has got from its fighter (cm), how often it broke out
    virtual double strength() const { return 0.0; }
    virtual double reach() const { return 0.0; }
    virtual int bursts() const { return 0; }
    bool harder() const { return harder_; }
    News takeNews();                            // the last one, once

    int rights() const { return rights_; }
    int wrongs() const { return wrongs_; }

protected:
    void tell(News n);
    bool crossesHalf(const Fight& fight, int self);   // true once: from here on it is harder

private:
    News news_ = News::None;
    int rights_ = 0, wrongs_ = 0;
    bool harder_ = false;
};

// AEGIS: no blow does anything while the shield is up. A throw breaks it. Below half it grows back
class ShieldTrial : public Trial {
public:
    explicit ShieldTrial(int help) : back_(kBack + help * 60) {}
    void update(Fight& fight, int self) override;
    bool stops(const HitInfo&) override;
    double takes() const override { return up_ ? 1.0 : kOpenTakes; }
    void thrown() override;
    bool held() const override { return held_; }
    Mood mood() const override { return up_ ? Mood::Danger : Mood::Open; }
    std::string says() const override { return up_ ? "SHIELD UP" : "SHIELD BROKEN - HIT HIM NOW"; }
    double left() const override;
    std::string helps() const override { return up_ ? "{THROW}  THROW HIM" : ""; }
    std::string whyLost() const override;

    static constexpr int kBack = 420;               // frames till it is back, below half
    static constexpr double kOpenTakes = 1.5;

private:
    bool up_ = true;
    bool held_ = false;   // in the throw that broke it
    int down_ = 0;
    int back_;
};

// SHURA: his sword takes a charge, and the blow with it paralyses. Blocked, it goes into himself. Below half: two in a row
class ThunderTrial : public Trial {
public:
    explicit ThunderTrial(int help) : charge_(kCharge + help * 15) {}
    void update(Fight& fight, int self) override;
    void drive(const Fight& fight, int self, FrameInput& in) override;
    bool shrugs() const override { return step_ == Step::Charge || step_ == Step::Rush; }
    double takes() const override { return shrugs() ? 0.4 : open_ > 0 ? kOpenTakes : 1.0; }
    bool charged() const override { return step_ == Step::Strike; }
    int bolt() const override { return kBolt; }
    void landed(Fight& fight, int self) override;
    void blocked(Fight& fight, int self) override;
    void thrown() override;
    Mood mood() const override;
    std::string says() const override;
    double left() const override;
    std::string helps() const override { return shrugs() || charged() ? "{BLOCK}  HOLD BLOCK" : ""; }
    std::string whyLost() const override;

    static constexpr int kFirst = 200;     // frames till the first
    static constexpr int kRest = 260;      // ... and between two
    static constexpr int kRestHarder = 190;
    static constexpr int kCharge = 54;     // the sword glows
    static constexpr int kAgain = 26;      // ... for the second in a row
    static constexpr int kRush = 100;      // he comes for this long at most
    static constexpr int kShock = 75;      // the player stands paralysed
    static constexpr int kShockHim = 130;  // ... and he does
    static constexpr int kBolt = 60;       // the harm the charge does on top
    static constexpr double kOpenTakes = 1.6;
    static constexpr const char* kBlow = "2";   // (with the stick forward: a wide cut to the middle)

private:
    enum class Step { Calm, Charge, Rush, Strike };
    void calm();
    Step step_ = Step::Calm;
    int frame_ = 0;       // of the step
    int wait_ = kFirst;
    int charge_;
    int whole_ = kCharge;   // how long this charge takes
    int open_ = 0;
    bool second_ = false;   // this is the second of two
    bool again_ = false;    // ... which is still to come
};

// GAUNTLET: he stamps on the ground, and it throws down whoever stands on it, guard or not. Who jumps in time finds him off
// his balance. Below half: two in a row
class QuakeTrial : public Trial {
public:
    explicit QuakeTrial(int help) : charge_(kCharge + help * 10) {}
    void update(Fight& fight, int self) override;
    void drive(const Fight& fight, int self, FrameInput& in) override;
    bool shrugs() const override { return step_ != Step::Calm; }
    double takes() const override { return shrugs() ? 0.4 : open_ > 0 ? kOpenTakes : 1.0; }
    bool intoGround() const override { return step_ == Step::Stamp || step_ == Step::Wave; }
    Mood mood() const override { return step_ != Step::Calm || second_ ? Mood::Danger : open_ > 0 ? Mood::Open : Mood::Calm; }
    std::string says() const override;
    double left() const override;
    std::string helps() const override;
    std::string whyLost() const override;
    double strength() const override { return step_ == Step::Charge || step_ == Step::Stamp ? 1.0 - left() : 0.0; }
    double reach() const override { return step_ == Step::Wave ? wave_ : 0.0; }
    int bursts() const override { return stamps_; }

    static constexpr int kFirst = 200, kRest = 270, kRestHarder = 200;
    static constexpr int kCharge = 52;       // he gathers himself (the stamp itself takes some more)
    static constexpr int kAgain = 24;        // ... for the second in a row
    static constexpr int kInTime = 40;       // frames before it is under the other one's feet that a jump is told: at once or half
                                             // a second late, it is in time
    static constexpr int kWave = 30;         // cm a frame that it runs along the ground
    static constexpr int kHarm = 120;
    static constexpr int kOpen = 150;
    static constexpr double kOpenTakes = 1.6;
    static constexpr const char* kBlow = "4";   // (with the stick forward: his heel comes down)

private:
    enum class Step { Calm, Charge, Stamp, Wave };
    void calm();
    bool now() const { return arrives_ <= kInTime; }
    Step step_ = Step::Calm;
    int frame_ = 0, wait_ = kFirst;
    int charge_, whole_ = kCharge;
    int toCome_ = 1000;     // frames till his foot is down ...
    int arrives_ = 1000;    // ... and till the ground shakes where the other one stands (< 0: it is past)
    int open_ = 0, stamps_ = 0;
    double wave_ = 0.0;     // how far it has run
    bool told_ = false, second_ = false, again_ = false, jumped_ = true;
    bool jumps_ = false;    // the other one is in the air: nothing more to tell him
};

// STILETTO: left alone for a moment she draws the other one's blood, and it makes her whole again. Any blow breaks it off and
// leaves her reeling. Below half she begins sooner and drinks faster
class BloodTrial : public Trial {
public:
    explicit BloodTrial(int help) : patience_(kPatience + help * 25) {}
    void update(Fight& fight, int self) override;
    void drive(const Fight& fight, int self, FrameInput& in) override;
    double takes() const override { return open_ > 0 ? kOpenTakes : 1.0; }
    Mood mood() const override { return drinks_ ? Mood::Danger : open_ > 0 ? Mood::Open : Mood::Calm; }
    std::string says() const override { return drinks_ ? "SHE DRINKS YOUR BLOOD" : open_ > 0 ? "SHE CHOKES - HIT HER NOW" : ""; }
    double left() const override { return !drinks_ && open_ > 0 ? static_cast<double>(open_) / kOpen : -1.0; }
    std::string helps() const override { return drinks_ ? "GO AFTER HER AND HIT HER" : ""; }
    std::string whyLost() const override;
    double strength() const override { return drinks_ ? 1.0 : 0.0; }

    static constexpr int kPatience = 65, kPatienceHarder = 45;   // frames without a blow on her
    static constexpr int kEvery = 3;         // frames for a point of health ...
    static constexpr int kGains = 2;         // ... that is worth so many to her
    static constexpr int kOpen = 150;
    static constexpr double kOpenTakes = 1.5;

private:
    bool drinks_ = false;
    int patience_, alone_ = 0, frame_ = 0, open_ = 0, drunk_ = 0, sip_ = 0;
};

// VAJRA: poison hangs round him. Inside it health runs out and blows on him do little; it is soon gone, and leaves him out of
// breath. Below half it reaches further and is back sooner
class PoisonTrial : public Trial {
public:
    explicit PoisonTrial(int help) : gather_(kGather + help * 15) {}
    void update(Fight& fight, int self) override;
    void drive(const Fight& fight, int self, FrameInput& in) override;
    bool shrugs() const override { return step_ != Step::Calm; }
    double takes() const override { return shrugs() ? 0.15 : open_ > 0 ? kOpenTakes : 1.0; }
    Mood mood() const override { return step_ != Step::Calm ? Mood::Danger : open_ > 0 ? Mood::Open : Mood::Calm; }
    std::string says() const override;
    double left() const override;
    std::string helps() const override;
    std::string whyLost() const override;
    double strength() const override { return step_ == Step::Cloud ? 1.0 : step_ == Step::Gather ? static_cast<double>(frame_) / whole_ : 0.0; }
    double reach() const override { return harder() ? kReachHarder : kReach; }

    static constexpr int kFirst = 180, kRest = 260, kRestHarder = 190;
    static constexpr int kGather = 60;       // (time enough to walk out of it)
    static constexpr int kCloud = 170;
    static constexpr int kHarm = 2;          // health a frame inside it
    static constexpr double kReach = 250.0, kReachHarder = 330.0;
    static constexpr double kRoom = 80.0;    // so much more than that behind the other one, or he backs away first
    static constexpr int kSting = 90;        // health lost to it that counts as a mistake
    static constexpr int kOpen = 150;
    static constexpr int kOpenFed = 45;      // ... when the other one stood in it: it did him good
    static constexpr double kOpenTakes = 1.4;

private:
    enum class Step { Calm, Gather, Cloud };
    bool hasRoom(const Fight& fight, int self) const;
    Step step_ = Step::Calm;
    int frame_ = 0, wait_ = kFirst, gather_, whole_ = kGather;
    int open_ = 0, lost_ = 0, all_ = 0;
    bool inside_ = false, near_ = false, makesRoom_ = false;
};

// GEMINI: he runs hot and strikes faster and faster, and no blow stops him. Enough of them on a guard and he is burnt out.
// Below half he lasts longer
class HeatTrial : public Trial {
public:
    explicit HeatTrial(int help) : warm_(kWarm + help * 15) {}
    void update(Fight& fight, int self) override;
    void drive(const Fight& fight, int self, FrameInput& in) override;
    bool shrugs() const override { return step_ != Step::Calm; }
    double takes() const override { return shrugs() ? 0.4 : open_ > 0 ? (harder() ? kOpenHarder : kOpenTakes) : 1.0; }
    void landed(Fight& fight, int self) override;
    void blocked(Fight& fight, int self) override;
    Mood mood() const override { return step_ != Step::Calm ? Mood::Danger : open_ > 0 ? Mood::Open : Mood::Calm; }
    std::string says() const override;
    double left() const override;
    std::string helps() const override { return step_ != Step::Calm ? "{BLOCK}  HOLD BLOCK TILL HE SMOKES" : ""; }
    std::string whyLost() const override;
    double strength() const override;   // (how hot he is)

    static constexpr int kFirst = 190, kRest = 270, kRestHarder = 210;
    static constexpr int kWarm = 45;
    static constexpr int kBlows = 5, kBlowsHarder = 8;   // on a guard, till he is burnt out
    static constexpr int kLongest = 330;                 // ... or so many frames, guard or not
    static constexpr int kOpen = 140;
    static constexpr double kOpenTakes = 1.5, kOpenHarder = 1.8;

private:
    enum class Step { Calm, Warm, Fury };
    Step step_ = Step::Calm;
    int frame_ = 0, wait_ = kFirst, warm_, whole_ = kWarm;
    int open_ = 0, guarded_ = 0;
};

}  // namespace sd::fight
