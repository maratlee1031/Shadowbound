#pragma once
#include <memory>
#include <string>
#include <vector>

namespace sd::fight {

// A power at work in a blow that landed, for whoever shows the fight
struct PowerUse {
    std::string id;
    int amount = 0;   // thunder: the damage its bolt did; leech: the health it won
};

// A blow that is about to land, as its fighter's powers may change it
struct Strike {
    int damage = 0;
    bool paired = false;   // a blow of a throw or an ender
    int stun = 0;          // frames more that the body reels
    int heals = 0;         // health its fighter wins back
    std::vector<PowerUse> uses;
};

// Something of its own that a fighter has in a fight and that changes how it is best fought with (the gauntlet's prizes).
// Its owner tells it what happens and it does its part (the Strategy pattern): a new power is a new class here and a line
// in all(), and nothing in the fight has to know of it. Taken again, it goes up a level.
class Power {
public:
    struct Info {
        std::string id, name;
        std::vector<std::string> levels;   // what it does, in words; from the second on, what that level adds
    };

    static const std::vector<Info>& all();
    static const Info* find(const std::string& id);   // (nullptr: there is none of that name)
    static std::unique_ptr<Power> make(const std::string& id, int level);   // level 1 and up (nullptr: no such power)
    static constexpr int kLevels = 3;

    virtual ~Power() = default;
    virtual const char* id() const = 0;
    int level() const { return level_; }

    virtual void update() {}                       // a frame of the fight goes by
    virtual void strike(Strike&) {}                // a blow of its owner's lands on the other's body
    virtual bool blinks() const { return false; }  // a dash forward would be a blink behind the other one now ...
    virtual void blinked() {}                      // ... and was
    virtual double ready() const { return 1.0; }   // how near it is to its next use (0 .. 1) ...
    virtual bool waits() const { return false; }   // ... if it has to wait for that at all

protected:
    explicit Power(int level) : level_(level) {}

private:
    int level_;
};

// Every so many blows a bolt comes down with one: more damage, and the body reels from it long enough to go on
class ThunderPower : public Power {
public:
    explicit ThunderPower(int level) : Power(level) {}
    const char* id() const override { return "thunder"; }
    void strike(Strike& s) override;
    double ready() const override { return static_cast<double>(blows_) / (every() - 1); }
    bool waits() const override { return true; }

    int every() const { return level() >= 3 ? 2 : 3; }
    int bolt() const { return level() >= 2 ? kBoltStrong : kBolt; }
    static constexpr int kBolt = 40, kBoltStrong = 65;
    static constexpr int kStun = 8;

private:
    int blows_ = 0;   // since the last bolt
};

// What its owner's blows take from the other one comes back to it as health
class LeechPower : public Power {
public:
    explicit LeechPower(int level) : Power(level) {}
    const char* id() const override { return "leech"; }
    void strike(Strike& s) override;

    double share(bool paired) const { return level() >= 3 && paired ? 1.0 : level() >= 2 ? 0.4 : 0.25; }
};

// Its owner's dash forward: gone, and back behind the other one
class BlinkPower : public Power {
public:
    explicit BlinkPower(int level) : Power(level) {}
    const char* id() const override { return "blink"; }
    void update() override;
    void strike(Strike& s) override;
    bool blinks() const override { return since_ >= rest(); }
    void blinked() override;
    double ready() const override { return blinks() ? 1.0 : static_cast<double>(since_) / rest(); }
    bool waits() const override { return true; }

    int rest() const { return level() >= 2 ? kRestQuick : kRest; }   // frames before the next one
    static constexpr int kRest = 210, kRestQuick = 100;
    static constexpr int kEdge = 60;          // the third level: a blow so soon after it hits harder ...
    static constexpr double kEdgeBy = 1.5;    // ... by this

private:
    int since_ = 100000;
    bool edge_ = false;   // that blow is still to come
};

}  // namespace sd::fight
