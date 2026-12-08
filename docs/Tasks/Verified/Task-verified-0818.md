# Verified Task — T-0818

**Sprint:** [SP-271] · **Epic:** [EP-064] · **Platform:** `[Apple]`
✅ **USER-VERIFIED 2026-12-08** (ctest 990/990, Mac interop 447/447, iOS 41/41, visionOS builds, no warnings; the live pass steps 1–12 on Mac, iPad and iPhone (user, 2026-12-08: *"Live Pass steps 1-12 pass on Mac, iPad and iPhone. …"*), with I-0399 and I-0400 (user, 2026-12-08: *"Both fixes pass on Mac, iPad and iPhone"*); ⚠️ Linux not built (another Epic) and CI not checked, nothing committed at the close) (user, 2026-12-08: *"Close SP-271"*)
**Archived:** 2026-12-08.

---

## ✅ T-0818 — `[Apple]` EP-064 S5: the EPUB Reader — reflowable and fixed layout, the book's scripts off

**Epic:** [EP-064] · **Sprint:** [SP-271] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-271.md`](../../Sprints/Closed/Sprint-SP-271.md) · **Status:** ✅ **Verified** 2026-12-08 (user, 2026-12-08: *"Close SP-271"*); was 🟠 Implemented - Not Verified · **Date Requested:** 2026-12-08 (user, 2026-12-08: *"We are working EP-064 and just closed SP-0270.  Next is planning for S5.  Please begin."*)

**Scope:** The EPUB host: `WKWebView` over the unpacked book with content scripts off and a no-network content rule (Q7); CSS-column pagination with the book's CSS; the `{href, progression}` locator (Q3); search across the spine; text size; fixed layout one page at a time, never reflowed (Q8, C-03). AC3. See [`../../Sprints/Closed/Sprint-SP-271.md`](../../Sprints/Closed/Sprint-SP-271.md).

**Implemented 2026-12-08:** `Inkwyn/Views/ArcadeEpubReader.swift` (new): `ArcadeEpubController` (content scripts off, the no-network content rule, the `.defaultClient` script, CSS columns, fixed layout scaled, the locator, Find… across the spine, links), `ArcadeEpubWebView` (keys, swipe, wheel; taps on iOS). See the Sprint's Progress.
