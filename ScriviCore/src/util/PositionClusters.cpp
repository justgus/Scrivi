#include "util/PositionClusters.hpp"

#include <algorithm>
#include <map>

namespace scrivi::util {

std::vector<PositionCluster> clusterPositions(const std::vector<PositionItem>& items, std::int64_t min, std::int64_t max,
                                              std::int64_t slices) {
    const std::int64_t count = std::max<std::int64_t>(slices, 1);
    const std::int64_t span = std::max<std::int64_t>(max - min, 1);
    const std::int64_t width = std::max<std::int64_t>(span / count, 1);
    std::map<std::int64_t, PositionCluster> bySlice;
    for (const auto& item : items) {
        const std::int64_t slice = std::clamp<std::int64_t>((item.at - min) / width, 0, count - 1);
        auto& c = bySlice[slice];
        c.slice = slice;
        c.anchor = min + slice * width + width / 2;
        c.members.push_back(item.id);
    }
    std::vector<PositionCluster> out;
    out.reserve(bySlice.size());
    for (auto& [_, c] : bySlice) out.push_back(std::move(c));
    return out;
}

}  // namespace scrivi::util
