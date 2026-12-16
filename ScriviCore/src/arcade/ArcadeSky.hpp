// EP-064 S7 (SP-274, T-0828, T-0829): the Arcade's sky — the Sun, the Moon, twilight, the key light, stars (A11, A12; AC-A12–A15).
//
// Pure, no I/O, no time zone: a UTC instant and, optionally, a reference place's coordinates (Q5). Normative for every renderer,
// as the Keep's Ground and the Hall's tree are: colours, gradients and shadows are the renderer's; positions and the light are not.
//
// sky {instant: "YYYY-MM-DDTHH:MM[:SS[.fff]](Z|±HH:MM)", utcOffsetMinutes?: int (the device's, for the simplified cycle only),
//      reference?: {latitude, longitude}, stars?: bool, constellations?: bool}
//   → {environment: "earth", simplified, twilight: "day" | "civil" | "nautical" | "astronomical" | "night",
//      bodies: [{id, kind: "sun" | "moon", altitude, azimuth, angularDiameter, illuminatedFraction, brightLimbAngle}],
//      light: {source: "sun" | "moon" | "sky", altitude, azimuth, intensity, warmth, directional},
//      stars?: [{altitude, azimuth, magnitude, colour}], constellations?: [{id, points: [alt, az, alt, az, …]}]}
//
//   Degrees throughout. `altitude` is APPARENT (standard refraction, faded out below −1°), so a body's centre rises at −0.27°
//   (the Sun's upper limb) as almanacs give it; `azimuth` from north through east. The Moon is TOPOCENTRIC (parallax, Q3).
//   `brightLimbAngle`: where the lit limb points, on a sky drawn with azimuth increasing to the right — degrees from straight up,
//   clockwise. `twilight` from the Sun's GEOMETRIC altitude: −0.833° / −6° / −12° / −18°.
//   `light` (Q8): one key light, CONTINUOUS minute to minute — a weighted blend of the Sun's direction (held at or above the
//   horizon), the Moon's (by height and phase) and the zenith (starlight / sky). `intensity` 0…1; `warmth` −1 (cool) … +1 (warm);
//   `directional` 0 (from the zenith: no shadows) … 1 (one body: full shadows); `source` names the largest share.
//   Stars to V ≈ 4.5 above the horizon only; constellation polylines whole (the renderer clips at the horizon).
//
//   Without `reference` (Q6, I-Q12): an explicitly SIMPLIFIED cycle on the device's local clock — the equinox sky at 40° N with
//   local noon at 12:00, so the Sun rises at 06:00 due east, culminates at 50° and sets at 18:00 due west — and the Moon at its
//   REAL phase, placed by that phase (a full Moon rises at 18:00). Stars turn with the same clock. `simplified: true`.
//
//   EP-069 S7 (SP-291 Q2, T-0886): with `scene: {illumination?, shadow?}` (Settings' strength factors, 1 when omitted) the
//   result also carries `scene: {view: {centre, horizon}, lighting: {colour, level, side, illumination, stoneLit, stoneShade,
//   edge, shadowOffset: {dx, dy}, shadowOpacity, cover, weave, skyDark}, description}`, and each body, star and constellation
//   point its place in the view: `x` (−0.5…0.5 of the width from the centre is in view; 240° across) and `y` (0 at the
//   horizon, 1 at the zenith; the horizon at `horizon` of the height), a line's as `xy: [x, y, x, y, …]`. The view faces the
//   equator (`centre` 180 in the north, 0 in the south; the simplified sky at 40° N). Colours are [r, g, b], 0…1. `lighting`
//   is the key light's effect on what stands before the sky — the stone, its shadow (offset in points), the covers (tinted
//   ≤ 15 %, never below 85 %), the Weave (≤ 10 %), `skyDark` for the Weave's palette — and `description` what a screen
//   reader says of the sky. Normative: the Mac's `SkyFrame`, `ArcadeLighting` and `SkyDescription` moved here.
//
// places {query} → {places: [{name, zone, countryCode, latitude, longitude}]} — the tz database's principal cities, matched on
//   the name case- and accent-insensitively; at most 50, by name.
#pragma once

#include "scrivi/Result.hpp"
#include "util/Json.hpp"

namespace scrivi::arcade {

Result<util::JsonDoc> sky(const util::JsonDoc& input);
Result<util::JsonDoc> skyPlaces(const util::JsonDoc& input);

// Exposed for the tests (Meeus example 21.b): J2000 RA/Dec → of date, degrees; `T` in Julian centuries TT from J2000.
struct RaDec { double ra, dec; };
RaDec precessJ2000(double ra, double dec, double T);

}  // namespace scrivi::arcade
