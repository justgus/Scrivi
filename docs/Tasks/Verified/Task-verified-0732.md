# Verified Task — T-0732

**Sprint:** [SP-251] · **Epic:** [EP-061] · **Platform:** `[Apple]`
✅ **USER-VERIFIED 2026-11-30** (live passes, Mac, iPad, iPhone) (user, 2026-11-30: *"Steps 1-8 pass on the Mac, iPad and iPhone."*)
**Archived:** 2026-11-30.

---

## ✅ T-0732 — `[Apple]` EP-061 S5b: the glyph appears as if being drawn

**Epic:** [EP-061] · **Status:** ✅ Verified · **Sprint:** [SP-251] (✅ Closed) →
[`../Sprints/Closed/Sprint-SP-251.md`](../Sprints/Closed/Sprint-SP-251.md) · **Date Requested:** 2026-11-30 (user, 2026-11-30: *"R2-Q1 through R2-Q6 as recommended.  Another consideration is the appearance animation.  It should appear as if it is being drawn.  .25s.  Add this to SP-251.  We may also need another core function to keep the stroke sequence in with the design seed."*)

**What:** the glyph appears stroke by stroke, in its stored stroke order, as if being drawn — 0.25 s in all; Reduce Motion shows it at once. Replays the committed entry's strokes (kept by [SP-250]); a core read of them if the History endpoint does not already return them.


**Built:** `KeepModel.drawingIn` / `drawIn` (0.25 s; skipped under Reduce Motion and for a cover); `WorkCard` draws through a `TimelineView` while it runs; `FolioShape`'s painter draws the first ⌈p·N⌉ strokes (`GlyphArt.drawStrokes`), then the committed image. Plays for Another Symbol, a mode change, Use This Design and the automatic glyph (D4). **Tests:** interop `drawnIn`. ✅ Live passes: Mac, iPad, iPhone (user, 2026-11-30).
