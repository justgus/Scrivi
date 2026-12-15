# Verified Task — T-0866

**Sprint:** [SP-285] · **Epic:** [EP-069] · **Platform:** `[Linux]`
✅ **USER-VERIFIED 2026-12-14** (live pass steps 1–10 on Linux (user, 2026-12-14: *"SP-285 Live Pass passes all Steps (1-10)."*); Linux App CI green at `c4dc9a2a` (run 49371257226, both jobs); closed (user, 2026-12-14: *"Close when CI is green"*)).
**Archived:** 2026-12-14, with [SP-285]'s close (user, 2026-12-14: *"Close when CI is green"*).

---

## ✅ T-0866 — `[Linux]` EP-069 S2: Organize… and Find…

**Epic:** [EP-069] · **Sprint:** [SP-285] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-285.md`](../../Sprints/Closed/Sprint-SP-285.md) · **Status:** ✅ **Verified** 2026-12-14 (user, 2026-12-14: *"Close when CI is green"*); was 🟠 Implemented - Not Verified 2026-12-14 (activated 2026-12-14, user: *"Activate and implement"*) · **Date Requested:** 2026-12-14 (user, 2026-12-14: *"Plan S2"*)

**Scope:** Organize… by the six orders, both directions, three spacings, one Undo; Find… subtractive, stepping with Ctrl+G, a match drawn on top of its neighbours until S3's carousel (Q5, Q6, Q8; LA6).

**Implementation (2026-12-14):** `ArcadeArrange.cpp`: Organize… (`askOrganize`) — six keys with the Mac's direction names and footnote, Spacing, one Undo. Find… — a bar at the top, above the arches (`arcadeFindField`; moved from above Add a Story after the live pass, (user, 2026-12-14: *"They appear at the top on the Mac, so, if it isn't a idiomatic position for find I think I'd prefer to see them at the top."*)), `arcade_find` on each keystroke and after each change; what does not match recedes; the match chosen and scrolled to, drawn on top of its overlapping neighbours (`ArcadeSurface::paintArch`); Ctrl+F, Ctrl+G / Ctrl+Shift+G (the window's Edit ▸ Find items, routed to the shown Arcade in `ScriviWindow::buildMenuBar` — fixed after the live pass, (user, 2026-12-14: *"The Find Bar is at the top.  But it only appears when I select find from the menu.  Ctrl-F does not seem to work."*)), Return / Shift+Return, Escape. Q8: after a change of order or spacing the chosen arch is kept in view (`applyArrangement`).

**Reference:** the finished Mac Arcade as EP-064 left it (`ArcadeModel.swift`, `ArcadeView.swift`), [SP-268] / [SP-269]; the Linux Hall's [SP-281] (`HallArrange.cpp`).
