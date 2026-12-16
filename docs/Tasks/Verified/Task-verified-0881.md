# Verified Task — T-0881

**Sprint:** [SP-289] · **Epic:** [EP-069] · **Platform:** `[Linux]`
✅ **USER-VERIFIED 2026-12-15** (live pass steps 1–10 (user, 2026-12-15: *"Live Pass Steps 1-10 pass."*; step 11 dropped), the Mac/iPad/iPhone reader text and the drop shadow (user, 2026-12-15: *"tested and passed."*); CI green: Linux App at `69428b90` (run 49672901153), Apple at `342db8cb`, ScriviCore at `7d3c00be`; closed (user, 2026-12-15: *"Close SP-289"*)).
**Archived:** 2026-12-15, with [SP-289]'s close (user, 2026-12-15: *"Close SP-289"*).

---

## ✅ T-0881 — `[Linux]` The Linux build compiles the app once — a shared library for the app and its smokes

**Epic:** [EP-069] · **Sprint:** [SP-289] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-289.md`](../../Sprints/Closed/Sprint-SP-289.md) · **Status:** ✅ Verified 2026-12-15 — was 🟠 Implemented - Not Verified 2026-12-15 (filed and activated 2026-12-15, user: *"File it as a task and do it now"*)

**Why:** Linux CI takes ~31 min, 27½ of it the build; the VM's full build ~13 min. Each smoke target compiles its own copy of the
app's sources: on `scrivi-vm`, 475 distinct sources are compiled 2,995 times (`ScriviBridge.cpp` 52×, `TimelinePanel.cpp` 25×,
`EditorShell.cpp` 24×, `ArcadeReader.cpp` and `ArcadeEpub.cpp` 18×). Compiling is 95 % of the build, linking under 5 %.

**Scope:** `platforms/linux/CMakeLists.txt` — the app's sources (all but `main.cpp`), its moc and resources (bundled fonts, the
Reader script) in one library compiled once; `scrivi_linux` and every smoke link it and compile only their own test files. No
source compiled differently for any target (the only per-target defines are the two tests' fixture paths). Not in scope: a
compiler cache between CI runs (a later step), CI workflow changes beyond what the restructure needs.

**Done when:** a clean build on `scrivi-vm` succeeds; ctest and all 58 smokes pass; the build's compile count and time are
measured before and after; Linux CI green and faster.

**Implementation (🟠 Implemented - Not Verified, 2026-12-15).** `platforms/linux/CMakeLists.txt` only, no source touched:
`scrivi_linux_app` (`:275`), a static library of the app target's own source list less `main.cpp`; a loop at the end of the file
(`:4385`) takes those files (headers too, so moc runs once) out of every executable that lists them and links the library instead.
The smokes' lists are unchanged and still say what each drives; fonts and the Reader script stay per target. No source registers
itself at startup, so a static library drops nothing; no test redefines an app function.
**Measured on `scrivi-vm`** (6 cores, Debug, Ninja, clean build of the same tree): **before 546 s, 1,727 files compiled, 9.7 GB;
after 73 s, 354 files, 7.5 GB** (7.5× faster). (The 2,995 in the filing came from a build log that kept entries for targets since
removed.) ctest 1,024/1,024; **58/58 smokes**; the repo's six guard scripts pass. **CI** at `69428b90` (run 49672901153): green; build **4 min 29 s** (was 27½), whole job **9 min 18 s** (was ~31).
