#include "keep/FolioConstruction.hpp"

#include "keep/KeepTunables.hpp"
#include "keep/Seed.hpp"

#include <algorithm>
#include <cstdlib>
#include <tuple>

namespace scrivi::keep {

namespace {

constexpr int W  = kGridWidth;
constexpr int H  = kGridMatureHeight;
constexpr int HN = kGridNascentHeight;
constexpr int D  = kNotchDepth;

// A 90° V whose mouth (2·D cells) is on the top edge and whose point is D rows down.
bool inNotch(int row, int col, const std::vector<int>& centres) {
    if (row >= D) { return false; }
    for (const int c : centres) {
        if (std::abs(2 * col + 1 - 2 * c) < 2 * (D - row)) { return true; }
    }
    return false;
}

struct Cell { int row; int col; };

// Every usable cell of the mature grid, in fill order: row-major, each cell's position pushed down by up to
// kFrontierJitterRows rows of seeded noise, so the lower edge of any prefix is ragged.
std::vector<Cell> fillOrder(std::string_view projectID, int volumeIndex, const std::vector<int>& centres) {
    SplitMix64 rng{seedFor("folio-construction-v1", std::string(projectID) + "#" + std::to_string(volumeIndex))};
    constexpr std::uint64_t K = 1000;
    std::vector<std::tuple<std::uint64_t, int, int>> keyed;
    keyed.reserve(static_cast<std::size_t>(W * H));
    for (int r = 0; r < H; ++r) {
        for (int c = 0; c < W; ++c) {
            const std::uint64_t noise = rng.below(K * kFrontierJitterRows);   // drawn for EVERY cell: notches never shift it
            if (inNotch(r, c, centres)) { continue; }
            keyed.emplace_back(static_cast<std::uint64_t>(r) * K + noise, r, c);
        }
    }
    std::ranges::sort(keyed);
    std::vector<Cell> order;
    order.reserve(keyed.size());
    for (const auto& [key, r, c] : keyed) { order.push_back({r, c}); }
    return order;
}

struct Volume {
    int index = 0;
    std::vector<int> centres;
    std::size_t usable = 0;
    std::size_t filled = 0;
    int envelope = HN;
    bool complete = false;
    std::vector<std::string> rows;
};

Volume buildVolume(std::string_view projectID, int index, std::string_view notchForm, std::uint64_t words,
                   std::uint64_t bar) {
    Volume v;
    v.index   = index;
    v.centres = notchCentres(notchForm);
    words     = std::min(words, bar);
    const auto order = fillOrder(projectID, index, v.centres);
    v.usable   = order.size();
    v.filled   = static_cast<std::size_t>((words * v.usable + bar / 2) / bar);
    v.complete = words == bar;
    int deepest = -1;
    for (std::size_t i = 0; i < v.filled; ++i) { deepest = std::max(deepest, order[i].row); }
    const int nominal = HN + static_cast<int>(((H - HN) * words + bar - 1) / bar);
    v.envelope = std::min(H, std::max(nominal, deepest + 1));
    if (v.complete) { v.envelope = H; }
    v.rows.assign(static_cast<std::size_t>(v.envelope), std::string(static_cast<std::size_t>(W), '.'));
    for (int r = 0; r < v.envelope; ++r) {
        for (int c = 0; c < W; ++c) {
            if (inNotch(r, c, v.centres)) { v.rows[static_cast<std::size_t>(r)][static_cast<std::size_t>(c)] = ' '; }
        }
    }
    for (std::size_t i = 0; i < v.filled; ++i) {
        v.rows[static_cast<std::size_t>(order[i].row)][static_cast<std::size_t>(order[i].col)] = '#';
    }
    return v;
}

util::JsonDoc volumeJson(const Volume& v) {
    util::JsonDoc d;
    d.setInt("index", v.index);
    d.setBool("complete", v.complete);
    d.setInt("envelopeHeight", v.envelope);
    d.setInt64("filledCells", static_cast<int64_t>(v.filled));
    d.setInt64("usableCells", static_cast<int64_t>(v.usable));
    for (const int c : v.centres) {
        util::JsonDoc n;
        n.setInt("centre", c);
        n.setInt("depth", D);
        d.appendToArray("notches", std::move(n));
    }
    if (!v.complete) {
        for (const auto& r : v.rows) { d.appendStringToArray("rows", r); }
    }
    return d;
}

}  // namespace

std::vector<int> notchCentres(std::string_view form) {
    if (form == kShortStory) { return {W / 3, 2 * W / 3}; }
    if (form == kNovella) { return {W / 2}; }
    return {};
}

std::vector<std::string> volumeRows(std::string_view projectID, int volumeIndex, std::string_view notchForm,
                                    std::uint64_t wordsInVolume, std::uint64_t bar) {
    return buildVolume(projectID, volumeIndex, notchForm, wordsInVolume, bar).rows;
}

util::JsonDoc folioConstruction(std::string_view projectID, std::string_view form, std::uint64_t words, std::uint64_t bar) {
    // Volumes 0 … n-1; volume k holds the words from k·bar to (k+1)·bar (Q8). Zero words is still one (nascent) volume.
    const std::uint64_t count = words == 0 ? 1 : (words + bar - 1) / bar;
    const auto wordsIn = [&](std::uint64_t k) { return words > k * bar ? std::min(words - k * bar, bar) : 0; };

    util::JsonDoc grid;
    grid.setInt("width", W);
    grid.setInt("height", H);
    grid.setInt("nascentHeight", HN);

    util::JsonDoc out;
    out.setSubDoc("grid", std::move(grid));
    out.setString("form", form);
    out.setInt64("wordCount", static_cast<int64_t>(words));
    out.setInt64("bar", static_cast<int64_t>(bar));
    out.setInt64("volumeCount", static_cast<int64_t>(count));
    out.setSubDoc("primary", volumeJson(buildVolume(projectID, 0, form, wordsIn(0), bar)));

    // K21.15 / SP-247 Q13: at most kMaxBehindVolumes stand behind the primary, complete ones first; the hindmost is ALWAYS the
    // work's last volume, so it keeps building in a cycle however many there are (Q15: "never finished until the writer says").
    // More than kMaxBehindVolumes behind: `elided`, and the app shows the ones between as an ellipsis.
    const std::uint64_t last = count - 1;
    const std::uint64_t behind = std::min<std::uint64_t>(last, kMaxBehindVolumes);
    const bool growing = last > 0 && wordsIn(last) < bar;
    out.setInt64("retiredCount", static_cast<int64_t>(growing ? behind - 1 : behind));
    out.setBool("elided", last > static_cast<std::uint64_t>(kMaxBehindVolumes));
    if (growing) {
        out.setSubDoc("growing", volumeJson(buildVolume(projectID, static_cast<int>(std::min<std::uint64_t>(last, 1'000'000)),
                                                        form, wordsIn(last), bar)));
    }
    return out;
}

}  // namespace scrivi::keep
