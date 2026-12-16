# Verified Task — T-0874

**Sprint:** [SP-288] · **Epic:** [EP-069] · **Platform:** `[Linux]`
✅ **USER-VERIFIED 2026-12-15** (live pass steps 1–11 (user, 2026-12-15: *"Live Pass Steps 1-11 passed."*); Linux App CI green at `69428b90` (run 49672901153, the Reader smoke on Qt 6.4 included); closed (user, 2026-12-15: *"Verify and close SP-288 when CI passes"*)).
**Archived:** 2026-12-15, with [SP-288]'s close (user, 2026-12-15: *"Verify and close SP-288 when CI passes"*).

---

## ✅ T-0874 — `[Linux]` EP-069 S5: The Reader window — PDF and the readable formats, Reading and Reference

**Epic:** [EP-069] · **Sprint:** [SP-288] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-288.md`](../../Sprints/Closed/Sprint-SP-288.md) · **Status:** ✅ Verified 2026-12-15 (was 🟠 Implemented - Not Verified 2026-12-15 (activated 2026-12-15 (user, 2026-12-15: *"Installed; activate"*))) · **Date Requested:** 2026-12-15 (user, 2026-12-15: *"Plan S5"*)

**Scope:** One Reading window per work and Reference windows, the toolbar, the place written as the Mac's rules; PDF in `QPdfView` with zoom and Find…; the readable formats in the Linux Hall reader's view with text size and Find… (Q5–Q7; LA8, LA9).

**Reference:** The Mac's `ArcadeReaderView.swift:15–157`, `:546–640`; [SP-271] Q8–Q11; `HallReader.{hpp,cpp}`.

**Implementation (🟠 Implemented - Not Verified, 2026-12-15):** `platforms/linux/src/ArcadeReader.{hpp,cpp}` (new). The window
(`ArcadeReader.cpp:291`): one Reading window per work, a Reference window per Open for Reference, titled *"<title> — Reading /
Reference"*, its size kept per format in `QSettings`; the toolbar's mode, *Switch to Reference* / *Continue Reading from Here*
(`:487`; an older Reading window gives way), the place, − / + and Find… (Ctrl+F, Ctrl+G, Ctrl+Shift+G, Ctrl+= / Ctrl+−). The Mac's
rules: the place written 600 ms after it settles and on close (`:459`), the end reached *read*, Reference never writing; every
reading write on one worker in order (`:58`, `:318`). **PDF** (`:72`): `QPdfView` one page at a time, the Mac's five zoom steps over
the fitted page, the keys and a page per wheel notch, Find… to the page that holds the match. **Readable** (`:184`): `text.md` in
the manuscript's presenter as the Linux Hall reader, scrolling, text size in five steps keeping the place, Find… selecting the
match, `{offset}` in Linux's own positions (Q6). Tests: `arcade_smoke` §16.
