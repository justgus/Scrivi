// EP-063 S1 (SP-260, T-0766 / T-0768): the Bibliography World, the `edition` kind, Tell this story, list and get.
#include <catch2/catch_test_macros.hpp>
#include "scrivi/scrivi.h"
#include "util/Json.hpp"
#include <atomic>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <unistd.h>

namespace {

namespace fs = std::filesystem;
using scrivi::util::JsonDoc;
using scrivi::util::parseJson;

JsonDoc envelope(const char* raw) {
    REQUIRE(raw != nullptr);
    auto parsed = parseJson(raw);
    scrivi_free(raw);
    REQUIRE(parsed.ok());
    return std::move(parsed.value());
}

JsonDoc ok(const char* raw) {
    JsonDoc env = envelope(raw);
    INFO("envelope: " << env.dump());
    REQUIRE(env.getBool("ok"));
    return env.getSubDoc("result");
}

bool failed(const char* raw) { return !envelope(raw).getBool("ok"); }

std::string slurp(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

const char* const kId = "identity-001";
const char* const kPersona = "persona-001";

// A project with text, a subtitle, two named authors and an unnamed one, and committed artwork.
struct Work {
    fs::path base, root, support, image;
    std::string projectID, sceneID, meta, content;
    Work() {
        static std::atomic<int> n{0};
        base = fs::temp_directory_path() / ("scrivi-bibliography-" + std::to_string(::getpid()) + "-" + std::to_string(n.fetch_add(1)));
        fs::remove_all(base);
        root = base / "Once.inkwyn";
        support = base / "support";
        image = base / "render.png";
        fs::create_directories(support);
        std::ofstream(image, std::ios::binary) << "PNG-BYTES-1";
        const JsonDoc created = ok(scrivi_create_project(r(), as(), "Once Upon", "once", kId, kPersona, "Kit Marlowe"));
        projectID = created.getString("projectID");
        const JsonDoc first = created.getSubDoc("firstScene");
        sceneID = first.getString("sceneID");
        meta = first.getString("metadataPath");
        content = first.getString("contentPath");
        ok(scrivi_open_project(r(), as(), kId));
        save("It was a dark and *stormy* night.\n");
        ok(scrivi_put_project_settings(r(), R"({"subtitle":"A Tale"})"));
        ok(scrivi_set_authors(r(), R"({"authors":[{"personaID":"persona-001","displayName":"Kit Marlowe"},{"displayName":"Ada"},{"displayName":"Scrivi"}]})"));
        commitArt();
        scrivi_free(scrivi_close_project(r()));
        ok(scrivi_put_pen_names(as(), R"({"penNames":["Kit Marlowe","J. R. Gustafson"],"default":"Kit Marlowe"})"));
    }
    ~Work() {
        scrivi_free(scrivi_close_project(r()));
        std::error_code ec;
        fs::remove_all(base, ec);
    }
    [[nodiscard]] const char* r() const { return root.c_str(); }
    [[nodiscard]] const char* as() const { return support.c_str(); }
    void save(const std::string& text) {
        ok(scrivi_save_scene(projectID.c_str(), r(), as(), sceneID.c_str(), meta.c_str(), content.c_str(), text.c_str(), 0, 0,
                             0.0, kId, kPersona, "T"));
    }
    void commitArt() {
        const std::string design = ok(scrivi_artwork_generate(R"({"seed":"bib"})")).dump(0);
        ok(scrivi_artwork_commit(r(), (R"({"mode":"glyph","design":)" + design + "}").c_str(), image.c_str()));
    }
    JsonDoc tell() { return ok(scrivi_bibliography_tell(as(), r())).getSubDoc("edition"); }
    JsonDoc list() { return ok(scrivi_bibliography_list_editions(as())); }
};

}  // namespace

TEST_CASE("Bibliography: the World is made on first use, with no project, and found again (SP-260 AC1)", "[bibliography][capi]") {
    Work w;
    const fs::path pkg = w.support / "Bibliography.inkwynworld";
    CHECK_FALSE(fs::exists(pkg));
    const JsonDoc first = w.list();
    CHECK(first.arraySize("editions") == 0);
    CHECK(fs::exists(pkg / "world.json"));
    CHECK(fs::exists(pkg / "index.json"));
    CHECK(first.getString("worldPath") == pkg.string());
    CHECK_FALSE(first.getString("worldID").empty());
    CHECK(w.list().getString("worldID") == first.getString("worldID"));
    CHECK_FALSE(fs::exists(w.root / "worlds"));   // no binding anywhere
}

TEST_CASE("Bibliography: `edition` is a derived, world-scoped, bibliography-only kind (SP-260 AC2)", "[bibliography][capi]") {
    const JsonDoc kinds = ok(scrivi_list_object_kinds());
    int editions = 0;
    for (std::size_t i = 0; i < kinds.arraySize("kinds"); ++i) {
        const JsonDoc k = kinds.arrayItem("kinds", i);
        if (k.getString("kind") == "edition") {
            ++editions;
            CHECK(k.getBool("isWorldScoped"));
            CHECK(k.getBool("bibliographyOnly"));
            CHECK(k.getString("subdir") == "editions");
        } else {
            CHECK_FALSE(k.getBool("bibliographyOnly"));
        }
    }
    CHECK(editions == 1);
    CHECK(kinds.getInt("count") == static_cast<int>(kinds.arraySize("kinds")));

    // The object endpoints never write one, and an ordinary world has no place for one.
    Work w;
    const JsonDoc world = ok(scrivi_create_world(w.r(), (w.base / "Eskandar.inkwynworld").c_str(), "Eskandar", ""));
    CHECK(failed(scrivi_create_object(w.r(), "edition", "Forged", "forged", kId, kPersona, "T",
                                      world.getString("worldID").c_str())));
    CHECK_FALSE(fs::exists(w.base / "Eskandar.inkwynworld" / "editions"));
    CHECK(fs::exists(w.base / "Eskandar.inkwynworld" / "characters"));
}

TEST_CASE("Bibliography: Tell preserves text, title, subtitle, credited authors, artwork, provenance (SP-260 AC3)",
          "[bibliography][capi]") {
    Work w;
    const JsonDoc e = w.tell();
    const std::string id = e.getString("editionID");
    CHECK(id.rfind("edition_", 0) == 0);
    CHECK(e.getString("displayName") == "Once Upon");
    CHECK(e.getString("subtitle") == "A Tale");
    CHECK(e.getString("workID") == w.projectID);
    CHECK(e.getSubDoc("source").getString("projectID") == w.projectID);
    CHECK(e.getSubDoc("source").getString("projectTitleAtTell") == "Once Upon");
    CHECK(e.getBool("visible"));
    CHECK(e.getString("textFormat") == "markdown");
    CHECK(e.getInt64("wordCount") > 0);
    CHECK_FALSE(e.getString("toldAt").empty());

    // Q6: Kit is a pen name, Ada is not, "Scrivi" is unnamed and never credited.
    REQUIRE(e.arraySize("authors") == 2);
    const std::string kitID = ok(scrivi_get_pen_names(w.as())).arrayItem("entries", 0).getString("id");
    CHECK(e.arrayItem("authors", 0).getString("displayName") == "Kit Marlowe");
    CHECK(e.arrayItem("authors", 0).getString("penNameID") == kitID);
    CHECK(e.arrayItem("authors", 1).getString("displayName") == "Ada");
    CHECK_FALSE(e.arrayItem("authors", 1).contains("penNameID"));

    // The text is the Markdown export, title page and byline included; the artwork the committed image.
    const std::string exported = ok(scrivi_export_manuscript(w.r(), R"({"format":"markdown"})")).getString("text");
    CHECK(slurp(e.getString("textPath")) == exported);
    CHECK(exported.find("stormy") != std::string::npos);
    CHECK(slurp(e.getString("artworkPath")) == "PNG-BYTES-1");

    const JsonDoc got = ok(scrivi_bibliography_get_edition(w.as(), id.c_str()));
    CHECK(got.getString("text") == exported);
    CHECK(got.getSubDoc("edition").getString("editionID") == id);

    // The World's own object views can read it.
    const fs::path pkg = w.support / "Bibliography.inkwynworld";
    CHECK(slurp(pkg / "editions" / (id + ".json")).find("scrivi.object.edition.v1") != std::string::npos);
    CHECK(slurp(pkg / "index.json").find(id) != std::string::npos);

    CHECK(failed(scrivi_bibliography_get_edition(w.as(), "../../etc")));
    CHECK(failed(scrivi_bibliography_get_edition(w.as(), "edition_none")));
}

TEST_CASE("Bibliography: Tell works on an open project, and a failed Tell leaves nothing (SP-260 AC3)", "[bibliography][capi]") {
    Work w;
    ok(scrivi_open_project(w.r(), w.as(), kId));
    w.save("Edited while open.\n");
    const JsonDoc e = w.tell();   // waits for the queued save
    CHECK(slurp(e.getString("textPath")).find("Edited while open.") != std::string::npos);
    scrivi_free(scrivi_close_project(w.r()));

    CHECK(failed(scrivi_bibliography_tell(w.as(), (w.base / "nothing.inkwyn").c_str())));
    CHECK(failed(scrivi_bibliography_tell("", w.r())));
    const fs::path pkg = w.support / "Bibliography.inkwynworld";
    CHECK(w.list().arraySize("editions") == 1);
    for (const auto& entry : fs::directory_iterator(pkg)) {
        CHECK(entry.path().filename().string().rfind(".tell-", 0) != 0);
    }
}

TEST_CASE("Bibliography: an edition never changes; a second Tell is a second edition (SP-260 AC4)", "[bibliography][capi]") {
    Work w;
    const JsonDoc first = w.tell();
    const fs::path pkg = w.support / "Bibliography.inkwynworld";
    const std::string id = first.getString("editionID");
    const std::string object = slurp(pkg / "editions" / (id + ".json"));
    const std::string text = slurp(first.getString("textPath"));
    const std::string art = slurp(first.getString("artworkPath"));

    ok(scrivi_open_project(w.r(), w.as(), kId));
    w.save("A different night.\n");
    ok(scrivi_set_project_title(w.r(), "Twice Upon"));
    std::ofstream(w.image, std::ios::binary) << "PNG-BYTES-2";
    w.commitArt();
    scrivi_free(scrivi_close_project(w.r()));
    ok(scrivi_rename_pen_name(w.as(), ok(scrivi_get_pen_names(w.as())).arrayItem("entries", 0).getString("id").c_str(), "Kit M."));

    CHECK(slurp(pkg / "editions" / (id + ".json")) == object);
    CHECK(slurp(first.getString("textPath")) == text);
    CHECK(slurp(first.getString("artworkPath")) == art);

    const JsonDoc second = w.tell();
    CHECK(second.getString("editionID") != id);
    CHECK(second.getString("workID") == first.getString("workID"));
    CHECK(second.getString("displayName") == "Twice Upon");
    CHECK(slurp(second.getString("artworkPath")) == "PNG-BYTES-2");
    const JsonDoc all = w.list();
    REQUIRE(all.arraySize("editions") == 2);
    CHECK(all.arrayItem("editions", 0).getString("editionID") == id);   // oldest first
}
