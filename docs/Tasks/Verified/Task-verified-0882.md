# Verified Task — T-0882

**Sprint:** [SP-290] · **Epic:** [EP-069] · **Platform:** `[Cross]`
✅ **USER-VERIFIED 2026-12-16** (live pass steps 1–10 on `791f84ad` (user, 2026-12-15: *"SP-290 Live Steps 1-10 pass"*) and 11–12 on `9d5bcb4a` (user, 2026-12-15: *"Live Pass Steps 11-12 pass"*)); CI green: Linux App at `9d5bcb4a` (run 49714516860), Apple at `9d5bcb4a` (run 49714516846), ScriviCore at `aed71e4d` (run 49708471134).
**Archived:** 2026-12-16, with [SP-290]'s close (user, 2026-12-16: *"Verify and close"*).

---

## ✅ T-0882 — `[Cross]` EP-069 S6b: The reader's link targets in the core — `scrivi_reader_text` links and targets, the Mac adopting them

**Epic:** [EP-069] · **Sprint:** [SP-290] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-290.md`](../../Sprints/Closed/Sprint-SP-290.md) · **Status:** ✅ Verified 2026-12-16 — was 🟠 Implemented - Not Verified 2026-12-15 (activated: user, 2026-12-15: *"Activate and implement"*)

**Scope:** Q3: `links: [{drawn, length, target}]` and `targets: [{drawn, names}]` (anchors; headings by their GitHub-style slug), additively; core tests. The Mac draws its links from them; old and new held to the same attributed string, then `ReaderLinkScan` deleted.

**Reference:** [SP-273] (the Mac's S6b) and its code; [SP-290] findings.

**Implementation (2026-12-15):** `ScriviCore/src/markdown/ReaderText.{hpp,cpp}` — `readerText` also collects `links` (consecutive drawn units with one target merged), `targets` (an anchor on the next drawn unit; a heading's slug, `manuscript::headingSlug`, on its first), and — beyond Q3's wording, so the Mac drops its own scan entirely — `lines` (level, first, afterBody) and `styles` (1 italic, 2 bold). `scrivi_c_api.cpp` emits them; `scrivi.h` documents them. Core tests: three new cases in `ReaderTextCApiTests.cpp` (292 assertions, 8 cases). Mac: `ScriviEngine.swift` decodes them; `HallView.swift`'s `EditionReaderText.attributed` builds the reader's attributed string from them alone, `ReaderLinkScan` deleted. Held equal first: 12,222 comparisons (golden, the S5 cases, 4,000 generated, link/anchor cases, three typographies) — text and attributes identical — then the old Swift removed. Mac interop 474/474; iOS app builds.

---
