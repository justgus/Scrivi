#pragma once
// [SP-295] Q2: the generated tables (UnicodeTables.cpp, by tools/gen_unicode_tables.py). Read through trunk/Unicode.hpp.
#include <cstddef>

namespace scrivi::trunk::tables {

struct Range { char32_t first, last; };
struct ClassRange { char32_t first, last; unsigned char cls; };
struct Mapping { char32_t from; unsigned char count; char32_t to[3]; };   // sorted by `from`
struct Composition { char32_t first, second, composed; };               // sorted by (first, second)

extern const char* const kUnicodeVersion;
extern const Range kWord[];
extern const std::size_t kWordCount;
extern const ClassRange kCombining[];
extern const std::size_t kCombiningCount;
extern const Mapping kFold[];
extern const std::size_t kFoldCount;
extern const Mapping kDecomposition[];
extern const std::size_t kDecompositionCount;
extern const Composition kComposition[];
extern const std::size_t kCompositionCount;

}  // namespace scrivi::trunk::tables
