#pragma once
// EP-061 S5a (SP-250, T-0728): a work's artwork and its History, IN THE PROJECT (R3) so it travels with it.
//
// `<project>/artwork/history.json` (schema scrivi.artwork.v1) — {schema, current, entries:[{entryID, committedAt, mode, image,
// restoredFrom?, design}]}, oldest first — and one image per entry, `artwork/<entryID>.png`, the committed appearance itself
// (Q4/Q10: a later generator never changes it). `design` is what `scrivi_artwork_generate` returned (seed, version, style, layout,
// strokes in stroke order, colour), kept so the drawn-in appearance replays the committed strokes (SP-251).
//
// Only a commit creates an entry; a restore creates a NEW entry copying an old one and destroys nothing (K24, R2-Q2).
// `project.json` carries `artwork` {entryID, image, mode, field, ink} — the current entry — so the project summary needs no
// extra read to draw a Folio.

#include "scrivi/Result.hpp"
#include "scrivi/Services.hpp"
#include "util/Json.hpp"

#include <string>

namespace scrivi::keep {

inline constexpr const char* kArtworkSchema = "scrivi.artwork.v1";

// {current, entries:[…]}; both empty when the work has no artwork yet.
Result<util::JsonDoc> artworkHistory(FileSystem& fs, const std::string& root);

// Copies `imagePath` into the package and records it as the current artwork. `mode`: glyph | design | cover.
// Returns {entry, current}.
Result<util::JsonDoc> commitArtwork(CoreServices& services, const std::string& root, const std::string& mode,
                                    const util::JsonDoc& design, const std::string& imagePath);

// A new entry that copies `entryID`'s design and image, made current. Returns {entry, current}.
Result<util::JsonDoc> restoreArtwork(CoreServices& services, const std::string& root, const std::string& entryID);

}  // namespace scrivi::keep
