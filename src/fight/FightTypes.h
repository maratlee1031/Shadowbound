#pragma once
#include <cstdint>
#include <string>

// The fight simulation (Mortal Kombat style): everything runs in whole frames at 60 a second, and
// positions are in centimetres along the line the two fighters stand on. Nothing here knows how the
// fight is drawn; a presenter (Unreal, a test) reads each fighter's position and AnimFrame.
namespace sd::fight {

constexpr int kFps = 60;
constexpr double kFrameTime = 1.0 / kFps;

// Where an attack lands, which decides what stops it: a standing block stops High, Mid and
// Overhead; a crouching block stops Mid and Low. High attacks pass over a crouching fighter.
enum class Height { High, Mid, Low, Overhead };
Height parseHeight(const std::string& text);   // "high", "mid", "low", "overhead"; throws std::invalid_argument
const char* toString(Height height);

// Button bits of FrameInput::held
enum Button : std::uint8_t {
    kButton1 = 1, kButton2 = 2, kButton3 = 4, kButton4 = 8,   // front punch, back punch, front kick, back kick
    kBlock = 16, kThrow = 32, kSuper = 64,
    kStance = 128,                                            // LT: with 擋 (RT) it is the fatal blow
};
constexpr std::uint8_t kAttackButtons = kButton1 | kButton2 | kButton3 | kButton4;

// One frame of one player's controls, in screen terms: the fighter turns them into forward and back.
struct FrameInput {
    int x = 0;                // -1 left, 0, +1 right
    int y = 0;                // -1 down, 0, +1 up
    std::uint8_t held = 0;    // Button bits held down this frame
};

// What the presenter should show for a fighter this frame: a clip and the clip time to pose it at.
// `serial` changes whenever a new action starts; the presenter then blends from the old pose to the
// new one over `blend` frames (a short cross-fade, so a string flows from one blow into the next).
struct AnimFrame {
    std::string clip;
    double time = 0.0;
    int blend = 0;
    std::uint32_t serial = 0;
    double anchor = 0.0;   // cm to shift the pose back so the body starts over the fighter's position
    std::string upper;     // when set: the upper body (spine up) shows this clip instead, at upperTime
    double upperTime = 0.0;
    std::string layer;     // when set: this clip at layerTime is blended over the whole pose ...
    double layerTime = 0.0;
    double layerWeight = 0.0;   // ... this much (0..1)
};

}  // namespace sd::fight
