#pragma once

// FNV-1a, 64 bits, shared by the parity test and the logic test (the checksums of the frozen references). Every number is written as
// bytes in a fixed order (little endian, the double by its IEEE-754 bits), so a checksum is the same on every platform and one changed
// bit of a number changes the bytes.
#include <bit>
#include <cstdint>
#include <string>
#include <string_view>

namespace btg::test {

struct Fnv {
    std::uint64_t h = 0xcbf29ce484222325ULL;

    void byte(unsigned char b) { h ^= b; h *= 0x100000001b3ULL; }
    void u64(std::uint64_t v) { for (int i = 0; i < 8; ++i) byte(static_cast<unsigned char>(v >> (8 * i))); }
    void i64(long long v) { u64(static_cast<std::uint64_t>(v)); }
    // -0 is written as 0: the comparison with the web never told them apart, so a frozen value must not ask a platform for more
    void f64(double v) { u64(std::bit_cast<std::uint64_t>(v == 0.0 ? 0.0 : v)); }
    // the length first: "ab" + "c" and "a" + "bc" are two different sequences
    void str(std::string_view s) { u64(s.size()); for (const char c : s) byte(static_cast<unsigned char>(c)); }
    void raw(std::string_view s) { for (const char c : s) byte(static_cast<unsigned char>(c)); }

    std::string hex() const {
        static const char* const DIGITS = "0123456789abcdef";
        std::string out;
        for (int shift = 60; shift >= 0; shift -= 4) out += DIGITS[(h >> shift) & 0xF];
        return out;
    }
};

} // namespace btg::test
