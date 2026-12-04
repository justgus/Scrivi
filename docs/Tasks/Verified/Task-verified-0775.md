# Verified Task — T-0775

**Sprint:** [SP-262] · **Epic:** [EP-063] · **Platform:** `[Apple]`
✅ **USER-VERIFIED 2026-12-03** (the live pass complete on Mac, iPad and iPhone (steps 1–14; step 13 removed by ruling; steps 5 and 7 repeated after the long-work fix); core 944 test cases, the Mac interop suite 415/415, iOS 41/41; ⚠️ CI not yet run (nothing committed at the close)) (user, 2026-12-03: *"Verify and close"*)
**Archived:** 2026-12-03.

---

## ✅ T-0775 — `[Apple]` The Hall's reader paginates (one page at a time), not scrolls

**Sprint:** [SP-262] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-262.md`](../../Sprints/Closed/Sprint-SP-262.md) (user, 2026-12-03: *"Plan S3.  Include the two finger swipe (T-0778) and paginated reader (T-0775)."*).

**Status:** ✅ **Verified** 2026-12-03 (user, 2026-12-03: *"Verify and close"*); implemented 2026-12-03 (user, 2026-12-03: *"Implement SP-262"*). Ruled by SP-262 Q2–Q4.

**Implementation:** `ReaderPages` (`Inkwyn/Views/HallView.swift:529`) lays the text out in one TextKit container per page (no line
across two) and draws the page; `ReaderPager` (`:585`) keeps the page shown and the place — the first character of the page turned
to, `HallModel.readerPlace` (key `scrivi.hall.readerPlace.v2.<id>`; the v1 scroll fraction is not read) — so a resize or rotation
re-lays out on the same text, without drift. Hosts: the Mac `PagedReaderHost` (`:697`) — arrows, Page Up / Down, Space / ⇧Space, a
trackpad swipe or a mouse wheel; iOS (`:821`) — one-finger swipes, taps in the side thirds, a keyboard's keys, VoiceOver's
three-finger swipe. A 0.2 s push, none under Reduce Motion; "Page n of m" beneath; VoiceOver reads the page and has Next / Previous
Page actions. The iPad sheet no longer swipes down to dismiss (Done closes it). **Live pass fix (steps 5, 7):** a long work took ~45 s to open and ~5 min to
resize — paginated on the main thread, one container per page, at every live-resize size. Now laid out once in one page-wide
container and cut at line boundaries, on a background thread with a progress bar; the Mac waits for a live resize to end, iOS
for the size to settle (user, 2026-12-03). Test: `readerPagesLong`. ✅ Steps 5 and 7 repeated and pass for *The France of Alexandre Dumas* (user, 2026-12-03:
*"These issues can be closed."*). ⚠️ The page cannot be selected or copied (the text
view was selectable). Tests: `readerPlace`, `readerPages`.

**From:** SP-261 live pass, step 7 (user, 2026-12-03): *"The reader should 'paginate' instead of scrolling… A 'paginated'
Reader shows one page of the manuscript and allows the person reading to move quickly to the next page by swiping left or up
and to the previous page by swiping right or down."* ✅ Ruled for a later Sprint, not SP-261 (user, 2026-12-03).

**Why:** a fast reader should not move their eye to find the next section, and should not scroll continually.

**What changes:** `EditionReaderView` / `ReaderTextView` (`Inkwyn/Views/HallView.swift`) — one page fills the reader; next page
on swipe left or up, previous on swipe right or down (and the arrow / Page keys on the Mac). The saved place (Q5, per device)
becomes a **text position** (the page's first character), not a scroll fraction, so a resized window still opens on that text.
