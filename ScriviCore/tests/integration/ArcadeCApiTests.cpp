// EP-064 S1 (SP-267, T-0797–T-0799): the Arcade World, collected works, covers, metadata History, Collections.
#include <catch2/catch_test_macros.hpp>
#include "scrivi/scrivi.h"
#include "util/Json.hpp"
#include <miniz.h>
#include <algorithm>
#include <atomic>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <unistd.h>
#include <utility>
#include <vector>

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

std::string zip(const std::vector<std::pair<std::string, std::string>>& parts) {
    mz_zip_archive z{};
    REQUIRE(mz_zip_writer_init_heap(&z, 0, 0));
    for (const auto& [name, data] : parts)
        REQUIRE(mz_zip_writer_add_mem(&z, name.c_str(), data.data(), data.size(), MZ_DEFAULT_LEVEL));
    void* buf = nullptr;
    std::size_t len = 0;
    REQUIRE(mz_zip_writer_finalize_heap_archive(&z, &buf, &len));
    std::string out(static_cast<const char*>(buf), len);
    z.m_pFree(z.m_pAlloc_opaque, buf);
    mz_zip_writer_end(&z);
    return out;
}

// A PNG's signature and IHDR, enough for its size; a JPEG's SOI, an APP0, then SOF0.
std::string png(int w, int h) {
    std::string s("\x89PNG\r\n\x1a\n\0\0\0\x0dIHDR", 16);
    for (int v : {w, h}) for (int shift : {24, 16, 8, 0}) s += static_cast<char>((v >> shift) & 0xFF);
    return s + std::string(5, '\0');
}
std::string jpeg(int w, int h) {
    std::string s("\xFF\xD8\xFF\xE0\x00\x04\x00\x00\xFF\xC0\x00\x11\x08", 13);
    for (int v : {h, w}) { s += static_cast<char>(v >> 8); s += static_cast<char>(v & 0xFF); }
    return s + std::string(10, '\0');
}

const char* const kContainer = R"(<?xml version="1.0"?><container xmlns="urn:oasis:names:tc:opendocument:xmlns:container"><rootfiles>)"
                               R"(<rootfile full-path="OEBPS/content.opf" media-type="application/oebps-package+xml"/></rootfiles></container>)";

std::string opf(const std::string& metadata, const std::string& manifest) {
    return R"(<?xml version="1.0"?><package xmlns="http://www.idpf.org/2007/opf" version="3.0" xmlns:opf="http://www.idpf.org/2007/opf">)"
           R"(<metadata xmlns:dc="http://purl.org/dc/elements/1.1/">)" + metadata + "</metadata><manifest>" + manifest +
           "</manifest></package>";
}

// EPUB 3: a cover-image JPEG, roles by refines, an ISBN.
std::string epub3(const std::vector<std::pair<std::string, std::string>>& extra = {}) {
    std::vector<std::pair<std::string, std::string>> parts{
        {"mimetype", "application/epub+zip"},
        {"META-INF/container.xml", kContainer},
        {"OEBPS/content.opf",
         opf(R"(<dc:title id="t">The Long Road</dc:title><dc:title id="s">A Journey</dc:title>)"
             R"(<meta refines="#t" property="title-type">main</meta><meta refines="#s" property="title-type">subtitle</meta>)"
             R"(<dc:creator id="c1">Ann Author</dc:creator><meta refines="#c1" property="role" scheme="marc:relators">aut</meta>)"
             R"(<dc:contributor id="c2">Tom Translator</dc:contributor><meta refines="#c2" property="role">trl</meta>)"
             R"(<dc:publisher>Small Press</dc:publisher><dc:date>2019-04</dc:date>)"
             R"(<dc:identifier id="id">urn:isbn:9780306406157</dc:identifier><dc:language>en</dc:language>)"
             R"(<dc:subject>Travel</dc:subject><dc:subject>Memoir</dc:subject>)",
             R"(<item id="cov" href="images/cover.jpg" media-type="image/jpeg" properties="cover-image"/>)")},
        {"OEBPS/images/cover.jpg", jpeg(300, 450)}};
    for (const auto& e : extra) parts.push_back(e);
    return zip(parts);
}

// EPUB 2: `<meta name="cover">` naming a PNG, an opf:role creator, no publisher or date.
std::string epub2() {
    return zip({{"mimetype", "application/epub+zip"},
                {"META-INF/container.xml", kContainer},
                {"OEBPS/content.opf",
                 opf(R"(<dc:title>Old Tales</dc:title><dc:creator opf:role="aut">Bea Bard</dc:creator><meta name="cover" content="c"/>)",
                     R"(<item id="c" href="cover.png" media-type="image/png"/>)")},
                {"OEBPS/cover.png", png(200, 320)}});
}

const char* const kW = "http://schemas.openxmlformats.org/wordprocessingml/2006/main";

std::string docx() {
    return zip({{"[Content_Types].xml", "<?xml version=\"1.0\"?><Types/>"},
                {"word/document.xml", std::string("<?xml version=\"1.0\" encoding=\"UTF-8\"?><w:document xmlns:w=\"") + kW +
                                          "\"><w:body><w:p><w:r><w:t>Some words here.</w:t></w:r></w:p></w:body></w:document>"},
                {"docProps/core.xml",
                 R"(<cp:coreProperties xmlns:cp="http://schemas.openxmlformats.org/package/2006/metadata/core-properties")"
                 R"( xmlns:dc="http://purl.org/dc/elements/1.1/"><dc:title>Field Notes</dc:title><dc:creator>Cy Writer</dc:creator>)"
                 R"(<dc:subject>Birds</dc:subject><cp:keywords>owls; hawks</cp:keywords></cp:coreProperties>)"}});
}

struct Arcade {
    fs::path base, support;
    Arcade() {
        static std::atomic<int> n{0};
        base = fs::temp_directory_path() / ("scrivi-arcade-" + std::to_string(::getpid()) + "-" + std::to_string(n.fetch_add(1)));
        fs::remove_all(base);
        support = base / "support";
        fs::create_directories(support);
    }
    ~Arcade() { std::error_code ec; fs::remove_all(base, ec); }
    [[nodiscard]] const char* as() const { return support.c_str(); }
    [[nodiscard]] fs::path pkg() const { return support / "Arcade.inkwynworld"; }
    fs::path file(const std::string& name, const std::string& bytes) const {
        const fs::path p = base / name;
        std::ofstream(p, std::ios::binary) << bytes;
        return p;
    }
    JsonDoc admit(const fs::path& p, const std::string& options = "{}") const {
        return ok(scrivi_arcade_admit(as(), p.c_str(), options.c_str())).getSubDoc("work");
    }
    JsonDoc history(const std::string& id) const { return ok(scrivi_arcade_history(as(), id.c_str())); }
    JsonDoc apply(const std::string& op) const { return ok(scrivi_arcade_collection_apply(as(), op.c_str())); }
};

std::vector<std::string> members(const JsonDoc& collections, const std::string& id) {
    for (std::size_t i = 0; i < collections.arraySize("collections"); ++i) {
        const auto c = collections.arrayItem("collections", i);
        if (c.getString("collectionID") == id) return c.getStringArray("members");
    }
    return {};
}

}  // namespace

TEST_CASE("Arcade: the World is made on first use, apart from the Bibliography's, and found again (SP-267 AC1)", "[arcade][capi]") {
    Arcade a;
    const JsonDoc first = ok(scrivi_arcade_list(a.as()));
    CHECK(first.arraySize("works") == 0);
    CHECK(fs::exists(a.pkg() / "world.json"));
    CHECK_FALSE(fs::exists(a.support / "Bibliography.inkwynworld"));
    const auto world = slurp(a.pkg() / "world.json");
    ok(scrivi_arcade_list(a.as()));
    CHECK(slurp(a.pkg() / "world.json") == world);
}

TEST_CASE("Arcade: collected, collection and mark are derived, world-scoped, Arcade-home kinds (SP-267 AC2)", "[arcade][capi]") {
    const JsonDoc kinds = ok(scrivi_list_object_kinds());
    int arcade = 0;
    for (std::size_t i = 0; i < kinds.arraySize("kinds"); ++i) {
        const JsonDoc k = kinds.arrayItem("kinds", i);
        const std::string kind = k.getString("kind"), home = k.getString("home");
        if (kind == "collected" || kind == "collection" || kind == "mark") {
            ++arcade;
            CHECK(home == "arcade");
            CHECK(k.getBool("isWorldScoped"));
            CHECK_FALSE(k.getBool("bibliographyOnly"));
        } else if (kind == "edition") {
            CHECK(home == "bibliography");
        } else if (kind == "trunkEntry" || kind == "mosaic") {   // SP-294 Q3, SP-300: the Trunk World's (TrunkCApiTests)
            CHECK(home == "trunk");
        } else {
            CHECK(home == "any");
        }
    }
    CHECK(arcade == 3);

    // An ordinary world neither makes their folders nor accepts them through the generic endpoints.
    Arcade a;
    const fs::path root = a.base / "W.inkwyn";
    ok(scrivi_create_project(root.c_str(), a.as(), "W", "w", "identity-001", "persona-001", "Kit"));
    const JsonDoc world = ok(scrivi_create_world(root.c_str(), (a.base / "E.inkwynworld").c_str(), "E", ""));
    CHECK(failed(scrivi_create_object(root.c_str(), "collected", "X", "x", "identity-001", "persona-001", "T",
                                      world.getString("worldID").c_str())));
    for (const char* dir : {"collected", "collections", "marks", "editions"}) CHECK_FALSE(fs::exists(a.base / "E.inkwynworld" / dir));
    scrivi_free(scrivi_close_project(root.c_str()));
}

TEST_CASE("Arcade: an EPUB 3 — kept byte-identical, its metadata read, its own cover at its size (SP-267 AC3, AC4)", "[arcade][capi]") {
    Arcade a;
    const fs::path file = a.file("road.epub", epub3());
    const JsonDoc w = a.admit(file);
    CHECK(w.getString("title") == "The Long Road");
    CHECK(w.getString("subtitle") == "A Journey");
    CHECK(w.getString("publisher") == "Small Press");
    CHECK(w.getString("published") == "2019-04");
    CHECK(w.getString("language") == "en");
    CHECK(w.getStringArray("subjects") == std::vector<std::string>{"Travel", "Memoir"});
    REQUIRE(w.arraySize("contributors") == 2);
    CHECK(w.arrayItem("contributors", 0).getString("name") == "Ann Author");
    CHECK(w.arrayItem("contributors", 0).getString("role") == "author");
    CHECK(w.arrayItem("contributors", 1).getString("role") == "translator");
    REQUIRE(w.arraySize("identifiers") == 1);
    CHECK(w.arrayItem("identifiers", 0).getString("scheme") == "isbn");
    CHECK(w.arrayItem("identifiers", 0).getString("value") == "9780306406157");
    CHECK_FALSE(w.contains("editionStatement"));   // never guessed
    CHECK_FALSE(w.contains("wordCount"));
    CHECK(w.getString("format") == "epub");
    CHECK(w.getString("textFormat") == "none");
    CHECK_FALSE(w.getBool("protected"));
    CHECK(slurp(w.getString("originalPath")) == slurp(file));
    const JsonDoc cover = w.getSubDoc("cover");
    CHECK(cover.getString("kind") == "image");
    CHECK(cover.getInt("width") == 300);
    CHECK(cover.getInt("height") == 450);
    CHECK(fs::path(w.getString("coverPath")).extension() == ".jpg");
    CHECK(slurp(w.getString("coverPath")) == jpeg(300, 450));
    CHECK(a.history(w.getString("collectedID")).arrayItem("entries", 0).getString("op") == "admit");
}

TEST_CASE("Arcade: an EPUB 2's meta cover; a protected EPUB flagged; font obfuscation is not protection (SP-267 AC3, AC4)",
          "[arcade][capi]") {
    Arcade a;
    const JsonDoc old = a.admit(a.file("old.epub", epub2()));
    CHECK(old.getString("title") == "Old Tales");
    CHECK(old.arrayItem("contributors", 0).getString("role") == "author");
    CHECK_FALSE(old.contains("publisher"));
    CHECK(old.getSubDoc("cover").getInt("width") == 200);
    CHECK(old.getSubDoc("cover").getInt("height") == 320);
    CHECK(fs::path(old.getString("coverPath")).extension() == ".png");

    CHECK(a.admit(a.file("drm.epub", epub3({{"META-INF/rights.xml", "<rights/>"}}))).getBool("protected"));
    const std::string fonts = R"(<encryption xmlns="urn:oasis:names:tc:opendocument:xmlns:container" xmlns:enc="http://www.w3.org/2001/04/xmlenc#">)"
                              R"(<enc:EncryptedData><enc:EncryptionMethod Algorithm="http://www.idpf.org/2008/embedding"/></enc:EncryptedData></encryption>)";
    const std::string aes = R"(<encryption xmlns="urn:oasis:names:tc:opendocument:xmlns:container" xmlns:enc="http://www.w3.org/2001/04/xmlenc#">)"
                            R"(<enc:EncryptedData><enc:EncryptionMethod Algorithm="http://www.w3.org/2001/04/xmlenc#aes128-cbc"/></enc:EncryptedData></encryption>)";
    CHECK_FALSE(a.admit(a.file("fonts.epub", epub3({{"META-INF/encryption.xml", fonts}})), R"({"force":true})").getBool("protected"));
    CHECK(a.admit(a.file("aes.epub", epub3({{"META-INF/encryption.xml", aes}})), R"({"force":true})").getBool("protected"));
}

TEST_CASE("Arcade: a .docx's text and core properties; Markdown by its name; a PDF from the platform's options (SP-267 AC3, AC4)",
          "[arcade][capi]") {
    Arcade a;
    const JsonDoc d = a.admit(a.file("notes.docx", docx()));
    CHECK(d.getString("title") == "Field Notes");
    CHECK(d.arrayItem("contributors", 0).getString("name") == "Cy Writer");
    CHECK(d.getStringArray("subjects") == std::vector<std::string>{"Birds", "owls", "hawks"});
    CHECK(d.getString("textFormat") == "markdown");
    CHECK(d.getInt64("wordCount") == 3);
    CHECK(slurp(d.getString("textPath")).find("Some words here.") != std::string::npos);
    CHECK(d.getSubDoc("cover").getString("kind") == "generated");
    CHECK_FALSE(d.getSubDoc("cover").getString("seed").empty());
    CHECK(d.getSubDoc("cover").getString("seed") != d.getString("collectedID"));   // K24

    const JsonDoc m = a.admit(a.file("Night Thoughts.md", "Dark and stormy.\n"));
    CHECK(m.getString("title") == "Night Thoughts");
    CHECK_FALSE(m.contains("contributors"));

    const fs::path first = a.file("page1.png", png(612, 792));
    const fs::path pdf = a.file("scan.pdf", "%PDF-1.7 not really");
    const JsonDoc p = a.admit(pdf, R"({"pdf":{"title":"Scanned","author":"Dee","subject":"Maps","pages":12,"encrypted":true},"coverPath":")" +
                                       first.string() + "\"}");
    CHECK(p.getString("title") == "Scanned");
    CHECK(p.arrayItem("contributors", 0).getString("name") == "Dee");
    CHECK(p.getStringArray("subjects") == std::vector<std::string>{"Maps"});
    CHECK(p.getBool("protected"));
    CHECK(p.getSubDoc("cover").getInt("width") == 612);
    CHECK(slurp(p.getString("originalPath")) == slurp(pdf));
}

TEST_CASE("Arcade: a file already collected is previewed as such, and written only when forced (SP-267 AC3)", "[arcade][capi]") {
    Arcade a;
    const fs::path file = a.file("road.epub", epub3());
    const JsonDoc preview = ok(scrivi_arcade_admit(a.as(), file.c_str(), R"({"preview":true})"));
    CHECK(preview.getString("title") == "The Long Road");
    CHECK(preview.getBool("hasCover"));
    CHECK(ok(scrivi_arcade_list(a.as())).arraySize("works") == 0);
    const std::string id = a.admit(file).getString("collectedID");
    const JsonDoc again = ok(scrivi_arcade_admit(a.as(), file.c_str(), "{}"));
    CHECK(again.getString("alreadyCollected") == id);
    CHECK(ok(scrivi_arcade_list(a.as())).arraySize("works") == 1);
    a.admit(file, R"({"force":true})");
    CHECK(ok(scrivi_arcade_list(a.as())).arraySize("works") == 2);
}

TEST_CASE("Arcade: editing metadata and the cover writes History; a cleared field is absent (SP-267 AC4, AC5)", "[arcade][capi]") {
    Arcade a;
    const std::string id = a.admit(a.file("road.epub", epub3())).getString("collectedID");
    const JsonDoc w = ok(scrivi_arcade_update(a.as(), id.c_str(),
                                              R"({"editionStatement":"2nd ed.","publisher":"","subjects":[],"notes":"Lent by Jo"})"))
                          .getSubDoc("work");
    CHECK(w.getString("editionStatement") == "2nd ed.");
    CHECK_FALSE(w.contains("publisher"));
    CHECK_FALSE(w.contains("subjects"));
    CHECK(ok(scrivi_arcade_get(a.as(), id.c_str())).getSubDoc("work").getString("notes") == "Lent by Jo");
    CHECK(failed(scrivi_arcade_update(a.as(), id.c_str(), R"({"title":""})")));
    CHECK(failed(scrivi_arcade_update(a.as(), id.c_str(), R"({"format":"pdf"})")));
    CHECK(failed(scrivi_arcade_update(a.as(), id.c_str(), R"({"contributors":[{"name":"X","role":"chef"}]})")));

    const fs::path img = a.file("mine.png", png(10, 20));
    const JsonDoc c = ok(scrivi_arcade_set_cover(a.as(), id.c_str(), (R"({"imagePath":")" + img.string() + "\"}").c_str())).getSubDoc("work");
    CHECK(c.getSubDoc("cover").getInt("height") == 20);
    CHECK(fs::exists(a.pkg() / "collected" / id / "cover.jpg"));   // the cover it replaced is kept
    ok(scrivi_arcade_set_cover(a.as(), id.c_str(), R"({"generated":true})"));
    CHECK(failed(scrivi_arcade_set_cover(a.as(), id.c_str(), R"({"imagePath":"/nowhere.png"})")));

    const JsonDoc h = a.history(id);
    REQUIRE(h.arraySize("entries") == 4);   // admit, update, setCover ×2 — the refusals wrote nothing
    const JsonDoc update = h.arrayItem("entries", 1);
    CHECK(update.getString("op") == "update");
    CHECK(update.getSubDoc("changes").getSubDoc("publisher").getString("before") == "Small Press");
    CHECK_FALSE(update.getSubDoc("changes").getSubDoc("publisher").contains("after"));
    CHECK_FALSE(update.getSubDoc("changes").contains("title"));
    CHECK(h.arrayItem("entries", 3).getSubDoc("changes").getSubDoc("cover").getSubDoc("after").getString("kind") == "generated");
}

TEST_CASE("Arcade: every Collection op's inverse restores exactly; a refused batch writes nothing (SP-267 AC6)", "[arcade][capi]") {
    Arcade a;
    const std::string w1 = a.admit(a.file("a.md", "One.\n")).getString("collectedID");
    const std::string w2 = a.admit(a.file("b.md", "Two.\n")).getString("collectedID");
    const std::string w3 = a.admit(a.file("c.md", "Three.\n")).getString("collectedID");
    const JsonDoc made = a.apply(R"({"op":"create","name":"Shelf","members":[")" + w1 + "\",\"" + w2 + R"("],"createdBy":"identity-001"})");
    const std::string s1 = made.getString("collectionID");
    const std::string s2 = a.apply(R"({"op":"create","name":"Other"})").getString("collectionID");
    CHECK(members(made, s1) == std::vector<std::string>{w1, w2});
    CHECK(made.arrayItem("collections", 0).getString("createdBy") == "identity-001");

    // Each op, then its inverse: the state returns exactly.
    for (const std::string op : {R"({"op":"rename","collection":")" + s1 + R"(","name":"Stack"})",
                                 R"({"op":"describe","collection":")" + s1 + R"(","description":"Reading next"})",
                                 R"({"op":"add","collection":")" + s1 + R"(","work":")" + w3 + R"(","index":0})",
                                 R"({"op":"removeMember","collection":")" + s1 + R"(","work":")" + w1 + "\"}",
                                 R"({"op":"reorder","collection":")" + s1 + R"(","work":")" + w2 + R"(","index":0})",
                                 R"({"op":"move","from":")" + s1 + R"(","to":")" + s2 + R"(","work":")" + w1 + "\"}",
                                 R"({"op":"copy","to":")" + s2 + R"(","work":")" + w2 + "\"}",
                                 R"({"op":"delete","collection":")" + s1 + "\"}"}) {
        INFO(op);
        const std::string before = ok(scrivi_arcade_collections(a.as())).dump();
        const JsonDoc done = a.apply(op);
        CHECK(done.dump() != before);
        a.apply(done.getSubDoc("inverse").dump());
        CHECK(ok(scrivi_arcade_collections(a.as())).dump() == before);
    }
    // move changes both in one call
    const JsonDoc moved = a.apply(R"({"op":"move","from":")" + s1 + R"(","to":")" + s2 + R"(","work":")" + w1 + "\"}");
    CHECK(members(moved, s1) == std::vector<std::string>{w2});
    CHECK(members(moved, s2) == std::vector<std::string>{w1});

    const std::string before = ok(scrivi_arcade_collections(a.as())).dump();
    const auto historyBefore = a.history(s1).arraySize("entries");
    CHECK(failed(scrivi_arcade_collection_apply(a.as(), (R"({"op":"batch","ops":[{"op":"rename","collection":")" + s1 +
                                                          R"(","name":"Z"},{"op":"add","collection":")" + s1 + R"(","work":"collected_nope"}]})").c_str())));
    CHECK(failed(scrivi_arcade_collection_apply(a.as(), R"({"op":"create","name":"  "})")));
    CHECK(ok(scrivi_arcade_collections(a.as())).dump() == before);
    CHECK(a.history(s1).arraySize("entries") == historyBefore);
    CHECK(a.history(s1).arrayItem("entries", 0).getString("op") == "create");
}

TEST_CASE("Arcade: removing a work takes it from every Collection; restoring puts back its files and places (SP-267 AC6)",
          "[arcade][capi]") {
    Arcade a;
    const JsonDoc work = a.admit(a.file("road.epub", epub3()));
    const std::string id = work.getString("collectedID");
    const std::string other = a.admit(a.file("b.md", "Two.\n")).getString("collectedID");
    const std::string s1 = a.apply(R"({"op":"create","name":"A","members":[")" + other + "\",\"" + id + "\"]}").getString("collectionID");
    const std::string s2 = a.apply(R"({"op":"create","name":"B","members":[")" + id + "\"]}").getString("collectionID");
    const std::string before = ok(scrivi_arcade_collections(a.as())).dump();

    const JsonDoc removed = ok(scrivi_arcade_remove(a.as(), id.c_str()));
    CHECK(removed.getSubDoc("inverse").getString("op") == "restore");
    const JsonDoc after = ok(scrivi_arcade_collections(a.as()));
    CHECK(members(after, s1) == std::vector<std::string>{other});
    CHECK(members(after, s2).empty());
    CHECK(ok(scrivi_arcade_list(a.as())).arraySize("works") == 1);
    CHECK(failed(scrivi_arcade_get(a.as(), id.c_str())));
    CHECK_FALSE(fs::exists(work.getString("originalPath")));

    const JsonDoc back = ok(scrivi_arcade_restore(a.as(), id.c_str())).getSubDoc("work");
    CHECK(slurp(back.getString("originalPath")) == slurp(a.base / "road.epub"));
    CHECK(fs::exists(back.getString("coverPath")));
    CHECK(ok(scrivi_arcade_collections(a.as())).dump() == before);
    CHECK_FALSE(fs::exists(a.pkg() / "removed" / id));
    CHECK(failed(scrivi_arcade_restore(a.as(), id.c_str())));
    const JsonDoc h = a.history(id);
    CHECK(h.arrayItem("entries", h.arraySize("entries") - 1).getString("op") == "restore");
    CHECK(failed(scrivi_arcade_history(a.as(), "../etc")));
}

TEST_CASE("Hall: an admitted EPUB's own cover is the edition's artwork (SP-267 Q11, T-0783)", "[arcade][hall][capi]") {
    Arcade a;
    const fs::path file = a.file("road.epub", epub3());
    const JsonDoc e = ok(scrivi_bibliography_admit(a.as(), file.c_str(), R"({"authors":["Kit"]})")).getSubDoc("edition");
    REQUIRE(e.contains("artworkPath"));
    CHECK(fs::path(e.getString("artworkPath")).extension() == ".jpg");
    CHECK(slurp(e.getString("artworkPath")) == jpeg(300, 450));
}

// ===== EP-064 S2 (SP-268, T-0801): the arrangement — arcade.json, arches, one inverse across both stores, Organize…, Find…

namespace {

struct Arches : Arcade {
    JsonDoc get() const { return ok(scrivi_arcade_arrangement(as())); }
    JsonDoc arrange(const std::string& op) const { return ok(scrivi_arcade_arrange(as(), op.c_str())); }
    // Each arch's ID, in order.
    std::vector<std::string> order(const JsonDoc& view) const {
        std::vector<std::string> out;
        for (std::size_t i = 0; i < view.arraySize("arches"); ++i) {
            const auto a = view.arrayItem("arches", i);
            out.push_back(a.contains("collectionID") ? a.getString("collectionID") : a.getString("collectedID"));
        }
        return out;
    }
    std::vector<std::string> order() const { return order(get()); }
    std::string state() const { return get().dump() + ok(scrivi_arcade_collections(as())).dump(); }
    std::string work(const std::string& name, const std::string& text) const {
        const auto id = admit(file(name, text)).getString("collectedID");
        arrange(R"({"op":"setSpacing","spacing":"balanced"})");   // placed now, so a later admission is newer than it
        return id;
    }
};

std::string q(const std::string& s) { return "\"" + s + "\""; }

}  // namespace

TEST_CASE("Arcade arrangement: a new work stands alone at the front; a Collection has one arch; a member none of its own (SP-268 AC1)",
          "[arcade][capi]") {
    Arches a;
    CHECK(a.get().arraySize("arches") == 0);
    CHECK(a.get().getString("spacing") == "balanced");
    const auto w1 = a.work("a.md", "One.\n");
    const auto w2 = a.work("b.md", "Two.\n");
    CHECK(a.order() == std::vector<std::string>{w2, w1});
    CHECK(fs::exists(a.support / "arcade.json"));

    // A Collection of w1, made through the arrangement at index 1: w1 is in it, so its own arch can go.
    const JsonDoc made = a.arrange(R"({"op":"batch","ops":[{"op":"collection","index":1,"collectionOp":{"op":"create","name":"Shelf","members":[)" +
                                   q(w1) + R"(]}},{"op":"unstand","work":)" + q(w1) + "}]}");
    const auto s1 = made.getString("collectionID");
    REQUIRE_FALSE(s1.empty());
    CHECK(a.order(made) == std::vector<std::string>{w2, s1});
    CHECK(made.arrayItem("arches", 1).getStringArray("members") == std::vector<std::string>{w1});
    CHECK(made.arrayItem("arches", 1).getString("name") == "Shelf");

    // A work in no Collection keeps its own arch.
    CHECK(failed(scrivi_arcade_arrange(a.as(), (R"({"op":"unstand","work":)" + q(w2) + "}").c_str())));
    // Copy out: w1 stands alone too, and stays a member; standAlone again only moves it.
    a.arrange(R"({"op":"standAlone","work":)" + q(w1) + R"(,"index":0})");
    a.arrange(R"({"op":"standAlone","work":)" + q(w1) + R"(,"index":3})");
    CHECK(a.order() == std::vector<std::string>{w2, s1, w1});
    a.arrange(R"({"op":"place","arch":)" + q(s1) + R"(,"index":0})");
    CHECK(a.order() == std::vector<std::string>{s1, w2, w1});
    // A Collection made elsewhere (S1's endpoint) appears at the front.
    const auto s2 = a.apply(R"({"op":"create","name":"Other"})").getString("collectionID");
    CHECK(a.order().front() == s2);
}

TEST_CASE("Arcade arrangement: every op's inverse restores the arches and the Collections together (SP-268 AC1, Q4)", "[arcade][capi]") {
    Arches a;
    const auto w1 = a.work("a.md", "One.\n");
    const auto w2 = a.work("b.md", "Two.\n");
    const auto w3 = a.work("c.md", "Three.\n");
    const auto s1 = a.arrange(R"({"op":"batch","ops":[{"op":"collection","index":0,"collectionOp":{"op":"create","name":"Shelf","members":[)" +
                              q(w1) + "," + q(w2) + R"(]}},{"op":"unstand","work":)" + q(w1) + R"(},{"op":"unstand","work":)" + q(w2) + "}]}")
                        .getString("collectionID");
    REQUIRE(a.order() == std::vector<std::string>{s1, w3});

    for (const std::string& op : std::vector<std::string>{
             // Move to empty space: its own arch, out of the Collection.
             R"({"op":"batch","ops":[{"op":"standAlone","work":)" + q(w1) + R"(,"index":2},{"op":"collection","collectionOp":{"op":"removeMember","collection":)" + q(s1) + R"(,"work":)" + q(w1) + "}}]}",
             // Convergence: two standalone works become a named Collection in the target's place.
             R"({"op":"batch","ops":[{"op":"collection","index":1,"collectionOp":{"op":"create","name":"Pair","members":[)" + q(w3) + "," + q(w1) + R"(]}},{"op":"unstand","work":)" + q(w3) + "}]}",
             R"({"op":"collection","collectionOp":{"op":"delete","collection":)" + q(s1) + "}}",
             R"({"op":"place","arch":)" + q(w3) + R"(,"index":0})",
             R"({"op":"organize","key":"title","ascending":true})",
             R"({"op":"setSpacing","spacing":"spacious"})"}) {
        INFO(op);
        const auto before = a.state();
        const JsonDoc done = a.arrange(op);
        const auto after = a.state();
        CHECK(after != before);
        const JsonDoc undone = a.arrange(done.getSubDoc("inverse").dump());
        CHECK(a.state() == before);
        const JsonDoc redone = a.arrange(undone.getSubDoc("inverse").dump());   // redo: the same state again
        CHECK(a.state() == after);
        a.arrange(redone.getSubDoc("inverse").dump());
        CHECK(a.state() == before);
    }
}

TEST_CASE("Arcade arrangement: a deleted Collection's works take its place; a refused batch writes nothing (SP-268 AC1)", "[arcade][capi]") {
    Arches a;
    const auto w1 = a.work("a.md", "One.\n");
    const auto w2 = a.work("b.md", "Two.\n");
    const auto w3 = a.work("c.md", "Three.\n");
    const auto s1 = a.arrange(R"({"op":"batch","ops":[{"op":"collection","index":1,"collectionOp":{"op":"create","name":"Shelf","members":[)" +
                              q(w2) + "," + q(w1) + R"(]}},{"op":"unstand","work":)" + q(w1) + R"(},{"op":"unstand","work":)" + q(w2) + "}]}")
                        .getString("collectionID");
    REQUIRE(a.order() == std::vector<std::string>{w3, s1});
    // w1 also in a second Collection: deleting the first leaves only w2 without a home.
    const auto s2 = a.arrange(R"({"op":"collection","index":2,"collectionOp":{"op":"create","name":"Keep","members":[)" + q(w1) + "]}}")
                        .getString("collectionID");
    a.arrange(R"({"op":"collection","collectionOp":{"op":"delete","collection":)" + q(s1) + "}}");
    CHECK(a.order() == std::vector<std::string>{w3, w2, s2});

    const auto before = a.state();
    const auto file = slurp(a.support / "arcade.json");
    CHECK(failed(scrivi_arcade_arrange(a.as(), (R"({"op":"batch","ops":[{"op":"place","arch":)" + q(w3) +
                                                R"(,"index":2},{"op":"collection","collectionOp":{"op":"add","collection":"collection_nope","work":)" + q(w3) + "}}]}").c_str())));
    CHECK(failed(scrivi_arcade_arrange(a.as(), R"({"op":"organize","key":"colour"})")));
    CHECK(failed(scrivi_arcade_arrange(a.as(), R"({"op":"setSpacing","spacing":"vast"})")));
    CHECK(failed(scrivi_arcade_arrange(a.as(), R"({"op":"place","arch":"collected_nope","index":0})")));
    CHECK(a.state() == before);
    CHECK(slurp(a.support / "arcade.json") == file);
}

TEST_CASE("Arcade arrangement: a damaged or later arcade.json is reported and never overwritten (SP-268 AC1)", "[arcade][capi]") {
    Arches a;
    a.work("a.md", "One.\n");
    for (const std::string bad : {std::string("{not json"), std::string(R"({"schema":"scrivi.arcade.v9","arches":[]})")}) {
        a.file("x", "");
        std::ofstream(a.support / "arcade.json") << bad;
        CHECK(failed(scrivi_arcade_arrangement(a.as())));
        CHECK(failed(scrivi_arcade_arrange(a.as(), R"({"op":"setSpacing","spacing":"compact"})")));
        CHECK(slurp(a.support / "arcade.json") == bad);
    }
}

TEST_CASE("Arcade arrangement: Organize… by title, author, date added and size; unknown last (SP-268 AC1, Q13)", "[arcade][capi]") {
    Arches a;
    const auto w1 = a.work("Beta.md", "A somewhat longer text than the others.\n");
    const auto w2 = a.work("alpha.md", "Short.\n");
    const auto w3 = a.work("Gamma.md", "Mid length.\n");
    ok(scrivi_arcade_update(a.as(), w1.c_str(), R"({"contributors":[{"name":"Zed","role":"author"}]})"));
    ok(scrivi_arcade_update(a.as(), w2.c_str(), R"({"contributors":[{"name":"Ámy","role":"author"}]})"));
    const auto s1 = a.arrange(R"({"op":"collection","collectionOp":{"op":"create","name":"Aardvark","members":[)" + q(w3) + "]}}")
                        .getString("collectionID");   // w3 stands alone too, and is the Collection's first member
    // Title: the Collection by its name.
    CHECK(a.order(a.arrange(R"({"op":"organize","key":"title","ascending":true})")) == std::vector<std::string>{s1, w2, w1, w3});
    CHECK(a.order(a.arrange(R"({"op":"organize","key":"title","ascending":false})")) == std::vector<std::string>{w3, w1, w2, s1});
    // Author: folded; w3 has none, so it and its Collection go last either way.
    CHECK(a.order(a.arrange(R"({"op":"organize","key":"author","ascending":true})")) == std::vector<std::string>{w2, w1, w3, s1});
    CHECK(a.order(a.arrange(R"({"op":"organize","key":"author","ascending":false})")) == std::vector<std::string>{w1, w2, w3, s1});
    // Size: the originals' bytes; the Collection by w3.
    const auto bySize = a.order(a.arrange(R"({"op":"organize","key":"size","ascending":true})"));
    CHECK(bySize.front() == w2);
    CHECK(bySize.back() == w1);
    // Added: accepted (admissions within one second tie, and a tie keeps the current order, so no order is asserted here).
    CHECK(a.order(a.arrange(R"({"op":"organize","key":"added","ascending":true})")).size() == 4);
    // Manual leaves the order alone; the members' own order is never touched.
    const auto manual = a.order();
    CHECK(a.order(a.arrange(R"({"op":"organize","key":"manual"})")) == manual);
}

TEST_CASE("Arcade find: every word, folded, across title, contributors and Collection names, in arch order (SP-268 AC2)", "[arcade][capi]") {
    Arches a;
    const auto w1 = a.work("The Owl.md", "One.\n");
    const auto w2 = a.work("Hawks.md", "Two.\n");
    ok(scrivi_arcade_update(a.as(), w1.c_str(), R"({"contributors":[{"name":"Zoë Écrivain","role":"author"}]})"));
    const auto s1 = a.arrange(R"({"op":"collection","index":0,"collectionOp":{"op":"create","name":"Birds of Prey","members":[)" + q(w2) + "]}}")
                        .getString("collectionID");
    const auto e1 = a.arrange(R"({"op":"collection","index":3,"collectionOp":{"op":"create","name":"Prey Studies"}})").getString("collectionID");
    REQUIRE(a.order() == std::vector<std::string>{s1, w2, w1, e1});
    const auto find = [&](const std::string& query) {
        std::vector<std::string> out;
        const auto r = ok(scrivi_arcade_find(a.as(), query.c_str()));
        for (std::size_t i = 0; i < r.arraySize("matches"); ++i) out.push_back(r.arrayItem("matches", i).getString("arch") + "/" + r.arrayItem("matches", i).getString("work"));
        return out;
    };
    CHECK(find("zoe ecrivain") == std::vector<std::string>{w1 + "/" + w1});
    CHECK(find("OWL") == std::vector<std::string>{w1 + "/" + w1});
    CHECK(find("hawks") == std::vector<std::string>{s1 + "/" + w2, w2 + "/" + w2});
    CHECK(find("prey") == std::vector<std::string>{s1 + "/" + w2, e1 + "/"});
    CHECK(find("hawks prey") == std::vector<std::string>{s1 + "/" + w2});
    CHECK(find("  ").empty());
    CHECK(find("nothing").empty());
}

TEST_CASE("Arcade arrangement: a Collection's featured work — set, kept, handed on, undone with the Collection (SP-269 AC1, Q7, Q8)",
          "[arcade][capi]") {
    Arches a;
    const auto w1 = a.work("a.md", "One.\n");
    const auto w2 = a.work("b.md", "Two.\n");
    const auto w3 = a.work("c.md", "Three.\n");
    const JsonDoc made = a.arrange(R"({"op":"collection","collectionOp":{"op":"create","name":"Shelf","members":[)" + q(w1) + "," + q(w2) +
                                   "," + q(w3) + "]}}");
    const auto s = made.getString("collectionID");
    const auto featured = [&] { return a.get().getSubDoc("featured").getString(s); };
    CHECK(featured().empty());

    CHECK(failed(scrivi_arcade_arrange(a.as(), (R"({"op":"setFeatured","collection":)" + q(s) + R"(,"work":"collected_none"})").c_str())));
    CHECK(failed(scrivi_arcade_arrange(a.as(), (R"({"op":"setFeatured","collection":"collection_none","work":)" + q(w1) + "}").c_str())));
    const JsonDoc set = a.arrange(R"({"op":"setFeatured","collection":)" + q(s) + R"(,"work":)" + q(w2) + "}");
    CHECK(featured() == w2);
    a.arrange(set.getSubDoc("inverse").dump(0));
    CHECK(featured().empty());
    a.arrange(R"({"op":"setFeatured","collection":)" + q(s) + R"(,"work":)" + q(w2) + "}");

    // Q7: w2 leaves its Collection — w3 (the next) takes the front; the inverse restores both the membership and the front.
    const JsonDoc removed = a.arrange(R"({"op":"collection","collectionOp":{"op":"removeMember","collection":)" + q(s) + R"(,"work":)" +
                                      q(w2) + "}}");
    CHECK(featured() == w3);
    a.arrange(removed.getSubDoc("inverse").dump(0));
    CHECK(featured() == w2);

    // An S2 file (no `featured`) reads as before; one naming a non-member forgets it.
    std::ofstream(a.support / "arcade.json") << R"({"schema":"scrivi.arcade.v1","spacing":"balanced","arches":[)" + q(s) +
                                                R"(],"featured":{)" + q(s) + ":" + q("collected_gone") + "}}";
    CHECK(featured().empty());
    CHECK(a.order() == std::vector<std::string>{s});
}

TEST_CASE("Arcade: a PNG or JPEG is an image work — kept, its own cover, never read as text (I-0395, SP-269 Q14)", "[arcade][capi]") {
    Arcade a;
    const fs::path scan = a.file("Page 12.PNG", png(1240, 1754));
    const JsonDoc preview = ok(scrivi_arcade_admit(a.as(), scan.c_str(), R"({"preview":true})"));
    CHECK(preview.getString("format") == "image");
    CHECK(preview.getString("title") == "Page 12");
    CHECK(preview.getBool("hasCover"));
    CHECK(preview.getInt("pixelWidth") == 1240);

    const JsonDoc w = a.admit(scan);
    CHECK(w.getString("format") == "image");
    CHECK(w.getString("textFormat") == "none");
    CHECK_FALSE(w.contains("wordCount"));
    CHECK_FALSE(w.contains("textPath"));
    CHECK(w.getSubDoc("cover").getString("kind") == "image");
    CHECK(w.getSubDoc("cover").getInt("height") == 1754);
    CHECK(w.getInt("pixelHeight") == 1754);
    CHECK(slurp(w.getString("originalPath")) == slurp(scan));

    CHECK(a.admit(a.file("leaf.jpeg", jpeg(800, 600))).getString("format") == "image");
    CHECK(failed(scrivi_arcade_admit(a.as(), a.file("broken.jpg", "not an image").c_str(), "{}")));
    CHECK(ok(scrivi_arcade_list(a.as())).arraySize("works") == 2);
}

// ===== EP-064 S4 (SP-270): Export Collection…, Import Collection…, Associate a File… =====================================

namespace {

// Every entry name in a zip, in order; and one entry's bytes.
std::vector<std::string> zipNames(const fs::path& p) {
    mz_zip_archive z{};
    REQUIRE(mz_zip_reader_init_file(&z, p.c_str(), 0));
    std::vector<std::string> out;
    for (mz_uint i = 0; i < mz_zip_reader_get_num_files(&z); ++i) {
        mz_zip_archive_file_stat st;
        REQUIRE(mz_zip_reader_file_stat(&z, i, &st));
        out.emplace_back(st.m_filename);
    }
    mz_zip_reader_end(&z);
    return out;
}
std::string zipEntry(const fs::path& p, const std::string& name) {
    mz_zip_archive z{};
    REQUIRE(mz_zip_reader_init_file(&z, p.c_str(), 0));
    std::size_t size = 0;
    void* data = mz_zip_reader_extract_file_to_heap(&z, name.c_str(), &size, 0);
    REQUIRE(data != nullptr);
    std::string out(static_cast<const char*>(data), size);
    mz_free(data);
    mz_zip_reader_end(&z);
    return out;
}
bool hasName(const std::vector<std::string>& names, const std::string& n) { return std::ranges::find(names, n) != names.end(); }
bool anyStarting(const std::vector<std::string>& names, const std::string& prefix) {
    return std::ranges::any_of(names, [&](const std::string& n) { return n.starts_with(prefix); });
}
std::string detailOf(const char* raw) {
    const JsonDoc env = envelope(raw);
    REQUIRE_FALSE(env.getBool("ok"));
    return env.getSubDoc("error").getString("detail");
}

const std::string kMarkdown = "# A Study\n\nSome words in a study.\n";

// An Arcade that imports (another writer's, or the same).
struct Elsewhere : Arches {
    JsonDoc import(const fs::path& p, const std::string& options = "{}") const {
        return ok(scrivi_arcade_import_collection(as(), p.c_str(), options.c_str()));
    }
    JsonDoc work(const std::string& id) const { return ok(scrivi_arcade_get(as(), id.c_str())).getSubDoc("work"); }
};

// A Collection of three: Markdown (readable), an EPUB with its own cover, a protected EPUB; made by "identity_me", one edit.
struct Shelf : Elsewhere {
    std::string md, epub, drm, coll;
    Shelf() {
        md = Arches::work("study.md", kMarkdown);
        epub = admit(file("road.epub", epub3())).getString("collectedID");
        drm = admit(file("drm.epub", epub3({{"META-INF/rights.xml", "<rights/>"}}))).getString("collectedID");
        coll = apply(R"({"op":"create","name":"Research","description":"For the book","createdBy":"identity_me","members":[)" + q(md) + "," +
                     q(epub) + "," + q(drm) + "]}")
                   .getString("collectionID");
        ok(scrivi_arcade_update(as(), md.c_str(), R"({"title":"A Study, Revised"})"));
    }
    fs::path exportTo(const std::string& name, bool history, bool documents) const {
        const fs::path p = base / name;
        const std::string o = std::string(R"({"history":)") + (history ? "true" : "false") + R"(,"documents":)" + (documents ? "true" : "false") + "}";
        const JsonDoc r = ok(scrivi_arcade_export_collection(as(), coll.c_str(), p.c_str(), o.c_str()));
        CHECK(r.getString("path") == p.string());
        CHECK(r.getInt64("works") == 3);
        return p;
    }
};


}  // namespace

TEST_CASE("Collection export: all four combinations hold exactly what was chosen; never a protected document or a person (SP-270 AC1)",
          "[arcade][capi]") {
    Shelf a;
    for (bool history : {false, true}) {
        for (bool documents : {false, true}) {
            const auto p = a.exportTo(std::string("c") + (history ? "h" : "r") + (documents ? "d" : "n") + ".inkwyncollection", history, documents);
            const auto names = zipNames(p);
            INFO("history " << history << " documents " << documents);
            REQUIRE(!names.empty());
            CHECK(names.front() == "collection.json");
            const JsonDoc m = std::move(parseJson(zipEntry(p, "collection.json")).value());
            CHECK(m.getString("schema") == "scrivi.collection-package.v1");
            CHECK(m.getBool("history") == history);
            CHECK(m.getBool("documents") == documents);
            CHECK(m.getSubDoc("collection").getString("name") == "Research");
            CHECK(m.getSubDoc("collection").getStringArray("members") == std::vector<std::string>{a.md, a.epub, a.drm});
            CHECK(m.arraySize("works") == 3);
            for (const auto& id : {a.md, a.epub, a.drm}) CHECK(hasName(names, "collected/" + id + ".json"));
            // Covers always: the EPUBs' own (the Markdown's is generated, so it has no file).
            CHECK(anyStarting(names, "collected/" + a.epub + "/cover"));
            CHECK(anyStarting(names, "collected/" + a.drm + "/cover"));
            CHECK(anyStarting(names, "history/") == history);
            if (history) {
                for (const auto& id : {a.md, a.epub, a.drm, a.coll}) CHECK(hasName(names, "history/" + id + ".jsonl"));
            }
            CHECK(hasName(names, "collected/" + a.md + "/original.md") == documents);
            CHECK(hasName(names, "collected/" + a.md + "/text.md") == documents);
            CHECK(hasName(names, "collected/" + a.epub + "/original.epub") == documents);
            CHECK_FALSE(hasName(names, "collected/" + a.drm + "/original.epub"));   // Q5
            if (documents) {
                CHECK(zipEntry(p, "collected/" + a.epub + "/original.epub") == slurp(a.base / "road.epub"));
                CHECK(m.arrayItem("works", 2).getString("notIncluded") == "protected");
                CHECK_FALSE(m.arrayItem("works", 2).getBool("hasDocument"));
                CHECK(m.arrayItem("works", 0).getBool("hasDocument"));
            }
            // Q6: no person, no arrangement, no reading state.
            const auto all = slurp(p);
            CHECK(all.find("identity_me") == std::string::npos);
            CHECK(all.find("createdBy") == std::string::npos);
            CHECK_FALSE(hasName(names, "arcade.json"));
        }
    }
    const JsonDoc r = ok(scrivi_arcade_export_collection(a.as(), a.coll.c_str(), (a.base / "x.inkwyncollection").c_str(), R"({"documents":true})"));
    REQUIRE(r.arraySize("notIncluded") == 1);
    CHECK(r.arrayItem("notIncluded", 0).getString("collectedID") == a.drm);
    CHECK(r.arrayItem("notIncluded", 0).getString("reason") == "protected");
    CHECK(r.getInt64("documents") == 2);
    CHECK(detailOf(scrivi_arcade_export_collection(a.as(), "collection_nope", (a.base / "y.inkwyncollection").c_str(), "{}")) == "notFound");
    CHECK_FALSE(fs::exists(a.base / "y.inkwyncollection"));
}

TEST_CASE("Collection import: an independent copy with provenance; missing documents; History rewritten; one Undo (SP-270 AC2)",
          "[arcade][capi]") {
    Shelf a;
    const auto refs = a.exportTo("Research.inkwyncollection", false, false);
    const auto full = a.exportTo("Research Full.inkwyncollection", true, true);

    Elsewhere b;
    const JsonDoc preview = ok(scrivi_arcade_import_collection(b.as(), refs.c_str(), R"({"preview":true})"));
    CHECK(preview.getString("name") == "Research");
    CHECK(preview.getString("description") == "For the book");
    REQUIRE(preview.arraySize("works") == 3);
    CHECK(preview.arrayItem("works", 0).getString("title") == "A Study, Revised");
    CHECK_FALSE(preview.arrayItem("works", 0).getBool("hasDocument"));
    CHECK_FALSE(preview.arrayItem("works", 0).contains("alreadyCollected"));
    CHECK(ok(scrivi_arcade_list(b.as())).arraySize("works") == 0);   // nothing written

    // References only: every work missing its document, each a new ID with provenance.
    const JsonDoc r1 = b.import(refs, R"({"createdBy":"identity_b"})");
    const auto missing = r1.getStringArray("missing");
    REQUIRE(missing.size() == 3);
    CHECK(r1.getStringArray("added").empty());
    for (const auto& id : missing) {
        CHECK(id != a.md);
        CHECK(id != a.epub);
        const JsonDoc w = b.work(id);
        CHECK(w.getString("document") == "missing");
        CHECK_FALSE(w.contains("originalPath"));
        CHECK_FALSE(w.contains("textPath"));
        CHECK(w.getSubDoc("provenance").getString("package") == "Research.inkwyncollection");
        CHECK_FALSE(w.getSubDoc("provenance").getString("exportedAt").empty());
        CHECK(b.history(id).arrayItem("entries", 0).getString("op") == "import");   // current revision: History starts here
    }
    CHECK(b.work(missing[1]).getSubDoc("cover").getString("kind") == "image");   // the EPUB's own cover came with it
    CHECK(fs::exists(b.work(missing[1]).getString("coverPath")));
    const std::string c1 = r1.getString("collectionID");
    CHECK(c1 != a.coll);
    CHECK(members(ok(scrivi_arcade_collections(b.as())), c1) == missing);
    const JsonDoc coll = ok(scrivi_arcade_collections(b.as())).arrayItem("collections", 0);
    CHECK(coll.getString("name") == "Research");
    CHECK(coll.getString("createdBy") == "identity_b");
    CHECK(coll.getSubDoc("provenance").getString("originalID") == a.coll);
    CHECK(b.order().front() == c1);   // its arch at the front

    // The full package, joined (not copied): the two documents fill in what was missing; the protected one stays missing.
    const JsonDoc r2 = b.import(full);
    CHECK(r2.getStringArray("joined") == missing);
    CHECK(r2.getStringArray("added").empty());
    CHECK(slurp(b.work(missing[0]).getString("originalPath")) == kMarkdown);
    CHECK(fs::exists(b.work(missing[0]).getString("textPath")));
    CHECK(slurp(b.work(missing[1]).getString("originalPath")) == slurp(a.base / "road.epub"));
    CHECK(b.work(missing[2]).getString("document") == "missing");
    CHECK(ok(scrivi_arcade_list(b.as())).arraySize("works") == 3);

    // Into an empty Arcade: two whole, one missing; History is the package's, with its IDs rewritten, then `import`.
    Elsewhere c;
    const JsonDoc r3 = c.import(full);
    REQUIRE(r3.getStringArray("added").size() == 2);
    REQUIRE(r3.getStringArray("missing").size() == 1);
    const auto mdHere = r3.getStringArray("added")[0];
    const JsonDoc h = c.history(mdHere);
    REQUIRE(h.arraySize("entries") == 3);
    CHECK(h.arrayItem("entries", 0).getString("op") == "admit");
    CHECK(h.arrayItem("entries", 1).getString("op") == "update");
    CHECK(h.arrayItem("entries", 2).getString("op") == "import");
    const JsonDoc ch = c.history(r3.getString("collectionID"));
    CHECK(ch.arrayItem("entries", 0).getString("op") == "create");
    CHECK(ch.arrayItem("entries", ch.arraySize("entries") - 1).getString("op") == "import");
    const auto historyText = slurp(c.pkg() / "history" / (r3.getString("collectionID") + ".jsonl"));
    CHECK(historyText.find(a.md) == std::string::npos);
    CHECK(historyText.find(mdHere) != std::string::npos);

    // Undo: the Collection goes; its works stay, each standing alone.
    c.arrange(r3.getSubDoc("inverse").dump());
    CHECK(ok(scrivi_arcade_collections(c.as())).arraySize("collections") == 0);
    CHECK(ok(scrivi_arcade_list(c.as())).arraySize("works") == 3);
    CHECK(c.order().size() == 3);

    // Back into the Arcade it came from: joined, and the original Collection and works untouched; with copies, new works.
    const auto worksBefore = ok(scrivi_arcade_list(a.as())).dump();
    const JsonDoc r4 = a.import(full);
    CHECK(r4.getStringArray("joined") == std::vector<std::string>{a.md, a.epub, a.drm});
    CHECK(members(ok(scrivi_arcade_collections(a.as())), a.coll) == std::vector<std::string>{a.md, a.epub, a.drm});
    CHECK(ok(scrivi_arcade_list(a.as())).dump() == worksBefore);
    const JsonDoc r5 = a.import(full, R"({"copies":true})");
    CHECK(r5.getStringArray("added").size() == 2);
    CHECK(r5.getStringArray("missing").size() == 1);
    CHECK(ok(scrivi_arcade_list(a.as())).arraySize("works") == 6);
}

TEST_CASE("Collection import: a non-package, a later version and an escaping path are refused with nothing written (SP-270 AC2)",
          "[arcade][capi]") {
    Elsewhere b;
    const auto manifest = [](const std::string& schema) {
        return R"({"schema":")" + schema + R"(","collection":{"name":"X","members":[]},"works":[]})";
    };
    CHECK(detailOf(scrivi_arcade_import_collection(b.as(), b.file("junk.inkwyncollection", "not a zip").c_str(), "{}")) == "notACollection");
    CHECK(detailOf(scrivi_arcade_import_collection(b.as(), b.file("plain.zip", zip({{"readme.txt", "hi"}})).c_str(), "{}")) == "notACollection");
    CHECK(detailOf(scrivi_arcade_import_collection(
              b.as(), b.file("extra.zip", zip({{"collection.json", manifest("scrivi.collection-package.v1")}, {"elsewhere/x", "x"}})).c_str(),
              "{}")) == "unsafeEntry");
    CHECK(detailOf(scrivi_arcade_import_collection(b.as(), b.file("nomanifest.zip", zip({{"collected/x.json", "{}"}})).c_str(), "{}")) ==
          "notACollection");
    CHECK(detailOf(scrivi_arcade_import_collection(b.as(), b.file("later.zip", zip({{"collection.json", manifest("scrivi.collection-package.v2")}})).c_str(),
                                                   "{}")) == "laterSchema");
    CHECK(detailOf(scrivi_arcade_import_collection(
              b.as(), b.file("evil.zip", zip({{"collection.json", manifest("scrivi.collection-package.v1")}, {"collected/../../evil", "x"}})).c_str(),
              "{}")) == "unsafeEntry");
    CHECK(detailOf(scrivi_arcade_import_collection(b.as(), b.file("other.zip", zip({{"collection.json", R"({"schema":"something.else"})"}})).c_str(),
                                                   "{}")) == "notACollection");
    CHECK(ok(scrivi_arcade_list(b.as())).arraySize("works") == 0);
    CHECK(ok(scrivi_arcade_collections(b.as())).arraySize("collections") == 0);
    CHECK_FALSE(fs::exists(b.base / "evil"));
    // An empty Collection imports as one.
    const JsonDoc r = b.import(b.file("empty.inkwyncollection", zip({{"collection.json", manifest("scrivi.collection-package.v1")}})));
    CHECK(members(ok(scrivi_arcade_collections(b.as())), r.getString("collectionID")).empty());
}

TEST_CASE("Associate a File…: the very file makes a missing work whole; a different one is asked about first (SP-270 AC3, Q12)",
          "[arcade][capi]") {
    Shelf a;
    const auto refs = a.exportTo("Research.inkwyncollection", false, false);
    Elsewhere b;
    const auto missing = b.import(refs).getStringArray("missing");
    const std::string md = missing[0];

    const JsonDoc odd = ok(scrivi_arcade_associate(b.as(), md.c_str(), b.file("other.md", "Something else.\n").c_str(), "{}"));
    CHECK(odd.getBool("mismatch"));
    CHECK(b.work(md).getString("document") == "missing");

    const JsonDoc same = ok(scrivi_arcade_associate(b.as(), md.c_str(), (a.base / "study.md").c_str(), "{}")).getSubDoc("work");
    CHECK_FALSE(same.contains("document"));
    CHECK(slurp(same.getString("originalPath")) == kMarkdown);
    CHECK(fs::exists(same.getString("textPath")));
    CHECK(same.getString("title") == "A Study, Revised");   // the metadata stays
    const JsonDoc h = b.history(md);
    CHECK(h.arrayItem("entries", h.arraySize("entries") - 1).getString("op") == "associate");
    CHECK(detailOf(scrivi_arcade_associate(b.as(), md.c_str(), (a.base / "study.md").c_str(), "{}")) == "notMissing");

    // A different file, forced: kept, its digest the work's now.
    const std::string other = epub2();   // made once: a zip holds the time it was made, so a second may differ
    const JsonDoc forced = ok(scrivi_arcade_associate(b.as(), missing[1].c_str(), b.file("other.epub", other).c_str(), R"({"force":true})"))
                               .getSubDoc("work");
    CHECK(forced.getString("format") == "epub");
    CHECK(slurp(forced.getString("originalPath")) == other);
    CHECK(forced.getString("title") == "The Long Road");
}

// MARK: — EP-064 S5 (SP-271, T-0816): the Reader's open and reading state

namespace {
// An EPUB with a spine of two chapters (and an unlisted third file), reflowable or fixed layout; `extra` adds entries.
std::string spinedEpub(bool fixed, const std::vector<std::pair<std::string, std::string>>& extra = {}) {
    const std::string layout = fixed ? R"(<meta property="rendition:layout">pre-paginated</meta>)" : "";
    std::vector<std::pair<std::string, std::string>> parts{
        {"mimetype", "application/epub+zip"},
        {"META-INF/container.xml", kContainer},
        {"OEBPS/content.opf",
         R"(<?xml version="1.0"?><package xmlns="http://www.idpf.org/2007/opf" version="3.0"><metadata xmlns:dc="http://purl.org/dc/elements/1.1/">)"
         R"(<dc:title>Two Chapters</dc:title>)" + layout +
             R"(</metadata><manifest><item id="c2" href="text/ch%202.xhtml" media-type="application/xhtml+xml"/>)"
             R"(<item id="c1" href="text/ch1.xhtml" media-type="application/xhtml+xml"/><item id="gone" href="text/gone.xhtml" media-type="application/xhtml+xml"/>)"
             R"(</manifest><spine><itemref idref="c1"/><itemref idref="gone"/><itemref idref="c2"/></spine></package>)"},
        {"OEBPS/text/ch1.xhtml", "<html><body><p>One.</p></body></html>"},
        {"OEBPS/text/ch 2.xhtml", "<html><body><p>Two, which is longer.</p></body></html>"},
        {"OEBPS/style.css", "p{}"}};
    for (const auto& e : extra) parts.push_back(e);
    return zip(parts);
}
}  // namespace

TEST_CASE("Reader: open says how each work is read, unpacks an EPUB once, and refuses what cannot be opened (SP-271 AC1, Q5, Q6)",
          "[arcade][capi]") {
    Elsewhere a;
    const auto md = a.Arches::work("notes.md", "# Notes\n\nA line.\n");
    const auto pdf = a.admit(a.file("scan.pdf", "%PDF-1.7 not really"), R"({"pdf":{"title":"Scan"}})").getString("collectedID");
    const auto bookBytes = spinedEpub(false);   // once: the zip stamps the time, so a second build can differ
    const auto book = a.admit(a.file("two.epub", bookBytes)).getString("collectedID");
    const auto fixed = a.admit(a.file("fixed.epub", spinedEpub(true))).getString("collectedID");
    const auto drm = a.admit(a.file("drm.epub", spinedEpub(false, {{"META-INF/rights.xml", "<rights/>"}}))).getString("collectedID");
    const auto image = a.admit(a.file("pic.png", png(20, 30))).getString("collectedID");

    const JsonDoc m = ok(scrivi_arcade_open(a.as(), md.c_str()));
    CHECK(m.getString("kind") == "readable");
    CHECK(m.getString("path") == a.work(md).getString("textPath"));
    CHECK(m.getSubDoc("reading").getString("status") == "unread");
    CHECK_FALSE(m.getSubDoc("reading").getString("lastOpenedAt").empty());   // Q14: any opening is an access
    CHECK(a.work(md).getSubDoc("reading").getString("status") == "unread");
    CHECK_FALSE(a.work(pdf).contains("reading"));   // never opened: no state

    const JsonDoc p = ok(scrivi_arcade_open(a.as(), pdf.c_str()));
    CHECK(p.getString("kind") == "pdf");
    CHECK(p.getString("path") == a.work(pdf).getString("originalPath"));
    CHECK(ok(scrivi_arcade_open(a.as(), image.c_str())).getString("kind") == "external");

    const JsonDoc e = ok(scrivi_arcade_open(a.as(), book.c_str()));
    CHECK(e.getString("kind") == "epub");
    const JsonDoc epub = e.getSubDoc("epub");
    CHECK(epub.getString("layout") == "reflowable");
    REQUIRE(epub.arraySize("spine") == 2);   // in reading order; an item the package lacks is left out
    CHECK(epub.arrayItem("spine", 0).getString("href") == "OEBPS/text/ch1.xhtml");
    CHECK(epub.arrayItem("spine", 1).getString("href") == "OEBPS/text/ch 2.xhtml");
    CHECK(epub.arrayItem("spine", 1).getInt64("bytes") > epub.arrayItem("spine", 0).getInt64("bytes"));
    const fs::path root = epub.getString("root");
    CHECK(root.string().starts_with(a.pkg().string()));
    CHECK(slurp(root / "OEBPS/text/ch1.xhtml") == "<html><body><p>One.</p></body></html>");
    CHECK(fs::exists(root / "OEBPS/style.css"));
    CHECK(ok(scrivi_arcade_open(a.as(), book.c_str())).getSubDoc("epub").getString("root") == root.string());   // reused
    CHECK(slurp(a.work(book).getString("originalPath")) == bookBytes);   // the original never altered
    CHECK(ok(scrivi_arcade_open(a.as(), fixed.c_str())).getSubDoc("epub").getString("layout") == "fixed");

    CHECK(detailOf(scrivi_arcade_open(a.as(), drm.c_str())) == "protected");
    CHECK(detailOf(scrivi_arcade_open(a.as(), "collected_nope")) == "notFound");
    // A book with a path that would leave the cache: refused, nothing left behind.
    const auto evil = a.admit(a.file("evil.epub", spinedEpub(false, {{"OEBPS/../../evil.txt", "x"}}))).getString("collectedID");
    CHECK(detailOf(scrivi_arcade_open(a.as(), evil.c_str())) == "unsafeEntry");
    for (const auto& f : fs::directory_iterator(a.pkg() / ".scrivi-cache" / "epub"))
        CHECK_FALSE(f.path().filename().string().starts_with(evil));
    CHECK_FALSE(fs::exists(a.pkg() / ".scrivi-cache" / "evil.txt"));
}

TEST_CASE("Reader: a note's text for the popup — its paragraph, its aside, or nothing (SP-291, I-0423)", "[arcade][capi]") {
    Arcade a;
    fs::create_directories(a.base / "book" / "text");
    const fs::path root = a.base / "book";
    // Calibre's shape (each note its own document, the id on the number's anchor) and EPUB 3's (an aside), and a chapter.
    a.file("book/text/n1.html", R"(<?xml version="1.0"?><html xmlns="http://www.w3.org/1999/xhtml"><head><style>p{}</style></head>)"
                                R"(<body><div class="body"><p class="cb"> </p><p class="n"><sup><a id="fn_1" href="c.html#r1">1</a></sup>  The great)"
                                "\n   cape, <i>Umbar</i>.</p></div></body></html>");
    a.file("book/text/c.html", R"(<html xmlns="http://www.w3.org/1999/xhtml" xmlns:epub="http://www.idpf.org/2007/ops"><body>)"
                               R"(<p>Text<a id="r1"/>.</p><aside epub:type="footnote" id="n2"><p>First.</p><p>Second.</p></aside>)"
                               R"(<span id="loose">loose words</span><p>a break<br/>here</p></body></html>)");
    a.file("book/text/soup.html", "<html><body><p id=x>not XML<p></body></html>");
    const auto note = [&](const char* href, const char* id) { return ok(scrivi_arcade_epub_note(root.c_str(), href, id)).getString("text"); };
    CHECK(note("text/n1.html", "fn_1") == "1 The great cape, Umbar.");   // the anchor's paragraph, white space folded
    CHECK(note("text/c.html", "n2") == "First.\n\nSecond.");              // the aside, a blank line between its paragraphs
    CHECK(note("text/c.html", "loose") == "loose words");                 // straight in the body: itself, never the chapter
    CHECK(detailOf(scrivi_arcade_epub_note(root.c_str(), "text/c.html", "nope")) == "notFound");
    CHECK(detailOf(scrivi_arcade_epub_note(root.c_str(), "text/soup.html", "x")) == "notFound");   // not XHTML: followed instead
    CHECK(detailOf(scrivi_arcade_epub_note(root.c_str(), "text/none.html", "x")) == "notFound");
    CHECK(detailOf(scrivi_arcade_epub_note(root.c_str(), "../support/x.html", "x")) == "unsafePath");
    CHECK(detailOf(scrivi_arcade_epub_note(root.c_str(), "/etc/hosts", "x")) == "unsafePath");
    // A note's number leads back into the text: its target is mid-paragraph (Calibre's anchor; or the reference link itself).
    a.file("book/text/d.html", R"(<html xmlns="http://www.w3.org/1999/xhtml"><body><p>Text<sup><a id="ref" href="n1.html#fn_1">1</a></sup><a id="anchor"/> more.</p><p><b><a id="lead" href="x">2</a></b> A note.</p></body></html>)");
    CHECK(detailOf(scrivi_arcade_epub_note(root.c_str(), "text/d.html", "anchor")) == "backLink");
    CHECK(detailOf(scrivi_arcade_epub_note(root.c_str(), "text/d.html", "ref")) == "backLink");
    CHECK(ok(scrivi_arcade_epub_note(root.c_str(), "text/d.html", "lead")).getString("text") == "2 A note.");
}

TEST_CASE("Reader: reading state is set, shared, cleared, kept through remove and restore, and never exported (SP-271 AC1, Q2–Q4)",
          "[arcade][capi]") {
    Shelf a;
    const std::string id = a.md;
    const JsonDoc r = ok(scrivi_arcade_set_reading(a.as(), id.c_str(), R"({"position":{"offset":12},"fraction":0.4})")).getSubDoc("reading");
    CHECK(r.getString("status") == "reading");   // a place starts the reading
    CHECK(r.getSubDoc("position").getInt64("offset") == 12);
    CHECK(r.getDouble("fraction") == 0.4);
    CHECK_FALSE(r.contains("schema"));
    // One state per work: list and get agree, whatever Collection it appears in.
    const JsonDoc list = ok(scrivi_arcade_list(a.as()));
    for (std::size_t i = 0; i < list.arraySize("works"); ++i) {
        const auto w = list.arrayItem("works", i);
        if (w.getString("collectedID") == id) CHECK(w.getSubDoc("reading").getDouble("fraction") == 0.4);
    }
    CHECK(ok(scrivi_arcade_set_reading(a.as(), id.c_str(), R"({"fraction":7})")).getSubDoc("reading").getDouble("fraction") == 1.0);
    CHECK(ok(scrivi_arcade_set_reading(a.as(), id.c_str(), R"({"status":"read"})")).getSubDoc("reading").getString("status") == "read");
    // A place while read leaves it read (Reading mode near the end does not unread it).
    CHECK(ok(scrivi_arcade_set_reading(a.as(), id.c_str(), R"({"position":{"offset":3}})")).getSubDoc("reading").getString("status") == "read");
    // No History: reading is not authoring.
    const auto entries = a.history(id).arraySize("entries");
    ok(scrivi_arcade_set_reading(a.as(), id.c_str(), R"({"fraction":0.5})"));
    CHECK(a.history(id).arraySize("entries") == entries);

    // Remove and restore: the state leaves and returns with the work.
    ok(scrivi_arcade_remove(a.as(), id.c_str()));
    CHECK_FALSE(fs::exists(a.pkg() / "reading" / (id + ".json")));
    ok(scrivi_arcade_restore(a.as(), id.c_str()));
    CHECK(a.work(id).getSubDoc("reading").getDouble("fraction") == 0.5);

    // Never in a package, so an imported copy starts unread.
    const auto p = a.exportTo("r.inkwyncollection", true, true);
    for (const auto& n : zipNames(p)) CHECK_FALSE(n.starts_with("reading/"));
    CHECK(slurp(p).find("\"fraction\"") == std::string::npos);
    Elsewhere b;
    for (const auto& w : b.import(p).getStringArray("added")) CHECK_FALSE(b.work(w).contains("reading"));

    // Unread clears the place.
    const JsonDoc u = ok(scrivi_arcade_set_reading(a.as(), id.c_str(), R"({"status":"unread"})")).getSubDoc("reading");
    CHECK(u.getString("status") == "unread");
    CHECK_FALSE(u.contains("position"));
    CHECK_FALSE(u.contains("fraction"));
    CHECK(failed(scrivi_arcade_set_reading(a.as(), id.c_str(), R"({"status":"skimmed"})")));
    CHECK(failed(scrivi_arcade_set_reading(a.as(), id.c_str(), R"({"position":3})")));
    CHECK(detailOf(scrivi_arcade_set_reading(a.as(), "collected_nope", R"({"fraction":0.1})")) == "notFound");

    // A work imported without its document cannot be opened.
    Elsewhere c;
    const auto missing = c.import(a.exportTo("refs.inkwyncollection", false, false), R"({"copies":true})").getStringArray("missing");
    REQUIRE_FALSE(missing.empty());
    CHECK(detailOf(scrivi_arcade_open(c.as(), missing[0].c_str())) == "missing");
}

TEST_CASE("Arcade arrangement: Organize… by Last Accessed — the latest opening first; never opened last (SP-271 AC1, Q14)",
          "[arcade][capi]") {
    Arches a;
    const auto w1 = a.work("one.md", "One.\n");
    const auto w2 = a.work("two.md", "Two.\n");
    const auto w3 = a.work("three.md", "Three.\n");
    // lastOpenedAt is stamped by the clock; set it directly so the order does not rest on one-second ticks.
    for (const auto& [id, at] : std::vector<std::pair<std::string, std::string>>{{w1, "2026-01-02T00:00:00Z"}, {w2, "2026-03-04T00:00:00Z"}}) {
        fs::create_directories(a.pkg() / "reading");
        std::ofstream(a.pkg() / "reading" / (id + ".json")) << R"({"schema":"scrivi.arcade-reading.v1","status":"reading","lastOpenedAt":")" + at + "\"}";
    }
    CHECK(a.order(a.arrange(R"({"op":"organize","key":"accessed","ascending":false})")) == std::vector<std::string>{w2, w1, w3});
    CHECK(a.order(a.arrange(R"({"op":"organize","key":"accessed","ascending":true})")) == std::vector<std::string>{w1, w2, w3});
    // A Collection is as recent as its latest work.
    const auto c = a.arrange(R"({"op":"collection","collectionOp":{"op":"create","name":"Pair","members":[)" + q(w3) + "," + q(w2) + "]}}")
                       .getString("collectionID");
    CHECK(a.order(a.arrange(R"({"op":"organize","key":"accessed","ascending":false})")).front() == c);
}

// MARK: — EP-064 S6 (SP-272, T-0820): marks and the shared clustering rule

namespace {
JsonDoc markOp(const Arches& a, const std::string& op) { return ok(scrivi_arcade_mark_apply(a.as(), op.c_str())); }
std::vector<std::string> markIDs(const Arches& a, const std::string& work) {
    std::vector<std::string> ids;
    const JsonDoc l = ok(scrivi_arcade_marks(a.as(), work.c_str()));
    for (std::size_t i = 0; i < l.arraySize("marks"); ++i) ids.push_back(l.arrayItem("marks", i).getString("markID"));
    return ids;
}
}  // namespace

TEST_CASE("Marks: the five kinds made, listed by position, changed, deleted and restored, each with its History (SP-272 AC1, Q2–Q5)",
          "[arcade][capi]") {
    Shelf a;
    const std::string w = a.md;
    const auto make = [&](const std::string& kind, double fraction, const std::string& more = "") {
        return markOp(a, R"({"op":"create","collectedID":)" + q(w) + R"(,"kind":")" + kind + R"(","locator":{"offset":)" +
                             std::to_string(static_cast<int>(fraction * 100)) + R"(,"length":5},"fraction":)" + std::to_string(fraction) + more + "}");
    };
    const JsonDoc h = make("highlight", 0.5, R"(,"excerpt":"some words")");
    const JsonDoc m = h.getSubDoc("mark");
    const auto hid = m.getString("markID");
    CHECK(hid.starts_with("mark_"));
    CHECK(m.getString("collectedID") == w);
    CHECK(m.getString("excerpt") == "some words");
    CHECK(m.getSubDoc("locator").getInt64("length") == 5);
    CHECK_FALSE(m.contains("schema"));
    CHECK(h.getSubDoc("inverse").getString("op") == "delete");
    const auto bid = make("bookmark", 0.1).getSubDoc("mark").getString("markID");
    const auto cid = make("citation", 0.9, R"(,"excerpt":"x","label":"p. 12")").getSubDoc("mark").getString("markID");
    make("annotation", 0.3, R"(,"note":"why")");
    make("quotation", 0.7);
    // Listed by position, whatever order they were made in.
    const auto ids = markIDs(a, w);
    REQUIRE(ids.size() == 5);
    CHECK(ids.front() == bid);
    CHECK(ids.back() == cid);
    CHECK(markIDs(a, a.epub).empty());   // another work's are its own

    // A change, and its inverse undoes it exactly; History records both.
    const JsonDoc u = markOp(a, R"({"op":"update","markID":)" + q(hid) + R"(,"kind":"annotation","note":"a thought"})");
    CHECK(u.getSubDoc("mark").getString("kind") == "annotation");
    CHECK(u.getSubDoc("mark").getString("note") == "a thought");
    const JsonDoc back = markOp(a, u.getSubDoc("inverse").dump(0));
    CHECK(back.getSubDoc("mark").getString("kind") == "highlight");
    CHECK_FALSE(back.getSubDoc("mark").contains("note"));
    const JsonDoc hist = a.history(hid);
    REQUIRE(hist.arraySize("entries") == 3);
    CHECK(hist.arrayItem("entries", 0).getString("op") == "create");
    CHECK(hist.arrayItem("entries", 1).getSubDoc("changes").getSubDoc("kind").getString("after") == "annotation");

    // Delete, then its inverse restores it whole, History kept.
    const JsonDoc d = markOp(a, R"({"op":"delete","markID":)" + q(hid) + "}");
    CHECK_FALSE(d.contains("mark"));
    CHECK(markIDs(a, w).size() == 4);
    CHECK(ok(scrivi_arcade_mark_apply(a.as(), d.getSubDoc("inverse").dump(0).c_str())).getSubDoc("mark").getString("excerpt") == "some words");
    CHECK(markIDs(a, w).size() == 5);
    CHECK(a.history(hid).arraySize("entries") == 5);   // create, update, update, delete, restore

    // The refusals write nothing.
    CHECK(detailOf(scrivi_arcade_mark_apply(a.as(), R"({"op":"create","collectedID":"collected_nope","kind":"highlight","locator":{"page":1}})")) == "notFound");
    CHECK(detailOf(scrivi_arcade_mark_apply(a.as(), (R"({"op":"create","collectedID":)" + q(w) + R"(,"kind":"doodle","locator":{"page":1}})").c_str())) == "invalidKind");
    CHECK(detailOf(scrivi_arcade_mark_apply(a.as(), (R"({"op":"create","collectedID":)" + q(w) + R"(,"kind":"highlight"})").c_str())) == "missingLocator");
    CHECK(detailOf(scrivi_arcade_mark_apply(a.as(), R"({"op":"update","markID":"mark_nope","note":"x"})")) == "notFound");
    CHECK(failed(scrivi_arcade_mark_apply(a.as(), R"({"op":"delete","markID":"../collected/x"})")));
    CHECK(detailOf(scrivi_arcade_marks(a.as(), "collected_nope")) == "notFound");
    CHECK(markIDs(a, w).size() == 5);

    // An excerpt keeps 1,000 characters, cut between characters.
    std::string longText;
    for (int i = 0; i < 1200; ++i) longText += "é";
    const auto ex = markOp(a, R"({"op":"create","collectedID":)" + q(w) + R"(,"kind":"quotation","locator":{"offset":0},"excerpt":")" + longText + R"("})")
                        .getSubDoc("mark").getString("excerpt");
    CHECK(ex.size() == 2000);

    // Remove and restore: the marks leave and return with their work.
    ok(scrivi_arcade_remove(a.as(), w.c_str()));
    CHECK_FALSE(fs::exists(a.pkg() / "marks" / (hid + ".json")));
    ok(scrivi_arcade_restore(a.as(), w.c_str()));
    CHECK(markIDs(a, w).size() == 6);
    CHECK(a.history(hid).arraySize("entries") == 5);

    // Never in a package, so an imported copy has none.
    const auto p = a.exportTo("m.inkwyncollection", true, true);
    for (const auto& n : zipNames(p)) CHECK_FALSE(n.starts_with("marks/"));
    CHECK(slurp(p).find("some words") == std::string::npos);
    Elsewhere b;
    for (const auto& added : b.import(p).getStringArray("added")) CHECK(markIDs(b, added).empty());
}

TEST_CASE("Clustering: the timeline's ruled rule — equal slices, empty ones absent, anchors at slice centres (SP-272 AC1, Q5, Q13)",
          "[arcade][capi][timeline]") {
    const auto run = [](const std::string& in) {
        const JsonDoc r = ok(scrivi_cluster_positions(in.c_str()));
        std::vector<std::tuple<std::int64_t, std::int64_t, std::vector<std::string>>> out;
        for (std::size_t i = 0; i < r.arraySize("clusters"); ++i) {
            const auto c = r.arrayItem("clusters", i);
            out.emplace_back(c.getInt64("slice"), c.getInt64("anchor"), c.getStringArray("members"));
        }
        return out;
    };
    // Ten slices of 0…100: width 10. Members keep the order given; slices come in order; the end falls in the last.
    const auto c = run(R"({"min":0,"max":100,"slices":10,"items":[{"id":"e","at":95},{"id":"a","at":1},{"id":"b","at":9},{"id":"c","at":10},{"id":"f","at":100}]})");
    REQUIRE(c.size() == 3);
    CHECK(c[0] == std::make_tuple(std::int64_t{0}, std::int64_t{5}, std::vector<std::string>{"a", "b"}));
    CHECK(c[1] == std::make_tuple(std::int64_t{1}, std::int64_t{15}, std::vector<std::string>{"c"}));
    CHECK(c[2] == std::make_tuple(std::int64_t{9}, std::int64_t{95}, std::vector<std::string>{"e", "f"}));
    // Integer slices, as the timeline's: 7 into 3 gives width 2; the remainder lands in the last slice.
    const auto r = run(R"({"min":0,"max":7,"slices":3,"items":[{"id":"x","at":6},{"id":"y","at":7}]})");
    REQUIRE(r.size() == 1);
    CHECK(std::get<0>(r[0]) == 2);
    CHECK(std::get<1>(r[0]) == 5);
    // More slices never merge what fewer kept apart (R3: zooming in refines).
    const std::string items = R"("items":[{"id":"1","at":3},{"id":"2","at":40},{"id":"3","at":41},{"id":"4","at":77}])";
    std::size_t last = 0;
    for (int n : {1, 2, 4, 8, 16, 64}) {
        const auto k = run(R"({"min":0,"max":100,"slices":)" + std::to_string(n) + "," + items + "}");
        CHECK(k.size() >= last);
        last = k.size();
    }
    CHECK(last == 4);
    // A degenerate span and no slices are safe; nothing in, nothing out.
    CHECK(run(R"({"min":5,"max":5,"slices":0,"items":[{"id":"a","at":5}]})").size() == 1);
    CHECK(run(R"({"min":0,"max":10,"slices":3,"items":[]})").empty());
    CHECK(failed(scrivi_cluster_positions("[]")));
}

TEST_CASE("History: a line that changes no field still carries an object of changes (SP-272)", "[arcade][capi]") {
    Shelf a;
    ok(scrivi_arcade_remove(a.as(), a.md.c_str()));
    ok(scrivi_arcade_restore(a.as(), a.md.c_str()));
    const JsonDoc h = a.history(a.md);
    REQUIRE(h.arraySize("entries") >= 2);
    for (std::size_t i = 0; i < h.arraySize("entries"); ++i) CHECK(h.arrayItem("entries", i).getSubDoc("changes").isObject());
}

TEST_CASE("Links: a mark linked into a project, the Arcade World bound once, seen from both ends, unlinked (SP-273 AC1, Q2–Q5)",
          "[arcade][capi]") {
    Shelf a;
    const fs::path root = a.base / "Golem.inkwyn";
    const JsonDoc created = ok(scrivi_create_project(root.c_str(), a.as(), "The Lone Golem", "golem", "identity-001", "persona-001", "Kit"));
    const std::string scene = created.getSubDoc("firstScene").getString("sceneID");
    ok(scrivi_open_project(root.c_str(), a.as(), "identity-001"));
    const std::string world = ok(scrivi_create_world(root.c_str(), (a.base / "Lands.inkwynworld").c_str(), "Lands", "")).getString("worldID");
    const std::string myton = ok(scrivi_create_object(root.c_str(), "character", "Myton", "myton", "identity-001", "persona-001", "Kit",
                                                      world.c_str())).getString("objectID");
    const auto mark = [&](const std::string& kind, const std::string& more) {
        return markOp(a, R"({"op":"create","collectedID":)" + q(a.md) + R"(,"kind":")" + kind +
                             R"(","locator":{"offset":0,"length":4},"fraction":0.2)" + more + "}").getSubDoc("mark").getString("markID");
    };
    const auto cite = mark("citation", R"(,"excerpt":"The stair","label":"p. 12")");
    const auto quote = mark("quotation", R"(,"excerpt":"Words worth keeping")");
    const auto link = [&](const std::string& op) { return scrivi_arcade_link(root.c_str(), a.as(), op.c_str()); };

    // The first link binds the Arcade World; the second does not bind it again.
    const JsonDoc l1 = ok(link(R"({"op":"create","markID":)" + q(cite) + R"(,"fromID":)" + q(myton) + R"(,"relationTypeCode":"cites","note":"the stair"})"));
    CHECK(l1.getBool("bound"));
    CHECK(l1.getSubDoc("edge").getString("from") == cite);   // stored as a source's citation is
    CHECK(l1.getSubDoc("edge").getString("to") == myton);
    const JsonDoc l2 = ok(link(R"({"op":"create","markID":)" + q(quote) + R"(,"fromID":)" + q(scene) + R"(,"relationTypeCode":"quotes"})"));
    CHECK_FALSE(l2.getBool("bound"));
    std::size_t arcadeBindings = 0;
    for (std::size_t i = 0; i < ok(scrivi_list_worlds(root.c_str())).arraySize("worlds"); ++i)
        if (ok(scrivi_list_worlds(root.c_str())).arrayItem("worlds", i).getString("displayName") == "Arcade") ++arcadeBindings;
    CHECK(arcadeBindings == 1);

    // Q4 (amended): a project's scenes read without opening it — what Link to… offers.
    const JsonDoc listed = ok(scrivi_list_scenes(root.c_str()));
    REQUIRE(listed.arraySize("scenes") >= 1);
    CHECK(listed.arrayItem("scenes", 0).getString("sceneID") == scene);

    // From the project: the mark is an endpoint like any other.
    const JsonDoc fromMyton = ok(scrivi_list_edges_for(root.c_str(), myton.c_str()));
    REQUIRE(fromMyton.arraySize("edges") == 1);
    CHECK(fromMyton.arrayItem("edges", 0).getString("otherID") == cite);
    CHECK(fromMyton.arrayItem("edges", 0).getString("otherKind") == "mark");
    // Q6: shown as “excerpt…” — Work title, label.
    CHECK(fromMyton.arrayItem("edges", 0).getString("otherDisplayName").find("\xE2\x80\x94 A Study, Revised, p. 12") != std::string::npos);
    CHECK(fromMyton.arrayItem("edges", 0).getString("otherDisplayName").starts_with("\xE2\x80\x9C"));

    // From the mark: its links in every project given; one never bound is skipped.
    const fs::path other = a.base / "Other.inkwyn";
    ok(scrivi_create_project(other.c_str(), a.as(), "Other", "other", "identity-001", "persona-001", "Kit"));
    const std::string paths = R"({"projects":[)" + q(root.string()) + "," + q(other.string()) + "]}";
    const JsonDoc links = ok(scrivi_arcade_mark_links(a.as(), cite.c_str(), paths.c_str()));
    REQUIRE(links.arraySize("links") == 1);
    CHECK(links.arrayItem("links", 0).getString("projectTitle") == "The Lone Golem");
    CHECK(links.arrayItem("links", 0).getString("projectID") == created.getString("projectID"));
    const JsonDoc one = ok(scrivi_arcade_mark(a.as(), cite.c_str()));
    CHECK(one.getSubDoc("mark").getString("label") == "p. 12");
    CHECK(one.getSubDoc("work").getString("collectedID") == a.md);
    CHECK(one.getSubDoc("work").getString("title") == "A Study, Revised");
    CHECK(detailOf(scrivi_arcade_mark(a.as(), "mark_nope")) == "notFound");
    CHECK(links.arrayItem("links", 0).getString("otherID") == myton);
    CHECK(links.arrayItem("links", 0).getString("label") == "cites");
    CHECK(links.arrayItem("links", 0).getString("note") == "the stair");
    CHECK_FALSE(links.contains("unreadable"));

    // A citation documents an object, never a scene; a mark that does not exist; a duplicate.
    CHECK(detailOf(link(R"({"op":"create","markID":)" + q(cite) + R"(,"fromID":)" + q(scene) + R"(,"relationTypeCode":"cites"})")) == "citesScene");
    CHECK(detailOf(link(R"({"op":"create","markID":"mark_nope","fromID":)" + q(myton) + R"(,"relationTypeCode":"cites"})")) == "notFound");
    CHECK(detailOf(link(R"({"op":"create","markID":)" + q(cite) + R"(,"fromID":)" + q(myton) + R"(,"relationTypeCode":"cites"})")) == "duplicateEdge");

    // The note changes in place, its edge ID kept (T-0459).
    const std::string edge = l1.getSubDoc("edge").getString("edgeID");
    CHECK(ok(scrivi_update_edge(root.c_str(), edge.c_str(), "pp. 12-14")).getString("note") == "pp. 12-14");
    const JsonDoc again = ok(scrivi_list_edges_for(root.c_str(), myton.c_str()));
    REQUIRE(again.arraySize("edges") == 1);
    CHECK(again.arrayItem("edges", 0).getString("edgeID") == edge);
    CHECK(again.arrayItem("edges", 0).getString("note") == "pp. 12-14");
    CHECK(failed(scrivi_update_edge(root.c_str(), "edge_nope", "x")));

    // Unlink; the mark's History holds both.
    ok(link(R"({"op":"delete","edgeID":)" + q(edge) + "}"));
    CHECK(ok(scrivi_list_edges_for(root.c_str(), myton.c_str())).arraySize("edges") == 0);
    const JsonDoc hist = a.history(cite);
    const auto n = hist.arraySize("entries");
    REQUIRE(n >= 3);
    CHECK(hist.arrayItem("entries", n - 2).getString("op") == "link");
    CHECK(hist.arrayItem("entries", n - 1).getString("op") == "unlink");
    CHECK(hist.arrayItem("entries", n - 1).getSubDoc("changes").getSubDoc("project").getString("before") == "The Lone Golem");
    scrivi_free(scrivi_close_project(root.c_str()));
}

TEST_CASE("Copy as Quotation: the excerpt, its authors, title and label (SP-273 AC1, Q7)", "[arcade][capi]") {
    Shelf a;
    ok(scrivi_arcade_update(a.as(), a.md.c_str(),
                            R"({"title":"The *Stairs*","contributors":[{"name":"Ada Byron","role":"author"},{"name":"Ed","role":"editor"},{"name":"Cy","role":"author"}]})"));
    const auto make = [&](const std::string& kind, const std::string& more) {
        return markOp(a, R"({"op":"create","collectedID":)" + q(a.md) + R"(,"kind":")" + kind +
                             R"(","locator":{"offset":0},"fraction":0.1)" + more + "}").getSubDoc("mark").getString("markID");
    };
    const JsonDoc c = ok(scrivi_arcade_quotation(a.as(), make("citation", R"(,"excerpt":"Up we go","label":"p. 12")").c_str()));
    CHECK(c.getString("text") == "\xE2\x80\x9CUp we go\xE2\x80\x9D \xE2\x80\x94 Ada Byron and Cy, The *Stairs*, p. 12");
    CHECK(c.getString("markdown") == "\xE2\x80\x9CUp we go\xE2\x80\x9D \xE2\x80\x94 Ada Byron and Cy, *The \\*Stairs\\**, p. 12");
    const JsonDoc h = ok(scrivi_arcade_quotation(a.as(), make("highlight", R"(,"excerpt":"Down")").c_str()));
    CHECK(h.getString("text") == "\xE2\x80\x9C" "Down\xE2\x80\x9D \xE2\x80\x94 Ada Byron and Cy, The *Stairs*");
    CHECK(detailOf(scrivi_arcade_quotation(a.as(), make("bookmark", "").c_str())) == "noExcerpt");
    CHECK(detailOf(scrivi_arcade_quotation(a.as(), "mark_nope")) == "notFound");
}

TEST_CASE("Citation pages: a source's page moves onto its citations' notes on open, once (SP-273 AC1, Q8, T-0459)", "[arcade][capi]") {
    Arcade a;
    const fs::path root = a.base / "P.inkwyn";
    ok(scrivi_create_project(root.c_str(), a.as(), "P", "p", "identity-001", "persona-001", "Kit"));
    const std::string world = ok(scrivi_create_world(root.c_str(), (a.base / "W.inkwynworld").c_str(), "W", "")).getString("worldID");
    const auto character = [&](const char* name) {
        return ok(scrivi_create_object(root.c_str(), "character", name, name, "identity-001", "persona-001", "Kit", world.c_str())).getString("objectID");
    };
    const auto myton = character("myton"), tin = character("tin");
    const std::string src = ok(scrivi_create_object(root.c_str(), "source", "Stairs", "stairs", "identity-001", "persona-001", "Kit", "")).getString("objectID");
    auto obj = std::move(parseJson(ok(scrivi_open_object(root.c_str(), "source", src.c_str(), "")).getString("objectJson")).value());
    for (const auto& [k, v] : {std::pair{"page", "23"}, std::pair{"author", "A. Writer"}}) {   // attributes are [{k, v}]
        JsonDoc kv;
        kv.setString("k", k);
        kv.setString("v", v);
        obj.appendToArray("attributes", std::move(kv));
    }
    ok(scrivi_save_object(root.c_str(), "source", obj.dump().c_str(), "identity-001", "persona-001", "Kit"));
    ok(scrivi_create_edge(root.c_str(), myton.c_str(), src.c_str(), "cites", ""));
    ok(scrivi_create_edge(root.c_str(), tin.c_str(), src.c_str(), "cites", "ch. 3"));

    ok(scrivi_open_project(root.c_str(), a.as(), "identity-001"));
    std::map<std::string, std::string> notes;
    const JsonDoc edges = ok(scrivi_list_edges_for(root.c_str(), src.c_str()));
    for (std::size_t i = 0; i < edges.arraySize("edges"); ++i)
        notes[edges.arrayItem("edges", i).getString("otherID")] = edges.arrayItem("edges", i).getString("note");
    CHECK(notes[myton] == "23");     // the empty note took the page
    CHECK(notes[tin] == "ch. 3");    // a note already there is kept
    const auto after = std::move(parseJson(ok(scrivi_open_object(root.c_str(), "source", src.c_str(), "")).getString("objectJson")).value());
    std::map<std::string, std::string> kept;
    for (std::size_t i = 0; i < after.arraySize("attributes"); ++i)
        kept[after.arrayItem("attributes", i).getString("k")] = after.arrayItem("attributes", i).getString("v");
    CHECK_FALSE(kept.contains("page"));
    CHECK(kept["author"] == "A. Writer");
    // A second open changes nothing.
    scrivi_free(scrivi_close_project(root.c_str()));
    ok(scrivi_open_project(root.c_str(), a.as(), "identity-001"));
    CHECK(ok(scrivi_list_edges_for(root.c_str(), myton.c_str())).arrayItem("edges", 0).getString("note") == "23");
    scrivi_free(scrivi_close_project(root.c_str()));
}

TEST_CASE("Links inside a .docx: kept in an Arcade work's text, not by Import ▸ Manuscript… (SP-273 AC1, Q10)", "[arcade][capi]") {
    Elsewhere a;
    const std::string rels = R"(<?xml version="1.0"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
                             R"x(<Relationship Id="rId9" Type="hyperlink" Target="https://example.com/a (b)" TargetMode="External"/>)x"
                             R"(</Relationships>)";
    const std::string body =
        R"(<w:p><w:hyperlink w:anchor="_Toc1"><w:r><w:t>Chapter Two</w:t></w:r></w:hyperlink></w:p>)"
        R"(<w:p><w:r><w:t xml:space="preserve">See </w:t></w:r><w:hyperlink r:id="rId9"><w:r><w:rPr><w:i/></w:rPr><w:t>the [site]</w:t></w:r></w:hyperlink>)"
        R"(<w:r><w:t xml:space="preserve"> and </w:t></w:r><w:hyperlink w:anchor="here"><w:r><w:t>the note</w:t></w:r></w:hyperlink><w:r><w:t>.</w:t></w:r></w:p>)"
        R"(<w:p><w:pPr><w:outlineLvl w:val="0"/></w:pPr><w:bookmarkStart w:id="1" w:name="_Toc1"/><w:r><w:t>Chapter Two</w:t></w:r></w:p>)"
        R"(<w:p><w:bookmarkStart w:id="2" w:name="here"/><w:r><w:t>The note itself.</w:t></w:r><w:bookmarkStart w:id="3" w:name="_GoBack"/></w:p>)";
    const auto make = [&] {
        std::vector<std::pair<std::string, std::string>> parts{
            {"[Content_Types].xml", "<?xml version=\"1.0\"?><Types/>"},
            {"word/document.xml", std::string("<?xml version=\"1.0\" encoding=\"UTF-8\"?><w:document xmlns:w=\"") + kW +
                                      "\" xmlns:r=\"r\"><w:body>" + body + "</w:body></w:document>"},
            {"word/_rels/document.xml.rels", rels}};
        return zip(parts);
    };
    const fs::path file = a.file("links.docx", make());
    const auto id = a.admit(file).getString("collectedID");
    const std::string text = slurp(ok(scrivi_arcade_open(a.as(), id.c_str())).getString("path"));
    INFO(text);
    CHECK(text.find("[Chapter Two](#chapter-two)") != std::string::npos);                     // to a heading: its slug
    CHECK(text.find("See [*the [site\\]*](https://example.com/a%20%28b%29) and [the note](#here).") != std::string::npos);
    CHECK(text.find("<a id=\"here\"></a>The note itself.") != std::string::npos);              // a bookmark in the text
    CHECK(text.find("_GoBack") == std::string::npos);
    CHECK(text.find("_Toc1") == std::string::npos);                                             // a heading keeps no anchor

    // Import ▸ Manuscript… is unchanged: the words only, the links reported.
    const JsonDoc read = ok(scrivi_import_manuscript(file.c_str(), "{}"));
    CHECK(read.dump().find("](") == std::string::npos);
    CHECK(read.dump().find("<a id") == std::string::npos);
    bool reported = false;
    for (std::size_t i = 0; i < read.arraySize("report"); ++i) reported = reported || read.arrayItem("report", i).getString("kind") == "link";
    CHECK(reported);
}
