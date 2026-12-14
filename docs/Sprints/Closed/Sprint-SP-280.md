---
sprint: SP-280
epic: EP-068
status: Closed
platform: Apple
created: 2026-12-12
---

# SP-280 — `[Apple]` [EP-068] (appended) The Hall's and the Arcade's Awakening: the tree, the Weave, the sky rising

**Status:** ✅ **CLOSED** 2026-12-12 (user, 2026-12-12: *"Close it"*). Was 🟡 **ACTIVE** 2026-12-12 (user, 2026-12-12: *"40 frames at 2 seconds is about 20 frames per second.  To make sure the animation appears \"continuous\" you will need at least 24 frames per second, which amounts to at least 48 frames.  With that caveat Q1-Q7 as recommended.  I wanted to get this done before we started planning for S3-5"*). Planned 2026-12-12 (user, 2026-12-12: *"… on the Mac (which is finished for both the Hall and the Arcade) neither the Hall nor the Arcade have an \"Awakening\" animation. … So, perhaps the tree can \"shiver\" after it is drawn … And perhaps the Arcade \"sky\" can \"rise\" into place. Let's say it starts at mindnight, then the starry sky rotates through however many hours are between midnight and the current time.  All in 2 seconds. … This is a new Sprint, appended to the current Epic (which is now a cross)."*). ✅ **Q1–Q7 ruled 2026-12-12 as recommended, Q4 with ≥ 24 fps** (user, 2026-12-12: *"40 frames at 2 seconds is about 20 frames per second.  To make sure the animation appears \"continuous\" you will need at least 24 frames per second, which amounts to at least 48 frames.  With that caveat Q1-Q7 as recommended.  I wanted to get this done before we started planning for S3-5"*).
**Epic:** [EP-068] → [`../Epics/Epic-EP-068.md`](../../Epics/Closed/Epic-EP-068.md) — appended; the Epic is now `[Cross]` (user, 2026-12-12).
**Carries:** [T-0849] the Hall's Awakening · [T-0850] the Arcade's Awakening.
**Platforms:** Mac, iPad, iPhone (and visionOS, which shares the views). ⚠️ **Not Linux in this Sprint:** the Linux Hall has no tree or
Weave yet (EP-068 S3–S5) and the Linux Arcade is EP-069 — see Q7.
**Size:** S — every animation exists; this starts them on a destination's first showing, and adds one: the sky's sweep.

---

## What reading the code found (2026-12-12, `main` at `48df6d9`)

1. **The Keep has an Awakening; the Hall and the Arcade have none.** `KeepModel.awaken` (`Inkwyn/App/KeepModel.swift:538`, SP-252
   T-0740, R2-Q1/Q2): the Keep's FIRST showing in each launch draws itself in over ~2 s — the Ground's lines from the centre out, the
   Folios arriving, then the Weave (below). A click, a drag or a key ends it; Reduce Motion shows the finished Keep. Nothing calls
   anything like it for the Hall or the Arcade: the tree fades in and the Weave is simply there — as the user saw.
2. **The tree's awakening exists, but only after a Tell.** `TreeMotion.awakenedAt` (`HallTree.swift:731`) drives SP-266 Q6's
   awakening: a light rising from the roots' tips up the trunk into the sites (~2.4 s), the sites answering by season — **spring**
   blossoms brighten, **summer** a flutter through the canopy, **autumn** loose leaves fall, **winter a shiver of the bare twigs and
   the buds catching the light** (`sway`, `:527`). It is set only when `HallModel.awakening` names a Tell's new edition (`:246`).
   So on 12 December the shiver the user asks for is already what the winter tree's awakening does.
3. **The Weave's draw-in exists, but only in the Keep.** `WeaveRenderer.draw(…, drawn:, bloom:)` (`KeepWeave.swift:68`, SP-253 R2-Q2)
   traces every thread from its start (`trimmedPath`) and then blooms the nodes. The Keep passes them (`KeepGround.swift:197`:
   threads 0.4 → 1.6 s, nodes 1.6 → 2.0 s). The Hall's and the Arcade's shared `DestinationWeaveLayer` (`HallTree.swift:772`) never
   does — and its `WeaveSource` protocol has no awakening start to time it from.
4. **The sky is the core's answer for one instant.** `ArcadeModel.refreshSky(at:)` (`ArcadeModel.swift:894`) asks
   `engine.arcadeSky(instant:reference:stars:constellations:)` once a minute; a call "costs microseconds" (SP-274 Q10). A sweep from
   midnight to now is that call for a run of instants — ~60 in 2 s at 30 fps (the ruling's floor is 24 fps; the layers today draw at 20) — computing Sun, Moon, stars and the covers'
   light (`ArcadeLighting`) at each, then settling on now's. ⚠️ The layer crossfades on every `skyGeneration` (`ArcadeSky.swift:319`,
   `.id` + `.transition(.opacity)`): the sweep must be drawn inside one timeline, never as 40 generations.
5. **Midnight is a zone's.** With a Geographic Reference (a place), the sky is that place's; the simplified sky (no reference) is the
   equinox sky at 40°N on this device's clock. At 3 p.m. the sweep runs through the night, the dawn and into the day: the stars fade
   as the sky lightens, as they would.

## Questions — ✅ ruled 2026-12-12, as recommended (Q4 amended)

| | Question | Recommendation |
|---|---|---|
| **Q1** | **When.** | **A destination's first showing in each launch**, as the Keep's (R2-Q1) — not every return, which would make switching tiresome. |
| **Q2** | **The tree** (finding 2). | **Its existing awakening**, now also on the first showing: the rising light, and the season's answer (winter: the shiver and the buds). No second, separate shiver. If a Tell's awakening is waiting for that tree (SP-279 brings the writer straight to it), **one** awakening plays, with the Tell's pulse on the new cover. |
| **Q3** | **The Weave** (finding 3). | **The Keep's draw-in** for the Hall's and the Arcade's Weave: the threads trace from 0.4 to 1.6 s, the nodes bloom by 2.0 s — the same timing, one shared code path. |
| **Q4** | **The sky's rise** (findings 4, 5). | **From today's midnight, in the sky's zone** (the reference place's, else this device's), **to now in 2 s**, easing out so it settles gently; Sun, Moon, stars and constellations all move, and the covers' light follows the sky. Then the once-a-minute sky as today. ✅ **Amended:** at least **24 fps** (≥ 48 frames in the 2 s) so it reads as continuous — built at 30 fps (~60 sky calls). |
| **Q5** | **Ending it early.** | **A click, a drag or a key ends it there**, showing the finished destination — as the Keep's. |
| **Q6** | **Reduce Motion and Rest.** | **Reduce Motion: none** (the finished destination). **Rest does not stop it** — it is the destination arriving, not ambient motion — as the Keep's. |
| **Q7** | **Linux.** | **Carried into the Sprints that build them**, not here: the Hall's tree and Weave awakening into EP-068 S3–S5's scope, the Arcade's (sky included) into EP-069. Recorded in both Epics. |

## Acceptance criteria (as recommended)

- [ ] **AC1** — [T-0849] The Hall's first showing in a launch: the tree's awakening (by season) and the Weave drawn in, ~2 s; later
  showings, none. A Tell's waiting awakening and the first showing play once.
- [ ] **AC2** — [T-0850] The Arcade's first showing in a launch: the Weave drawn in, and the sky sweeping from midnight to now in 2 s
  (the covers' light with it); then the sky as today.
- [ ] **AC3** — A click, a drag or a key ends either; Reduce Motion shows the finished destination; Rest does not stop it.
- [ ] **AC4** — Tests: the Hall's and the Arcade's `awaken` play once per launch and not under Reduce Motion (as the Keep's
  `ScriviInteropTests` cases at `:10637`); the sweep's instants run from local midnight to now and end on now's sky. Mac, iOS,
  visionOS build and tests; guards; CI green.
- [ ] **AC5** — Live pass on Mac, iPad and iPhone.

## Tasks

| Task | Scope |
|---|---|
| [T-0849] | `[Apple]` The Hall's Awakening: `HallModel.awaken` once per launch; the tree's `awakenedAt` on it; `DestinationWeaveLayer` draws in from the source's awakening start (the Keep's timing); ends on input; tests. |
| [T-0850] | `[Apple]` The Arcade's Awakening: `ArcadeModel.awaken`; the Weave draw-in (shared with T-0849); the sky's sweep midnight → now in 2 s, inside the sky layer's timeline, the covers' light with it; tests. |

## Live pass (AC5) — Mac, iPad and iPhone (quit and relaunch Inkwyn before each first showing)

1. **The Hall's first showing.** Launch; go to the Hall. The tree's light rises from the roots through the branches (in December:
   the bare twigs shiver and the buds catch the light), and the Weave's threads trace themselves in, then its nodes bloom — ~2 s.
2. **Not again.** Go to the Keep and back to the Hall: the Hall is simply there.
3. **The Arcade's first showing — no freeze (I-0411).** Go to the Arcade (same launch) from the Keep, and on another launch from
   the Hall: no freeze; after the wipe the Weave draws in, and the sky turns from midnight to now in 2 s — smoothly, not in steps;
   the Sun (and the Moon, if it is up) move into place; by day it passes through the dawn and the stars fade. When the rise ends,
   the arches', covers' and Weave's light changes once to now's, over a second.
4. **Ended early.** Relaunch; show the Hall and at once press a key (iPad/iPhone: touch the screen): everything is there at once.
   The same in the Arcade: the sky goes to now.
5. **Rest.** Turn on Rest for the Hall and the Arcade; relaunch; show each: the arrival still plays (then all is still).
6. **Reduce Motion.** Turn it on; relaunch; show each: no arrival — the finished Hall and Arcade, the sky at now.
7. **A Tell straight into the Hall.** Relaunch; from the Keep, change a work and Tell it; Done: the Hall arrives with ONE awakening
   (and, if the new cover's tab is shown, its pulse).
8. **Just after midnight.** Between 00:00 and 01:00, relaunch and show the Arcade: the sky turns a full day, from the midnight before.
9. **A cover changed.** Change a work's cover in the Arcade: the new one shows at once.

## Progress log

- **2026-12-12** — 🔵 created in Planning (user, 2026-12-12: *"… on the Mac (which is finished for both the Hall and the Arcade) neither the Hall nor the Arcade have an \"Awakening\" animation. … So, perhaps the tree can \"shiver\" after it is drawn … And perhaps the Arcade \"sky\" can \"rise\" into place. Let's say it starts at mindnight, then the starry sky rotates through however many hours are between midnight and the current time.  All in 2 seconds. … This is a new Sprint, appended to the current Epic (which is now a cross)."*), from a read of the Mac's Keep, Hall, Arcade and sky code at `48df6d9`. Q1–Q7 to rule.
- **2026-12-12** — ✅ Q1–Q7 ruled as recommended; Q4 amended to ≥ 24 fps (built at 30) (user, 2026-12-12: *"40 frames at 2 seconds is about 20 frames per second.  To make sure the animation appears \"continuous\" you will need at least 24 frames per second, which amounts to at least 48 frames.  With that caveat Q1-Q7 as recommended.  I wanted to get this done before we started planning for S3-5"*). 🟡 activated: the user wants it done before S3–S5's planning; T-0849, T-0850 → `Task-active.md`.
- **2026-12-12** — Implemented; T-0849, T-0850 → 🟠 Implemented - Not Verified. One new type (`DestinationAwakening`, in `HallTree.swift`
  — no new file); the tree's, the Weave's and the sky's own drawing reused. Mac interop 466 tests: the 3 new pass; 2 issues are
  T-0739's Weave flake again (passes alone). iOS 41/41; visionOS builds; no warnings; guards clean. ⚠️ A stale, unsigned
  `InkwynInteropTests.xctest` in DerivedData failed code signing twice and hid the new tests once; removing that build product fixed it.
  Q4: a reference place's midnight is its LOCAL MEAN midnight (from its longitude) — the reference stores no time zone. Live pass above.
- **2026-12-12** — Tried by the user before the live pass (user, 2026-12-12: *"… if the Arcade is displayed at midnight, or in a condition where there will be no actual animation.  Another thing we need to do is \"pre-load\" the Arcade's animation when the app starts.  When I transition from the Keep to the Arcade, or from the Hall to the Arcade, the app \"freezes\" while the skies are loaded and by the time the transition is complete, the Awakening animation has also already played."*). Measured: the sky is not the cost (~1.5 ms a sky, ~90 ms the whole rise);
  the freeze is **[I-0411]** — the Arcade's covers read from disk on the main thread at every redraw, which the rise made 30× a second;
  and the arrival began behind the wipe. Fixed as proposed (user, 2026-12-12: *"As proposed"*): covers decoded once off the main thread and kept (`coverArt`), the
  Arcade and its covers pre-loaded at launch, the arrival begun after the 0.35-s wipe; and **the midnight case**: within an hour of
  midnight, the rise starts at the midnight before (a full day's turn). The other "no animation" case is Reduce Motion, as ruled (Q6).
  Mac 466/466, iOS 41/41, visionOS builds; guards clean. Live pass steps 3, 8 and 9 added/changed.
- **2026-12-12** — Live pass steps 1, 2 and 4–9 ✅ PASS (user, 2026-12-12: *"Live Pass Steps 1, 2, and 4-9 all pass.  The Arcade animation is appearing jerkily I'm seeing about 4 frames of the animation (both the sky and the weave)."*). Step 3 jerky: measured (above, [I-0411]'s second cause) — each step of the rise
  rebuilt the whole Arcade through its lighting; ~26 of 60 steps landed with 60 works, ~23 with 200. Fixed: the sky moves by its own
  light, the arches, covers and Weave's tint take theirs once at the end (1 s, animated); the loop is paced to frame times. Measured
  after: ~60 steps at 33 ms, whatever the Arcade's size. ⚠️ **Q4 changed in effect:** the covers' light no longer follows the rise
  step by step — it is the user's to accept or rule otherwise. Mac 466/466, iOS 41/41, visionOS builds; guards clean. Step 3 to repeat.
- **2026-12-12** — **Live pass: all 9 steps ✅ PASS** (user, 2026-12-12: *"All Live Pass Steps now pass."*) — step 3 as rewritten, so the
  covers' light taking now's once at the rise's end (Q4 in effect) passed with it. AC5 met; ready to close on the user's word.
- **2026-12-12** — ✅ **Closed** (user, 2026-12-12: *"Close it"*): T-0849, T-0850 and I-0411 ✅ Verified and archived.

## Retrospective (2026-12-12)

**Delivered:** T-0849 ✅ and T-0850 ✅ — on each destination's first showing in a launch the Hall's tree awakens and its Weave draws in,
and the Arcade's Weave draws in while its sky turns from midnight to now in 2 s at 30 fps; a key, click or touch ends it; Reduce Motion
skips it. I-0411 ✅ — the Arcade no longer freezes on its first showing. Live pass 9/9, step 3 at the third attempt.

**Went well:** measuring before fixing, twice. The sky — the obvious suspect — cost ~1.5 ms; the freeze was the covers' main-thread reads
(an [SP-277] fix the Arcade never had), and the jerky rise was the whole Arcade rebuilt through one shared `lighting`. A temporary test
that played a real rise in a visible window and timed each step turned "about 4 frames" into numbers that scaled with the Arcade's size
— and showed the fix held at 60 and 200 works.

**Went badly:** the first build shipped a rise that could not be seen: its clock started behind the 0.35-s wipe, and each step
re-lit every cover. Both were in the code to read before the live pass — an animation that changes a value the whole surface reads is a
rebuild per frame. The stale `InkwynInteropTests.xctest` in DerivedData cost three runs (unsigned; then 0 tests; then old tests); the
cure each time was to delete that product (and once the target's intermediates). Q4's "the covers' light follows the rise" became one
1-s change at the end — accepted with step 3.

**Carried:** nothing. Linux's Awakening waits for its tree and Weave (EP-068 S3–S5) and its Arcade (EP-069), per Q7.
