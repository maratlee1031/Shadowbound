#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace sd {

// A QR code of one size: version 3 (29 x 29), low error correction, up to 53 characters. Enough for an address on the
// local network, and nothing else is needed.
class Qr {
public:
    static constexpr int kSize = 29;
    static constexpr int kMost = 53;

    // throws std::length_error when the text is too long
    explicit Qr(const std::string& text);
    bool dark(int x, int y) const { return dark_[y][x]; }

    // the error correction of a block (for the tests as well)
    static std::vector<std::uint8_t> correction(const std::vector<std::uint8_t>& data, int count);

private:
    using Grid = std::array<std::array<bool, kSize>, kSize>;
    void set(int x, int y, bool dark);   // one that is no data
    void drawPatterns();
    void drawFormat(int mask);
    void drawData(const std::vector<std::uint8_t>& all);
    void turn(int mask);                 // the mask on, or off again
    int badness() const;

    Grid dark_{};
    Grid fixed_{};
};

}  // namespace sd
