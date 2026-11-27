#pragma once

#include <map>
#include <string>
#include <string_view>
#include <utility>

namespace sd {

// One of the 8 directions of the phone's tilt (or none), relative to the way the fighter faces:
// Forward is toward the opponent.
enum class Direction { Neutral, Forward, Back, Up, Down, UpForward, UpBack, DownForward, DownBack };

// The four action buttons on the phone, plus the super: 拳 (punch) and 腳 (kick) strike,
// 防 (guard) blocks or dodges on the spot, 動 (move) rolls, flips and jumps somewhere.
// Super (大招) is 拳 and 腳 pressed together: throws and showy moves, paid for with energy.
enum class Button { Punch, Kick, Guard, Move, Super };

Direction parseDirection(std::string_view text);   // "neutral", "forward", "up_back", ... (throws std::invalid_argument)
Button parseButton(std::string_view text);         // "punch", "kick", "guard", "move", "super"
const char* toString(Direction d);
const char* toString(Button b);

// Phone tilt -> direction. tiltX: + = tilted right, tiltY: + = tilted up (away from the player),
// both roughly in [-1, 1]. facing: +1 when the fighter faces right, -1 when it faces left.
// Tilts smaller than deadZone count as Neutral; otherwise the tilt picks one of 8 45° sectors.
Direction directionFromTilt(double tiltX, double tiltY, int facing, double deadZone = 0.25);

// What each button does in each direction: button + direction -> action id (a move, a guard or a
// movement).
class ControlScheme {
public:
    void bind(Button button, Direction direction, std::string actionId);

    // The action for this input. A diagonal with nothing bound falls back to its horizontal part
    // (UpForward -> Forward), then its vertical part (-> Up), then Neutral. nullptr when unbound.
    const std::string* action(Button button, Direction direction) const;

    const std::map<std::pair<Button, Direction>, std::string>& bindings() const { return bindings_; }

private:
    const std::string* exact(Button button, Direction direction) const;

    std::map<std::pair<Button, Direction>, std::string> bindings_;
};

}  // namespace sd
