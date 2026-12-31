#include "Qr.h"

#include <algorithm>
#include <cstdlib>
#include <stdexcept>

namespace sd {

namespace {

constexpr int kData = 55;        // codewords of version 3, low
constexpr int kCorrection = 15;

std::uint8_t times(std::uint8_t a, std::uint8_t b) {
    int r = 0;
    for (int i = 7; i >= 0; --i) {
        r = (r << 1) ^ ((r >> 7) * 0x11D);
        r ^= ((b >> i) & 1) * a;
    }
    return static_cast<std::uint8_t>(r);
}

}  // namespace

std::vector<std::uint8_t> Qr::correction(const std::vector<std::uint8_t>& data, int count) {
    // the generator: (x - 1)(x - 2)(x - 4)...
    std::vector<std::uint8_t> by(count, 0);
    by[count - 1] = 1;
    std::uint8_t root = 1;
    for (int i = 0; i < count; ++i) {
        for (int j = 0; j < count; ++j) {
            by[j] = times(by[j], root);
            if (j + 1 < count) by[j] ^= by[j + 1];
        }
        root = times(root, 2);
    }
    std::vector<std::uint8_t> rest(count, 0);
    for (const std::uint8_t b : data) {
        const std::uint8_t f = b ^ rest[0];
        rest.erase(rest.begin());
        rest.push_back(0);
        for (int i = 0; i < count; ++i) rest[i] ^= times(by[i], f);
    }
    return rest;
}

Qr::Qr(const std::string& text) {
    if (text.size() > static_cast<std::size_t>(kMost)) throw std::length_error("too long for this QR code");
    std::vector<bool> bits;
    const auto put = [&bits](int value, int count) {
        for (int i = count - 1; i >= 0; --i) bits.push_back(((value >> i) & 1) != 0);
    };
    put(4, 4);   // (bytes)
    put(static_cast<int>(text.size()), 8);
    for (const char c : text) put(static_cast<std::uint8_t>(c), 8);
    put(0, 4);   // (the end; there is always room for it)
    std::vector<std::uint8_t> all;
    for (std::size_t i = 0; i < bits.size(); i += 8) {
        int b = 0;
        for (std::size_t j = i; j < i + 8; ++j) b = b * 2 + (j < bits.size() && bits[j] ? 1 : 0);
        all.push_back(static_cast<std::uint8_t>(b));
    }
    for (std::uint8_t pad = 0xEC; all.size() < static_cast<std::size_t>(kData); pad ^= 0xEC ^ 0x11) all.push_back(pad);
    const auto more = correction(all, kCorrection);
    all.insert(all.end(), more.begin(), more.end());

    drawPatterns();
    drawFormat(0);   // (its place is taken)
    drawData(all);
    int best = 0, least = -1;
    for (int mask = 0; mask < 8; ++mask) {
        turn(mask);
        drawFormat(mask);
        const int bad = badness();
        if (least < 0 || bad < least) {
            least = bad;
            best = mask;
        }
        turn(mask);
    }
    turn(best);
    drawFormat(best);
}

void Qr::set(int x, int y, bool dark) {
    dark_[y][x] = dark;
    fixed_[y][x] = true;
}

void Qr::drawPatterns() {
    for (int i = 0; i < kSize; ++i) {
        set(6, i, i % 2 == 0);
        set(i, 6, i % 2 == 0);
    }
    for (const auto& c : {std::pair{3, 3}, std::pair{kSize - 4, 3}, std::pair{3, kSize - 4}}) {
        for (int dy = -4; dy <= 4; ++dy) {
            for (int dx = -4; dx <= 4; ++dx) {
                const int x = c.first + dx, y = c.second + dy, far = std::max(std::abs(dx), std::abs(dy));
                if (x >= 0 && x < kSize && y >= 0 && y < kSize) set(x, y, far != 2 && far != 4);
            }
        }
    }
    for (int dy = -2; dy <= 2; ++dy) {
        for (int dx = -2; dx <= 2; ++dx) set(22 + dx, 22 + dy, std::max(std::abs(dx), std::abs(dy)) != 1);
    }
}

void Qr::drawFormat(int mask) {
    const int data = (1 << 3) | mask;   // (1: low)
    int rest = data;
    for (int i = 0; i < 10; ++i) rest = (rest << 1) ^ ((rest >> 9) * 0x537);
    const int bits = ((data << 10) | rest) ^ 0x5412;
    const auto bit = [bits](int i) { return ((bits >> i) & 1) != 0; };
    for (int i = 0; i <= 5; ++i) set(8, i, bit(i));
    set(8, 7, bit(6));
    set(8, 8, bit(7));
    set(7, 8, bit(8));
    for (int i = 9; i < 15; ++i) set(14 - i, 8, bit(i));
    for (int i = 0; i < 8; ++i) set(kSize - 1 - i, 8, bit(i));
    for (int i = 8; i < 15; ++i) set(8, kSize - 15 + i, bit(i));
    set(8, kSize - 8, true);
}

void Qr::drawData(const std::vector<std::uint8_t>& all) {
    std::size_t i = 0;
    for (int right = kSize - 1; right >= 1; right -= 2) {
        if (right == 6) right = 5;
        for (int down = 0; down < kSize; ++down) {
            for (int j = 0; j < 2; ++j) {
                const int x = right - j;
                const bool up = ((right + 1) & 2) == 0;
                const int y = up ? kSize - 1 - down : down;
                if (fixed_[y][x] || i >= all.size() * 8) continue;
                dark_[y][x] = ((all[i >> 3] >> (7 - (i & 7))) & 1) != 0;
                ++i;
            }
        }
    }
}

void Qr::turn(int mask) {
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            bool it = false;
            switch (mask) {
                case 0: it = (x + y) % 2 == 0; break;
                case 1: it = y % 2 == 0; break;
                case 2: it = x % 3 == 0; break;
                case 3: it = (x + y) % 3 == 0; break;
                case 4: it = (x / 3 + y / 2) % 2 == 0; break;
                case 5: it = x * y % 2 + x * y % 3 == 0; break;
                case 6: it = (x * y % 2 + x * y % 3) % 2 == 0; break;
                default: it = ((x + y) % 2 + x * y % 3) % 2 == 0; break;
            }
            if (it && !fixed_[y][x]) dark_[y][x] = !dark_[y][x];
        }
    }
}

int Qr::badness() const {
    // long runs, squares of one colour and too much of one (what looks like a corner is left out: any mask can be read)
    int bad = 0, darks = 0;
    for (int way = 0; way < 2; ++way) {
        const auto at = [this, way](int a, int b) { return way == 0 ? dark_[a][b] : dark_[b][a]; };
        for (int a = 0; a < kSize; ++a) {
            int run = 1;
            for (int b = 1; b <= kSize; ++b) {
                if (b < kSize && at(a, b) == at(a, b - 1)) {
                    ++run;
                    continue;
                }
                if (run >= 5) bad += run - 2;
                run = 1;
            }
        }
    }
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            darks += dark_[y][x] ? 1 : 0;
            if (x + 1 < kSize && y + 1 < kSize && dark_[y][x] == dark_[y][x + 1] && dark_[y][x] == dark_[y + 1][x] &&
                dark_[y][x] == dark_[y + 1][x + 1]) bad += 3;
        }
    }
    return bad + std::abs(darks * 20 - kSize * kSize * 10) / (kSize * kSize) * 10;
}

}  // namespace sd
