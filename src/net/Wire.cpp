#include "net/Wire.h"

#include <algorithm>
#include <cctype>

namespace sd::net {

void ByteWriter::text(const std::string& s) {
    const std::size_t n = std::min<std::size_t>(s.size(), 255);
    u8(static_cast<std::uint8_t>(n));
    out_.insert(out_.end(), s.begin(), s.begin() + static_cast<std::ptrdiff_t>(n));
}

std::uint64_t ByteReader::get(int n) {
    if (at_ + static_cast<std::size_t>(n) > in_.size()) {
        ok_ = false;
        return 0;
    }
    std::uint64_t v = 0;
    for (int i = 0; i < n; ++i) v |= static_cast<std::uint64_t>(in_[at_ + static_cast<std::size_t>(i)]) << (8 * i);
    at_ += static_cast<std::size_t>(n);
    return v;
}

std::string ByteReader::text() {
    const std::size_t n = u8();
    if (!ok_ || at_ + n > in_.size()) {
        ok_ = false;
        return {};
    }
    std::string s(in_.begin() + static_cast<std::ptrdiff_t>(at_), in_.begin() + static_cast<std::ptrdiff_t>(at_ + n));
    at_ += n;
    return s;
}

std::uint64_t sipHash(std::uint64_t k0, std::uint64_t k1, const std::uint8_t* data, std::size_t size) {
    std::uint64_t v0 = k0 ^ 0x736f6d6570736575ULL, v1 = k1 ^ 0x646f72616e646f6dULL;
    std::uint64_t v2 = k0 ^ 0x6c7967656e657261ULL, v3 = k1 ^ 0x7465646279746573ULL;
    const auto rotl = [](std::uint64_t x, int b) { return (x << b) | (x >> (64 - b)); };
    const auto round = [&] {
        v0 += v1; v1 = rotl(v1, 13); v1 ^= v0; v0 = rotl(v0, 32);
        v2 += v3; v3 = rotl(v3, 16); v3 ^= v2;
        v0 += v3; v3 = rotl(v3, 21); v3 ^= v0;
        v2 += v1; v1 = rotl(v1, 17); v1 ^= v2; v2 = rotl(v2, 32);
    };
    const auto word = [&](std::uint64_t m) { v3 ^= m; round(); round(); v0 ^= m; };
    std::size_t i = 0;
    for (; i + 8 <= size; i += 8) {
        std::uint64_t m = 0;
        for (int b = 0; b < 8; ++b) m |= static_cast<std::uint64_t>(data[i + static_cast<std::size_t>(b)]) << (8 * b);
        word(m);
    }
    std::uint64_t last = static_cast<std::uint64_t>(size) << 56;
    for (int b = 0; i < size; ++i, ++b) last |= static_cast<std::uint64_t>(data[i]) << (8 * b);
    word(last);
    v2 ^= 0xff;
    for (int r = 0; r < 4; ++r) round();
    return v0 ^ v1 ^ v2 ^ v3;
}

static std::uint64_t hashNumbers(std::uint64_t k0, std::uint64_t k1, std::uint64_t a, std::uint64_t b) {
    std::uint8_t raw[16];
    for (int i = 0; i < 8; ++i) {
        raw[i] = static_cast<std::uint8_t>(a >> (8 * i));
        raw[8 + i] = static_cast<std::uint8_t>(b >> (8 * i));
    }
    return sipHash(k0, k1, raw, sizeof raw);
}

RoomKey::RoomKey(const std::string& code) {
    const auto* d = reinterpret_cast<const std::uint8_t*>(code.data());
    k0_ = sipHash(0x5368616477426f75ULL, 0x6e64526f6f6d4b31ULL, d, code.size());
    k1_ = sipHash(0x6e64526f6f6d4b32ULL, 0x5368616477426f75ULL, d, code.size());
    // (many times over: trying out every code there is takes long)
    for (std::uint64_t i = 0; i < 200000; ++i) {
        const std::uint64_t a = hashNumbers(k0_, k1_, i, 1);
        k1_ = hashNumbers(k1_, k0_, i, 2);
        k0_ = a;
    }
}

// (the nonce, the text under a stream of hashes, and a hash over both)
Bytes RoomKey::seal(const Bytes& plain, std::uint64_t nonce) const {
    ByteWriter w;
    w.u64(nonce);
    Bytes out = w.bytes();
    std::uint64_t stream = 0;
    for (std::size_t i = 0; i < plain.size(); ++i) {
        if (i % 8 == 0) stream = hashNumbers(k0_, k1_ ^ 0x73747265616dULL, nonce, i / 8);
        out.push_back(static_cast<std::uint8_t>(plain[i] ^ static_cast<std::uint8_t>(stream >> (8 * (i % 8)))));
    }
    const std::uint64_t mark = sipHash(k0_ ^ 0x6d61726bULL, k1_, out.data(), out.size());
    for (int i = 0; i < 8; ++i) out.push_back(static_cast<std::uint8_t>(mark >> (8 * i)));
    return out;
}

std::optional<Bytes> RoomKey::open(const Bytes& sealed) const {
    if (sealed.size() < kExtra) return std::nullopt;
    const std::size_t end = sealed.size() - 8;
    std::uint64_t mark = 0, nonce = 0;
    for (std::size_t i = 0; i < 8; ++i) {
        mark |= static_cast<std::uint64_t>(sealed[end + i]) << (8 * i);
        nonce |= static_cast<std::uint64_t>(sealed[i]) << (8 * i);
    }
    if (mark != sipHash(k0_ ^ 0x6d61726bULL, k1_, sealed.data(), end)) return std::nullopt;
    Bytes out;
    std::uint64_t stream = 0;
    for (std::size_t i = 0; i + 8 < end; ++i) {
        if (i % 8 == 0) stream = hashNumbers(k0_, k1_ ^ 0x73747265616dULL, nonce, i / 8);
        out.push_back(static_cast<std::uint8_t>(sealed[8 + i] ^ static_cast<std::uint8_t>(stream >> (8 * (i % 8)))));
    }
    return out;
}

std::string RoomKey::meetingPlace() const {
    ByteWriter w;
    w.u64(hashNumbers(k0_, k1_, 0x706c616365ULL, 0));
    w.u64(hashNumbers(k0_, k1_, 0x706c616365ULL, 1));
    return "shadowbound-" + toHex(w.bytes());
}

const std::string& RoomCode::alphabet() {
    static const std::string letters = "23456789ABCDEFGHJKMNPQRSTUVWXYZ";
    return letters;
}

std::string RoomCode::make(std::uint64_t random) {
    std::string code;
    for (int i = 0; i < kLength; ++i) {
        random = hashNumbers(random, 0x636f6465ULL, static_cast<std::uint64_t>(i), 0);
        code += alphabet()[random % alphabet().size()];
    }
    return code;
}

std::string RoomCode::tidy(const std::string& typed) {
    std::string code;
    for (const char c : typed) {
        if (c == ' ' || c == '-') continue;
        const char up = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        if (alphabet().find(up) == std::string::npos) return {};
        code += up;
    }
    return code.size() == kLength ? code : std::string();
}

bool nameTakes(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ' || c == '-' || c == '_' || c == '.';
}

std::string tidyName(const std::string& typed) {
    std::string name;
    for (const char c : typed)
        if (nameTakes(c) && name.size() < kNameLength && !(c == ' ' && (name.empty() || name.back() == ' '))) name += c;
    while (!name.empty() && name.back() == ' ') name.pop_back();
    return name;
}

std::string toHex(const Bytes& b) {
    static const char* digits = "0123456789abcdef";
    std::string s;
    for (const std::uint8_t v : b) {
        s += digits[v >> 4];
        s += digits[v & 15];
    }
    return s;
}

std::optional<Bytes> fromHex(const std::string& s) {
    if (s.size() % 2) return std::nullopt;
    const auto digit = [](char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; };
    Bytes out;
    for (std::size_t i = 0; i < s.size(); i += 2) {
        const int a = digit(s[i]), b = digit(s[i + 1]);
        if (a < 0 || b < 0) return std::nullopt;
        out.push_back(static_cast<std::uint8_t>(a * 16 + b));
    }
    return out;
}

}  // namespace sd::net
