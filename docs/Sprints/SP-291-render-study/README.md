# SP-291 Q3 — the Arcade's sky, Linux beside the Mac

Each platform's own shipped renderer at 2×, with the same layout, skies, arches and covers: the Mac's `SkyPainter` and the lit
`ArchShape` (`ArcadeSky.swift`, `ArcadeView.swift`) through `ImageRenderer` (`ArcadeSkyDrawnTests.linuxSkyStudy`, run with
`SCRIVI_STUDY`), and Linux's `ArcadeSky::draw` and `ArcadeSky::drawStone` (`ArcadeSky.cpp`) through `QPainter` (`arcade_smoke`
§19, run with `ARCADE_RENDER_DIR`). Both read the same sky from the core: the Sun, the Moon, the stars, the key light, and now
the view and the light's effect on the stone (`scrivi_arcade_sky` with `scene`, [T-0886]).

SP-274 Q11's ten hours in New York (polar noon at Longyearbyen), a night with constellation lines, and the hand-made sky of two
suns and three moons (D-01, unlit). Normal prominence, illumination and shadow. The covers are three flat colours tinted as a
cover is. The sheet's background is the desktop's light or dark; the sky ignores both (A03). Only the label font differs.

## Light

**Mac**

![](mac-sky-hours-light.png)

**Linux**

![](linux-sky-hours-light.png)

## Dark

**Mac**

![](mac-sky-hours-dark.png)

**Linux**

![](linux-sky-hours-dark.png)
