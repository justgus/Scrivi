# Verified Task — T-0757

**Sprint:** [SP-257] · **Epic:** [EP-066] · **Platform:** `[Linux]`
✅ **USER-VERIFIED 2026-12-02** (live pass, `scrivi-vm` steps 1–11, Dark Mode and light) (user, 2026-12-02: *"Live PAss Steps 1-9 all pass."*; *"committed pulled and built. steps 10-11 pass."*)
**Archived:** 2026-12-02.

---

## ✅ T-0757 — `[Linux]` EP-066 S4: the glyph drawn in

**Epic:** [EP-066] · **Status:** ✅ Verified · **Sprint:** [SP-257] (✅ Closed) →
[`../../Sprints/Closed/Sprint-SP-257.md`](../../Sprints/Closed/Sprint-SP-257.md) · **Date Requested:** 2026-12-02 (user, 2026-12-02: *"Plan S4"*)

**What:** a new glyph or design draws its strokes in 0.25 s, then its image; a cover appears (AC4, Q5). Findings, questions and ACs: the Sprint.

**Built:** `KeepModel::startDrawIn`: the new design's strokes one by one over 0.25 s (`artPainter`), then its image, which a commit hands straight over (no flicker); a cover simply appears. ⚠️ Reduce Motion is S5 (a `shortcut:` comment). **Tests:** `keep_smoke` §10 (mutation: drawn-in disabled → §10 fails). ⏳ the live pass.

---
