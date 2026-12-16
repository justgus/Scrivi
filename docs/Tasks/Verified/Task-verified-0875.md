# Verified Task — T-0875

**Sprint:** [SP-288] · **Epic:** [EP-069] · **Platform:** `[Linux]`
✅ **USER-VERIFIED 2026-12-15** (live pass steps 1–11 (user, 2026-12-15: *"Live Pass Steps 1-11 passed."*); Linux App CI green at `69428b90` (run 49672901153, the Reader smoke on Qt 6.4 included); closed (user, 2026-12-15: *"Verify and close SP-288 when CI passes"*)).
**Archived:** 2026-12-15, with [SP-288]'s close (user, 2026-12-15: *"Verify and close SP-288 when CI passes"*).

---

## ✅ T-0875 — `[Linux]` EP-069 S5: The EPUB Reader in Qt WebEngine

**Epic:** [EP-069] · **Sprint:** [SP-288] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-288.md`](../../Sprints/Closed/Sprint-SP-288.md) · **Status:** ✅ Verified 2026-12-15 (was 🟠 Implemented - Not Verified 2026-12-15 (activated 2026-12-15 (user, 2026-12-15: *"Installed; activate"*))) · **Date Requested:** 2026-12-15 (user, 2026-12-15: *"Plan S5"*)

**Scope:** The shared script in its own world; the book's scripts off; an interceptor refusing all but the book's folder; reflowable paged (two columns when wider than tall), fixed layout scaled, never reflowed; `{href, progression}`; Find… across the book; text size; CI's apt line (Q4; LA8).

**Reference:** The Mac's `ArcadeEpubReader.swift`; [SP-271] Q7, Q8, [I-0399], [I-0400].

**Implementation (🟠 Implemented - Not Verified, 2026-12-15):** `platforms/linux/src/ArcadeEpub.{hpp,cpp}` (new): the Mac's
controller on Qt WebEngine, the shared script in `ApplicationWorld`. Q4 (`ArcadeEpub.cpp:27`, `:60`, `:90`): an off-the-record
profile; `JavascriptEnabled` off; an interceptor refusing all but files inside the book's unpacked folder (and data: / blob:);
remote access from local content off; no plugins, no windows; a link inside the book moves within it, one out opens in the browser
only on a click. One chapter at a time (`:157`), the place `{href, progression}`, the fraction weighed by chapter size (`:238`),
turning by the keys and the wheel (`:327`), relaid out 250 ms after a resize (two columns when wider than tall), Find… across
chapters (`:269`), a fixed layout one page without text size. `Qt6::PdfWidgets` and `Qt6::WebEngineWidgets` in every Arcade
target; `Qt::AA_ShareOpenGLContexts` in `main.cpp`; CI installs `qt6-webengine-dev`. Tests: the new `arcade_reader_smoke`
(§1–§5), its CI step.
