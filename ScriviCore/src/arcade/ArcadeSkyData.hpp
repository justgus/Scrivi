// EP-064 S7 (SP-274): the sky's data tables, generated into ArcadeSkyData.cpp by scripts/gen-arcade-sky-data.py.
#pragma once

#include <span>

namespace scrivi::arcade::skydata {

struct SkyPlace { const char* name; const char* zone; const char* countries; double latitude, longitude; };
struct SkyStar  { double ra, dec, vmag, bv; };   // J2000, degrees; V magnitude; B−V colour
struct SkyPoint { double ra, dec; };             // J2000, degrees
struct SkyLine  { const char* constellation; int start, count; };   // a polyline of linePoints()

std::span<const SkyPlace> places();   // sorted by name
std::span<const SkyStar>  stars();    // brightest first
std::span<const SkyPoint> linePoints();
std::span<const SkyLine>  lines();

}  // namespace scrivi::arcade::skydata
