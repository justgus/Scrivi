# SP-304 Q8 — the Trunk's Ground, the Mac beside Linux

In every row the **Mac is on the left, Linux on the right**, each drawn by its own shipped renderer from the same Ground out of the
core (`scrivi_trunk_ground`, balanced, Normal prominence): the Mac's `TrunkGroundLayer.draw` through `ImageRenderer`
(`KeepShellTests.trunkGroundParity`, run with `TEST_RUNNER_SCRIVI_STUDY=1`), Linux's `TrunkGround::draw` through `QPainter`
(`scrivi_linux_artwork_study <out> trunk`). Both are over Linux's backdrop, so only the Ground can differ.

1. The Trunk holding five things, in a 1200 × 760 window.
2. The same in an 820 × 560 window.
3. Half-way from three things to five, 100 seconds into its motion.

Measured over each pair: the mean difference in brightness is 0.32–0.36 of 255 levels (line smoothing and the backdrop's gradient).

## Light

![](trunk-ground-light.png)

## Dark

![](trunk-ground-dark.png)
