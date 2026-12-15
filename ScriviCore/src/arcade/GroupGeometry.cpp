#include "arcade/GroupGeometry.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <vector>

namespace scrivi::arcade {

namespace {

Result<util::JsonDoc> refuse(std::string message) {
    return Result<util::JsonDoc>::failure({.code = ErrorCode::invalidArgument, .message = std::move(message)});
}

bool fine(double v) { return std::isfinite(v) && v >= 0; }

}  // namespace

Result<util::JsonDoc> groupGeometry(const util::JsonDoc& input) {
    const std::vector<double> widths = input.getDoubleArray("widths");
    if (widths.size() != input.arraySize("widths")) { return refuse("widths must be numbers"); }
    if (!std::ranges::all_of(widths, fine)) { return refuse("each width must be finite and not negative"); }
    const double gap = input.getDouble("gap"), maxWidth = input.getDouble("maxWidth");
    if (!fine(gap) || !fine(maxWidth)) { return refuse("gap and maxWidth must be finite and not negative"); }

    const std::size_t n = widths.size();
    const double sum = std::accumulate(widths.begin(), widths.end(), 0.0);
    const double widest = n == 0 ? 0 : *std::ranges::max_element(widths);
    const double natural = sum + gap * static_cast<double>(n > 0 ? n - 1 : 0);   // side by side, with gaps
    const double width = std::max(std::min(natural, maxWidth), widest);          // one cover is never squeezed
    const double mean = n == 0 ? 0 : sum / static_cast<double>(n);
    const bool overlapping = n > 1 && natural > maxWidth;
    const double step = overlapping ? std::max(0.0, (width - widths.back()) / static_cast<double>(n - 1)) : 0;
    const double exposed = overlapping ? (mean > 0 ? step / mean : 1) : 1;   // the share of each cover left showing

    util::JsonDoc out;
    out.setDouble("width", width);
    if (overlapping) { out.setDouble("step", step); }
    out.setDouble("exposed", exposed);
    out.setBool("carouselFromLine", exposed < kGroupOnset);
    out.setBool("carouselFromCarousel", exposed < kGroupRelease);
    std::vector<double> xs(n);
    double x = 0;
    for (std::size_t i = 0; i < n; ++i) {   // overlapping evenly, or side by side
        xs[i] = overlapping ? static_cast<double>(i) * step : x;
        x += widths[i] + gap;
    }
    out.setDoubleArray("lineXs", xs);
    out.setDouble("radius", std::max(0.0, (width - widest * 0.75) / 2));   // the front centred, the smaller sides inside

    if (input.contains("rotation")) {
        const double rotation = input.getDouble("rotation", std::nan(""));
        if (!std::isfinite(rotation)) { return refuse("rotation must be a finite number"); }
        const auto count = static_cast<long long>(n);
        long long front = 0;
        std::vector<double> offsets(n, 0);
        if (n > 0) {
            front = std::llround(rotation) % count;   // rounded half away from zero, as the Mac's `rounded()`
            if (front < 0) { front += count; }
            const double half = static_cast<double>(n) / 2;
            for (std::size_t i = 0; i < n; ++i) {
                double k = std::fmod(static_cast<double>(i) - rotation, static_cast<double>(n));
                if (k > half) { k -= static_cast<double>(n); }
                if (k <= -half) { k += static_cast<double>(n); }
                offsets[i] = k;
            }
        }
        out.setInt("front", static_cast<int>(front));
        out.setDoubleArray("offsets", offsets);
    }
    return Result<util::JsonDoc>::success(std::move(out));
}

}  // namespace scrivi::arcade
