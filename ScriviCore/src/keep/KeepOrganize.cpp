#include "keep/KeepOrganize.hpp"

#include "keep/KeepTunables.hpp"
#include "keep/Seed.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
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
    const auto groupKey = [&](const Work& w) -> std::string {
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

    // Rows: left to right until the next Folio does not fit, and a new row for each group.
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
        if (r + 1 < rows.size() && groupKey(works[rows[r + 1].members.front()]) != groupKey(works[rows[r].members.front()])) {
            y += gap;   // a little more air between groups
        }
    }
    // Too tall for the surface: draw the rows closer together so Folios overlap (K22.7) — never shrink them.
    bool overlapped = false;
    if (rows.size() > 1) {
        const double lastY = rows.back().y;
        const double room  = surfaceH - gap - rows.back().height - gap;   // where the last row may start
        if (lastY > room) {
            const double k = std::max(0.0, room) / (lastY - gap);
            for (auto& row : rows) { row.y = gap + (row.y - gap) * k; }
            overlapped = true;
        }
    }

    util::JsonDoc out;
    for (const auto& row : rows) {
        double x = (surfaceW - row.width) / 2;
        for (const std::size_t i : row.members) {
            const auto& w = works[i];
            SplitMix64 rng{seedFor("keep-organize-v1", w.projectID)};
            const double dx = jitter(rng) * gap / 3;
            const double dy = jitter(rng) * gap / 3;
            util::JsonDoc p;
            p.setString("projectID", w.projectID);
            p.setDouble("x", x + dx);
            p.setDouble("y", row.y + (row.height - w.height) / 2 + dy);
            out.appendToArray("positions", std::move(p));
            x += w.width + gap;
        }
    }
    out.setBool("overlapped", overlapped);
    return Result<util::JsonDoc>::success(std::move(out));
}

}  // namespace scrivi::keep
