#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace sd::net {

using Bytes = std::vector<std::uint8_t>;

// Writes numbers into a packet, lowest byte first (the same on every computer)
class ByteWriter {
public:
    void u8(std::uint8_t v) { out_.push_back(v); }
    void u16(std::uint16_t v) { put(v, 2); }
    void u32(std::uint32_t v) { put(v, 4); }
    void u64(std::uint64_t v) { put(v, 8); }
    void text(const std::string& s);   // at most 255 characters
    const Bytes& bytes() const { return out_; }

private:
    void put(std::uint64_t v, int n) { for (int i = 0; i < n; ++i) out_.push_back(static_cast<std::uint8_t>(v >> (8 * i))); }
    Bytes out_;
};

// Reads them back. A packet that is too short gives zeros and is not ok()
class ByteReader {
public:
    explicit ByteReader(const Bytes& in) : in_(in) {}
    std::uint8_t u8() { return static_cast<std::uint8_t>(get(1)); }
    std::uint16_t u16() { return static_cast<std::uint16_t>(get(2)); }
    std::uint32_t u32() { return static_cast<std::uint32_t>(get(4)); }
    std::uint64_t u64() { return get(8); }
    std::string text();
    bool ok() const { return ok_; }

private:
    std::uint64_t get(int n);
    const Bytes& in_;
    std::size_t at_ = 0;
    bool ok_ = true;
};

// What only the two in a room know: made from the room's code. Every packet is sealed with it, so nobody else can read
// one, and a packet from anywhere else (or a damaged one) is thrown away.
class RoomKey {
public:
    explicit RoomKey(const std::string& code);
    Bytes seal(const Bytes& plain, std::uint64_t nonce) const;
    std::optional<Bytes> open(const Bytes& sealed) const;
    // the name of the meeting place on the internet: does not give the code away
    std::string meetingPlace() const;

    static constexpr std::size_t kExtra = 16;   // a sealed packet is this much longer

private:
    std::uint64_t k0_ = 0, k1_ = 0;
};

// a keyed hash (SipHash-2-4)
std::uint64_t sipHash(std::uint64_t k0, std::uint64_t k1, const std::uint8_t* data, std::size_t size);

// A room's code: six letters and digits, without the ones that look alike (0 O, 1 I L)
struct RoomCode {
    static constexpr int kLength = 6;
    static const std::string& alphabet();
    static std::string make(std::uint64_t random);
    // as a player types it: small letters, spaces and dashes are fine. Empty: not a code
    static std::string tidy(const std::string& typed);
};

// A player's name as the game can show it: letters, digits, spaces and - _ . in one line, no longer than kNameLength
constexpr std::size_t kNameLength = 12;
bool nameTakes(char c);
std::string tidyName(const std::string& typed);

// To and from text, for places that only carry text
std::string toHex(const Bytes& b);
std::optional<Bytes> fromHex(const std::string& s);

}  // namespace sd::net
