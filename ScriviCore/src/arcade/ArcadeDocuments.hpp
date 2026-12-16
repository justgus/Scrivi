#pragma once
// EP-064 S1 (SP-267, T-0798): what a collected document says of itself — rulings Q5–Q8.
//
// EPUB: META-INF/container.xml names the package (OPF); its Dublin Core metadata, its cover image (EPUB 3 `cover-image`, else
// EPUB 2 `<meta name="cover">`), and whether it is protected (META-INF/rights.xml, or encryption.xml encrypting anything beyond
// font obfuscation — which is not DRM). .docx: docProps/core.xml. Nothing absent is ever guessed (H05). Pure: the caller reads
// the file and caps its size.

#include "scrivi/Result.hpp"
#include "util/Json.hpp"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace scrivi::arcade {

struct Cover {
    std::string bytes;
    std::string extension;   // ".png" | ".jpg" | ".gif"
    int width = 0, height = 0;
};

struct DocumentFacts {
    // The metadata found, in the collected work's own shape: title?, subtitle?, contributors:[{name, role}], publisher?,
    // published?, identifiers:[{scheme, value}], language?, subjects:[…]. Absent = not found.
    util::JsonDoc metadata;
    std::optional<Cover> cover;
    bool isProtected = false;
};

// invalidArgument "notEpub" when it is not a readable EPUB package.
[[nodiscard]] Result<DocumentFacts> readEpub(std::string_view bytes);

// EP-064 S5 (SP-271 Q5): what the Reader needs of an EPUB — its spine in reading order (each item's path in the package and its
// uncompressed size, which weighs the whole-book fraction) and whether it is fixed layout (`rendition:layout pre-paginated`).
struct EpubSpineItem {
    std::string href;          // the path inside the package, as unpacked
    std::uint64_t bytes = 0;
};
struct EpubBook {
    std::vector<EpubSpineItem> spine;
    bool fixedLayout = false;
};

// invalidArgument "notEpub" when it is not a readable EPUB package, or has no spine.
[[nodiscard]] Result<EpubBook> readEpubSpine(std::string_view bytes);

// SP-271 Q6: every entry written below `dest` (which must not exist), with the archive's safe-entry rule: invalidArgument
// "unsafeEntry" when a name would leave it. On failure `dest` is removed. The caller renames `dest` into place.
[[nodiscard]] Result<void> unpackEpub(std::string_view bytes, const std::filesystem::path& dest);

// SP-291 (I-0423): a note's text for the Reader's popup — the element `id` names in an XHTML document, or the block (paragraph,
// aside, list item…) that holds it, as plain text with blank lines between blocks. invalidArgument "notFound" when the file is
// not well-formed XHTML or has no such element; "backLink" when text comes before the element in its block — a note begins
// at its target, a link back to the text lands mid-paragraph (the Reader then follows the link instead).
[[nodiscard]] Result<std::string> epubNoteText(std::string_view xhtml, std::string_view id);

// Its core properties; empty metadata when it has none (or is not a .docx).
[[nodiscard]] DocumentFacts readDocxProperties(std::string_view bytes);

// An image the Arcade can keep as a cover: its extension and pixel size, by its first bytes (PNG, JPEG, GIF). nullopt: not one.
[[nodiscard]] std::optional<Cover> coverImage(std::string bytes);

// MARC relator → the collected work's role: aut author, edt editor, trl translator, ill illustrator; anything else other.
[[nodiscard]] std::string contributorRole(std::string_view marc);

// An identifier as {scheme, value}: isbn (urn:isbn:, isbn:, or 10 / 13 ISBN digits), doi (doi:, 10.…), uri (a URL); else other.
[[nodiscard]] std::pair<std::string, std::string> classifyIdentifier(std::string_view text, std::string_view declaredScheme = {});

}  // namespace scrivi::arcade
