# Verified Task — T-0883

**Sprint:** [SP-290] · **Epic:** [EP-069] · **Platform:** `[Linux]`
✅ **USER-VERIFIED 2026-12-16** (live pass steps 1–10 on `791f84ad` (user, 2026-12-15: *"SP-290 Live Steps 1-10 pass"*) and 11–12 on `9d5bcb4a` (user, 2026-12-15: *"Live Pass Steps 11-12 pass"*)); CI green: Linux App at `9d5bcb4a` (run 49714516860), Apple at `9d5bcb4a` (run 49714516846), ScriviCore at `aed71e4d` (run 49708471134).
**Archived:** 2026-12-16, with [SP-290]'s close (user, 2026-12-16: *"Verify and close"*).

---

## ✅ T-0883 — `[Linux]` EP-069 S6b: Marks linked from the Linux Reader — Link to…, the popup's links, Unlink, Copy as Quotation

**Epic:** [EP-069] · **Sprint:** [SP-290] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-290.md`](../../Sprints/Closed/Sprint-SP-290.md) · **Status:** ✅ Verified 2026-12-16 — was 🟠 Implemented - Not Verified 2026-12-15 (activated: user, 2026-12-15: *"Activate and implement"*)

**Scope:** Q2, Q7: bind `scrivi_list_scenes`; *Link to…* (every project on the Keep → scene or object → relation) in the popup and the selection menu; the popup's Links section, each followed into the project (the Landing Page hides, the Reader stays) and unlinked; *Copy as Quotation*; the Marks list's link glyph.

**Reference:** [SP-273] (the Mac's S6b) and its code; [SP-290] findings.

**Implementation (2026-12-15):** `ArcadeReader.{hpp,cpp}` — the popup's Links section (each followed into its project, Unlink beside it), *Link to…* and *Copy as Quotation* in the popup and the selection menu (from a selection: a quotation mark is made first), the Marks list's 🔗; `LinkPicker` (project → scene or object → relation; "A scene cannot cite" warned and not committed, as the Mac's `citesScene`). `ScriviBridge` binds `scrivi_list_scenes`. `LandingWindow.cpp` supplies the Keep's projects (works and Shelf, ready, by title) and follows a link: the project opens as from the Keep, then `EditorShell::showLinked` (new) shows the scene or opens the object once loaded. Tests: `arcade_smoke` §18 (link, refused twice, the picker's rule, the picker lists the project, quotation on the clipboard as text and Markdown, Unlink).

---
