# Verified Task — T-0869

**Sprint:** [SP-286] · **Epic:** [EP-069] · **Platform:** `[Linux]`
✅ **USER-VERIFIED 2026-12-14** (live pass steps 1–13 on the Mac, iPad, iPhone and Linux (user, 2026-12-14: *"Live Pass Steps 1-11 pass."*; *"Live Pass Steps 12-13 pass."*); Linux App CI and Apple CI green at `0a4ca2d5` (Linux run 49450567272, both jobs); closed (user, 2026-12-14: *"Close when CI is green"*)).
**Archived:** 2026-12-14, with [SP-286]'s close (user, 2026-12-14: *"Close when CI is green"*).

---

## ✅ T-0869 — `[Linux]` EP-069 S3: The Linux Group presenter, in the Arcade — overlap, carousel, turning, the front kept

**Epic:** [EP-069] · **Sprint:** [SP-286] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-286.md`](../../Sprints/Closed/Sprint-SP-286.md) · **Status:** ✅ **Verified** 2026-12-14 (user, 2026-12-14: *"Close when CI is green"*); was 🟠 Implemented - Not Verified 2026-12-14 (activated 2026-12-14, user: *"Activate and implement"*) · **Date Requested:** 2026-12-14 (user, 2026-12-14: *"Verify and plan S3"*)

**Scope:** A painter-and-events `GroupPresenter` (Q3); turning as the Mac (Q4); `featured` read and written off the Undo stack (Q5); replacing SP-284's overlap, the first cover in front; drops after the front only, a drop coming to the front in one Undo; Find… turning to the match (Q6; LA5, LA6).

**Reference:** the Mac's `GroupPresenter.swift:90–352`, `ArcadeView.swift:350–400`, `ArcadeModel.swift:210–221`; [SP-269].

**Implementation (🟠 Implemented - Not Verified, 2026-12-14):** `platforms/linux/src/GroupPresenter.hpp/.cpp` — a plain object
(Q3): the core's layout, the Mac's ring drawing (`GroupTuning`), the 0.35 s blend and 0.4 s turn (cuts under Reduce Motion), a drag,
a sideways scroll settling after 160 ms, `follow` / `turnBy` / `turnTo`, and `featured` when a turn the writer made settles. In the
Arcade (`ArcadeSurface.cpp:465` `placeCovers`): one presenter per arch, the first cover in front of an overlap, drawn back to front
with the front's shadow, hit-tested nearest first; a sideways scroll turns (`:795`); ← / → on a carousel's front turn it and go on to
the next arch past an end (`:890`) — **my choice, the Mac's keys only move between covers**; a click on a cover behind brings it
round, a drag across the ring turns it (`ArcadeArrange.cpp` mouse events); the front kept by `setFeatured` off the Undo stack;
a drop goes after the front and comes to it in the same Undo (`ArcadeArrange.cpp:230` `fronting`); Find… turns a carousel to its
match and back when it ends (`:753`), SP-285 Q5's draw-on-top removed; the plate's subtitle is the front's title; AT-SPI hears a
carousel's front alone, with "n of m" and turn actions. Tests: `arcade_smoke` §14 (keys, the front kept and read again, ← off the
first, a click behind, a sideways scroll, AT-SPI, a drop and its Undo, Find…, Reduce Motion) and §7 updated (a carousel is heard by
its front); `arcade_bridge_smoke` for the binding; all 55 Linux smokes green on `scrivi-vm`.
