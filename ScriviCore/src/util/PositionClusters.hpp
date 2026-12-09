#pragma once
// EP-064 S6 (SP-272 Q5, Q13; T-0820): the timeline's ruled clustering, in the core so every surface shares it — the timeline's
// dots and the Reader's side tabs. `Scrivi_Timeline_Clustering_Design_v0_1.md` §3.1a (I-0208, user 2026-09-14):
//   • buckets are EQUAL slices of the whole span, `slices` of them (the caller asks for as many as fit);
//   • an item's slice is `(at − min) / sliceWidth`, clamped into the last slice; INTEGER arithmetic, as the timeline's;
//   • an empty slice yields no cluster;
//   • `anchor` is the slice's centre (a cluster of one is drawn at its member's own position, which the caller has).
// Clusters come in slice order; members keep the order they were given in.

#include <cstdint>
#include <string>
#include <vector>

namespace scrivi::util {

struct PositionItem {
    std::string id;
    std::int64_t at = 0;
};

struct PositionCluster {
    std::int64_t slice = 0;
    std::int64_t anchor = 0;
    std::vector<std::string> members;
};

std::vector<PositionCluster> clusterPositions(const std::vector<PositionItem>& items, std::int64_t min, std::int64_t max,
                                              std::int64_t slices);

}  // namespace scrivi::util
