# Verified Task — T-0860

**Sprint:** [SP-284] · **Epic:** [EP-069] · **Platform:** `[Linux]`
✅ **USER-VERIFIED 2026-12-14** (live pass steps 1–10 on Linux (user, 2026-12-14: *"SP-284 Live Pass passes all Steps (1-10)."*); closed (user, 2026-12-14: *"Close now"*)).
**Archived:** 2026-12-14, with [SP-284]'s close (user, 2026-12-14: *"Close now"*).

---

## ✅ T-0860 — `[Linux]` EP-069 S1: The Arcade binding — all 26 endpoints through `ScriviBridge`

**Epic:** [EP-069] · **Sprint:** [SP-284] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-284.md`](../../Sprints/Closed/Sprint-SP-284.md) · **Status:** ✅ **Verified** 2026-12-14 (user, 2026-12-14: *"Close now"*); was 🟠 Implemented - Not Verified 2026-12-13 (activated 2026-12-13, user: *"Activate and implement"*) · **Date Requested:** 2026-12-13 (user, 2026-12-13: *"Activate EP-069 and plan S1"*)

**Scope:** Every `scrivi_arcade_*` endpoint (26) a `ScriviBridge` method, a refusal carrying `errorMessage` / `errorDetail`; `arcade_bridge_smoke` drives each through the bridge, refusals included; the Arcade World made on first use (SP-284 Q1; LA1).

**Implementation (2026-12-13):** `ScriviBridge.hpp/.cpp` (26 methods, after the Hall's); `tests/arcade_bridge_smoke.cpp`/`.sh`; CMake target `scrivi_linux_arcade_bridge_smoke`; CI step "Arcade binding smoke test". Passes on `scrivi-vm`.

**Reference:** the finished Mac Arcade as EP-064 left it, and the rulings of [SP-267]–[SP-269] (LA1).
