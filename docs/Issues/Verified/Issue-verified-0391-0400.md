# Verified Issues: I-0391 – I-0400

Issues the user has VERIFIED, archived out of `Issue-active.md`.
⚠️ **A new decade.** ✅ **I-0381–I-0390 are in [`Issue-verified-0381-0390.md`](Issue-verified-0381-0390.md).**

| ID | Title | Severity | Sprint | Status |
| -- | ----- | -------- | ------ | ------ |
| **I-0391** | `[Apple]` **Closing a project opened from the Keep held its write queue for good** — its access was released before its last save | High | [SP-261] | ✅ **Verified** |
| **I-0392** | `[Core]` **A co-author missing from the pen-name menu got no Hall tab** — the Tell now adds them to the menu | Medium | [SP-261] | ✅ **Verified** |

---

## I-0391: `[Apple]` Closing a project opened from the Keep holds its write queue for good

**Status:** ✅ **Verified** 2026-12-03 ([SP-261] live pass, (user, 2026-12-03: *"Yes, verify and close"*)) — found in SP-261's live pass (Sprint-SP-261.md, steps 4, 6, 9).

**Symptom:** after a project window closes, the project's Tell, Return to Production and open all fail with *"the project's
earlier writes have not landed yet"*, and the Keep dims the work. The user's console, both projects (*The River of Time*,
*The Brightness of Entropy*): `window closed …` → `stampWritingSurface QUEUED …` → `queued save FAILED … held=true`.

**Cause:** `ProjectSession.close()` released the project's security-scoped access (`deepLinkAccessURL` — set when a project is
opened through `ensureOpenAndShow`, i.e. from the Keep or the Hall) **before** `saveAllDirtyBlocking()` (added by [I-0328]).
The quit's resume-place stamp then failed with a permission error, which the write queue treats as an unreachable volume and
holds on (`WriteQueue.cpp`, [SP-195] Q1 (a)) — retrying a write that can never land, and refusing every later file call.

**Fix:** `Inkwyn/App/ProjectSession.swift` `close()` — the access is released last, after the saves, the history close and
`closeProject`. ⚠️ A queue already held in a running app stays held until the app quits; relaunch before re-testing.

**Verify:** open a project from the Keep, scroll, close its window; Tell it, and Return to Production: both work; the Keep does
not dim it; the console shows `queued save WROTE` after `window closed`, never `FAILED … held=true`.

## I-0392: `[Core]` A co-author missing from the pen-name menu gets no Hall tab

**Status:** ✅ **Verified** 2026-12-03 ([SP-261] live pass, (user, 2026-12-03: *"Yes, verify and close"*)) — found in SP-261's live pass (Sprint-SP-261.md, step 4).

**Symptom:** *The River of Time* (Mike Stoddard and Terence Strong) was told while Terence was not on the Mac's pen-name menu;
its editions show only in Mike's tab. The Hall makes a tab per pen name (Q1), and a name joins the menu only when typed as an
author on this Mac ([SP-210]) — Terence was made an author earlier, or on Linux, so he never joined it.

**Fix (user ruling 2026-12-03):** the Tell adds each named author the menu lacks to it, with a new ID (the first becomes the
default if there is none), and credits them by that ID — `scrivi_bibliography_tell`, `ScriviCore/src/public_api/scrivi_c_api.cpp`.
A failed menu save only costs the ID: the credit keeps its name, which Q2 still matches. The Tell sheet's "It will join"
names every credited author, and the app reads the menu again after a Tell (`Inkwyn/Views/HallView.swift`). Test:
`BibliographyCApiTests.cpp`, "Tell preserves …" — Ada is added, keeps the order and default, and a second Tell adds nothing.
⚠️ Editions told earlier are unchanged (they never change, AC4): they carry the co-author's name only, and join that pen name's
tab by name once it is on the menu.

**Verify:** with a co-author not on the pen-name menu, Tell the work: the sheet says it joins both; afterwards the co-author is
on the menu and has a tab holding the edition.
