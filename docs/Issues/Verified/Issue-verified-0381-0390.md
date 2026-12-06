# Verified Issues: I-0381 – I-0390

Issues the user has VERIFIED, archived out of `Issue-active.md`.
⚠️ **A new decade.** ✅ **I-0371–I-0380 are in [`Issue-verified-0371-0380.md`](Issue-verified-0371-0380.md).**
⚠️ **I-0383 – I-0390 were skipped, never used** — the counter moved 383 → 393 at [SP-261]'s close; this batch holds I-0381 and
I-0382 only (EP-063 Audit Check F-5, 2026-12-05).

| ID | Title | Severity | Sprint | Status |
| -- | ----- | -------- | ------ | ------ |
| **I-0381** | `[Linux]` **A selected spine on the Shelf was washed out** — its border was drawn with `drawPath`, which also filled it with the Shelf's 88 % background brush | Medium | [SP-257] | ✅ **Verified** |
| **I-0382** | `[Apple]` **Dragging a spine picked up the wrong book** (Mac, iPad, iPhone) — a spine caught clicks outside its own slot | High | [SP-257] | ✅ **Verified** |

---

## I-0381: `[Linux]` A selected spine on the Shelf was washed out

**Status:** ✅ **Verified** 2026-12-02 ([SP-257] live pass; user: *"committed pulled and built. steps 10-11 pass."*)
**Found:** 2026-12-02, after [SP-257]'s live pass (user: *"When Selected, a Folio on the Shelf becomes \"unreadable\" in both light and
dark modes. The \"overlay\" that is drawn inside the selection border almost completely washes out the color, artwork, and all the
words on the Spine."*). From [SP-256]; the art ([SP-257]) made it plain.
**Cause:** `KeepShelf::drawSpine` drew the selection border with `QPainter::drawPath`, which fills as well as strokes — with the
brush `paintEvent` had left set: the Shelf's own background at 88 %.
**Fix:** `strokePath` (`platforms/linux/src/KeepShelf.cpp:435`).
**Test:** `keep_smoke` §9 compares the selected spine's centre with the border and without it; with the old code it fails
(`#e0dbd9` vs `#734e3d`).

## I-0382: `[Apple]` Dragging a spine picked up the wrong book

**Status:** ✅ **Verified** 2026-12-02 ([SP-257] live pass; user: *"committed pulled and built. steps 10-11 pass."*)
**Found:** 2026-12-02 (user: *"when I put my pointer over a spine and try and drag it around or off the Shelf, the app picks up the
wrong book. At first I though it was a pointing anomaly. But I noticed it on the iPad and iPhone as well."*).
**Cause (inferred from the code, not reproduced):** `SpineView` draws its art as a square as tall as the spine, centred on it, and the
title as a horizontal frame turned 90°. Both reach far past the spine's own width; `clipShape` hides the overflow but does not clip
hit-testing. So a spine caught presses about two spines to either side, and the later one in the row, drawn on top, won.
**Fix:** `.contentShape(Rectangle())` on each spine in `ShelfView.cell` (`Inkwyn/Views/KeepView.swift`): it is hit only in its own slot.
**Test:** none automated (a SwiftUI hit area); Mac and iOS build. The live pass checks it.
**Not changed:** the Mac shows no selection on the Shelf — by the user's account not a problem; not filed.
