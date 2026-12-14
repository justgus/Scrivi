# Verified Task — T-0859

**Sprint:** [SP-283] · **Epic:** [EP-068] · **Platform:** `[Linux]`
✅ **USER-VERIFIED 2026-12-13** (live pass steps 1–9 on Linux (user, 2026-12-13: *"SP-283 Live Pass passes all Steps (1-9)."*); closed (user, 2026-12-13: *"Close now"*)).
**Archived:** 2026-12-13, with [SP-283]'s close (user, 2026-12-13: *"Close now"*).

---

## ✅ T-0859 — `[Linux]` EP-068 S5: The awakening on Linux: a Tell's, and the Hall's first showing

**Epic:** [EP-068] · **Sprint:** [SP-283] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-283.md`](../../Sprints/Closed/Sprint-SP-283.md) · **Status:** ✅ **Verified** 2026-12-13 (user, 2026-12-13: *"Close now"*); was 🟠 Implemented - Not Verified 2026-12-13 (🟡 Active 2026-12-13 (user, 2026-12-13: *"Activate and implement"*)) · **Date Requested:** 2026-12-13 (user, 2026-12-13: *"Plan S5"*)

**Scope:** A Tell that makes a new edition remembers it (in memory) and awakens the tree of the tab holding it, once, when that tab is next seen, with the Weave's pulse at the new cover; the Hall's first showing in a launch awakens the tree and draws the Weave in (~2.4 s, 30 fps), ended by a key or a click, played as one with a waiting Tell's; none under Reduce Motion, Rest does not stop it (SP-283 Q5, Q6, Q8; SP-280 Q7).

**Reference:** the Mac's Hall as [SP-266] and [SP-280] left it (LH12's motion, LH13).

**Implemented:** `TellDialog::told` carries the new edition's ID; `LandingWindow` hands it to `HallGround::awaken`, which waits (in memory) until a tab holding it is seen, then sets the tree's awakening and pulses the Weave at its cover (or its closed Group's cell, `HallSurface`'s `coverAt`). The first showing in a launch: the tree's awakening and the Weave drawn in (the Keep's 0.4–1.6 s / 2.0 s timing), 2.4 s at 30 fps; a key or a click ends it (an application event filter, as the Keep's); none under Reduce Motion; a waiting Tell plays with it as one. Uncredited has no tree: its Tell gets the pulse only.
