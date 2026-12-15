#pragma once
// EP-069 S6a (SP-289 Q2, T-0877) — the text a READER draws from a work's Markdown, and where each drawn unit came from.
// Moved here from Apple's `EditionReaderText` (`Inkwyn/Views/HallView.swift`), `MarkdownEmphasis.blocks` and `ReaderLinkScan`
// so both platforms count a readable mark's position the same way: blocks (maximal runs of non-blank lines) joined by one
// blank line; inside a block, `[words](target)` leaves its words, `<a id="…"></a>` leaves nothing, and the emphasis markers and
// heading prefixes the analyzer reports are dropped. Offsets are UTF-16 units (NSString, QString).
#include "MarkdownText.hpp"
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

struct ReaderText {
    Units text;
    std::vector<ReaderSegment> segments;
};

[[nodiscard]] ReaderText readerText(UnitsView markdown);

} // namespace scrivi::markdown
