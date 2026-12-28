// SP-311 Q5 — how long the core takes to begin a story from N passages of one work. Only the core: no window, no queue.
// The source is only read; the Mosaic and the new work are made in <workDir>, which must not exist yet and is the caller's to remove.
// Asked for as many passages as the work has scenes or more, it takes the whole work, as one Folio in the order (SP-312 Q9).
//   sp311_begin_cost_probe <projectRoot> <workDir> [passages = 100]
#include <scrivi/scrivi.h>

#include <nlohmann/json.hpp>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <string>
#include <thread>

using nlohmann::json;

static json take(const char* what, const char* raw)
{
    json r = json::parse(raw);
    scrivi_free(raw);
    if (!r.value("ok", false)) { std::fprintf(stderr, "%s failed: %s\n", what, r.dump().substr(0, 600).c_str()); std::exit(1); }
    return r.at("result");
}

int main(int argc, char** argv)
{
    if (argc < 3) { std::fprintf(stderr, "usage: sp311_begin_cost_probe <projectRoot> <workDir> [passages]\n"); return 2; }
    const std::string source = argv[1], dir = argv[2], support = (std::filesystem::temp_directory_path() / "sp311-support").string(), made = dir + "/begun.inkwyn";
    const size_t want = argc > 3 ? std::stoul(argv[3]) : 100;
    if (std::filesystem::exists(dir)) { std::fprintf(stderr, "%s is already there\n", dir.c_str()); return 2; }
    std::filesystem::create_directories(dir);
    std::filesystem::remove_all(support);   // app support is on this machine's disk, wherever the work goes, as in the app
    std::filesystem::create_directories(support);
    const auto timed = [](const char* what, auto call) {
        const auto t = std::chrono::steady_clock::now();
        json r = take(what, call());
        std::printf("%-28s %8.2f s\n", what, std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count());
        return r;
    };

    const json revisions = timed("read its History", [&] { return scrivi_trunk_revisions(source.c_str(), "{}"); });
    const std::string event = revisions.at("current");
    const json work = timed("read its words", [&] { return scrivi_trunk_work_at(source.c_str(), event.c_str()); });
    const std::string text = work.at("text");
    std::string projectID;
    {   // project.json has it, and reading it opens nothing
        FILE* f = std::fopen((source + "/project.json").c_str(), "rb");
        std::string all;
        char buf[4096];
        for (size_t n; f != nullptr && (n = std::fread(buf, 1, sizeof buf, f)) > 0;) { all.append(buf, n); }
        if (f != nullptr) { std::fclose(f); }
        const json p = json::parse(all);
        projectID = p.contains("projectID") ? p.at("projectID") : p.at("id");
    }
    json tiles = json::array();
    const json& scenes = work.at("scenes");
    const size_t step = std::max<size_t>(1, scenes.size() / want);   // from the whole work, not its first chapters
    const bool whole = want >= scenes.size();
    if (whole) { tiles.push_back({{"kind", "work"}, {"x", 0}, {"y", 0}, {"projectID", projectID}, {"title", "Dumas"}}); }
    for (size_t i = 0; !whole && i < scenes.size() && tiles.size() < want; i += step) {
        const json& s = scenes[i];
        const std::string words = text.substr(s.at("startUtf8"), s.at("lengthUtf8"));
        const std::string passage = words.substr(0, words.find('\n'));   // its first paragraph
        const size_t length = passage.size();
        if (passage.empty() || !s.value("current", false)) { continue; }
        tiles.push_back({{"kind", "passage"}, {"x", 0}, {"y", 0}, {"text", passage},
                         {"provenance", {{"projectID", projectID}, {"workTitle", "Dumas"}, {"eventID", event}, {"sceneID", s.at("sceneID")}, {"offsetUtf8", 0}, {"length", length}}}});
    }
    const std::string mosaic = take("mosaic_create", scrivi_mosaic_create(support.c_str(), "Probe")).at("mosaic").at("mosaicID");
    const json added = take("add", scrivi_mosaic_apply(support.c_str(), mosaic.c_str(), json{{"ops", {{{"op", "add"}, {"tiles", tiles}}}}}.dump().c_str()));
    take("order", scrivi_mosaic_apply(support.c_str(), mosaic.c_str(), json{{"ops", {{{"op", "order"}, {"ids", added.at("made")}}}}}.dump().c_str()));
    const json asked{{"preview", true}, {"sources", {{projectID, source}}}};
    timed("preview", [&] { return scrivi_mosaic_begin(support.c_str(), mosaic.c_str(), asked.dump().c_str()); });
    const json options{{"sources", {{projectID, source}}},
                       {"newProject", {{"projectRootPath", made}, {"title", "Begun"}, {"slug", "begun"}, {"form", "novel"}, {"identityID", "identity-001"}, {"personaID", "persona-001"}, {"displayName", "Probe"}}}};
    // [I-0450] While it runs: when the bar reaches each tenth, and how long a change to the Mosaic and a read of the source wait.
    std::atomic<bool> over{false};
    std::string bar;
    double change = 0, read = 0;
    std::thread watching([&] {
        const auto t = std::chrono::steady_clock::now();
        const auto since = [](auto from) { return std::chrono::duration<double>(std::chrono::steady_clock::now() - from).count(); };
        for (int tenth = 0; !over; std::this_thread::sleep_for(std::chrono::milliseconds(50))) {
            const double f = take("progress", scrivi_mosaic_begin_progress(made.c_str())).value("fraction", 0.0);
            for (; f * 10 >= tenth; ++tenth) { char at[32]; std::snprintf(at, sizeof at, " %d%%:%.1fs", tenth * 10, since(t)); bar += at; }
            auto from = std::chrono::steady_clock::now();
            take("a change", scrivi_mosaic_apply(support.c_str(), mosaic.c_str(), R"({"ops":[{"op":"rename","name":"Probe"}]})"));
            change = std::max(change, since(from));
            from = std::chrono::steady_clock::now();
            take("a read", scrivi_trunk_revisions(source.c_str(), "{}"));
            read = std::max(read, since(from));
        }
    });
    const json r = timed("begin the work", [&] { return scrivi_mosaic_begin(support.c_str(), mosaic.c_str(), options.dump().c_str()); });
    over = true;
    watching.join();
    std::printf("the bar:%s\nthe longest wait meanwhile: a change to the Mosaic %.2f s, a read of the source %.2f s\n", bar.c_str(), change, read);
    std::printf("%zu tiles of %zu scenes -> %d scenes, %d words, %d links, %zu not linked\n", tiles.size(), scenes.size(), r.value("sceneCount", 0), r.value("words", 0), r.value("links", 0),
                r.contains("skipped") ? r.at("skipped").size() : 0);
    return 0;
}
