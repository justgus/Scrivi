#pragma once

#include <QString>

class KeepModel;
class QMenu;
class QWidget;

// EP-066 S4 (SP-257, T-0755 / T-0756): Folio Artwork ▸ and its two dialogs — shared by a Folio's menu and a spine's
// (the Mac's FolioArtworkMenu, ArtworkHistorySheet and CoverSheet, KeepArtwork.swift).
namespace KeepArtworkMenu {

// SP-251 D2: Another Symbol (the mode it is in) · Glyph · Generated Design · Cover Image… · History… — the mode it is in is
// not offered. Each commits at once and adds one History entry; none is on Edit ▸ Undo (SP-250 Q6).
void add(QMenu* menu, KeepModel* model, const QString& projectID, QWidget* parent);

// K24 / R2-Q2: every committed design, newest first; Use This Design commits a copy as a new entry.
void showHistory(KeepModel* model, const QString& projectID, QWidget* parent);

// SP-257 Q4 (the Mac's D3): the writer's image, in the Folio's mature 2:3 shape, dragged to place its focus; Use This Cover or
// Cancel (nothing changes).
void chooseCover(KeepModel* model, const QString& projectID, QWidget* parent);

// SP-257 Q7: what the art is, for AT-SPI — "Kanji glyph", "Generated design", "Cover image"; empty with none.
[[nodiscard]] QString describe(const KeepModel* model, const QString& projectID);

}   // namespace KeepArtworkMenu
