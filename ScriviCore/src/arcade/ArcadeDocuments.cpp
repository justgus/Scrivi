#include "arcade/ArcadeDocuments.hpp"

#include "project_package/ProjectArchive.hpp"

#include "miniz.h"
#include "pugixml.hpp"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <map>
#include <functional>
#include <string>
#include <vector>

namespace scrivi::arcade {

namespace {

constexpr std::size_t kMaxPart = 32u << 20;   // a package document or cover far past any real one is not inflated

struct Zip {
    mz_zip_archive z{};
    bool open = false;
    explicit Zip(std::string_view bytes) { open = mz_zip_reader_init_mem(&z, bytes.data(), bytes.size(), 0); }
    ~Zip() { if (open) mz_zip_reader_end(&z); }
    Zip(const Zip&) = delete;
    Zip& operator=(const Zip&) = delete;

    [[nodiscard]] bool has(const std::string& name) { return open && mz_zip_reader_locate_file(&z, name.c_str(), nullptr, 0) >= 0; }
    std::optional<std::string> read(const std::string& name) {
        if (!open) return std::nullopt;
        const int index = mz_zip_reader_locate_file(&z, name.c_str(), nullptr, 0);
        if (index < 0) return std::nullopt;
        mz_zip_archive_file_stat st;
        if (!mz_zip_reader_file_stat(&z, static_cast<mz_uint>(index), &st) || st.m_uncomp_size > kMaxPart) return std::nullopt;
        std::size_t size = 0;
        void* data = mz_zip_reader_extract_to_heap(&z, static_cast<mz_uint>(index), &size, 0);
        if (data == nullptr) return std::nullopt;
        std::string out(static_cast<const char*>(data), size);
        mz_free(data);
        return out;
    }
};

// An element's or attribute's name without its namespace prefix.
std::string_view local(const char* name) {
    std::string_view n{name};
    const auto colon = n.find(':');
    return colon == std::string_view::npos ? n : n.substr(colon + 1);
}

// Every element named `name` (any namespace) below `root`, in document order (pugixml's XPath is compiled out).
std::vector<pugi::xml_node> descendants(const pugi::xml_node& root, std::string_view name) {
    std::vector<pugi::xml_node> out;
    for (auto n = root.first_child(); n; ) {
        if (n.type() == pugi::node_element && local(n.name()) == name) out.push_back(n);
        if (n.first_child()) { n = n.first_child(); continue; }
        while (n && !n.next_sibling() && n != root) n = n.parent();
        if (!n || n == root) break;
        n = n.next_sibling();
    }
    return out;
}

bool parse(pugi::xml_document& doc, const std::string& xml) {
    return static_cast<bool>(doc.load_buffer(xml.data(), xml.size(), pugi::parse_default));   // no DTD is read
}

std::string attr(const pugi::xml_node& node, std::string_view name) {
    for (auto a : node.attributes()) if (local(a.name()) == name) return a.value();
    return {};
}

std::string trimmed(std::string_view s) {
    const auto b = s.find_first_not_of(" \t\r\n");
    if (b == std::string_view::npos) return {};
    return std::string(s.substr(b, s.find_last_not_of(" \t\r\n") - b + 1));
}

std::string lower(std::string s) {
    std::ranges::transform(s, s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

// A path in the package: `href` relative to the OPF's folder, percent-escapes undone, `..` resolved.
std::string packagePath(const std::string& opfPath, const std::string& href) {
    std::string decoded;
    for (std::size_t i = 0; i < href.size(); ++i) {
        if (href[i] == '%' && i + 2 < href.size() && std::isxdigit(static_cast<unsigned char>(href[i + 1])) &&
            std::isxdigit(static_cast<unsigned char>(href[i + 2]))) {
            decoded += static_cast<char>(std::stoi(href.substr(i + 1, 2), nullptr, 16));
            i += 2;
        } else if (href[i] == '#') {
            break;
        } else {
            decoded += href[i];
        }
    }
    const auto slash = opfPath.rfind('/');
    std::string joined = (slash == std::string::npos ? std::string{} : opfPath.substr(0, slash + 1)) + decoded;
    std::vector<std::string> parts;
    std::size_t start = 0;
    while (start <= joined.size()) {
        const auto end = std::min(joined.find('/', start), joined.size());
        const std::string part = joined.substr(start, end - start);
        if (part == "..") { if (!parts.empty()) parts.pop_back(); }
        else if (!part.empty() && part != ".") parts.push_back(part);
        start = end + 1;
    }
    std::string out;
    for (const auto& p : parts) out += (out.empty() ? "" : "/") + p;
    return out;
}

bool isbnDigits(std::string_view s) {
    std::string d;
    for (char c : s) {
        if (std::isdigit(static_cast<unsigned char>(c)) || c == 'X' || c == 'x') d += c;
        else if (c != '-' && c != ' ') return false;
    }
    return d.size() == 10 || d.size() == 13;
}

// The package document: its path in the zip, parsed. False when there is none.
bool openPackage(Zip& zip, std::string& opfPath, pugi::xml_document& opf) {
    const auto containerXml = zip.read("META-INF/container.xml");
    pugi::xml_document container;
    if (!containerXml || !parse(container, *containerXml)) return false;
    for (const auto& n : descendants(container, "rootfile")) {
        opfPath = attr(n, "full-path");
        if (!opfPath.empty()) break;
    }
    const auto opfXml = opfPath.empty() ? std::nullopt : zip.read(opfPath);
    return opfXml && parse(opf, *opfXml);
}

// Font obfuscation (IDPF and Adobe's) hides a font's bytes; it locks nothing a reader shows, so it is not DRM.
bool isFontObfuscation(std::string_view algorithm) {
    return algorithm == "http://www.idpf.org/2008/embedding" || algorithm == "http://ns.adobe.com/pdf/enc#RC";
}

}  // namespace

std::string contributorRole(std::string_view marc) {
    const std::string m = lower(trimmed(marc));
    if (m == "aut") return "author";
    if (m == "edt") return "editor";
    if (m == "trl") return "translator";
    if (m == "ill") return "illustrator";
    return "other";
}

std::pair<std::string, std::string> classifyIdentifier(std::string_view text, std::string_view declaredScheme) {
    const std::string v = trimmed(text);
    const std::string l = lower(v);
    const std::string scheme = lower(std::string(declaredScheme));
    if (l.starts_with("urn:isbn:")) return {"isbn", trimmed(v.substr(9))};
    if (l.starts_with("isbn:")) return {"isbn", trimmed(v.substr(5))};
    if (scheme == "isbn" || isbnDigits(v)) return {"isbn", v};
    if (l.starts_with("doi:")) return {"doi", trimmed(v.substr(4))};
    if (l.starts_with("https://doi.org/")) return {"doi", v.substr(16)};
    if (scheme == "doi" || l.starts_with("10.")) return {"doi", v};
    if (l.starts_with("http://") || l.starts_with("https://")) return {"uri", v};
    return {"other", v};
}

std::optional<Cover> coverImage(std::string bytes) {
    const auto u = [&](std::size_t i) { return static_cast<std::uint32_t>(static_cast<unsigned char>(bytes[i])); };
    Cover c;
    if (bytes.size() >= 24 && bytes.compare(0, 8, "\x89PNG\r\n\x1a\n") == 0) {
        c.extension = ".png";
        c.width = static_cast<int>((u(16) << 24) | (u(17) << 16) | (u(18) << 8) | u(19));
        c.height = static_cast<int>((u(20) << 24) | (u(21) << 16) | (u(22) << 8) | u(23));
    } else if (bytes.size() >= 10 && (bytes.compare(0, 6, "GIF87a") == 0 || bytes.compare(0, 6, "GIF89a") == 0)) {
        c.extension = ".gif";
        c.width = static_cast<int>(u(6) | (u(7) << 8));
        c.height = static_cast<int>(u(8) | (u(9) << 8));
    } else if (bytes.size() >= 4 && u(0) == 0xFF && u(1) == 0xD8) {
        c.extension = ".jpg";
        // The first start-of-frame marker holds the size (SOF0–SOF15, not DHT C4, JPG C8 or DAC CC).
        for (std::size_t i = 2; i + 9 < bytes.size();) {
            if (u(i) != 0xFF) { ++i; continue; }
            const auto marker = u(i + 1);
            if (marker == 0xFF) { ++i; continue; }
            if (marker == 0xD8 || marker == 0x01 || (marker >= 0xD0 && marker <= 0xD7)) { i += 2; continue; }
            const auto length = (u(i + 2) << 8) | u(i + 3);
            if (marker >= 0xC0 && marker <= 0xCF && marker != 0xC4 && marker != 0xC8 && marker != 0xCC) {
                c.height = static_cast<int>((u(i + 5) << 8) | u(i + 6));
                c.width = static_cast<int>((u(i + 7) << 8) | u(i + 8));
                break;
            }
            i += 2 + length;
        }
    } else {
        return std::nullopt;
    }
    if (c.width <= 0 || c.height <= 0) return std::nullopt;
    c.bytes = std::move(bytes);
    return c;
}

Result<DocumentFacts> readEpub(std::string_view bytes) {
    const auto notEpub = [] {
        return Result<DocumentFacts>::failure(Error{ErrorCode::invalidArgument, "the file is not a readable EPUB", {}, "notEpub"});
    };
    Zip zip(bytes);
    std::string opfPath;
    pugi::xml_document opf;
    if (!zip.open || !openPackage(zip, opfPath, opf)) return notEpub();

    DocumentFacts facts;
    pugi::xml_node package = opf.document_element(), metadata, manifest;
    for (auto child : package.children()) {
        if (local(child.name()) == "metadata") metadata = child;
        if (local(child.name()) == "manifest") manifest = child;
    }
    // EPUB 3 refinements: <meta refines="#id" property="…">value</meta>, by the refined element's id.
    std::map<std::string, std::map<std::string, std::string>> refines;
    std::string coverID;
    for (auto m : metadata.children()) {
        if (local(m.name()) != "meta") continue;
        if (attr(m, "name") == "cover") coverID = attr(m, "content");   // EPUB 2
        const std::string target = attr(m, "refines");
        if (target.size() > 1 && target[0] == '#') refines[target.substr(1)][attr(m, "property")] = trimmed(m.text().get());
    }
    auto& md = facts.metadata;
    for (auto e : metadata.children()) {
        const auto name = local(e.name());
        const std::string text = trimmed(e.text().get());
        if (text.empty()) continue;
        const auto& refined = refines[attr(e, "id")];
        if (name == "title") {
            const auto type = refined.contains("title-type") ? refined.at("title-type") : std::string{};
            if (type == "subtitle") { if (!md.contains("subtitle")) md.setString("subtitle", text); }
            else if (!md.contains("title")) md.setString("title", text);
        } else if (name == "creator" || name == "contributor") {
            std::string role = attr(e, "role");   // EPUB 2: opf:role
            if (role.empty() && refined.contains("role")) role = refined.at("role");
            util::JsonDoc c;
            c.setString("name", text);
            c.setString("role", role.empty() ? (name == "creator" ? "author" : "other") : contributorRole(role));
            md.appendToArray("contributors", std::move(c));
        } else if (name == "publisher" && !md.contains("publisher")) {
            md.setString("publisher", text);
        } else if (name == "date" && !md.contains("published")) {
            md.setString("published", text);
        } else if (name == "language" && !md.contains("language")) {
            md.setString("language", text);
        } else if (name == "subject") {
            md.appendStringToArray("subjects", text);
        } else if (name == "identifier") {
            std::string scheme = attr(e, "scheme");   // EPUB 2: opf:scheme
            if (scheme.empty() && refined.contains("identifier-type")) scheme = refined.at("identifier-type");
            const auto [s, v] = classifyIdentifier(text, scheme);
            util::JsonDoc id;
            id.setString("scheme", s);
            id.setString("value", v);
            md.appendToArray("identifiers", std::move(id));
        }
    }
    // The cover: EPUB 3's cover-image item, else EPUB 2's named item.
    std::string coverHref;
    for (auto item : manifest.children()) {
        if (local(item.name()) != "item") continue;
        const std::string props = " " + attr(item, "properties") + " ";
        if (props.find(" cover-image ") != std::string::npos) { coverHref = attr(item, "href"); break; }
        if (!coverID.empty() && attr(item, "id") == coverID) coverHref = attr(item, "href");
    }
    if (!coverHref.empty()) {
        if (auto image = zip.read(packagePath(opfPath, coverHref))) facts.cover = coverImage(std::move(*image));
    }
    // Q8: rights.xml, or anything encrypted beyond font obfuscation.
    facts.isProtected = zip.has("META-INF/rights.xml");
    if (!facts.isProtected) {
        if (const auto enc = zip.read("META-INF/encryption.xml")) {
            pugi::xml_document doc;
            if (parse(doc, *enc)) {
                for (const auto& n : descendants(doc, "EncryptionMethod")) {
                    if (!isFontObfuscation(attr(n, "Algorithm"))) { facts.isProtected = true; break; }
                }
            } else {
                facts.isProtected = true;   // an encryption manifest that cannot be read is treated as locking something
            }
        }
    }
    return Result<DocumentFacts>::success(std::move(facts));
}

Result<EpubBook> readEpubSpine(std::string_view bytes) {
    const auto notEpub = [] {
        return Result<EpubBook>::failure(Error{ErrorCode::invalidArgument, "the file is not a readable EPUB", {}, "notEpub"});
    };
    Zip zip(bytes);
    std::string opfPath;
    pugi::xml_document opf;
    if (!zip.open || !openPackage(zip, opfPath, opf)) return notEpub();
    EpubBook book;
    std::map<std::string, std::string> hrefs;   // manifest id → href
    pugi::xml_node spine;
    for (auto child : opf.document_element().children()) {
        const auto name = local(child.name());
        if (name == "manifest") {
            for (auto item : child.children()) if (local(item.name()) == "item") hrefs[attr(item, "id")] = attr(item, "href");
        } else if (name == "spine") {
            spine = child;
        } else if (name == "metadata") {
            for (auto m : child.children()) {
                if (local(m.name()) == "meta" && attr(m, "property") == "rendition:layout")
                    book.fixedLayout = trimmed(m.text().get()) == "pre-paginated";
            }
        }
    }
    for (auto ref : spine.children()) {
        if (local(ref.name()) != "itemref") continue;
        const auto it = hrefs.find(attr(ref, "idref"));
        if (it == hrefs.end() || it->second.empty()) continue;
        EpubSpineItem item{.href = packagePath(opfPath, it->second)};
        if (const int index = mz_zip_reader_locate_file(&zip.z, item.href.c_str(), nullptr, 0); index >= 0) {
            mz_zip_archive_file_stat st;
            if (mz_zip_reader_file_stat(&zip.z, static_cast<mz_uint>(index), &st)) item.bytes = st.m_uncomp_size;
        } else {
            continue;   // a spine item the package does not hold cannot be shown
        }
        book.spine.push_back(std::move(item));
    }
    if (book.spine.empty()) return notEpub();
    return Result<EpubBook>::success(std::move(book));
}

Result<void> unpackEpub(std::string_view bytes, const std::filesystem::path& dest) {
    const auto fail = [&](ErrorCode code, const std::string& why, const char* reason) {
        std::error_code ec;
        std::filesystem::remove_all(dest, ec);
        return Result<void>::failure(Error{code, why, dest.string(), reason});
    };
    Zip zip(bytes);
    if (!zip.open) return fail(ErrorCode::invalidArgument, "the file is not a readable EPUB", "notEpub");
    std::error_code ec;
    if (!std::filesystem::create_directories(dest, ec) || ec) return fail(ErrorCode::ioError, "the reading cache cannot be made", "");
    const mz_uint n = mz_zip_reader_get_num_files(&zip.z);
    for (mz_uint i = 0; i < n; ++i) {
        mz_zip_archive_file_stat st;
        if (!mz_zip_reader_file_stat(&zip.z, i, &st)) return fail(ErrorCode::invalidArgument, "the file is not a readable EPUB", "notEpub");
        const std::string name = st.m_filename;
        if (!project_package::ProjectArchive::safeEntryName(name))
            return fail(ErrorCode::invalidArgument, "the book holds a path that leaves it: " + name, "unsafeEntry");
        const auto target = dest / std::filesystem::path(name);
        if (st.m_is_directory) { std::filesystem::create_directories(target, ec); continue; }
        std::filesystem::create_directories(target.parent_path(), ec);
        if (!mz_zip_reader_extract_to_file(&zip.z, i, target.string().c_str(), 0))
            return fail(ErrorCode::ioError, "the book cannot be unpacked: " + name, "unreadable");
    }
    return Result<void>::success();
}

DocumentFacts readDocxProperties(std::string_view bytes) {
    DocumentFacts facts;
    Zip zip(bytes);
    const auto core = zip.read("docProps/core.xml");
    pugi::xml_document doc;
    if (!core || !parse(doc, *core)) return facts;
    auto& md = facts.metadata;
    for (auto e : doc.document_element().children()) {
        const auto name = local(e.name());
        const std::string text = trimmed(e.text().get());
        if (text.empty()) continue;
        if (name == "title") md.setString("title", text);
        else if (name == "language") md.setString("language", text);
        else if (name == "creator") {
            util::JsonDoc c;
            c.setString("name", text);
            c.setString("role", "author");
            md.appendToArray("contributors", std::move(c));
        } else if (name == "subject") md.appendStringToArray("subjects", text);
        else if (name == "keywords") {
            std::size_t start = 0;
            while (start < text.size()) {
                const auto end = std::min(text.find_first_of(",;", start), text.size());
                if (const auto k = trimmed(std::string_view(text).substr(start, end - start)); !k.empty()) md.appendStringToArray("subjects", k);
                start = end + 1;
            }
        }
    }
    return facts;
}

namespace {

std::string localName(const pugi::xml_node& n) {
    const std::string name = n.name();
    const auto colon = name.find(':');
    return lower(colon == std::string::npos ? name : name.substr(colon + 1));
}

bool isBlock(const pugi::xml_node& n) {
    static const char* const kBlocks[] = {"p", "aside", "li", "dd", "dt", "div", "section", "blockquote", "td", "footer", "body"};
    const std::string name = localName(n);
    return std::ranges::any_of(kBlocks, [&](const char* b) { return name == b; });
}

// The text below `n`, a blank line between blocks, runs of white space as one space; scripts and styles left out.
void noteText(const pugi::xml_node& n, std::string& out) {
    for (const pugi::xml_node& c : n.children()) {
        if (c.type() == pugi::node_pcdata || c.type() == pugi::node_cdata) {
            for (const char ch : std::string_view(c.value())) {
                const bool space = std::isspace(static_cast<unsigned char>(ch)) != 0;
                if (!space) out.push_back(ch);
                else if (!out.empty() && out.back() != ' ' && out.back() != '\n') out.push_back(' ');
            }
        } else if (c.type() == pugi::node_element) {
            const std::string name = localName(c);
            if (name == "script" || name == "style") continue;
            const bool block = isBlock(c) || name == "br";
            if (block) { while (!out.empty() && out.back() == ' ') out.pop_back(); if (!out.empty() && out.back() != '\n') out += "\n\n"; }
            noteText(c, out);
        }
    }
}

}  // namespace

Result<std::string> epubNoteText(std::string_view xhtml, std::string_view id) {
    const auto notFound = [] { return Result<std::string>::failure(Error{ErrorCode::invalidArgument, "no such note", {}, "notFound"}); };
    pugi::xml_document doc;
    if (id.empty() || !doc.load_buffer(xhtml.data(), xhtml.size(), pugi::parse_default | pugi::parse_ws_pcdata)) return notFound();
    const pugi::xml_node target = doc.find_node([&](const pugi::xml_node& n) {
        return n.type() == pugi::node_element && std::string_view(n.attribute("id").value()) == id;
    });
    if (!target) return notFound();
    pugi::xml_node note = target;   // an anchor inside a paragraph: the paragraph
    while (!isBlock(note) && note.parent() && note.parent().type() == pugi::node_element) note = note.parent();
    if (localName(note) == "body") note = target;   // never the whole chapter
    if (note != target) {   // a note begins at its target; text before it means a link back into the text
        // 1: text comes first; 2: the target comes first; 0: neither, in this subtree
        const std::function<int(const pugi::xml_node&)> first = [&](const pugi::xml_node& n) {
            if (n == target) return 2;
            if (n.type() == pugi::node_pcdata)
                return std::string_view(n.value()).find_first_not_of(" \t\r\n") != std::string_view::npos ? 1 : 0;
            for (pugi::xml_node c = n.first_child(); c; c = c.next_sibling())
                if (const int r = first(c)) return r;
            return 0;
        };
        if (first(note) == 1) return Result<std::string>::failure(Error{ErrorCode::invalidArgument, "a link back to the text", {}, "backLink"});
    }
    std::string out;
    noteText(note, out);
    while (!out.empty() && (out.back() == ' ' || out.back() == '\n')) out.pop_back();
    const auto first = out.find_first_not_of(" \n");
    out = first == std::string::npos ? std::string() : out.substr(first);
    if (out.empty()) return notFound();
    constexpr std::size_t kLongest = 4000;   // a popup, not a chapter
    if (out.size() > kLongest) {
        std::size_t cut = kLongest;
        while (cut > 0 && (static_cast<unsigned char>(out[cut]) & 0xC0) == 0x80) --cut;   // never inside a UTF-8 character
        out = out.substr(0, cut) + "…";
    }
    return Result<std::string>::success(std::move(out));
}

}  // namespace scrivi::arcade

