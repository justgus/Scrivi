#pragma once
// EP-061 S1 (SP-245): seeds for the Keep's procedural geometry. ⚠️ Integer arithmetic only — never <random>'s
// distributions, whose output is implementation-defined — so the Mac, Linux and Windows draw the same Folio (AC4).
// Each use names its own DOMAIN, so the construction, the arrangement and (later) the artwork never share a seed (K24).

#include "util/Hash.hpp"

#include <cstdint>
#include <string>
#include <string_view>

namespace scrivi::keep {

// SHA-256 of "domain|identity", first 64 bits.
inline std::uint64_t seedFor(std::string_view domain, std::string_view identity) {
    const std::string hex = util::sha256Hex(std::string(domain) + "|" + std::string(identity));
    return std::stoull(hex.substr(0, 16), nullptr, 16);
}

// splitmix64: a small, well-mixed, fully specified generator.
struct SplitMix64 {
    std::uint64_t state;
    std::uint64_t next() {
        std::uint64_t z = (state += 0x9E3779B97F4A7C15ULL);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
        return z ^ (z >> 31);
    }
    // In [0, n) for n > 0. The modulo bias is negligible for the small n used here.
    std::uint64_t below(std::uint64_t n) { return next() % n; }
};

}  // namespace scrivi::keep
