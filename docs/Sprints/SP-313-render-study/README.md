# SP-313 render study — the inscriptions on Linux, beside the Mac's (Q9)

Drawn 2026-12-28, before any button is replaced, on flat grounds in each place's own colour. ⏳ **For the user to judge.**

- `1-the-five.png` — the five at full size, light and dark: the Keep, Hall, Arcade, Trunk, and the Mosaic's while it is disabled.
- `2-smallest-window.png` — the same five as fitted to a small window (0.7 of the size, short line-work).
- `3-states-scripts-and-weight.png` — at rest, under the pointer, pressed, small; Russian, Japanese, Arabic. Mac, Qt 6.10 (`scrivi-vm`), Qt 6.4 (CI's).

**What it settles (finding 5).** Qt 6.10 sets Figtree's weight to 550 and the letters are the Mac's. ⚠️ Qt 6.4 cannot: it draws the font's lightest weight, whatever
is asked. It affects Inkwyn built on Qt older than 6.7. The boxes for Japanese there are a container without a Japanese font, not a fault.
Other scripts come from each system's own fonts, so their weight differs: on `scrivi-vm` they are lighter than the Mac's.

**Drawn by** `scrivi_linux_inscription_study <out>` (`platforms/linux/tests/inscription_study.cpp`) and `study.swift` (the Mac's own drawing code from
`Inkwyn/Views/Inscription.swift`); `side.swift` lays them side by side.
