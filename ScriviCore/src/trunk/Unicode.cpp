// [SP-295] T-0902: see Unicode.hpp.
#include "trunk/Unicode.hpp"
#include "trunk/UnicodeTables.hpp"

#include <algorithm>

namespace scrivi::trunk {
namespace {

using namespace tables;

constexpr char32_t kSBase = 0xAC00, kLBase = 0x1100, kVBase = 0x1161, kTBase = 0x11A7;
constexpr char32_t kLCount = 19, kVCount = 21, kTCount = 28, kNCount = kVCount * kTCount, kSCount = kLCount * kNCount;

const Mapping* findMapping(const Mapping* table, std::size_t n, char32_t c) {
    const Mapping* end = table + n;
    const Mapping* it = std::lower_bound(table, end, c, [](const Mapping& m, char32_t v) { return m.from < v; });
    return it != end && it->from == c ? it : nullptr;
}

unsigned char combiningClass(char32_t c) {
    const ClassRange* end = kCombining + kCombiningCount;
    const ClassRange* it = std::upper_bound(kCombining, end, c, [](char32_t v, const ClassRange& r) { return v < r.first; });
    if (it == kCombining) return 0;
    --it;
    return c <= it->last ? it->cls : 0;
}

void decompose(char32_t c, std::u32string& out) {
    if (c >= kSBase && c < kSBase + kSCount) {
        const char32_t s = c - kSBase;
        out += kLBase + s / kNCount;
        out += kVBase + (s % kNCount) / kTCount;
        if (s % kTCount) out += kTBase + s % kTCount;
        return;
    }
    if (const Mapping* m = findMapping(kDecomposition, kDecompositionCount, c)) {
        for (int i = 0; i < m->count; ++i) decompose(m->to[i], out);
        return;
    }
    out += c;
}

char32_t compose(char32_t a, char32_t b) {
    if (a >= kLBase && a < kLBase + kLCount && b >= kVBase && b < kVBase + kVCount) {
        return kSBase + ((a - kLBase) * kVCount + (b - kVBase)) * kTCount;
    }
    if (a >= kSBase && a < kSBase + kSCount && (a - kSBase) % kTCount == 0 && b > kTBase && b < kTBase + kTCount) {
        return a + (b - kTBase);
    }
    const Composition* end = kComposition + kCompositionCount;
    const Composition* it = std::lower_bound(kComposition, end, std::pair{a, b}, [](const Composition& x, std::pair<char32_t, char32_t> v) {
        return x.first != v.first ? x.first < v.first : x.second < v.second;
    });
    return it != end && it->first == a && it->second == b ? it->composed : 0;
}

}  // namespace

std::u32string decodeUtf8(std::string_view s) {
    std::u32string out;
    out.reserve(s.size());
    for (std::size_t i = 0; i < s.size();) {
        const auto b = static_cast<unsigned char>(s[i]);
        const std::size_t len = b < 0x80 ? 1 : (b >> 5) == 6 ? 2 : (b >> 4) == 14 ? 3 : (b >> 3) == 30 ? 4 : 0;
        bool ok = len > 0 && i + len <= s.size();
        for (std::size_t k = 1; ok && k < len; ++k) ok = (static_cast<unsigned char>(s[i + k]) >> 6) == 2;
        if (!ok) { out += U'�'; ++i; continue; }
        char32_t c = len == 1 ? b : len == 2 ? b & 0x1F : len == 3 ? b & 0x0F : b & 0x07;
        for (std::size_t k = 1; k < len; ++k) c = (c << 6) | (static_cast<unsigned char>(s[i + k]) & 0x3F);
        out += c;
        i += len;
    }
    return out;
}

std::string encodeUtf8(std::u32string_view s) {
    std::string out;
    out.reserve(s.size());
    for (char32_t c : s) {
        if (c < 0x80) { out += static_cast<char>(c); }
        else if (c < 0x800) { out += static_cast<char>(0xC0 | (c >> 6)); out += static_cast<char>(0x80 | (c & 0x3F)); }
        else if (c < 0x10000) {
            out += static_cast<char>(0xE0 | (c >> 12));
            out += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (c & 0x3F));
        } else {
            out += static_cast<char>(0xF0 | (c >> 18));
            out += static_cast<char>(0x80 | ((c >> 12) & 0x3F));
            out += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (c & 0x3F));
        }
    }
    return out;
}

bool isWordChar(char32_t c) {
    if (c < 0x80) return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
    const Range* end = kWord + kWordCount;
    const Range* it = std::upper_bound(kWord, end, c, [](char32_t v, const Range& r) { return v < r.first; });
    return it != kWord && c <= (it - 1)->last;
}

std::u32string nfc(std::u32string_view s) {
    // Decompose, order each run of marks by class (stable), then compose.
    std::u32string d;
    d.reserve(s.size());
    for (char32_t c : s) decompose(c, d);
    for (std::size_t i = 0; i < d.size();) {
        if (combiningClass(d[i]) == 0) { ++i; continue; }
        std::size_t j = i;
        while (j < d.size() && combiningClass(d[j]) != 0) ++j;
        std::stable_sort(d.begin() + static_cast<std::ptrdiff_t>(i), d.begin() + static_cast<std::ptrdiff_t>(j),
                         [](char32_t a, char32_t b) { return combiningClass(a) < combiningClass(b); });
        i = j;
    }
    std::u32string out;
    out.reserve(d.size());
    std::ptrdiff_t starter = -1;
    unsigned char lastClass = 0;
    for (char32_t c : d) {
        const unsigned char cls = combiningClass(c);
        if (starter >= 0) {
            const bool blocked = out.size() - 1 != static_cast<std::size_t>(starter) && (lastClass == 0 || lastClass >= cls);
            if (!blocked) {
                if (const char32_t composed = compose(out[static_cast<std::size_t>(starter)], c)) {
                    out[static_cast<std::size_t>(starter)] = composed;
                    continue;
                }
            }
        }
        if (cls == 0) { starter = static_cast<std::ptrdiff_t>(out.size()); lastClass = 0; }
        else lastClass = cls;
        out += c;
    }
    return out;
}

std::u32string caseFold(std::u32string_view s) {
    std::u32string out;
    out.reserve(s.size());
    for (char32_t c : s) {
        if (c < 0x80) { out += (c >= 'A' && c <= 'Z') ? c + 32 : c; continue; }
        if (const Mapping* m = findMapping(kFold, kFoldCount, c)) {
            for (int i = 0; i < m->count; ++i) out += m->to[i];
        } else {
            out += c;
        }
    }
    return out;
}

std::string wordKey(std::string_view word, bool matchCase) {
    // ASCII: NFC is itself and case folding is lowercase.
    if (std::ranges::all_of(word, [](char c) { return static_cast<unsigned char>(c) < 0x80; })) {
        std::string out(word);
        if (!matchCase) for (char& c : out) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
        return out;
    }
    auto n = nfc(decodeUtf8(word));
    return encodeUtf8(matchCase ? n : nfc(caseFold(n)));
}

std::vector<WordSpan> words(std::string_view text) {
    std::vector<WordSpan> out;
    auto at = [&](std::size_t i, std::size_t& len) -> char32_t {
        const auto b = static_cast<unsigned char>(text[i]);
        if (b < 0x80) { len = 1; return b; }
        len = b < 0x80 ? 1 : (b >> 5) == 6 ? 2 : (b >> 4) == 14 ? 3 : (b >> 3) == 30 ? 4 : 1;
        if (i + len > text.size()) { len = 1; return U'�'; }
        return decodeUtf8(text.substr(i, len)).front();
    };
    std::size_t i = 0, len = 0;
    while (i < text.size()) {
        if (!isWordChar(at(i, len))) { i += len; continue; }
        const std::size_t begin = i;
        std::size_t end = i + len;
        i = end;
        while (i < text.size()) {
            const char32_t c = at(i, len);
            if (isWordChar(c)) { i += len; end = i; continue; }
            if (c == U'\'' || c == U'’' || c == U'-') {   // inner only: a word character must follow
                std::size_t next = 0;
                if (i + len < text.size() && isWordChar(at(i + len, next))) { i += len; continue; }
            }
            break;
        }
        out.push_back({begin, end});
        i = end;
    }
    return out;
}

bool isStarter(char32_t c) { return combiningClass(c) == 0; }

bool isSpaceChar(char32_t c) {
    return c == U' ' || c == U'\t' || c == U'\n' || c == U'\r' || c == U'\f' || c == U'\v' || c == 0x85 || c == 0xA0 ||
           c == 0x1680 || (c >= 0x2000 && c <= 0x200A) || c == 0x2028 || c == 0x2029 || c == 0x202F || c == 0x205F ||
           c == 0x3000;
}

const char* unicodeVersion() { return tables::kUnicodeVersion; }

}  // namespace scrivi::trunk
