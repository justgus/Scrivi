# Verified Task — T-0863

**Sprint:** [SP-284] · **Epic:** [EP-069] · **Platform:** `[Linux]`
✅ **USER-VERIFIED 2026-12-14** (live pass steps 1–10 on Linux (user, 2026-12-14: *"SP-284 Live Pass passes all Steps (1-10)."*); closed (user, 2026-12-14: *"Close now"*)).
**Archived:** 2026-12-14, with [SP-284]'s close (user, 2026-12-14: *"Close now"*).

---

## ✅ T-0863 — `[Linux]` EP-069 S1: Get Info… — metadata with History, and the cover

**Epic:** [EP-069] · **Sprint:** [SP-284] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-284.md`](../../Sprints/Closed/Sprint-SP-284.md) · **Status:** ✅ **Verified** 2026-12-14 (user, 2026-12-14: *"Close now"*); was 🟠 Implemented - Not Verified 2026-12-13 (activated 2026-12-13, user: *"Activate and implement"*) · **Date Requested:** 2026-12-13 (user, 2026-12-13: *"Activate EP-069 and plan S1"*)

**Scope:** In the cover's menu and Ctrl+I: every field (contributors with roles, identifiers with schemes), the cover (Choose an Image…, Generate Another, Use the Book's Own Cover), the file's facts, the History in words; Save writes one `update`, a refusal said and the dialog kept (SP-284 Q7; LA2).

**Implementation (2026-12-13):** `platforms/linux/src/ArcadeInfo.hpp/.cpp` (new): every field in the Mac's sections, contributors with roles and identifiers with schemes (add/remove), Choose an Image… / Generate Another / Use the Book's Own Cover, the file's facts, the History in words newest first; Save writes one `arcade_update` of what changed, a refusal shown with the dialog kept open; the Arcade reloads on any change. In the cover's menu and on Ctrl+I.

**Reference:** the finished Mac Arcade as EP-064 left it, and the rulings of [SP-267]–[SP-269] (LA2).
