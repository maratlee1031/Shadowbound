#pragma once

#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace sd {

// One of the 8 directions of the phone's tilt (or none), relative to the way the fighter faces:
// Forward is toward the opponent.
enum class Direction { Neutral, Forward, Back, Up, Down, UpForward, UpBack, DownForward, DownBack };

// The phone's buttons. The game uses Mortal Kombat-style buttons: One (1, front punch), Two (2, back
// punch), Three (3, front kick), Four (4, back kick), Block (擋, held), Throw (摔) and Super (大招,
// paid for with energy). Punch, Kick, Guard and Move are the earlier four-button layout (拳 腳 防 動),
// still read for older data.
enum class Button { Punch, Kick, Guard, Move, Super, One, Two, Three, Four, Block, Throw };

Direction parseDirection(std::string_view text);   // "neutral", "forward", "up_back", ... (throws std::invalid_argument)
Button parseButton(std::string_view text);         // "1", "2", "3", "4", "block", "throw", "super" (or punch, kick, guard, move)
bool isAttackButton(Button b);                      // 1 2 3 4 (and the old punch, kick)
const char* toString(Direction d);
const char* toString(Button b);

// Phone tilt -> direction. tiltX: + = tilted right, tiltY: + = tilted up (away from the player),
// both roughly in [-1, 1]. facing: +1 when the fighter faces right, -1 when it faces left.
// Tilts smaller than deadZone count as Neutral; otherwise the tilt picks one of 8 45° sectors.
Direction directionFromTilt(double tiltX, double tiltY, int facing, double deadZone = 0.25);

// One input in Mortal Kombat notation: a direction letter (F forward, B back, U up, D down; DF, DB,
// UF, UB for diagonals) and an attack button: "1", "B2", "D4", "DF3".
struct Input {
    Button button = Button::One;
    Direction direction = Direction::Neutral;
};
Input parseInput(std::string_view text);           // throws std::invalid_argument
std::string toString(const Input& in);
// A motion of a special move, "B,F" or "D,B": the directions held one after another.
std::vector<Direction> parseMotion(std::string_view text);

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
