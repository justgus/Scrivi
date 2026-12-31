#pragma once
// T-0784 (SP-315) — an ePub as a manuscript. Rulings (user, 2026-12-30): Q5 a chapter is an entry of the book's own table of
// contents (EPUB 3 nav, else NCX), else one spine file; Q6 the cover, title, contents and copyright pages the book marks as such
// are left out and named in the notes, and the cover image is kept for the project's artwork; Q7 a copy-protected book is
// refused, pictures are left out and counted. The text is read as a .docx's is: italic and bold kept, the rest literal.
// Pure: the caller reads the file.

#include "manuscript/ManuscriptImport.hpp"

#include <string_view>

namespace scrivi::manuscript {

// A zip that is an ePub (it holds META-INF/container.xml), whatever its name.
[[nodiscard]] bool looksLikeEpub(std::string_view bytes);

// invalidArgument "notEpub" (not a readable package), "protected" (copy protection), "notText" (nothing to read in it).
// The report adds bookPages (pages left out, `example` naming them) and unreadablePart.
[[nodiscard]] Result<ImportedManuscript> importEpub(std::string_view bytes);

}  // namespace scrivi::manuscript
