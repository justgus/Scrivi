# Verified Task — T-0754

**Sprint:** [SP-257] · **Epic:** [EP-066] · **Platform:** `[Linux]`
✅ **USER-VERIFIED 2026-12-02** (live pass, `scrivi-vm` steps 1–11, Dark Mode and light) (user, 2026-12-02: *"Live PAss Steps 1-9 all pass."*; *"committed pulled and built. steps 10-11 pass."*)
**Archived:** 2026-12-02.

---

## ✅ T-0754 — `[Linux]` EP-066 S4: the render study and the art on a Folio

**Epic:** [EP-066] · **Status:** ✅ Verified · **Sprint:** [SP-257] (✅ Closed) →
[`../../Sprints/Closed/Sprint-SP-257.md`](../../Sprints/Closed/Sprint-SP-257.md) · **Date Requested:** 2026-12-02 (user, 2026-12-02: *"Plan S4"*)

**What:** the Linux renderer and a side-by-side study with the Mac (⏸ your eye); the committed PNG drawn on the Folio's grown cells, its volumes and its spine, under a title scrim (AC1, Q1, Q8). Findings, questions and ACs: the Sprint.

**Built:** `KeepArtwork` (the Mac's `GlyphArt` in `QPainter`, non-zero fill), proved by the render study (30 designs; mean difference 0.01/255; ✅ user). `KeepModel` loads each committed PNG off the UI thread; `paintWork` fills the grown cells with the art (field, then the glyph in its square, or a cover cut at its focus), the volumes take the field ×0.72, the title sits on a scrim at the foot; `drawSpine` takes a centre slice under a scrim. **Tests:** `keep_bridge_smoke` (the renderer), `keep_smoke` §10 (the field on screen). ⏳ the live pass.

---
