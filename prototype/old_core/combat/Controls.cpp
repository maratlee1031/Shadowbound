#include "combat/Controls.h"

#include <cmath>
#include <stdexcept>

namespace sd {

namespace {

struct Name {
    Direction direction;
    const char* text;
};
constexpr Name kDirections[] = {
    {Direction::Neutral, "neutral"},         {Direction::Forward, "forward"},   {Direction::Back, "back"},
    {Direction::Up, "up"},                   {Direction::Down, "down"},         {Direction::UpForward, "up_forward"},
    {Direction::UpBack, "up_back"},          {Direction::DownForward, "down_forward"},
    {Direction::DownBack, "down_back"},
};

// the parts a diagonal falls back to: horizontal first, then vertical
std::pair<Direction, Direction> partsOf(Direction d) {
    switch (d) {
        case Direction::UpForward: return {Direction::Forward, Direction::Up};
        case Direction::UpBack: return {Direction::Back, Direction::Up};
        case Direction::DownForward: return {Direction::Forward, Direction::Down};
        case Direction::DownBack: return {Direction::Back, Direction::Down};
        default: return {d, d};
    }
}

}  // namespace

Direction parseDirection(std::string_view text) {
    for (const Name& n : kDirections) {
        if (text == n.text) return n.direction;
    }
    throw std::invalid_argument("unknown direction \"" + std::string(text) + "\"");
}

Button parseButton(std::string_view text) {
    if (text == "punch") return Button::Punch;
    if (text == "kick") return Button::Kick;
    if (text == "guard") return Button::Guard;
    if (text == "move") return Button::Move;
    if (text == "super") return Button::Super;
    if (text == "1") return Button::One;
    if (text == "2") return Button::Two;
    if (text == "3") return Button::Three;
    if (text == "4") return Button::Four;
    if (text == "block") return Button::Block;
    if (text == "throw") return Button::Throw;
    throw std::invalid_argument("unknown button \"" + std::string(text) + "\" (expected 1, 2, 3, 4, block, throw or super)");
}

bool isAttackButton(Button b) {
    return b == Button::One || b == Button::Two || b == Button::Three || b == Button::Four || b == Button::Punch ||
           b == Button::Kick;
}

namespace {
Direction fromLetters(std::string_view s) {
    if (s.empty()) return Direction::Neutral;
    if (s == "F") return Direction::Forward;
    if (s == "B") return Direction::Back;
    if (s == "U") return Direction::Up;
    if (s == "D") return Direction::Down;
    if (s == "UF") return Direction::UpForward;
    if (s == "UB") return Direction::UpBack;
    if (s == "DF") return Direction::DownForward;
    if (s == "DB") return Direction::DownBack;
    throw std::invalid_argument("unknown direction \"" + std::string(s) + "\" (expected F, B, U, D, UF, UB, DF or DB)");
}
const char* toLetters(Direction d) {
    switch (d) {
        case Direction::Neutral: return "";
        case Direction::Forward: return "F";
        case Direction::Back: return "B";
        case Direction::Up: return "U";
        case Direction::Down: return "D";
        case Direction::UpForward: return "UF";
        case Direction::UpBack: return "UB";
        case Direction::DownForward: return "DF";
        case Direction::DownBack: return "DB";
    }
    return "?";
}
}  // namespace

Input parseInput(std::string_view text) {
    if (text.empty() || text.back() < '1' || text.back() > '4') {
        throw std::invalid_argument("input \"" + std::string(text) + "\" must end with a button 1-4");
    }
    Input in;
    in.button = parseButton(text.substr(text.size() - 1));
    in.direction = fromLetters(text.substr(0, text.size() - 1));
    return in;
}

std::string toString(const Input& in) { return std::string(toLetters(in.direction)) + toString(in.button); }

std::vector<Direction> parseMotion(std::string_view text) {
    std::vector<Direction> out;
    std::size_t start = 0;
    while (true) {
        const std::size_t comma = text.find(',', start);
        const std::string_view part = text.substr(start, comma == std::string_view::npos ? std::string_view::npos : comma - start);
        const Direction d = fromLetters(part);
        if (d == Direction::Neutral) throw std::invalid_argument("motion \"" + std::string(text) + "\" has an empty step");
        out.push_back(d);
        if (comma == std::string_view::npos) break;
        start = comma + 1;
    }
    return out;
}

const char* toString(Direction d) {
    for (const Name& n : kDirections) {
        if (n.direction == d) return n.text;
    }
    return "?";
}

const char* toString(Button b) {
    switch (b) {
        case Button::Punch: return "punch";
        case Button::Kick: return "kick";
        case Button::Guard: return "guard";
        case Button::Move: return "move";
        case Button::Super: return "super";
        case Button::One: return "1";
        case Button::Two: return "2";
        case Button::Three: return "3";
        case Button::Four: return "4";
        case Button::Block: return "block";
        case Button::Throw: return "throw";
    }
    return "?";
}

Direction directionFromTilt(double tiltX, double tiltY, int facing, double deadZone) {
    if (std::hypot(tiltX, tiltY) < deadZone) return Direction::Neutral;
    // angle with "forward" (toward the opponent) at 0 and "up" at 90 degrees
    const double forwardX = facing >= 0 ? tiltX : -tiltX;
    const double degrees = std::atan2(tiltY, forwardX) * 180.0 / 3.14159265358979323846;
    const int sector = static_cast<int>(std::lround(degrees / 45.0));   // -4 .. 4
    switch (sector) {
        case 0: return Direction::Forward;
        case 1: return Direction::UpForward;
        case 2: return Direction::Up;
        case 3: return Direction::UpBack;
        case 4:
        case -4: return Direction::Back;
        case -3: return Direction::DownBack;
        case -2: return Direction::Down;
        case -1: return Direction::DownForward;
        default: return Direction::Neutral;
    }
}

void ControlScheme::bind(Button button, Direction direction, std::string actionId) {
    bindings_[{button, direction}] = std::move(actionId);
}

const std::string* ControlScheme::exact(Button button, Direction direction) const {
    const auto it = bindings_.find({button, direction});
    return it == bindings_.end() ? nullptr : &it->second;
}

const std::string* ControlScheme::action(Button button, Direction direction) const {
    if (const std::string* a = exact(button, direction)) return a;
    const auto [horizontal, vertical] = partsOf(direction);
    if (const std::string* a = exact(button, horizontal)) return a;
    if (const std::string* a = exact(button, vertical)) return a;
    return exact(button, Direction::Neutral);
}

}  // namespace sd
