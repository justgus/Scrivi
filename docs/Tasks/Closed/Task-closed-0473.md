# Task-closed-0473: Timeline endpoint parity on Apple

**Status:** ⛔️ **Closed, not built — 2026-12-30** ([SP-315] Q2, ruled as recommended (user, 2026-12-30: *"As recommended"*))
**Date Closed:** 2026-12-30 · **Sprint Assigned:** none · **Epic:** none

**Why:** nothing would use the three calls. Linux can reach them, but no Linux window or menu calls them, and neither app can put a timeline in a World. The offset a writer
does set, on an imported timeline, already works on both platforms. If timelines in Worlds are ever built, these calls come with them. The endpoints stay in the core.

---

## ⚠️ T-0473 — `[Apple]` Timeline endpoint parity

**Epic:** ⚠️ **NONE — deliberately unassigned** · **Ruled:** 2026-08-25 (user)

⚠️ **Three endpoints are unreached on Apple**: `resolve_timeline_project_times`,
`set_timeline_epoch_offset`, `set_world_epoch_offset`. ✅ **All three are bridged on Linux** (SP-121), and
⚠️ **the two epoch-offset endpoints have real core implementations AND core tests** (`WorldStore`) — so
this is a missing Apple surface, not missing capability.

⚠️ **Linux's Timeline Panel is 1,422 lines and is the mature surface; Apple's is thinner.** ⚠️ **This is
a genuine platform asymmetry**, and the endpoints exist because Linux needed them first.

✅ **User ruling: Apple parity IS owed — file it so it is tracked rather than rediscovered at each audit.**
⚠️ **NOT scheduled, and carries NO Epic** — it is a tracked debt, and ⚠️ **must not be read as a
commitment in any current Epic.**

⚠️ **`resolve_timeline_project_times` has NO core test either** — unlike the two epoch setters.
