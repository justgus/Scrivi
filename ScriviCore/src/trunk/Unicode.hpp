#pragma once
// [SP-295] T-0902 (Epic Q6): the Unicode the Trunk's search needs — NFC, case folding, what a word is — from the generated
// tables (UnicodeTables.cpp), no library. Offsets are UTF-8 bytes in the caller's text.
#include <string>
#include <string_view>
#include <vector>

namespace scrivi::trunk {

// Invalid UTF-8 reads as U+FFFD, one byte at a time.
std::u32string decodeUtf8(std::string_view s);
std::string encodeUtf8(std::u32string_view s);

bool isWordChar(char32_t c);   // letters, marks, digits (L*, M*, N*)
bool isStarter(char32_t c);    // canonical combining class 0
bool isSpaceChar(char32_t c);  // Unicode white space
std::u32string nfc(std::u32string_view s);
std::u32string caseFold(std::u32string_view s);   // full folding (as Python's str.casefold)

// What two words are compared by: NFC, then case folded unless `matchCase`, then NFC again (folding can unnormalise).
std::string wordKey(std::string_view word, bool matchCase);

// Epic Q6: a word is a run of letters, marks and digits, keeping an inner ' ’ or - (don't, well-being).
struct WordSpan { std::size_t begin, end; };
std::vector<WordSpan> words(std::string_view text);

const char* unicodeVersion();

}  // namespace scrivi::trunk
