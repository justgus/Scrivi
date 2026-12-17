// scrivi_passage_spike.cpp — the SPIKE for [SP-294] T-0901 (EP-065 Q5). ⚠️ NOT A TEST: it asserts nothing.
//
//   scrivi_passage_spike <project>
//
// Reads the project's WHOLE history (`HistoryStore::loadWhole`: every archive, then the live log — read-only, it writes
// nothing) and follows every passage through every later edit on every branch (tools/PassageTracker.hpp). Prints the time,
// the peak memory, and how the passages written on the path to the current node stand there. Point it at a COPY (I-0150).

#include "PassageTracker.hpp"
#include "history/HistoryStore.hpp"
#include "platform/LocalFileSystem.hpp"
#include "util/PathUtils.hpp"

#include <sys/resource.h>

#include <chrono>
#include <cstdio>

namespace {

double since(std::chrono::steady_clock::time_point t0) {
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
}

double peakMB() {
    rusage u{};
    getrusage(RUSAGE_SELF, &u);
#if defined(__APPLE__)
    return static_cast<double>(u.ru_maxrss) / (1024.0 * 1024.0);
#else
    return static_cast<double>(u.ru_maxrss) / 1024.0;
#endif
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "usage: scrivi_passage_spike <project>\n");
        return 2;
    }
    scrivi::platform::LocalFileSystem fs;
    auto t0 = std::chrono::steady_clock::now();
    auto whole = scrivi::history::HistoryStore::loadWhole(scrivi::util::join(argv[1], "history"), &fs);
    if (!whole.service) {
        std::fprintf(stderr, "no history at %s\n", argv[1]);
        return 1;
    }
    std::printf("load_ms %.0f nodes %zu archived %zu peak_mb %.1f\n", since(t0), whole.service->nodes().size(),
                whole.archived.size(), peakMB());
    t0 = std::chrono::steady_clock::now();
    scrivi::spike::Tracker tracker;
    const auto rep = tracker.run(*whole.service);
    std::printf("track_ms %.0f events %zu leaves %zu passages %zu rewrites %zu max_segments %zu peak_mb %.1f\n", since(t0),
                rep.events, rep.leaves, rep.passages, rep.rewrites, rep.maxSegments, peakMB());
    std::printf("bad_diffs %zu bad_coverage %zu max_fork_copies %zu\n", rep.badDiffs, rep.badCoverage, rep.maxForkCopies);
    for (const auto& id : rep.badDiffIDs) {
        const auto it = whole.archived.find(id);
        // The product's own replay of the parent: does the diff match THAT? (Tells the tracker's error from the history's.)
        const auto& n = whole.service->nodes().at(id);
        const std::string parentText = n.parentID ? whole.service->textsAt(*n.parentID)[n.sceneID] : std::string{};
        const bool productMatches = n.diff.offsetUtf8 + n.diff.removed.size() <= parentText.size() &&
                                    parentText.compare(n.diff.offsetUtf8, n.diff.removed.size(), n.diff.removed) == 0;
        std::printf("  bad_diff %s %s hunks %zu product_replay_matches %s\n", id.c_str(),
                    it == whole.archived.end() ? "live" : ("archived:" + it->second).c_str(), n.diff.more.size() + 1,
                    productMatches ? "yes" : "no");
    }
    using F = scrivi::spike::Fate;
    auto at = [&](F f) { const auto it = rep.atHead.find(f); return it == rep.atHead.end() ? std::size_t{0} : it->second; };
    std::printf("at_head whole %zu cut %zu split %zu gone %zu\n", at(F::whole), at(F::cut), at(F::split), at(F::gone));
    return 0;
}
