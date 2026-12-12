# Verified Issues — I-0411 – I-0420

*Last Updated: 2026-12-12 — batch opened: I-0411 archived with [SP-280]'s close (user, 2026-12-12: *"Close it"*).*

---

## I-0411: `[Apple]` The Arcade freezes on its first showing — every cover reads its image file on the main thread, each redraw

**Status:** ✅ **Verified** 2026-12-12 — [SP-280] live pass step 3 (user, 2026-12-12: *"All Live Pass Steps now pass."*); archived with [SP-280]'s close (user, 2026-12-12: *"Close it"*). Was 🟠 Resolved - Not Verified 2026-12-12, in [SP-280] (user, 2026-12-12: *"As proposed"*)
**Found:** 2026-12-12, trying [SP-280]'s Arcade Awakening (user, 2026-12-12: *"… if the Arcade is displayed at midnight, or in a condition where there will be no actual animation.  Another thing we need to do is \"pre-load\" the Arcade's animation when the app starts.  When I transition from the Keep to the Arcade, or from the Hall to the Arcade, the app \"freezes\" while the skies are loaded and by the time the transition is complete, the Awakening animation has also already played."*)
**Cause (measured, then read):** not the sky — one `arcadeSky` costs ~1.5 ms in the core (406 stars, 150 constellation lines), the
2-s rise ~90 ms in all. `ArcadeCoverArt` (`Inkwyn/Views/ArcadeView.swift`) read each cover with `EditionCover.image(path)` —
`NSImage(contentsOfFile:)` — **in its body**, on the main thread, at every redraw: the first showing read every cover during the
transition, and SP-280's rise, re-lighting the covers 30× a second, read them all 30× a second. [SP-277] moved the Hall's covers off
the main thread and left the Arcade's. And the arrival's clock started when the Arcade was asked to show, so it played behind the wipe.
**Fix:** `ArcadeModel.coverArt` / `loadCovers` — each cover decoded once, off the main thread (ImageIO, a ≤ 720-px thumbnail decoded
before it is kept), for the launch; `setCover` reads a changed cover again (it rewrites the same `cover.<ext>`). `preload()` reads the
Arcade and its covers at launch (`DestinationShell`, `KeepView.swift`). `DestinationAwakening.play(after:)` begins 0.35 s on, once
the wipe is over (`HallTree.swift`; the tree's `busyUntil` counts an awakening still to begin).
**Second cause — the rise jerky** {F}: measured (a temporary test playing a real rise in a visible window, removed after): of the 60
steps, 26 landed with 60 works (median gap 42 ms), 23 with 200 (91 ms) — the cost grew with the Arcade. Each step changed
`ArcadeModel.lighting`, which `ArcadeSurface` itself reads (the Weave's tint), so every step rebuilt the whole Arcade. **Fix:** the sky
draws by `skyLighting`, moving with each step; `lighting` — the arches, the covers, the Weave's tint — is held through the rise and taken
once at its end, a 1-s animated change (none under Reduce Motion). And the loop is paced to each frame's time, not 1/30 s after the work.
Measured after: ~60 steps, median gap 33 ms (30 fps) with 60 and with 200 works. ⚠️ So the covers' light no longer follows the
rise step by step (Q4): it moves from midnight's to now's in one change at the end — the user's to rule in the live pass.
**Test:** the Mac interop suite (466); the arrival test checks it begins after the wipe. ⚠️ The frame measure was a temporary test — the live pass judges.
**Verify:** relaunch; go from the Keep or the Hall to the Arcade: no freeze, and the whole rise is seen after the wipe.
