// EP-063 S1 (SP-260, T-0766 / T-0768): the Bibliography World, the `edition` kind, Tell this story, list and get.
#include <catch2/catch_test_macros.hpp>
#include "scrivi/scrivi.h"
#include "util/Json.hpp"
#include "hall/HallStore.hpp"
#include <miniz.h>
#include <atomic>
#include <filesystem>
#include <fstream>
#include <chrono>
#include <cstdlib>
#include <thread>
#include <iterator>
#include <regex>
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

// ⚠️ Each Tell a few milliseconds apart: "newest first" breaks a tie by the edition's UUIDv7, which orders by time only
// across milliseconds — under a parallel ctest two Tells could share one and come out in either order (SP-281).
void apart() { std::this_thread::sleep_for(std::chrono::milliseconds(3)); }

// The core's scratch folders go here for as long as this lives: in the shared one, another test's could be seen mid-use.
struct OwnTemp {
    fs::path dir;
    std::string before;
    explicit OwnTemp(fs::path d) : dir(std::move(d)) {
        if (const char* t = std::getenv("TMPDIR")) { before = t; }
        fs::create_directories(dir);
        ::setenv("TMPDIR", dir.c_str(), 1);
    }
    ~OwnTemp() { before.empty() ? ::unsetenv("TMPDIR") : ::setenv("TMPDIR", before.c_str(), 1); }
    OwnTemp(const OwnTemp&) = delete;
    OwnTemp& operator=(const OwnTemp&) = delete;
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

    // Q6: Kit is a pen name; Ada was not, and the Tell adds her (SP-261 live pass), keeping the menu's order and default;
    // "Scrivi" is unnamed and never credited, nor added.
    REQUIRE(e.arraySize("authors") == 2);
    const JsonDoc menu = ok(scrivi_get_pen_names(w.as()));
    REQUIRE(menu.arraySize("entries") == 3);
    CHECK(menu.arrayItem("entries", 2).getString("name") == "Ada");
    CHECK(menu.getString("default") == "Kit Marlowe");
    CHECK(e.arrayItem("authors", 0).getString("displayName") == "Kit Marlowe");
    CHECK(e.arrayItem("authors", 0).getString("penNameID") == menu.arrayItem("entries", 0).getString("id"));
    CHECK(e.arrayItem("authors", 1).getString("displayName") == "Ada");
    CHECK(e.arrayItem("authors", 1).getString("penNameID") == menu.arrayItem("entries", 2).getString("id"));
    CHECK(w.tell().arrayItem("authors", 1).getString("penNameID") == menu.arrayItem("entries", 2).getString("id"));
    CHECK(ok(scrivi_get_pen_names(w.as())).arraySize("entries") == 3);   // a second Tell adds nothing again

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

TEST_CASE("Bibliography: an edition records the type the writer chose, and only that (SP-261 Q6, T-0774)", "[bibliography][capi]") {
    Work w;
    CHECK_FALSE(w.tell().contains("typography"));   // nothing chosen: absent, so the reader's defaults

    ok(scrivi_put_project_settings(w.r(), R"({"subtitle":"A Tale","typeface":"Courier Prime","textSize":20,"paragraphIndent":"none"})"));
    const JsonDoc e = w.tell();
    REQUIRE(e.contains("typography"));
    const JsonDoc t = e.getSubDoc("typography");
    CHECK(t.getString("typeface") == "Courier Prime");
    CHECK(t.getDouble("textSize") == 20.0);
    CHECK(t.getString("paragraphIndent") == "none");
    CHECK_FALSE(t.contains("indentEm"));
    const std::string id = e.getString("editionID");
    CHECK(ok(scrivi_bibliography_get_edition(w.as(), id.c_str())).getSubDoc("edition").getSubDoc("typography").getString("typeface")
          == "Courier Prime");
}

TEST_CASE("Bibliography: a Tell that changes nothing makes no edition; editions are numbered per work (T-0776, T-0777)",
          "[bibliography][capi]") {
    Work w;
    const JsonDoc first = w.tell();
    CHECK(first.getInt("editionNumber") == 1);
    const JsonDoc again = ok(scrivi_bibliography_tell(w.as(), w.r()));
    CHECK(again.getBool("unchanged"));
    CHECK(again.getSubDoc("edition").getString("editionID") == first.getString("editionID"));
    CHECK(again.getSubDoc("edition").getInt("editionNumber") == 1);
    CHECK(w.list().arraySize("editions") == 1);

    // Any change — here only the subtitle — is a second edition, numbered 2; the listing numbers each work's own.
    ok(scrivi_put_project_settings(w.r(), R"({"subtitle":"Another Tale"})"));
    const JsonDoc second = w.tell();
    CHECK_FALSE(second.contains("unchanged"));
    CHECK(second.getInt("editionNumber") == 2);
    const JsonDoc all = w.list();
    REQUIRE(all.arraySize("editions") == 2);
    CHECK(all.arrayItem("editions", 0).getInt("editionNumber") == 1);
    CHECK(all.arrayItem("editions", 1).getInt("editionNumber") == 2);
}

TEST_CASE("Bibliography: a Tell records the work's form and bar (SP-262 Q7, T-0779)", "[bibliography][capi]") {
    Work w;
    ok(scrivi_set_project_literary(w.r(), R"({"form":"novella","bar":30000})"));
    const JsonDoc told = w.tell();
    REQUIRE(told.contains("literary"));
    CHECK(told.getSubDoc("literary").getString("form") == "novella");
    CHECK(told.getSubDoc("literary").getInt64("bar") == 30000);
    const JsonDoc got = ok(scrivi_bibliography_get_edition(w.as(), told.getString("editionID").c_str()));
    CHECK(got.getSubDoc("edition").getSubDoc("literary").getString("form") == "novella");
    // The form is not part of a telling's sameness: changing it alone makes no edition.
    ok(scrivi_set_project_literary(w.r(), R"({"form":"novel"})"));
    CHECK(ok(scrivi_bibliography_tell(w.as(), w.r())).getBool("unchanged"));
}

TEST_CASE("Bibliography: identical editions are found and collapsed to the earliest (T-0777)", "[bibliography][capi]") {
    Work w;
    const JsonDoc first = w.tell();
    const std::string a = first.getString("editionID");
    const fs::path eds = w.support / "Bibliography.inkwynworld" / "editions";
    // Two copies told before the check existed (as The River of Time's were): the same telling, later.
    auto copyAs = [&](const std::string& id, const std::string& toldAt) {
        fs::copy(eds / a, eds / id, fs::copy_options::recursive);
        std::string json = slurp(eds / (a + ".json"));
        for (const auto& [from, to] : {std::pair{a, id}, std::pair{first.getString("toldAt"), toldAt}}) {
            for (auto p = json.find(from); p != std::string::npos; p = json.find(from, p + to.size())) json.replace(p, from.size(), to);
        }
        std::ofstream(eds / (id + ".json")) << json;
    };
    copyAs("edition_b", "2999-01-01T00:00:00Z");
    copyAs("edition_c", "2999-01-02T00:00:00Z");
    CHECK(w.list().arraySize("editions") == 3);

    const JsonDoc found = ok(scrivi_bibliography_find_duplicate_editions(w.as()));
    REQUIRE(found.arraySize("duplicates") == 2);
    CHECK(found.arrayItem("duplicates", 0).getString("editionID") == "edition_b");
    CHECK(found.arrayItem("duplicates", 0).getString("sameAs") == a);
    CHECK(found.arrayItem("duplicates", 1).getString("sameAs") == a);

    // SP-314: only as much is read as tells them apart — a text of the same length but other words is still another telling.
    const std::string text = slurp(eds / "edition_b" / "text.md");
    REQUIRE_FALSE(text.empty());
    std::string other = text;
    other[0] = other[0] == 'x' ? 'y' : 'x';
    std::ofstream(eds / "edition_b" / "text.md", std::ios::binary) << other;
    CHECK_FALSE(ok(scrivi_bibliography_find_duplicate_editions(w.as())).contains("duplicates"));   // c follows b, which differs
    std::ofstream(eds / "edition_b" / "text.md", std::ios::binary) << text;

    // Only a duplicate goes, whatever is asked: the original, asked for, stays.
    const JsonDoc done = ok(scrivi_bibliography_collapse_duplicate_editions(w.as(), (R"({"editionIDs":[")" + a + R"(","edition_b"]})").c_str()));
    REQUIRE(done.arraySize("removed") == 1);
    CHECK(done.getStringArray("removed")[0] == "edition_b");
    CHECK_FALSE(fs::exists(eds / "edition_b.json"));
    CHECK_FALSE(fs::exists(eds / "edition_b"));
    CHECK(fs::exists(eds / (a + ".json")));
    ok(scrivi_bibliography_collapse_duplicate_editions(w.as(), R"({"editionIDs":["edition_c"]})"));
    CHECK(w.list().arraySize("editions") == 1);
    CHECK_FALSE(ok(scrivi_bibliography_find_duplicate_editions(w.as())).contains("duplicates"));
    CHECK(failed(scrivi_bibliography_collapse_duplicate_editions(w.as(), "not json")));
}

// ===== SP-263 (EP-063 S3b): Add a Completed Work…, Make a Working Copy, the exports =====

namespace {
std::string admitOptions(const std::string& extra = "") {
    return R"({"authors":["Kit Marlowe","Ada"])" + extra + "}";
}
}  // namespace

TEST_CASE("Bibliography: a readable work is admitted — the original kept, its text read, its authors credited (SP-263 AC1)",
          "[bibliography][capi]") {
    Work w;
    const OwnTemp temp(w.base / "tmp");
    const fs::path file = w.base / "The Far Shore.md";
    std::ofstream(file) << "# One\n\nThe tide came in, and then it went out again.\n";

    const JsonDoc preview = ok(scrivi_bibliography_admit(w.as(), file.c_str(), admitOptions(R"(,"preview":true)").c_str()));
    CHECK(preview.getString("title") == "The Far Shore");   // the file's name: it has no title page
    CHECK(preview.getString("format") == "markdown");
    CHECK(preview.getInt64("wordCount") == 10);
    CHECK(preview.getString("form") == "shortStory");
    CHECK_FALSE(preview.contains("alreadyAdmitted"));
    CHECK_FALSE(w.list().contains("editions"));   // a preview writes nothing

    const JsonDoc e = ok(scrivi_bibliography_admit(w.as(), file.c_str(), admitOptions(R"(,"subtitle":"Collected")").c_str()))
                          .getSubDoc("edition");
    CHECK(e.getString("workID").rfind("admission_", 0) == 0);
    CHECK(e.getString("subtitle") == "Collected");
    CHECK(e.getInt("editionNumber") == 1);
    CHECK(e.getSubDoc("source").getString("admittedFrom") == "The Far Shore.md");
    CHECK(e.getSubDoc("source").getString("format") == "markdown");
    CHECK(e.getSubDoc("literary").getString("form") == "shortStory");
    CHECK(e.getSubDoc("literary").getInt64("bar") == 5000);
    CHECK(slurp(e.getString("originalPath")) == slurp(file));
    const std::string text = slurp(e.getString("textPath"));
    CHECK(text.find("The Far Shore") != std::string::npos);
    CHECK(text.find("Kit Marlowe and Ada") != std::string::npos);   // the byline, from the authors given
    CHECK(text.find("The tide came in") != std::string::npos);
    REQUIRE(e.arraySize("authors") == 2);
    CHECK(e.arrayItem("authors", 0).contains("penNameID"));
    CHECK(e.arrayItem("authors", 1).contains("penNameID"));   // Ada joined the pen-name menu
    CHECK(ok(scrivi_bibliography_get_edition(w.as(), e.getString("editionID").c_str())).getString("text") == text);

    // Q5: the same file again is found, and admitted only when forced.
    const JsonDoc again = ok(scrivi_bibliography_admit(w.as(), file.c_str(), admitOptions().c_str()));
    CHECK(again.getString("alreadyAdmitted") == e.getString("editionID"));
    CHECK(w.list().arraySize("editions") == 1);
    ok(scrivi_bibliography_admit(w.as(), file.c_str(), admitOptions(R"(,"force":true)").c_str()));
    CHECK(w.list().arraySize("editions") == 2);
    CHECK(failed(scrivi_bibliography_admit(w.as(), (w.base / "missing.md").c_str(), "{}")));
    CHECK(failed(scrivi_bibliography_admit(w.as(), file.c_str(), R"({"form":"epic"})")));
    REQUIRE(fs::equivalent(fs::temp_directory_path(), temp.dir));
    CHECK(fs::is_empty(temp.dir));   // no scratch folder is left behind
}

TEST_CASE("Bibliography: a PDF is kept, not read; its original exports, its text does not (SP-263 AC1, AC5)", "[bibliography][capi]") {
    Work w;
    const fs::path file = w.base / "Old Book.pdf";
    std::ofstream(file, std::ios::binary) << "%PDF-1.4 not really";
    const JsonDoc e = ok(scrivi_bibliography_admit(w.as(), file.c_str(), admitOptions().c_str())).getSubDoc("edition");
    CHECK(e.getString("displayName") == "Old Book");
    CHECK(e.getString("textFormat") == "none");
    CHECK_FALSE(e.contains("wordCount"));
    CHECK(e.getSubDoc("literary").getString("form") == "novel");
    CHECK(e.getSubDoc("source").getString("format") == "pdf");
    CHECK(ok(scrivi_bibliography_get_edition(w.as(), e.getString("editionID").c_str())).getString("text").empty());
    const std::string id = e.getString("editionID");
    CHECK(envelope(scrivi_bibliography_export_edition(w.as(), id.c_str(), R"({"format":"markdown"})"))
              .getSubDoc("error").getString("detail") == "notReadable");
    const fs::path out = w.base / "copy.pdf";
    ok(scrivi_bibliography_export_edition(w.as(), id.c_str(), (R"({"original":true,"destPath":")" + out.string() + "\"}").c_str()));
    CHECK(slurp(out) == slurp(file));
    CHECK(envelope(scrivi_bibliography_make_working_copy(w.as(), id.c_str(), R"({"projectRootPath":"/tmp/x"})"))
              .getSubDoc("error").getString("detail") == "notReadable");
}

TEST_CASE("Bibliography: a working copy is linked, and its Tell joins the work (SP-263 AC2)", "[bibliography][capi]") {
    Work w;
    const fs::path file = w.base / "Harbour.md";
    std::ofstream(file) << "# One\n\nShips in the harbour.\n";
    const JsonDoc e = ok(scrivi_bibliography_admit(w.as(), file.c_str(), admitOptions(R"(,"title":"Harbour Lights")").c_str()))
                          .getSubDoc("edition");
    const fs::path copy = w.base / "Harbour.inkwyn";
    const JsonDoc made = ok(scrivi_bibliography_make_working_copy(
        w.as(), e.getString("editionID").c_str(),
        (R"({"projectRootPath":")" + copy.string() + R"(","identityID":"identity-001","personaID":"persona-001"})").c_str()));
    CHECK(fs::exists(copy));
    const JsonDoc listed = w.list().arrayItem("editions", 0);
    CHECK(listed.getString("workProjectID") == made.getString("projectID"));
    const JsonDoc summary = ok(scrivi_get_project_summary(copy.c_str()));
    CHECK(summary.getString("title") == "Harbour Lights");

    // The working copy's text is the admitted text: a Tell makes nothing; a change is the work's 2nd Edition.
    const JsonDoc same = ok(scrivi_bibliography_tell(w.as(), copy.c_str()));
    CHECK(same.getBool("unchanged"));
    CHECK(same.getSubDoc("edition").getString("editionID") == e.getString("editionID"));
    ok(scrivi_put_project_settings(copy.c_str(), R"({"subtitle":"Revised"})"));
    const JsonDoc second = ok(scrivi_bibliography_tell(w.as(), copy.c_str())).getSubDoc("edition");
    CHECK(second.getString("workID") == e.getString("workID"));
    CHECK(second.getInt("editionNumber") == 2);
    CHECK(failed(scrivi_bibliography_make_working_copy(
        w.as(), e.getString("editionID").c_str(),
        (R"({"projectRootPath":")" + copy.string() + R"(","identityID":"identity-001","personaID":"persona-001"})").c_str())));
}

TEST_CASE("Bibliography: an edition exports in every format from its frozen text (SP-263 AC5)", "[bibliography][capi]") {
    Work w;
    const JsonDoc e = w.tell();
    w.save("Changed after the Tell.\n");   // the export is the edition's, not the project's now
    const std::string id = e.getString("editionID");
    const JsonDoc md = ok(scrivi_bibliography_export_edition(w.as(), id.c_str(), R"({"format":"markdown"})"));
    CHECK(md.getString("text").find("stormy") != std::string::npos);
    CHECK(md.getString("text").find("Changed after") == std::string::npos);
    CHECK(md.getString("text").find("Kit Marlowe and Ada") != std::string::npos);
    const JsonDoc html = ok(scrivi_bibliography_export_edition(w.as(), id.c_str(), R"({"format":"html","document":"print"})"));
    CHECK(html.getString("text").find("<em>stormy</em>") != std::string::npos);
    const fs::path docx = w.base / "Once.docx";
    ok(scrivi_bibliography_export_edition(w.as(), id.c_str(), (R"({"format":"docx","destPath":")" + docx.string() + "\"}").c_str()));
    CHECK(fs::file_size(docx) > 0);
    const fs::path epub = w.base / "Once.epub";
    ok(scrivi_bibliography_export_edition(w.as(), id.c_str(), (R"({"format":"epub","destPath":")" + epub.string() + "\"}").c_str()));
    CHECK(fs::file_size(epub) > 0);
    // The edition's artwork is the ePub's cover (live pass, SP-263): the image, the cover-image item, and a cover page first.
    const auto part = [&](const char* name) {
        mz_zip_archive z{};
        REQUIRE(mz_zip_reader_init_file(&z, epub.c_str(), 0));
        std::size_t n = 0;
        void* p = mz_zip_reader_extract_file_to_heap(&z, name, &n, 0);
        std::string out = p ? std::string(static_cast<const char*>(p), n) : std::string{};
        mz_free(p);
        mz_zip_reader_end(&z);
        return out;
    };
    CHECK(part("OEBPS/cover.png") == "PNG-BYTES-1");
    const std::string opf = part("OEBPS/content.opf");
    CHECK(opf.find(R"(<item id="cover-image" href="cover.png" media-type="image/png" properties="cover-image"/>)") != std::string::npos);
    CHECK(opf.find("<spine>\n<itemref idref=\"cover\"/>\n<itemref idref=\"title\"/>") != std::string::npos);
    CHECK(part("OEBPS/cover.xhtml").find(R"(<img src="cover.png")") != std::string::npos);
}

TEST_CASE("Bibliography: a pen name's bibliography, oldest work first, every edition (SP-263 AC6)", "[bibliography][capi]") {
    Work w;
    const JsonDoc first = w.tell();
    ok(scrivi_put_project_settings(w.r(), R"({"subtitle":"Another Tale"})"));
    apart();
    w.tell();
    const fs::path file = w.base / "Later Story.md";
    std::ofstream(file) << "Words.\n";
    ok(scrivi_bibliography_admit(w.as(), file.c_str(), R"({"authors":["Kit Marlowe"]})"));
    const std::string kit = first.arrayItem("authors", 0).getString("penNameID");

    const JsonDoc one = ok(scrivi_bibliography_export(w.as(), (R"({"format":"markdown","penNameID":")" + kit + "\"}").c_str()));
    const std::string t = one.getString("text");
    INFO(t);
    CHECK(t.find("Bibliography") != std::string::npos);
    CHECK(t.find("by Kit Marlowe") != std::string::npos);
    CHECK(t.find("# Once Upon") < t.find("# Later Story"));   // oldest work first
    CHECK(t.find("*Another Tale*") != std::string::npos);     // the latest edition's subtitle
    CHECK(t.find("1st Edition — told ") != std::string::npos);
    CHECK(t.find("2nd Edition — told ") != std::string::npos);
    CHECK(t.find("With Ada") != std::string::npos);
    CHECK(t.find("Short Story · 1 words") != std::string::npos);

    const std::string all = ok(scrivi_bibliography_export(w.as(), R"({"format":"markdown"})")).getString("text");
    INFO(all);
    CHECK(all.find("# Kit Marlowe") < all.find("# Ada"));   // the default first
    CHECK(all.find("## Once Upon") != std::string::npos);
    CHECK(all.find("By Kit Marlowe and Ada") != std::string::npos);
    CHECK(failed(scrivi_bibliography_export(w.as(), R"({"format":"markdown","penNameID":"penname_nobody"})")));
}

// --- EP-063 S4 (SP-264, T-0785): the Hall's arrangement -----------------------------------------------------------------------

namespace {

// A tab's grid as "editionID" and "G:<name>[member,…]".
std::vector<std::string> grid(const JsonDoc& hall, std::size_t tab = 0) {
    std::vector<std::string> out;
    const JsonDoc t = hall.arrayItem("tabs", tab);
    for (std::size_t i = 0; i < t.arraySize("items"); ++i) {
        const JsonDoc item = t.arrayItem("items", i);
        if (item.contains("groupID")) {
            std::string g = "G:" + item.getString("name") + "[";
            for (const auto& m : item.getStringArray("members")) g += m + ",";
            out.push_back(g + "]");
        } else {
            out.push_back(item.getString("editionID"));
        }
    }
    return out;
}

// Three editions of the work, told in turn (each with its own subtitle): a, b, c — c the newest.
struct Told : Work {
    std::string a, b, c, tab;
    Told() {
        a = tell().getString("editionID");
        ok(scrivi_put_project_settings(r(), R"({"subtitle":"Été Revisited"})"));
        apart();
        b = tell().getString("editionID");
        ok(scrivi_put_project_settings(r(), R"({"subtitle":"Third Telling"})"));
        apart();
        c = tell().getString("editionID");
        tab = get().arrayItem("tabs", 0).getString("id");
    }
    JsonDoc get() { return ok(scrivi_hall_get(as())); }
    JsonDoc apply(const std::string& op) { return ok(scrivi_hall_apply(as(), op.c_str())); }
    std::string op(const std::string& name, const std::string& rest) {
        return R"({"op":")" + name + R"(","tab":")" + tab + "\"" + (rest.empty() ? "" : "," + rest) + "}";
    }
};

}  // namespace

TEST_CASE("Hall: tabs from the core, newest Tell first; an arrangement kept and undone exactly (SP-264 AC1)", "[hall][capi]") {
    Told w;
    const JsonDoc hall = w.get();
    CHECK(hall.arrayItem("tabs", 0).getString("name") == "Kit Marlowe");   // the default pen name first
    CHECK(hall.getString("spacing") == "balanced");
    CHECK(grid(hall) == std::vector<std::string>{w.c, w.b, w.a});
    CHECK_FALSE(fs::exists(w.support / "hall.json"));                     // reading writes nothing

    const JsonDoc moved = w.apply(w.op("reorder", R"("item":")" + w.c + R"(","index":2)"));
    CHECK(grid(moved) == std::vector<std::string>{w.b, w.a, w.c});
    CHECK(grid(w.get()) == std::vector<std::string>{w.b, w.a, w.c});      // kept
    const JsonDoc undone = w.apply(moved.getSubDoc("inverse").dump(0));
    CHECK(grid(undone) == std::vector<std::string>{w.c, w.b, w.a});
    CHECK(grid(w.apply(undone.getSubDoc("inverse").dump(0))) == std::vector<std::string>{w.b, w.a, w.c});   // the redo

    // Refusals change nothing.
    const std::string before = slurp(w.support / "hall.json");
    CHECK(failed(scrivi_hall_apply(w.as(), w.op("reorder", R"("item":")" + w.c + R"(","index":3)").c_str())));
    CHECK(failed(scrivi_hall_apply(w.as(), R"({"op":"reorder","tab":"nobody","item":"x","index":0})")));
    CHECK(failed(scrivi_hall_apply(w.as(), R"({"op":"setSpacing","spacing":"huge"})")));
    CHECK(failed(scrivi_hall_apply(w.as(), (R"({"op":"batch","ops":[)" + w.op("organize", R"("key":"told","ascending":true)") + "," +
                                           w.op("ungroup", R"("group":"none")") + "]}").c_str())));
    CHECK(slurp(w.support / "hall.json") == before);

    // Q14 and the spacing: kept, each undoable.
    const JsonDoc shown = w.apply(R"({"op":"showTab","tab":")" + w.tab + "\"}");
    CHECK(shown.getString("shownTab") == w.tab);
    CHECK(w.apply(R"({"op":"setSpacing","spacing":"spacious"})").getSubDoc("inverse").getString("spacing") == "balanced");
    CHECK(w.get().getString("spacing") == "spacious");
}

TEST_CASE("Hall: Groups — named, in the first member's place, left, dissolved, ungrouped (SP-264 AC1, Q6, Q13)", "[hall][capi]") {
    Told w;
    CHECK(failed(scrivi_hall_apply(w.as(), w.op("group", R"("name":"  ","members":[")" + w.b + "\",\"" + w.a + "\"]").c_str())));
    CHECK(failed(scrivi_hall_apply(w.as(), w.op("group", R"("name":"Pair","members":[")" + w.b + "\"]").c_str())));
    const JsonDoc grouped = w.apply(w.op("group", R"("name":" The Tale ","members":[")" + w.b + "\",\"" + w.a + "\"]"));
    CHECK(grid(grouped) == std::vector<std::string>{w.c, "G:The Tale[" + w.b + "," + w.a + ",]"});
    const std::string group = grouped.arrayItem("tabs", 0).arrayItem("items", 1).getString("groupID");
    CHECK(group.rfind("hallgroup_", 0) == 0);

    CHECK(grid(w.apply(w.op("addToGroup", R"("group":")" + group + R"(","edition":")" + w.c + R"(","index":0)"))) ==
          std::vector<std::string>{"G:The Tale[" + w.c + "," + w.b + "," + w.a + ",]"});
    CHECK(grid(w.apply(w.op("renameGroup", R"("group":")" + group + R"(","name":"Tellings")"))) ==
          std::vector<std::string>{"G:Tellings[" + w.c + "," + w.b + "," + w.a + ",]"});
    const JsonDoc left = w.apply(w.op("removeFromGroup", R"("edition":")" + w.c + R"(","index":1)"));
    CHECK(grid(left) == std::vector<std::string>{"G:Tellings[" + w.b + "," + w.a + ",]", w.c});
    // Q13: a Group of one is its member, in its place.
    CHECK(grid(w.apply(w.op("removeFromGroup", R"("edition":")" + w.a + R"(","index":0)"))) ==
          std::vector<std::string>{w.a, w.b, w.c});
    const JsonDoc again = w.apply(w.op("group", R"("name":"Again","members":[")" + w.c + "\",\"" + w.a + "\"]"));
    CHECK(grid(again) == std::vector<std::string>{w.b, "G:Again[" + w.c + "," + w.a + ",]"});   // in c's place
    const std::string g2 = again.arrayItem("tabs", 0).arrayItem("items", 1).getString("groupID");
    CHECK(grid(w.apply(w.op("ungroup", R"("group":")" + g2 + "\""))) == std::vector<std::string>{w.b, w.c, w.a});
}

TEST_CASE("Hall: Organize… by told, title, form, length; a Group by its first member (SP-264 AC1, Q9)", "[hall][capi]") {
    Told w;
    CHECK(grid(w.apply(w.op("organize", R"("key":"told","ascending":true)"))) == std::vector<std::string>{w.a, w.b, w.c});
    CHECK(grid(w.apply(w.op("organize", R"("key":"told","ascending":false)"))) == std::vector<std::string>{w.c, w.b, w.a});
    w.apply(w.op("group", R"("name":"Old","members":[")" + w.a + "\",\"" + w.c + "\"]"));
    const auto byTold = grid(w.apply(w.op("organize", R"("key":"told","ascending":true)")));
    CHECK(byTold == std::vector<std::string>{"G:Old[" + w.a + "," + w.c + ",]", w.b});   // the Group sorts as `a`, its order kept
    for (const char* key : {"title", "form", "length"}) {
        CHECK(w.get().arrayItem("tabs", 0).arraySize("items") == 2);
        ok(scrivi_hall_apply(w.as(), w.op("organize", std::string(R"("key":")") + key + R"(","ascending":true)").c_str()));
    }
    CHECK(failed(scrivi_hall_apply(w.as(), w.op("organize", R"("key":"colour","ascending":true)").c_str())));
}

TEST_CASE("Hall: Organize… groups each work's editions, newest first; the writer's Groups kept, a work's own joined (SP-281 Q9)",
          "[hall][capi]") {
    const auto admitted = [](Told& w) {
        apart();
        const fs::path file = w.base / "The Far Shore.md";
        std::ofstream(file) << "# One\n\nThe tide came in.\n";
        return ok(scrivi_bibliography_admit(w.as(), file.c_str(), admitOptions().c_str())).getSubDoc("edition").getString("editionID");
    };
    SECTION("three editions of one work become one Group; an admitted work, its own work, stays alone") {
        Told w;
        const std::string d = admitted(w);
        CHECK(grid(w.get()) == std::vector<std::string>{d, w.c, w.b, w.a});
        const JsonDoc done = w.apply(w.op("organize", R"("key":"told","ascending":true,"groupEditions":true)"));
        CHECK(grid(done) == std::vector<std::string>{"G:Once Upon[" + w.c + "," + w.b + "," + w.a + ",]", d});   // sorted as c
        // one Undo: the grid as it was
        CHECK(grid(w.apply(done.getSubDoc("inverse").dump(0))) == std::vector<std::string>{d, w.c, w.b, w.a});
        // without the option, nothing is grouped
        CHECK(grid(w.apply(w.op("organize", R"("key":"told","ascending":false)"))) == std::vector<std::string>{d, w.c, w.b, w.a});
    }
    SECTION("an edition the writer grouped with another work stays; the rest of its work is grouped") {
        Told w;
        const std::string d = admitted(w);
        w.apply(w.op("group", R"("name":"Mixed","members":[")" + w.b + "\",\"" + d + "\"]"));
        const JsonDoc done = w.apply(w.op("organize", R"("key":"told","ascending":false,"groupEditions":true)"));
        CHECK(grid(done) == std::vector<std::string>{"G:Once Upon[" + w.c + "," + w.a + ",]", "G:Mixed[" + w.b + "," + d + ",]"});
    }
    SECTION("a Group of one work's editions is that work's: its loose editions join it, newest first; its name kept") {
        Told w;
        w.apply(w.op("group", R"("name":"Mine","members":[")" + w.a + "\",\"" + w.b + "\"]"));
        const JsonDoc done = w.apply(w.op("organize", R"("key":"title","ascending":true,"groupEditions":true)"));
        CHECK(grid(done) == std::vector<std::string>{"G:Mine[" + w.c + "," + w.b + "," + w.a + ",]"});
        // asked again, nothing changes
        CHECK(grid(w.apply(w.op("organize", R"("key":"title","ascending":true,"groupEditions":true)"))) == grid(done));
    }
}

TEST_CASE("Hall: a tab remembers how it was organized; the order stands for a new Tell; by hand it is Manual (SP-281 Q10–Q13)",
          "[hall][capi]") {
    Told w;
    const auto how = [](const JsonDoc& h) {
        const JsonDoc t = h.arrayItem("tabs", 0);
        return t.getString("order") + (t.getBool("ascending") ? "+" : "-") + (t.getBool("groupEditions") ? "G" : "");
    };
    const auto tellAgain = [&](const char* subtitle) {
        ok(scrivi_put_project_settings(w.r(), (std::string(R"({"subtitle":")") + subtitle + "\"}").c_str()));
        apart();
        return w.tell().getString("editionID");
    };
    CHECK(how(w.get()) == "manual-");
    const JsonDoc sorted = w.apply(w.op("organize", R"("key":"told","ascending":true)"));
    CHECK(how(sorted) == "told+");
    CHECK(how(w.get()) == "told+");                                          // Q10: kept in hall.json
    // Q12: the order stands — the new edition lands last, oldest first, not at the front.
    const std::string d = tellAgain("Fourth");
    CHECK(grid(w.get()) == std::vector<std::string>{w.a, w.b, w.c, d});
    // Q11: by hand it is Manual; Q13: one Undo puts back the order AND "told".
    const JsonDoc moved = w.apply(w.op("reorder", R"("item":")" + d + R"(","index":0)"));
    CHECK(how(moved) == "manual+");
    const JsonDoc undone = w.apply(moved.getSubDoc("inverse").dump(0));
    CHECK(how(undone) == "told+");
    CHECK(grid(undone) == std::vector<std::string>{w.a, w.b, w.c, d});
    // Q11: Manual keeps the order; with the checkbox each work's editions gather where the first stood, newest first.
    const JsonDoc gathered = w.apply(w.op("organize", R"("key":"manual","ascending":false,"groupEditions":true)"));
    CHECK(how(gathered) == "manual-G");
    CHECK(grid(gathered) == std::vector<std::string>{"G:Once Upon[" + d + "," + w.c + "," + w.b + "," + w.a + ",]"});
    const std::string group = gathered.arrayItem("tabs", 0).arrayItem("items", 0).getString("groupID");
    CHECK(how(w.apply(w.op("renameGroup", R"("group":")" + group + R"(","name":"Tellings")"))) == "manual-G");   // not an arrangement
    // Q12: a new Tell joins its work's Group, on top.
    const std::string e = tellAgain("Fifth");
    CHECK(grid(w.get()) == std::vector<std::string>{"G:Tellings[" + e + "," + d + "," + w.c + "," + w.b + "," + w.a + ",]"});
    // Taken apart by hand: Manual, the checkbox off, and the next Tell stays loose at the front.
    CHECK(how(w.apply(w.op("ungroup", R"("group":")" + group + "\""))) == "manual-");
    const std::string f = tellAgain("Sixth");
    CHECK(grid(w.get()).front() == f);
    CHECK(failed(scrivi_hall_apply(w.as(), w.op("organize", R"("key":"colour")").c_str())));
}

TEST_CASE("Hall: a Group a new Tell makes is named for its newest edition, the same on every read (SP-281 Q12)", "[hall][capi]") {
    Told w;
    // c never arranged; the checkbox on: c gathers its work's loose editions.
    const JsonDoc h = w.apply(w.op("restoreTab", R"("state":{"items":[")" + w.b + "\",\"" + w.a + R"("],"order":"manual","groupEditions":true})"));
    CHECK(grid(h) == std::vector<std::string>{"G:Once Upon[" + w.c + "," + w.b + "," + w.a + ",]"});
    CHECK(h.arrayItem("tabs", 0).arrayItem("items", 0).getString("groupID") == "hallgroup_" + w.c);
    CHECK(grid(w.get()) == grid(h));
}

TEST_CASE("Hall: Find… matches every word, ignoring case and accents, in grid order (SP-264 AC2, Q10)", "[hall][capi]") {
    Told w;
    const auto find = [&](const char* q) { return ok(scrivi_hall_find(w.as(), w.tab.c_str(), q)).getStringArray("editionIDs"); };
    CHECK(find("ete") == std::vector<std::string>{w.b});                       // "Été", folded
    CHECK(find("ÉTÉ revisited") == std::vector<std::string>{w.b});
    CHECK(find("once") == std::vector<std::string>{w.c, w.b, w.a});            // the title, every edition
    CHECK(find("ada third") == std::vector<std::string>{w.c});                 // a credited name and the subtitle
    const std::string year = ok(scrivi_bibliography_get_edition(w.as(), w.a.c_str())).getSubDoc("edition").getString("toldAt").substr(0, 4);
    REQUIRE(year.size() == 4);                                                 // never a fixed year: it is today's
    CHECK(find(year.c_str()).size() == 3);                                     // the year told
    CHECK(find("   ").empty());
    CHECK(find("ete nowhere").empty());
    CHECK(failed(scrivi_hall_find(w.as(), "nobody", "once")));
    CHECK(scrivi::hall::foldForSearch("ÀÉÎÕÜ Çß Łódź") == "aeiou cs lodz");
}

TEST_CASE("Hall: withdraw hides an edition from every tab and Find; its inverse restores the arrangement exactly (SP-294 Q2)",
          "[hall][capi][SP-294]") {
    Told w;
    w.apply(w.op("group", R"("name":"Pair","members":[")" + w.b + "\",\"" + w.a + "\"]"));
    const std::string before = slurp(w.support / "hall.json");
    const auto arranged = grid(w.get());

    const JsonDoc out = w.apply(R"({"op":"withdraw","edition":")" + w.b + "\"}");
    CHECK(grid(out) == std::vector<std::string>{w.c, w.a});                 // the Group of one is its member
    CHECK(out.getStringArray("withdrawn") == std::vector<std::string>{w.b});
    CHECK(ok(scrivi_hall_find(w.as(), w.tab.c_str(), "ete")).getStringArray("editionIDs").empty());
    CHECK(failed(scrivi_hall_apply(w.as(), (R"({"op":"withdraw","edition":")" + w.b + "\"}").c_str())));   // already
    CHECK(failed(scrivi_hall_apply(w.as(), R"({"op":"withdraw","edition":"nobody"})")));

    const JsonDoc back = w.apply(out.getSubDoc("inverse").dump(0));
    CHECK(grid(back) == arranged);                                           // the Group and its order, exactly
    CHECK_FALSE(back.contains("withdrawn"));
    CHECK(slurp(w.support / "hall.json") == before);
    CHECK(grid(w.apply(back.getSubDoc("inverse").dump(0))) == std::vector<std::string>{w.c, w.a});   // the redo

    // A bare unwithdraw brings it back at the front; the edition itself was never touched.
    const JsonDoc bare = w.apply(R"({"op":"unwithdraw","edition":")" + w.b + "\"}");
    CHECK(grid(bare).front() == w.b);
    CHECK(failed(scrivi_hall_apply(w.as(), (R"({"op":"unwithdraw","edition":")" + w.b + "\"}").c_str())));
}

TEST_CASE("Hall: an edition gone is forgotten; a damaged hall.json is reported, never overwritten (SP-264 AC1, Q13)", "[hall][capi]") {
    Told w;
    const std::string stale = std::string(R"({"schema":"scrivi.hall.v1","shownTab":"","spacing":"compact","tabs":{")") + w.tab +
        R"(":{"items":["hallgroup_x","edition_gone",")" + w.a + R"("],"groups":[{"groupID":"hallgroup_x","name":"X","members":["edition_gone",")" +
        w.b + R"("]}]}}})";
    std::ofstream(w.support / "hall.json") << stale;
    CHECK(grid(w.get()) == std::vector<std::string>{w.c, w.b, w.a});   // c never arranged: at the front; X of one is b
    std::ofstream(w.support / "hall.json") << "{ not json";
    CHECK(failed(scrivi_hall_get(w.as())));
    CHECK(failed(scrivi_hall_apply(w.as(), R"({"op":"setSpacing","spacing":"compact"})")));
    CHECK(slurp(w.support / "hall.json") == "{ not json");
    std::ofstream(w.support / "hall.json") << R"({"schema":"scrivi.hall.v2"})";
    CHECK(failed(scrivi_hall_get(w.as())));
}

TEST_CASE("Hall: a tab per pen name — by ID after a rename, by trimmed name without one; Uncredited last, only when needed (SP-264, SP-261 Q1–Q2)",
          "[hall][capi]") {
    Told w;
    const JsonDoc menu = ok(scrivi_get_pen_names(w.as()));
    const std::string kit = menu.arrayItem("entries", 0).getString("id"), ada = menu.arrayItem("entries", 2).getString("id");
    const auto names = [&] {
        std::vector<std::string> out;
        const JsonDoc h = w.get();
        for (std::size_t i = 0; i < h.arraySize("tabs"); ++i) out.push_back(h.arrayItem("tabs", i).getString("name"));
        return out;
    };
    CHECK(names() == std::vector<std::string>{"Kit Marlowe", "J. R. Gustafson", "Ada"});   // no Uncredited while none is
    CHECK(grid(w.get(), 2) == std::vector<std::string>{w.c, w.b, w.a});                     // coauthored: in both tabs

    // Rewrites an edition's credit on disk: `id`'s pen-name ID dropped and the author renamed (as an edition told before IDs).
    const auto uncredit = [&](const std::string& edition, const std::string& id, const std::string& from, const std::string& to) {
        const fs::path p = w.support / "Bibliography.inkwynworld" / "editions" / (edition + ".json");
        std::string text = slurp(p);
        text = std::regex_replace(text, std::regex(R"(,\s*"penNameID"\s*:\s*")" + id + "\""), "");
        text = std::regex_replace(text, std::regex(R"("displayName"\s*:\s*")" + from + "\""), "\"displayName\": \"" + to + "\"");
        REQUIRE(text.find(id) == std::string::npos);
        std::ofstream(p, std::ios::binary | std::ios::trunc) << text;
    };
    uncredit(w.b, ada, "Ada", " Ada ");          // no ID: joins the pen name of the same (trimmed) name
    uncredit(w.c, ada, "Ada", "Someone");        // c credits no pen name at all
    uncredit(w.c, kit, "Kit Marlowe", "Nobody");
    ok(scrivi_rename_pen_name(w.as(), kit.c_str(), "Christopher"));   // b and a still credit Kit by ID

    CHECK(names() == std::vector<std::string>{"Christopher", "J. R. Gustafson", "Ada", "Uncredited"});
    CHECK(grid(w.get(), 0) == std::vector<std::string>{w.b, w.a});
    CHECK(grid(w.get(), 1).empty());
    CHECK(grid(w.get(), 2) == std::vector<std::string>{w.b, w.a});
    CHECK(grid(w.get(), 3) == std::vector<std::string>{w.c});
    CHECK(w.get().arrayItem("tabs", 3).getString("id") == "uncredited");
}

TEST_CASE("Hall: a credit whose pen name is gone from the menu meets it again by name (I-0409)", "[hall][capi]") {
    Told w;
    const JsonDoc menu = ok(scrivi_get_pen_names(w.as()));
    const std::string ada = menu.arrayItem("entries", 2).getString("id"), def = menu.getString("default");
    // The bug: a rename by a whole-list save dropped Ada's ID; Ada came back as a NEW pen name, its old credits orphaned.
    ok(scrivi_put_pen_names(w.as(), (R"({"penNames":["Kit Marlowe","J. R. Gustafson"],"default":")" + def + "\"}").c_str()));
    ok(scrivi_put_pen_names(w.as(), (R"({"penNames":["Kit Marlowe","J. R. Gustafson","Ada"],"default":")" + def + "\"}").c_str()));
    const JsonDoc after = ok(scrivi_get_pen_names(w.as()));
    REQUIRE(after.arrayItem("entries", 2).getString("id") != ada);
    const JsonDoc h = w.get();
    CHECK(h.arraySize("tabs") == 3);                                          // no Uncredited: the orphans found Ada
    CHECK(h.arrayItem("tabs", 2).getString("name") == "Ada");
    CHECK(grid(h, 2) == std::vector<std::string>{w.c, w.b, w.a});
}

TEST_CASE("Hall: a Group's featured edition — set, kept, handed to its neighbour, undone (SP-269 AC1, Q7, Q8)", "[hall][capi]") {
    Told w;
    const JsonDoc grouped = w.apply(w.op("group", R"("name":"Three","members":[")" + w.a + "\",\"" + w.b + "\"]"));
    const std::string g = grouped.arrayItem("tabs", 0).arrayItem("items", 1).getString("groupID");
    w.apply(w.op("addToGroup", R"("group":")" + g + R"(","edition":")" + w.c + "\""));   // [a, b, c]
    const auto featured = [&] { return w.get().arrayItem("tabs", 0).arrayItem("items", 0).getString("featured"); };
    CHECK(featured().empty());                                                       // none yet: the first is in front

    CHECK(failed(scrivi_hall_apply(w.as(), w.op("setFeatured", R"("group":")" + g + R"(","edition":"edition_none")").c_str())));
    CHECK(failed(scrivi_hall_apply(w.as(), w.op("setFeatured", R"("group":"none","edition":")" + w.b + "\"").c_str())));
    const JsonDoc set = w.apply(w.op("setFeatured", R"("group":")" + g + R"(","edition":")" + w.b + "\""));
    CHECK(featured() == w.b);
    CHECK(slurp(w.support / "hall.json").find(R"("featured": ")" + w.b) != std::string::npos);   // kept
    w.apply(set.getSubDoc("inverse").dump(0));
    CHECK(featured().empty());
    w.apply(w.op("setFeatured", R"("group":")" + g + R"(","edition":")" + w.b + "\""));

    // Q7: b leaves — the next (c) takes the front; Undo puts b back in front.
    const JsonDoc left = w.apply(w.op("removeFromGroup", R"("edition":")" + w.b + R"(","index":0)"));
    CHECK(featured() == "");   // index 0 is now b itself
    CHECK(w.get().arrayItem("tabs", 0).arrayItem("items", 1).getString("featured") == w.c);
    w.apply(left.getSubDoc("inverse").dump(0));
    CHECK(featured() == w.b);
    // The last member leaves: the previous takes the front.
    w.apply(w.op("setFeatured", R"("group":")" + g + R"(","edition":")" + w.c + "\""));
    w.apply(w.op("removeFromGroup", R"("edition":")" + w.c + R"(","index":0)"));
    CHECK(w.get().arrayItem("tabs", 0).arrayItem("items", 1).getString("featured") == w.b);
    CHECK(scrivi::hall::refeatured("x", {"w", "x"}, {"w"}) == "w");
    CHECK(scrivi::hall::refeatured("x", {"x"}, {}).empty());
}

// ===== SP-277 (T-0841): the Hall's folder ============================================================================

namespace {
std::string detail(const char* raw) { return envelope(raw).getSubDoc("error").getString("detail"); }
std::string folderOpt(const fs::path& p) { return R"({"folder":")" + p.string() + "\"}"; }
}  // namespace

TEST_CASE("Hall folder: adopting one carries the names and arrangement; the copy adds, never removes; a second device shares it (AC1, AC3)", "[hall][capi]") {
    Told w;
    const fs::path shared = w.base / "shared", other = w.base / "other";
    fs::create_directories(shared);
    fs::create_directories(other);
    const JsonDoc none = ok(scrivi_hall_folder_get(w.as()));
    CHECK(none.getString("folder").empty());
    CHECK_FALSE(none.getBool("asked"));
    CHECK(none.getBool("available"));
    w.apply(w.op("reorder", R"("item":")" + w.c + R"(","index":2)"));          // [b, a, c]
    const JsonDoc before = ok(scrivi_get_pen_names(w.as()));

    const JsonDoc set = ok(scrivi_hall_folder_set(w.as(), folderOpt(shared).c_str()));
    CHECK(set.getString("folder") == shared.string());
    CHECK(set.getBool("asked"));
    CHECK(set.getInt("editionsToCopy") == 3);
    CHECK(ok(scrivi_get_pen_names(w.as())).dump() == before.dump());          // Q4: an empty folder takes the device's, IDs and all
    CHECK(fs::exists(shared / "hall.json"));                                  // Q5: and its arrangement
    CHECK(grid(w.get()).empty());                                             // the folder's Hall: nothing told there yet

    CHECK(ok(scrivi_hall_folder_copy_in(w.as())).getInt("copied") == 3);
    CHECK(grid(w.get()) == std::vector<std::string>{w.b, w.a, w.c});
    CHECK(fs::exists(w.support / "Bibliography.inkwynworld" / "editions" / (w.a + ".json")));   // never removed from the device
    CHECK(fs::exists(shared / "Bibliography.inkwynworld" / "editions" / w.a / "text.md"));
    const JsonDoc listed = ok(scrivi_bibliography_list_editions(w.as()));
    CHECK(listed.getString("worldPath") == (shared / "Bibliography.inkwynworld").string());
    CHECK(listed.arrayItem("editions", 0).getString("worldID") == listed.getString("worldID"));   // re-homed in the folder's World
    CHECK(ok(scrivi_hall_folder_copy_in(w.as())).getInt("copied") == 0);

    // A second device, with its own names: a shared name keeps the folder's ID, its own is added, the folder's default stays.
    ok(scrivi_put_pen_names(other.c_str(), R"({"penNames":["Other Name","Kit Marlowe"],"default":"Other Name"})"));
    CHECK(ok(scrivi_hall_folder_set(other.c_str(), folderOpt(shared).c_str())).getInt("editionsToCopy") == 0);
    const JsonDoc merged = ok(scrivi_get_pen_names(other.c_str()));
    CHECK(merged.getStringArray("penNames") == std::vector<std::string>{"Kit Marlowe", "J. R. Gustafson", "Ada", "Other Name"});
    CHECK(merged.getString("default") == before.getString("default"));
    CHECK(merged.arrayItem("entries", 0).getString("id") == before.arrayItem("entries", 0).getString("id"));
    const JsonDoc there = ok(scrivi_hall_get(other.c_str()));
    CHECK(there.arrayItem("tabs", 0).getString("id") == w.tab);              // one Hall
    CHECK(grid(there) == std::vector<std::string>{w.b, w.a, w.c});

    // The tab last shown is each device's own; a rename on one is seen on the other.
    const std::string ada = there.arrayItem("tabs", 2).getString("id");
    ok(scrivi_hall_apply(other.c_str(), (R"({"op":"showTab","tab":")" + ada + "\"}").c_str()));
    CHECK(ok(scrivi_hall_get(other.c_str())).getString("shownTab") == ada);
    CHECK(w.get().getString("shownTab") != ada);
    ok(scrivi_rename_pen_name(other.c_str(), ada.c_str(), "Ada L."));
    CHECK(ok(scrivi_get_pen_names(w.as())).getStringArray("penNames")[2] == "Ada L.");
    CHECK(slurp(w.support / "pen-names.json").find("Ada L.") != std::string::npos);   // Q3: the device's copy kept fresh
}

TEST_CASE("Hall folder: one that is not there refuses with the reason and creates nothing; pen names fall back (AC2)", "[hall][capi]") {
    Told w;
    const fs::path shared = w.base / "shared";
    fs::create_directories(shared);
    CHECK(detail(scrivi_hall_folder_set(w.as(), folderOpt(w.base / "nowhere").c_str())) == "hallFolderUnavailable");
    CHECK_FALSE(fs::exists(w.support / "hall-folder.json"));
    ok(scrivi_hall_folder_set(w.as(), folderOpt(shared).c_str()));
    ok(scrivi_hall_folder_copy_in(w.as()));
    fs::remove_all(shared);   // unmounted

    CHECK_FALSE(ok(scrivi_hall_folder_get(w.as())).getBool("available"));
    CHECK(ok(scrivi_get_pen_names(w.as())).arraySize("penNames") == 3);     // the device's last copy
    CHECK(detail(scrivi_put_pen_names(w.as(), R"({"penNames":["Kit Marlowe"]})")) == "hallFolderUnavailable");
    CHECK(detail(scrivi_rename_pen_name(w.as(), "penname_x", "Y")) == "hallFolderUnavailable");
    CHECK(detail(scrivi_hall_get(w.as())) == "hallFolderUnavailable");
    CHECK(detail(scrivi_hall_apply(w.as(), w.op("reorder", R"("item":")" + w.c + R"(","index":2)").c_str())) == "hallFolderUnavailable");
    CHECK(detail(scrivi_bibliography_tell(w.as(), w.r())) == "hallFolderUnavailable");
    CHECK(detail(scrivi_bibliography_list_editions(w.as())) == "hallFolderUnavailable");
    CHECK(detail(scrivi_hall_folder_copy_in(w.as())) == "hallFolderUnavailable");
    CHECK_FALSE(fs::exists(shared));                                          // nothing made in its place

    ok(scrivi_hall_folder_set(w.as(), R"({"folder":""})"));                  // Use This Device: the device's Hall, as it was
    CHECK(grid(w.get()) == std::vector<std::string>{w.c, w.b, w.a});
    CHECK(ok(scrivi_hall_folder_get(w.as())).getBool("asked"));
}
