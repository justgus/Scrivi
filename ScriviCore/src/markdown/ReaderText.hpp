#pragma once
// EP-069 S6a (SP-289 Q2, T-0877) — the text a READER draws from a work's Markdown, and where each drawn unit came from.
// Moved here from Apple's `EditionReaderText` (`Inkwyn/Views/HallView.swift`), `MarkdownEmphasis.blocks` and `ReaderLinkScan`
// so both platforms count a readable mark's position the same way: blocks (maximal runs of non-blank lines) joined by one
// blank line; inside a block, `[words](target)` leaves its words, `<a id="…"></a>` leaves nothing, and the emphasis markers and
// heading prefixes the analyzer reports are dropped. Offsets are UTF-16 units (NSString, QString).
#include "MarkdownText.hpp"
#include <string>
#include <vector>

namespace scrivi::markdown {

// A run of drawn units copied from consecutive source units: drawn [drawn, drawn+length) ← source [source, source+length).
// Units not in any segment (the blank line between blocks) have no source.
struct ReaderSegment {
    int drawn = 0;
    int source = 0;
    int length = 0;
    bool operator==(const ReaderSegment&) const = default;
};

// SP-290 Q3: a link's drawn words and where it goes ("https://…", "#name"), as the scan read `[words](target)`.
struct ReaderLink {
    int drawn = 0;
    int length = 0;
    std::string target;
    bool operator==(const ReaderLink&) const = default;
};

// SP-290 Q3: the names an inside link (`#name`) can go to, on the first unit drawn there: `<a id>`/`<a name>` anchors (on the next
// non-newline unit drawn at or after them, across blocks), then a heading's GitHub-style slug on its first unit.
struct ReaderTarget {
    int drawn = 0;
    std::vector<std::string> names;
    bool operator==(const ReaderTarget&) const = default;
};

// SP-290 Q3: what a reader styles a line by — its drawn units [drawn, drawn+length) (the newline after it, if any, at drawn+length),
// its heading level (0: body), whether it is its block's first line, and whether the block before was body (no heading): the
// first-line indent rule ("book" indents a body paragraph that follows body).
struct ReaderLine {
    int drawn = 0;
    int length = 0;
    int level = 0;
    bool first = false;
    bool afterBody = false;
    bool operator==(const ReaderLine&) const = default;
};

// SP-290 Q3: runs of drawn units of one emphasis style (bits as the analyzer's: 1 italic, 2 bold); style 0 is not listed.
struct ReaderStyle {
    int drawn = 0;
    int length = 0;
    int style = 0;
    bool operator==(const ReaderStyle&) const = default;
};

struct ReaderText {
    Units text;
    std::vector<ReaderSegment> segments;
    std::vector<ReaderLink> links;
    std::vector<ReaderTarget> targets;
    std::vector<ReaderLine> lines;
    std::vector<ReaderStyle> styles;
};

[[nodiscard]] ReaderText readerText(UnitsView markdown);

} // namespace scrivi::markdown
