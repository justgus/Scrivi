# Verified Task — T-0885

**Sprint:** [SP-290] · **Epic:** [EP-069] · **Platform:** `[Linux]`
✅ **USER-VERIFIED 2026-12-16** (live pass steps 1–10 on `791f84ad` (user, 2026-12-15: *"SP-290 Live Steps 1-10 pass"*) and 11–12 on `9d5bcb4a` (user, 2026-12-15: *"Live Pass Steps 11-12 pass"*)); CI green: Linux App at `9d5bcb4a` (run 49714516860), Apple at `9d5bcb4a` (run 49714516846), ScriviCore at `aed71e4d` (run 49708471134).
**Archived:** 2026-12-16, with [SP-290]'s close (user, 2026-12-16: *"Verify and close"*).

---

## ✅ T-0885 — `[Linux]` EP-069 S6b: Links inside documents in the Linux readers

**Epic:** [EP-069] · **Sprint:** [SP-290] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-290.md`](../../Sprints/Closed/Sprint-SP-290.md) · **Status:** ✅ Verified 2026-12-16 — was 🟠 Implemented - Not Verified 2026-12-15 (activated: user, 2026-12-15: *"Activate and implement"*)

**Scope:** Q4–Q6: the presenter hides every source unit the core does not draw (Arcade readable host and Hall reader); links underlined, the pointing hand, followed on a click without a drag — outside to the browser (`http`, `https`, `mailto`), inside to the target; PDF links via `QPdfLinkModel` on Qt 6.6+, compiled out on 6.4; EPUB unchanged.

**Reference:** [SP-273] (the Mac's S6b) and its code; [SP-290] findings.

**Implementation (2026-12-15):** `ManuscriptPresenter::setReaderText` — in the readable readers, every source unit the core does not draw is hidden; the core's bold and italic applied; links underlined in the palette's link colour. New `ReaderLinks.{hpp,cpp}`: the pointing hand, a click without a drag follows (outside: `http`, `https`, `mailto` to the browser; inside: scroll to the target; a broken one does nothing). Used by the Arcade's readable host and the Hall's reader (`HallReader.cpp`). PDF (Qt 6.6+ only): links found from `QPdfLinkModel`'s rows and followed (outside to the browser, inside to the page). Tests: `arcade_smoke` §18 (syntax and anchors with no width, underlined, followed out and in, a drag not followed; a PDF link followed on 6.6+, skipped on 6.4 with a line).
