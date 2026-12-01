#include "keep/KeepOrganize.hpp"

#include "keep/KeepTunables.hpp"
#include "keep/Seed.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <functional>
#include <limits>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace scrivi::keep {

namespace {

struct Work {
    std::string projectID, title, lastModified, created, form, penName;
    double width = 0, height = 0, extent = 0;
    std::size_t given = 0;   // input position: the "none" order and every tie-break
};

Result<util::JsonDoc> refuse(std::string message) {
    return Result<util::JsonDoc>::failure({.code = ErrorCode::invalidArgument, .message = std::move(message)});
}

std::string folded(const std::string& s) {
    std::string out = s;
    std::ranges::transform(out, out.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return out;
}

int formRank(const std::string& form) {
    if (form == kShortStory) { return 0; }
    if (form == kNovella) { return 1; }
    if (form == kNovel || form.empty()) { return 2; }   // a work with no form reads as a novel (SP-245 Q5)
    return 3;
}

// In [-1, 1], from the work's identity alone.
double jitter(SplitMix64& rng) { return (static_cast<double>(rng.below(2001)) - 1000.0) / 1000.0; }

// In [0, 1].
double unit(SplitMix64& rng) { return static_cast<double>(rng.below(1'000'001)) / 1'000'000.0; }

struct Rect { double x = 0, y = 0, w = 0, h = 0; };
struct Placement { std::vector<Rect> rects; bool overlapped = false; };

double overlapArea(const Rect& a, const Rect& b, double inflate = 0) {
    const double ox = std::min(a.x + a.w + inflate, b.x + b.w) - std::max(a.x - inflate, b.x);
    const double oy = std::min(a.y + a.h + inflate, b.y + b.h) - std::max(a.y - inflate, b.y);
    return ox > 0 && oy > 0 ? ox * oy : 0;
}

// The empty space between two rectangles (0 when they touch or overlap).
double clearance(const Rect& a, const Rect& b) {
    const double dx = std::max({0.0, b.x - (a.x + a.w), a.x - (b.x + b.w)});
    const double dy = std::max({0.0, b.y - (a.y + a.h), a.y - (b.y + b.h)});
    return std::hypot(dx, dy);
}

using GroupKey = std::function<std::string(const Work&)>;

// Each group gets a vertical band of the surface in proportion to its size (one band when ungrouped); within its band each
// work, in order, takes the best of its candidate places: seeded random places (the strew) and places against the edges
// of the works already down (so a crowded surface still finds the gaps). Best = (1) least overlap, (2) least intrusion
// into the spacing, (3) the most room around it — which spreads the works out across the whole band.
Placement strew(const std::vector<Work>& works, const GroupKey& groupKey, double gap, double surfaceW, double surfaceH) {
    constexpr int kRandomCandidates = 48;
    std::vector<std::pair<std::size_t, std::size_t>> bands;   // [first, last) runs of one group
    for (std::size_t i = 0; i < works.size(); ++i) {
        if (bands.empty() || groupKey(works[i]) != groupKey(works[bands.back().first])) { bands.emplace_back(i, i); }
        bands.back().second = i + 1;
    }
    Placement out;
    double bandX = 0;
    for (const auto& [first, last] : bands) {
        const double bandW = surfaceW * static_cast<double>(last - first) / static_cast<double>(works.size());
        for (std::size_t i = first; i < last; ++i) {
            const Work& w = works[i];
            const auto inside = [&](double x, double y) {
                const double maxX = std::max(bandX, bandX + bandW - w.width), maxY = std::max(0.0, surfaceH - w.height);
                return Rect{std::clamp(x, bandX, maxX), std::clamp(y, 0.0, maxY), w.width, w.height};
            };
            std::vector<Rect> candidates;
            SplitMix64 rng{seedFor("keep-strew-v1", w.projectID)};
            for (int c = 0; c < kRandomCandidates; ++c) {
                const double x = bandX + unit(rng) * std::max(0.0, bandW - w.width);
                const double y = unit(rng) * std::max(0.0, surfaceH - w.height);
                candidates.push_back(inside(x, y));
            }
            for (const Rect& r : out.rects) {   // slid a little along the neighbour's edge, so they never line up
                const double sy = jitter(rng) * w.height / 3, sx = jitter(rng) * w.width / 3;
                candidates.push_back(inside(r.x + r.w + gap, r.y + sy));
                candidates.push_back(inside(r.x - w.width - gap, r.y + sy));
                candidates.push_back(inside(r.x + sx, r.y + r.h + gap));
                candidates.push_back(inside(r.x + sx, r.y - w.height - gap));
            }
            Rect best;
            double bestOverlap = std::numeric_limits<double>::infinity(), bestIntrusion = 0, bestRoom = 0;
            for (const Rect& c : candidates) {
                double overlap = 0, intrusion = 0;
                // The surface's edges count as neighbours, so the works keep off the very edge when there is room.
                double room = std::min({c.x - 0, surfaceW - (c.x + c.w), c.y - 0, surfaceH - (c.y + c.h)}) + gap;
                for (const Rect& r : out.rects) {
                    overlap += overlapArea(c, r);
                    intrusion += overlapArea(c, r, gap);
                    room = std::min(room, clearance(c, r));
                }
                const bool better = overlap < bestOverlap - 1e-9 ||
                                    (overlap <= bestOverlap + 1e-9 && (intrusion < bestIntrusion - 1e-9 ||
                                                                       (intrusion <= bestIntrusion + 1e-9 && room > bestRoom)));
                if (better) { best = c; bestOverlap = overlap; bestIntrusion = intrusion; bestRoom = room; }
            }
            out.overlapped = out.overlapped || bestOverlap > 0;
            out.rects.push_back(best);
        }
        bandX += bandW;
    }
    return out;
}

// SP-245's packing — left to right until the next Folio does not fit, a new row for each group — with seeded nudges. Only
// used when the strew could not lay every work apart and this can.
Placement rows(const std::vector<Work>& works, const GroupKey& groupKey, double gap, double surfaceW, double surfaceH) {
    struct Row { std::vector<std::size_t> members; double width = 0, height = 0, y = 0; };
    std::vector<Row> rows;
    std::string currentGroup;
    for (std::size_t i = 0; i < works.size(); ++i) {
        const auto& w = works[i];
        const bool newGroup = i > 0 && groupKey(w) != currentGroup;
        const bool full = !rows.empty() && rows.back().width + gap + w.width > surfaceW - 2 * gap;
        if (rows.empty() || newGroup || full) { rows.emplace_back(); }
        auto& row = rows.back();
        row.width += (row.members.empty() ? 0 : gap) + w.width;
        row.height = std::max(row.height, w.height);
        row.members.push_back(i);
        currentGroup = groupKey(w);
    }
    double y = gap;
    for (std::size_t r = 0; r < rows.size(); ++r) {
        rows[r].y = y;
        y += rows[r].height + gap;
    }
    Placement out;
    out.rects.resize(works.size());
    // Too tall, or a row too wide: it does not fit.
    out.overlapped = (!rows.empty() && y > surfaceH) ||
                     std::ranges::any_of(rows, [&](const Row& r) { return r.width > surfaceW; });
    for (const auto& row : rows) {
        double x = (surfaceW - row.width) / 2;
        for (const std::size_t i : row.members) {
            const auto& w = works[i];
            SplitMix64 rng{seedFor("keep-organize-v1", w.projectID)};
            const double dx = jitter(rng) * gap / 3;
            const double dy = jitter(rng) * gap / 3;
            out.rects[i] = Rect{x + dx, row.y + (row.height - w.height) / 2 + dy, w.width, w.height};
            x += w.width + gap;
        }
    }
    return out;
}

}  // namespace

Result<util::JsonDoc> organize(const util::JsonDoc& input) {
    const std::string order   = input.getString("order", "none");
    const std::string group   = input.getString("group", "none");
    const std::string spacing = input.getString("spacing", "balanced");
    const bool descending     = input.getBool("descending", false);
    static const std::set<std::string> orders{"none", "title", "lastModified", "created", "extent"};
    static const std::set<std::string> groups{"none", "form", "penName"};
    static const std::map<std::string, double> gaps{
        {"compact", kCompactGap}, {"balanced", kBalancedGap}, {"spacious", kSpaciousGap}};
    if (!orders.contains(order)) { return refuse("unknown order: " + order); }
    if (!groups.contains(group)) { return refuse("unknown group: " + group); }
    if (!gaps.contains(spacing)) { return refuse("unknown spacing: " + spacing); }

    const auto surface = input.getSubDoc("surface");
    const double surfaceW = surface.getDouble("width", kSurfaceWidth);
    const double surfaceH = surface.getDouble("height", kSurfaceHeight);
    if (!(surfaceW > 0) || !(surfaceH > 0) || !std::isfinite(surfaceW) || !std::isfinite(surfaceH)) {
        return refuse("the surface must have a positive width and height");
    }

    std::vector<Work> works;
    std::set<std::string> seen;
    for (std::size_t i = 0; i < input.arraySize("works"); ++i) {
        const auto w = input.arrayItem("works", i);
        Work work;
        work.projectID    = w.getString("projectID");
        work.width        = w.getDouble("width");
        work.height       = w.getDouble("height");
        work.title        = w.getString("title");
        work.lastModified = w.getString("lastModified");
        work.created      = w.getString("created");
        work.extent       = w.getDouble("extent");
        work.form         = w.getString("form");
        work.penName      = w.getString("penName");
        work.given        = i;
        if (work.projectID.empty()) { return refuse("a work has no projectID"); }
        if (!seen.insert(work.projectID).second) { return refuse("a work is listed twice: " + work.projectID); }
        if (!(work.width > 0) || !(work.height > 0) || !std::isfinite(work.width) || !std::isfinite(work.height)) {
            return refuse("a work's size must be positive: " + work.projectID);
        }
        works.push_back(std::move(work));
    }

    // Order within a group, then groups in their own order. Every comparison ends on the input position, so equal keys
    // keep the order the writer had (stable and deterministic).
    const auto before = [&](const Work& a, const Work& b) {
        int cmp = 0;
        if (order == "title") { cmp = folded(a.title).compare(folded(b.title)); }
        else if (order == "lastModified") { cmp = a.lastModified.compare(b.lastModified); }
        else if (order == "created") { cmp = a.created.compare(b.created); }
        else if (order == "extent") { cmp = a.extent < b.extent ? -1 : a.extent > b.extent ? 1 : 0; }
        if (descending) { cmp = -cmp; }
        return cmp != 0 ? cmp < 0 : a.given < b.given;
    };
    const GroupKey groupKey = [&](const Work& w) -> std::string {
        if (group == "form") { return std::to_string(formRank(w.form)); }
        if (group == "penName") { return w.penName.empty() ? std::string("\x7f") : folded(w.penName); }   // unnamed last
        return {};
    };
    std::ranges::sort(works, [&](const Work& a, const Work& b) {
        const auto ga = groupKey(a), gb = groupKey(b);
        return ga != gb ? ga < gb : before(a, b);
    });

    std::vector<double> heights;
    for (const auto& w : works) { heights.push_back(w.height); }
    std::ranges::sort(heights);
    const double median = heights.empty() ? 0 : heights[heights.size() / 2];
    const double gap = gaps.at(spacing) * median;

    // SP-246 T-0716: STREW the works across the surface, as a writer leaves them on a desk (user, 2026-11-29) — never
    // overlapping when they can all lie apart, overlapping as little as possible when they cannot.
    Placement placed = strew(works, groupKey, gap, surfaceW, surfaceH);
    if (placed.overlapped) {
        // The greedy strew can miss a fit a regular packing finds: then the rows, if they fit without overlap.
        Placement packed = rows(works, groupKey, gap, surfaceW, surfaceH);
        if (!packed.overlapped) { placed = std::move(packed); }
    }

    util::JsonDoc out;
    for (std::size_t i = 0; i < works.size(); ++i) {
        util::JsonDoc p;
        p.setString("projectID", works[i].projectID);
        p.setDouble("x", placed.rects[i].x);
        p.setDouble("y", placed.rects[i].y);
        out.appendToArray("positions", std::move(p));
    }
    out.setBool("overlapped", placed.overlapped);
    return Result<util::JsonDoc>::success(std::move(out));
}

Result<util::JsonDoc> makeRoom(const util::JsonDoc& input) {
    const auto surface = input.getSubDoc("surface");
    const double surfaceW = surface.getDouble("width", kSurfaceWidth);
    const double surfaceH = surface.getDouble("height", kSurfaceHeight);
    if (!(surfaceW > 0) || !(surfaceH > 0) || !std::isfinite(surfaceW) || !std::isfinite(surfaceH)) {
        return refuse("the surface must have a positive width and height");
    }
    const auto positive = [](double v) { return v > 0 && std::isfinite(v); };
    const auto incoming = input.getSubDoc("incoming");
    const std::string newID = incoming.getString("projectID");
    const double nw = incoming.getDouble("width"), nh = incoming.getDouble("height");
    if (newID.empty()) { return refuse("the incoming work has no projectID"); }
    if (!positive(nw) || !positive(nh)) { return refuse("the incoming work's size must be positive"); }

    const double nx = (surfaceW - nw) / 2, ny = (surfaceH - nh) / 2;
    const double ncx = nx + nw / 2, ncy = ny + nh / 2;
    const double cap = kAdmissionJostle * std::max(nw, nh);

    util::JsonDoc out;
    std::set<std::string> seen{newID};
    for (std::size_t i = 0; i < input.arraySize("works"); ++i) {
        const auto w = input.arrayItem("works", i);
        const std::string id = w.getString("projectID");
        const double x = w.getDouble("x"), y = w.getDouble("y");
        const double ww = w.getDouble("width"), wh = w.getDouble("height");
        if (id.empty()) { return refuse("a work has no projectID"); }
        if (!seen.insert(id).second) { return refuse("a work is listed twice: " + id); }
        if (!positive(ww) || !positive(wh) || !std::isfinite(x) || !std::isfinite(y)) {
            return refuse("a work's position or size is not valid: " + id);
        }
        const bool overlaps = x < nx + nw && nx < x + ww && y < ny + nh && ny < y + wh;
        if (!overlaps) { continue; }

        // Away from the newcomer's centre; a work centred exactly on it goes in a direction its identity chooses.
        double dx = (x + ww / 2) - ncx, dy = (y + wh / 2) - ncy;
        if (std::hypot(dx, dy) < 1e-9) {
            SplitMix64 rng{seedFor("keep-admit-v1", id)};
            const double a = static_cast<double>(rng.below(3600)) / 3600.0 * 2 * 3.14159265358979323846;
            dx = std::cos(a); dy = std::sin(a);
        }
        const double len = std::hypot(dx, dy);
        dx /= len; dy /= len;
        // The distance along (dx, dy) that clears the newcomer on either axis: the smaller of the two.
        double clear = std::numeric_limits<double>::infinity();
        if (std::abs(dx) > 1e-9) { clear = std::min(clear, (dx > 0 ? nx + nw - x : x + ww - nx) / std::abs(dx)); }
        if (std::abs(dy) > 1e-9) { clear = std::min(clear, (dy > 0 ? ny + nh - y : y + wh - ny) / std::abs(dy)); }
        const double t = std::min(clear, cap);
        double mx = x + dx * t, my = y + dy * t;
        // Soft bounds: never pushed further outside the surface than it already was.
        mx = std::clamp(mx, std::min(x, 0.0), std::max(x, surfaceW - ww));
        my = std::clamp(my, std::min(y, 0.0), std::max(y, surfaceH - wh));
        if (mx == x && my == y) { continue; }
        util::JsonDoc m;
        m.setString("projectID", id);
        m.setDouble("x", mx);
        m.setDouble("y", my);
        out.appendToArray("moves", std::move(m));
    }
    util::JsonDoc pos;
    pos.setDouble("x", nx);
    pos.setDouble("y", ny);
    out.setSubDoc("position", std::move(pos));
    return Result<util::JsonDoc>::success(std::move(out));
}

Result<util::JsonDoc> rummage(const util::JsonDoc& input) {
    const auto surface = input.getSubDoc("surface");
    const double surfaceW = surface.getDouble("width", kSurfaceWidth);
    const double surfaceH = surface.getDouble("height", kSurfaceHeight);
    if (!(surfaceW > 0) || !(surfaceH > 0) || !std::isfinite(surfaceW) || !std::isfinite(surfaceH)) {
        return refuse("the surface must have a positive width and height");
    }
    const auto valid = [](double x, double y, double w, double h) {
        return std::isfinite(x) && std::isfinite(y) && w > 0 && h > 0 && std::isfinite(w) && std::isfinite(h);
    };
    const auto dragged = input.getSubDoc("dragged");
    const std::string draggedID = dragged.getString("projectID");
    const double dx0 = dragged.getDouble("x"), dy0 = dragged.getDouble("y");
    const double dw = dragged.getDouble("width"), dh = dragged.getDouble("height");
    if (draggedID.empty()) { return refuse("the dragged work has no projectID"); }
    if (!valid(dx0, dy0, dw, dh)) { return refuse("the dragged work's position or size is not valid"); }
    const double dcx = dx0 + dw / 2, dcy = dy0 + dh / 2;

    util::JsonDoc out;
    std::set<std::string> seen;
    for (std::size_t i = 0; i < input.arraySize("works"); ++i) {
        const auto w = input.arrayItem("works", i);
        const std::string id = w.getString("projectID");
        const double x = w.getDouble("x"), y = w.getDouble("y"), ww = w.getDouble("width"), wh = w.getDouble("height");
        if (id.empty()) { return refuse("a work has no projectID"); }
        if (!seen.insert(id).second) { return refuse("a work is listed twice: " + id); }
        if (!valid(x, y, ww, wh)) { return refuse("a work's position or size is not valid: " + id); }
        if (id == draggedID) { continue; }
        const bool overlaps = x < dx0 + dw && dx0 < x + ww && y < dy0 + dh && dy0 < y + wh;
        if (!overlaps) { continue; }
        double ux = (x + ww / 2) - dcx, uy = (y + wh / 2) - dcy;
        const double d = std::hypot(ux, uy);
        if (d < 1e-9) { ux = 1; uy = 0; } else { ux /= d; uy /= d; }   // dead centre: aside to the right
        const double step = std::min(ww, wh) / 4;
        const double keep = std::min(ww, wh) / 4;   // the soft bounds: this much stays on the surface
        const double mx = std::clamp(x + ux * step, keep - ww, surfaceW - keep);
        const double my = std::clamp(y + uy * step, keep - wh, surfaceH - keep);
        util::JsonDoc m;
        m.setString("projectID", id);
        m.setDouble("x", mx);
        m.setDouble("y", my);
        out.appendToArray("moves", std::move(m));
    }
    return Result<util::JsonDoc>::success(std::move(out));
}

}  // namespace scrivi::keep
