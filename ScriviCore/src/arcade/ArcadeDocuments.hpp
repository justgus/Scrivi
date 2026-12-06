#pragma once
// EP-064 S1 (SP-267, T-0798): what a collected document says of itself — rulings Q5–Q8.
//
// EPUB: META-INF/container.xml names the package (OPF); its Dublin Core metadata, its cover image (EPUB 3 `cover-image`, else
// EPUB 2 `<meta name="cover">`), and whether it is protected (META-INF/rights.xml, or encryption.xml encrypting anything beyond
// font obfuscation — which is not DRM). .docx: docProps/core.xml. Nothing absent is ever guessed (H05). Pure: the caller reads
// the file and caps its size.

#include "scrivi/Result.hpp"
#include "util/Json.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <utility>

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

// Its core properties; empty metadata when it has none (or is not a .docx).
[[nodiscard]] DocumentFacts readDocxProperties(std::string_view bytes);

// An image the Arcade can keep as a cover: its extension and pixel size, by its first bytes (PNG, JPEG, GIF). nullopt: not one.
[[nodiscard]] std::optional<Cover> coverImage(std::string bytes);

// MARC relator → the collected work's role: aut author, edt editor, trl translator, ill illustrator; anything else other.
[[nodiscard]] std::string contributorRole(std::string_view marc);

// An identifier as {scheme, value}: isbn (urn:isbn:, isbn:, or 10 / 13 ISBN digits), doi (doi:, 10.…), uri (a URL); else other.
[[nodiscard]] std::pair<std::string, std::string> classifyIdentifier(std::string_view text, std::string_view declaredScheme = {});

}  // namespace scrivi::arcade
