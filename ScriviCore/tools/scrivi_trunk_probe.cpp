// scrivi_trunk_probe.cpp — MEASUREMENT for [SP-295] (EP-065 S2, Q9). ⚠️ NOT A TEST: it asserts nothing.
//
//   scrivi_trunk_probe <project>
//
// Removes the work's Trunk index, then times: the first search (the full build), the index's size, a word, a wildcard, a
// phrase and a nested boolean search on the built index, and one new event's catch-up. Prints peak memory after each.
// ⚠️ It records an event and writes `.scrivi-cache/`: point it at a COPY, never at real writing work (I-0150).

#include "scrivi/scrivi.h"
#include "util/Json.hpp"

#include <sys/resource.h>
#if defined(__APPLE__)
#include <mach/mach.h>
#endif

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <string>

namespace {

double since(std::chrono::steady_clock::time_point t0) {
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
}

scrivi::util::JsonDoc result(const char* raw) {
    const std::string text = raw ? raw : "";
    scrivi_free(raw);
    auto parsed = scrivi::util::parseJson(text);
    if (!parsed.ok() || !parsed.value().getBool("ok")) {
        std::fprintf(stderr, "FAILED: %s\n", text.substr(0, 400).c_str());
        std::exit(1);
    }
    return parsed.value().getSubDoc("result");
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

// What the system judges an app by (iOS ends one over its limit): memory in use now, not the peak.
double footprintMB() {
#if defined(__APPLE__)
    task_vm_info_data_t v{};
    mach_msg_type_number_t n = TASK_VM_INFO_COUNT;
    if (task_info(mach_task_self(), TASK_VM_INFO, reinterpret_cast<task_info_t>(&v), &n) == KERN_SUCCESS) return v.phys_footprint / (1024.0 * 1024.0);
#endif
    return 0;
}

void timed(const char* root, const char* label, const char* query) {
    scrivi::util::JsonDoc q;
    q.setString("query", query);
    const auto t0 = std::chrono::steady_clock::now();
    const auto r = result(scrivi_trunk_search_work(root, q.dump(-1).c_str()));
    const auto idx = r.getSubDoc("index");
    std::printf("%s_ms %.0f results %lld rebuilt %d caughtUp %d peak_mb %.1f footprint_mb %.1f  [%s]\n", label, since(t0),
                static_cast<long long>(r.getInt64("total")), idx.getBool("rebuilt"), idx.getBool("caughtUp"), peakMB(),
                footprintMB(), query);
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) { std::fprintf(stderr, "usage: scrivi_trunk_probe <project>\n"); return 2; }
    const char* root = argv[1];
    std::error_code ec;
    std::filesystem::remove(std::filesystem::path(root) / ".scrivi-cache" / "trunk-index.bin", ec);

    const std::string current = result(scrivi_history_open(root)).getString("currentNodeID");
    std::printf("peak_mb_after_open %.1f footprint_mb %.1f\n", peakMB(), footprintMB());
    timed(root, "build", "rain");
    const auto st = result(scrivi_trunk_index_status(root));
    std::printf("index_bytes %lld events %lld words %lld\n", static_cast<long long>(st.getInt64("bytes")),
                static_cast<long long>(st.getInt64("events")), static_cast<long long>(st.getInt64("words")));
    timed(root, "word", "horses");
    timed(root, "wildcard", "batt*");
    timed(root, "phrase", "\"the sea looked like\"");
    timed(root, "boolean", "(rain OR sea) AND NOT (Lyon OR \"hammered pewter\")");

    // One new event: append a sentence to the scene the last event touched.
    const auto texts = result(scrivi_history_text_at(root, current.c_str(), "")).getSubDoc("texts");
    std::string scene, text;
    if (const auto keys = texts.objectKeys(); !keys.empty()) { scene = keys.front(); text = texts.getString(scene); }
    scrivi::util::JsonDoc p;
    p.setString("kind", "typing");
    p.setInt64("cursorBefore", 0);
    p.setInt64("cursorAfter", 0);
    result(scrivi_history_record_event(root, scene.c_str(), (text + " Probe words.").c_str(), p.dump(-1).c_str()));
    timed(root, "catchup", "probe");
    timed(root, "rebuild_check", "probe");
    result(scrivi_history_close(root));
    // [SP-296] Q1(b): closed, searched once — then a query its words cannot satisfy is skipped without reading the history.
    timed(root, "closed_first", "horses");
    timed(root, "closed_skip", "xylophonequartz");
    timed(root, "closed_match", "horses");
    return 0;
}
