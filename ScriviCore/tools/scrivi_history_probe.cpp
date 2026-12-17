// scrivi_history_probe.cpp — MEASUREMENT for [SP-292] (EP-062 AC3). ⚠️ NOT A TEST: it asserts nothing.
//
//   scrivi_history_probe <project> [walk]
//
// Times scrivi_history_open on <project> and prints the process's peak memory after it. With `walk`, also times a full
// scrivi_history_walk (every page) and scrivi_history_text_at on its first event. ⚠️ The open may compact the history,
// and the close writes to it: point it at a COPY, never at real writing work (I-0150).

#include "scrivi/scrivi.h"
#include "util/Json.hpp"

#include <sys/resource.h>

#include <chrono>
#include <cstdio>
#include <string>

namespace {

double since(std::chrono::steady_clock::time_point t0)
{
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
}

scrivi::util::JsonDoc result(const char* raw)
{
    const std::string text = raw ? raw : "";
    scrivi_free(raw);
    auto parsed = scrivi::util::parseJson(text);
    if (!parsed.ok() || !parsed.value().getBool("ok")) {
        std::fprintf(stderr, "FAILED: %s\n", text.substr(0, 400).c_str());
        std::exit(1);
    }
    return parsed.value().getSubDoc("result");
}

double peakMB()
{
    rusage u{};
    getrusage(RUSAGE_SELF, &u);
#if defined(__APPLE__)
    return static_cast<double>(u.ru_maxrss) / (1024.0 * 1024.0);   // bytes
#else
    return static_cast<double>(u.ru_maxrss) / 1024.0;              // kilobytes
#endif
}

}  // namespace

int main(int argc, char** argv)
{
    if (argc < 2) {
        std::fprintf(stderr, "usage: scrivi_history_probe <project> [walk]\n");
        return 2;
    }
    const char* root = argv[1];
    const bool walk = argc > 2 && std::string(argv[2]) == "walk";

    auto t0 = std::chrono::steady_clock::now();
    result(scrivi_history_open(root));
    std::printf("open_ms %.0f\n", since(t0));
    std::printf("peak_mb_after_open %.1f\n", peakMB());

    if (walk) {
        t0 = std::chrono::steady_clock::now();
        std::string after, first;
        long events = 0, archived = 0;
        for (;;) {
            scrivi::util::JsonDoc opts;
            if (!after.empty()) { opts.setString("afterEventID", after); }
            opts.setInt("limit", 5000);
            const auto page = result(scrivi_history_walk(root, opts.dump(-1).c_str()));
            for (std::size_t i = 0; i < page.arraySize("events"); ++i) {
                const auto e = page.arrayItem("events", i);
                if (first.empty()) { first = e.getString("eventID"); }
                ++events;
                if (e.getBool("archived")) { ++archived; }
            }
            after = page.getString("next");
            if (after.empty()) { break; }
        }
        std::printf("walk_ms %.0f events %ld archived %ld\n", since(t0), events, archived);
        if (!first.empty()) {
            t0 = std::chrono::steady_clock::now();
            result(scrivi_history_text_at(root, first.c_str(), ""));
            std::printf("text_at_first_ms %.0f\n", since(t0));
        }
        std::printf("peak_mb_after_walk %.1f\n", peakMB());
    }
    result(scrivi_history_close(root));
    return 0;
}
