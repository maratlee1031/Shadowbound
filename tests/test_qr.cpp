// The QR code of the phone's pad: read back here by the standard's own rules.
#include <string>
#include <vector>

#include "TestFramework.h"
#include "util/Qr.h"

using sd::Qr;

TEST("QR: the error correction is the standard's") {
    // (the worked example of version 1-M, "HELLO WORLD")
    const std::vector<std::uint8_t> data{32, 91, 11, 120, 209, 114, 220, 77, 67, 64, 236, 17, 236, 17, 236, 17};
    const std::vector<std::uint8_t> want{196, 35, 39, 119, 235, 215, 231, 226, 93, 23};
    CHECK(Qr::correction(data, 10) == want);
}

TEST("QR: an address can be read back") {
    const std::string text = "http://192.168.100.123:27795/K7QM2P";
    const Qr qr(text);
    constexpr int n = Qr::kSize;
    // the format, beside the top left corner, from the standard's table for low correction
    const int table[8] = {0x77C4, 0x72F3, 0x7DAA, 0x789D, 0x662F, 0x6318, 0x6C41, 0x6976};
    int format = 0;
    for (int i = 14; i >= 9; --i) format = format * 2 + qr.dark(14 - i, 8);
    format = format * 2 + qr.dark(7, 8);
    format = format * 2 + qr.dark(8, 8);
    format = format * 2 + qr.dark(8, 7);
    for (int i = 5; i >= 0; --i) format = format * 2 + qr.dark(8, i);
    int mask = -1;
    for (int m = 0; m < 8; ++m) {
        if (table[m] == format) mask = m;
    }
    CHECK(mask >= 0);
    const auto fixed = [](int x, int y) {
        return (x < 9 && y < 9) || (x >= n - 8 && y < 9) || (x < 9 && y >= n - 8) || x == 6 || y == 6 ||
               (x >= 20 && x <= 24 && y >= 20 && y <= 24);
    };
    const auto turned = [mask](int i, int j) {   // (i: the row)
        switch (mask) {
            case 0: return (i + j) % 2 == 0;
            case 1: return i % 2 == 0;
            case 2: return j % 3 == 0;
            case 3: return (i + j) % 3 == 0;
            case 4: return (i / 2 + j / 3) % 2 == 0;
            case 5: return (i * j) % 2 + (i * j) % 3 == 0;
            case 6: return ((i * j) % 2 + (i * j) % 3) % 2 == 0;
            default: return ((i + j) % 2 + (i * j) % 3) % 2 == 0;
        }
    };
    std::vector<bool> bits;
    bool up = true;
    for (int right = n - 1; right > 0; right -= 2, up = !up) {
        if (right == 6) --right;
        for (int k = 0; k < n; ++k) {
            const int y = up ? n - 1 - k : k;
            for (const int x : {right, right - 1}) {
                if (!fixed(x, y)) bits.push_back(qr.dark(x, y) != turned(y, x));
            }
        }
    }
    CHECK(bits.size() == 70 * 8 + 7);
    const auto take = [&bits](int at, int count) {
        int v = 0;
        for (int i = 0; i < count; ++i) v = v * 2 + (bits[at + i] ? 1 : 0);
        return v;
    };
    CHECK(take(0, 4) == 4);
    CHECK(take(4, 8) == static_cast<int>(text.size()));
    std::string back;
    for (std::size_t i = 0; i < text.size(); ++i) back += static_cast<char>(take(12 + static_cast<int>(i) * 8, 8));
    CHECK(back == text);
    // the corners and the lone dark module
    CHECK(qr.dark(0, 0) && !qr.dark(1, 1) && qr.dark(3, 3) && !qr.dark(7, 7) && qr.dark(8, n - 8) && qr.dark(22, 22));
}
