# Closed Issue (Not Verified) — I-0444

## I-0444: `[Core]` `[Apple]` The readers show the backslashes that the manuscript hides

**Reason for Closure:** (user, 2026-12-30: *"I-0444 has not recurred.  Close it."*). ⚠️ Filed from reading the code, never seen in the app, and that code is unchanged: `ReaderText.cpp` keeps the backslash, and the Mac, iPad and iPhone readers draw the text as it is. So a typed `1.`, `*` or `#` may still show one there. Reopen it if one is seen.

**Found:** 2026-12-24, building [SP-308]: `trunk_spyglass_smoke` could not find *shut.* where the text holds `shut\.`.
**What:** `scrivi_reader_text` keeps an escape as written (`ScriviCore/src/markdown/ReaderText.cpp:58`, *"an escape stays"*), so its `text` holds the backslash. ✅ Shown by the
test on Linux. ⚠️ By reading, not seen in the app: the Mac, iPad and iPhone draw that text as it is (`EditionReaderText.attributed`, `Inkwyn/Views/HallView.swift`), so their
Spyglass, the Hall's reader and the Arcade's readable reader would show `\.` where the manuscript shows a full stop. Dumas has few of them; a writer who types `1.`, `*` or `#` has more.
**Linux:** its views hide the backslash. The Spyglass also drops it from what Find searches (`dropEscapes`, `Spyglass.cpp`).
**Fix direction:** ⚠️ a readable mark's place counts in this text (`golden.json`), so dropping the backslash moves the marks already made after one. Either move them, or have the
Apple readers hide the backslash as Linux does.
**Severity:** Medium.
**Sprint:** Not assigned.
**Status:** ⚪ **CLOSED — Has not recurred** (2026-12-30, user-directed)
**Was:** 🔵 Open.
