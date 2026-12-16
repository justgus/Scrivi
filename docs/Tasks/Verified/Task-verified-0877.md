# Verified Task — T-0877

**Sprint:** [SP-289] · **Epic:** [EP-069] · **Platform:** `[Cross]`
✅ **USER-VERIFIED 2026-12-15** (live pass steps 1–10 (user, 2026-12-15: *"Live Pass Steps 1-10 pass."*; step 11 dropped), the Mac/iPad/iPhone reader text and the drop shadow (user, 2026-12-15: *"tested and passed."*); CI green: Linux App at `69428b90` (run 49672901153), Apple at `342db8cb`, ScriviCore at `7d3c00be`; closed (user, 2026-12-15: *"Close SP-289"*)).
**Archived:** 2026-12-15, with [SP-289]'s close (user, 2026-12-15: *"Close SP-289"*).

---

## ✅ T-0877 — `[Cross]` EP-069 S6a: The readable reader's text in the core — `scrivi_reader_text`, the Mac adopting it

**Epic:** [EP-069] · **Sprint:** [SP-289] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-289.md`](../../Sprints/Closed/Sprint-SP-289.md) · **Status:** ✅ Verified 2026-12-15 — was 🟠 Implemented - Not Verified 2026-12-15 (activated 2026-12-15, user: *"Activate and implement"*)

**Scope:** The Mac's drawn-text rule (`EditionReaderText`, `HallView.swift:1050`; `MarkdownEmphasis.blocks`, `ReaderLinkScan`) moved into the core as `scrivi_reader_text` → `{text, segments}`; the Mac's and iOS's Hall reader and Arcade readable reader build their text from it with no visible change; the golden reader fixtures and the equality proof first (Q2, Q9; LA10).

**Reference:** [SP-289] findings 4 and 7; [SP-288] finding 6; [SP-272] Q4 (corrected).

**Progress (🟡 still Active, 2026-12-15) — the core and the proof are done; the Mac's adoption is NOT, and waits on a ruling.**
`readerText()` (`ScriviCore/src/markdown/ReaderText.cpp:106`) and `scrivi_reader_text` (`scrivi.h:1707`, `scrivi_c_api.cpp:9540`);
core tests `[reader-text]` (`tests/integration/ReaderTextCApiTests.cpp`, 5 cases); the binding `ScriviEngine.readerText(markdown:)`
(`ScriviEngine.swift:1404`, visionOS stub `:2767`). The golden fixtures in `ScriviCore/tests/fixtures/reader/` (`golden.md`, `.epub`,
`.pdf`, `marks-golden.json`), referenced by the interop test target in `Inkwyn.xcodeproj`. Mac interop: `ReaderTextAgreementTests`
(`ScriviInteropTests.swift:12628`) — the core's text equals `EditionReaderText`'s on the golden file, the structural corpus and
4,000 generated cases; `ReaderGoldenMarksTests` (`:12696`) — the golden EPUB CFIs and PDF quads through the Mac's own Reader hosts.
⚠️ **Not done: `EditionReaderText` still builds its own string** (AC1 as written). Its scan also produces the styles, link targets
and anchors, so taking only the string from the core keeps the Swift rule rather than removing it; the agreement test holds the two
equal instead (the EP-048 L2 pattern). To rule before this Task is marked implemented.
✅ **Ruled (user, 2026-12-15: *"The Mac will use the core's rule."*):** done — `EditionReaderText.attributed` (`HallView.swift`) takes
its characters from `scrivi_reader_text` and only styles them, each by the source character it came from (`ReaderLinkScan.source`).
Proven identical, text and attributes, to the Swift rule it replaced before that was deleted; Mac 474/474, iOS builds.
