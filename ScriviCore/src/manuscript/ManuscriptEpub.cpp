#include "manuscript/ManuscriptEpub.hpp"

#include "arcade/ArcadeDocuments.hpp"
#include "arcade/EpubPackage.hpp"
#include "manuscript/ManuscriptDocx.hpp"

#include <array>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace scrivi::manuscript {

namespace {

using namespace epub;

// XHTML's named characters: pugixml knows only XML's five. Latin-1 is U+00A0 onward, in order.
constexpr std::array kLatin1{
    "nbsp", "iexcl", "cent", "pound", "curren", "yen", "brvbar", "sect", "uml", "copy", "ordf", "laquo", "not", "shy", "reg", "macr",
    "deg", "plusmn", "sup2", "sup3", "acute", "micro", "para", "middot", "cedil", "sup1", "ordm", "raquo", "frac14", "frac12", "frac34",
    "iquest", "Agrave", "Aacute", "Acirc", "Atilde", "Auml", "Aring", "AElig", "Ccedil", "Egrave", "Eacute", "Ecirc", "Euml", "Igrave",
    "Iacute", "Icirc", "Iuml", "ETH", "Ntilde", "Ograve", "Oacute", "Ocirc", "Otilde", "Ouml", "times", "Oslash", "Ugrave", "Uacute",
    "Ucirc", "Uuml", "Yacute", "THORN", "szlig", "agrave", "aacute", "acirc", "atilde", "auml", "aring", "aelig", "ccedil", "egrave",
    "eacute", "ecirc", "euml", "igrave", "iacute", "icirc", "iuml", "eth", "ntilde", "ograve", "oacute", "ocirc", "otilde", "ouml",
    "divide", "oslash", "ugrave", "uacute", "ucirc", "uuml", "yacute", "thorn", "yuml"};
static_assert(kLatin1.size() == 96);
const std::map<std::string, std::uint32_t, std::less<>> kOtherNames{
    {"mdash", 0x2014}, {"ndash", 0x2013}, {"hellip", 0x2026}, {"lsquo", 0x2018}, {"rsquo", 0x2019}, {"sbquo", 0x201A},
    {"ldquo", 0x201C}, {"rdquo", 0x201D}, {"bdquo", 0x201E}, {"lsaquo", 0x2039}, {"rsaquo", 0x203A}, {"dagger", 0x2020},
    {"Dagger", 0x2021}, {"bull", 0x2022}, {"prime", 0x2032}, {"Prime", 0x2033}, {"trade", 0x2122}, {"euro", 0x20AC},
    {"OElig", 0x152}, {"oelig", 0x153}, {"Scaron", 0x160}, {"scaron", 0x161}, {"Yuml", 0x178}, {"ensp", 0x2002}, {"emsp", 0x2003},
    {"thinsp", 0x2009}, {"zwnj", 0x200C}, {"zwj", 0x200D}, {"minus", 0x2212}, {"rarr", 0x2192}, {"larr", 0x2190}, {"lowast", 0x2217}};

// The names decoded, soft hyphens dropped, any run of white space one space.
std::string characters(std::string_view raw) {
    std::string out;
    for (std::size_t i = 0; i < raw.size(); ++i) {
        if (raw[i] == '&') {
            const auto end = raw.find(';', i);
            if (end != std::string_view::npos && end - i < 10) {
                const auto name = raw.substr(i + 1, end - i - 1);
                std::uint32_t cp = 0;
                if (const auto it = kOtherNames.find(name); it != kOtherNames.end()) cp = it->second;
                else if (const auto l = std::ranges::find(kLatin1, name); l != kLatin1.end())
                    cp = 0xA0 + static_cast<std::uint32_t>(l - kLatin1.begin());
                if (cp != 0) {
                    if (cp != 0xAD) appendUtf8(out, cp);
                    i = end;
                    continue;
                }
            }
        }
        if (raw.substr(i, 2) == "\xC2\xAD") { ++i; continue; }
        if (std::isspace(static_cast<unsigned char>(raw[i])) != 0) { if (out.empty() || out.back() != ' ') out += ' '; }
        else out += raw[i];
    }
    return out;
}

bool hasWord(const std::string& list, std::initializer_list<std::string_view> words) {
    std::size_t at = 0;
    while (at < list.size()) {
        const auto end = std::min(list.find_first_of(" \t\r\n", at), list.size());
        const auto word = std::string_view(list).substr(at, end - at);
        if (std::ranges::find(words, word) != words.end()) return true;
        at = end + 1;
    }
    return false;
}

// Q6: what a page is, when the book says so — its `epub:type`, a guide's `type`, or the class Inkwyn's own export writes.
std::string bookPage(const std::string& type) {
    if (hasWord(type, {"cover"})) return "cover";
    if (hasWord(type, {"titlepage", "title-page", "halftitlepage", "halftitle"})) return "title page";
    if (hasWord(type, {"toc"})) return "contents";
    if (hasWord(type, {"copyright-page", "copyright"})) return "copyright page";
    return {};
}

// Letters and digits only, lower case: is a heading the chapter's title again?
std::string letters(std::string_view s) {
    std::string out;
    for (const char c : s) {
        const auto u = static_cast<unsigned char>(c);
        if (u >= 0x80 || std::isalnum(u) != 0) out += static_cast<char>(u < 0x80 ? std::tolower(u) : u);
    }
    return out;
}

struct Mark { std::string file, id, title; };

struct Block {
    std::string md, plain;   // `plain`: a heading's words
    int heading = 0;
    bool item = false;
};

struct BookChapter {
    std::string title;
    bool named = false;
    std::vector<Block> blocks;
};

struct Book {
    Zip& zip;
    std::set<std::string> italic, bold;          // the classes the book's own style sheets give a slant or weight
    std::string coverPath;
    std::map<std::string, ImportNote> notes;
    std::vector<std::string> order, pages;       // `pages`: the kinds of page left out, each once
    std::size_t pageCount = 0;
    std::vector<BookChapter> chapters;

    // The document being read.
    std::string file;
    std::map<std::string, std::string> marks;    // element id → the chapter that starts there
    std::vector<Segment> runs;
    std::string listMark;                        // the next paragraph's "- " or "1. "
    int heading = 0;

    void note(const std::string& kind, std::string_view example, std::size_t count = 1) {
        std::string line = trimmed(example);
        if (line.size() > 80) {
            std::size_t n = 80;
            while (n > 0 && (static_cast<unsigned char>(line[n]) & 0xC0) == 0x80) --n;
            line = line.substr(0, n) + "…";
        }
        auto [it, fresh] = notes.try_emplace(kind, ImportNote{kind, 0, line});
        if (fresh) order.push_back(kind);
        it->second.count += count;
    }
    void leftOut(const std::string& page) {
        ++pageCount;
        if (std::ranges::find(pages, page) == pages.end()) pages.push_back(page);
    }
    std::string where() const { return chapters.back().title.empty() ? file : chapters.back().title; }

    void open(const std::string& title, bool named) {
        flush();
        chapters.push_back({title, named, {}});
    }

    void flush() {
        std::string plain;
        for (const auto& r : runs) plain += r.text;
        std::string words = plain;   // a no-break space alone is a spacer, not a paragraph
        for (std::size_t at = 0; (at = words.find("\xC2\xA0", at)) != std::string::npos;) words.replace(at, 2, " ");
        if (trimmed(words).empty()) { runs.clear(); return; }
        auto& blocks = chapters.back().blocks;
        const std::string line = trimmed(words);
        if (heading == 0 && (line == "* * *" || line == "***" || line == "*" || line == "#" || line == "⁂")) {
            blocks.push_back({.md = "* * *", .plain = {}});
        } else {
            if (heading > 0) for (auto& r : runs) r.bold = false;
            std::string md = inlineMarkdown(runs);
            if (heading > 0) {
                std::ranges::replace(md, '\n', ' ');
                blocks.push_back({.md = std::string(static_cast<std::size_t>(std::max(heading, 2)), '#') + " " + md, .plain = line,
                                  .heading = heading});
            } else {
                blocks.push_back({.md = listMark + md, .plain = {}, .item = !listMark.empty()});
            }
        }
        listMark.clear();
        runs.clear();
    }

    void text(std::string_view raw, bool b, bool i) {
        std::string s = characters(raw);
        const bool atStart = runs.empty() || runs.back().text.ends_with(' ') || runs.back().text.ends_with('\n');
        if (atStart && s.starts_with(' ')) s.erase(0, 1);
        if (!s.empty()) runs.push_back({.text = std::move(s), .bold = b, .italic = i, .link = {}, .anchor = {}});
    }

    static std::string plainText(const pugi::xml_node& n) {
        std::string out;
        for (auto c : n.children()) {
            if (c.type() == pugi::node_pcdata || c.type() == pugi::node_cdata) out += c.value();
            else out += plainText(c);
        }
        return trimmed(characters(out));
    }

    void walk(const pugi::xml_node& parent, bool b, bool i, int depth) {
        if (depth > 200) return;   // no book nests so far; a file made to does not exhaust the stack
        int item = 0;
        const std::string list = lower(std::string(local(parent.name())));
        for (auto n : parent.children()) {
            if (n.type() == pugi::node_pcdata || n.type() == pugi::node_cdata) { text(n.value(), b, i); continue; }
            if (n.type() != pugi::node_element) continue;
            const std::string name = lower(std::string(local(n.name())));
            if (name == "script" || name == "style" || name == "head" || name == "template") continue;
            if (const auto it = marks.find(attr(n, "id")); it != marks.end() && !it->first.empty()) open(it->second, true);
            const std::string type = attr(n, "type"), cls = attr(n, "class");
            if (const auto page = bookPage(type.empty() && hasWord(cls, {"titlepage"}) ? "titlepage" : type);
                !page.empty() && name != "a") { flush(); leftOut(page); continue; }
            if (hasWord(type, {"noteref"})) { note("footnote", where()); continue; }
            if (hasWord(type, {"footnote", "footnotes", "endnote", "endnotes", "rearnote", "rearnotes"})) continue;   // counted at its mark
            if (name == "img" || name == "svg" || name == "object" || name == "video" || name == "audio" || name == "image") {
                if (packagePath(file, attr(n, "src")) != coverPath || coverPath.empty()) note("picture", where());
                continue;
            }
            if (name == "math") { note("equation", where()); continue; }
            if (name == "br") { if (!runs.empty()) runs.push_back({.text = "\n", .bold = b, .italic = i, .link = {}, .anchor = {}}); continue; }
            if (name == "hr") { flush(); chapters.back().blocks.push_back({.md = "* * *", .plain = {}}); continue; }

            const std::string style = attr(n, "style");
            bool bold2 = b || name == "strong" || name == "b", italic2 = i || name == "em" || name == "i" || name == "cite" || name == "dfn";
            std::size_t at = 0;
            while (at < cls.size()) {
                const auto end = std::min(cls.find(' ', at), cls.size());
                bold2 = bold2 || bold.contains(cls.substr(at, end - at));
                italic2 = italic2 || italic.contains(cls.substr(at, end - at));
                at = end + 1;
            }
            if (style.find("italic") != std::string::npos) italic2 = true;
            if (style.find("font-weight") != std::string::npos && style.find("bold") != std::string::npos) bold2 = true;

            if (name == "a" && !attr(n, "href").empty()) note("link", plainText(n));
            if (name == "u" || name == "s" || name == "del" || name == "strike") note("formatting", plainText(n));
            const bool isHeading = name.size() == 2 && name[0] == 'h' && name[1] >= '1' && name[1] <= '6';
            static const std::set<std::string> kInline{"a", "abbr", "b", "bdi", "bdo", "big", "cite", "code", "del", "dfn", "em", "font", "i",
                                                       "ins", "kbd", "label", "mark", "q", "s", "samp", "small", "span", "strike", "strong",
                                                       "sub", "sup", "time", "tt", "u", "var", "ruby", "rb", "wbr", "switch", "case", "default"};
            if (kInline.contains(name)) { walk(n, bold2, italic2, depth + 1); continue; }
            flush();
            if (name == "table") note("docxTable", plainText(n));
            if (name == "blockquote") note("formatting", plainText(n));
            if (name == "li") {
                ++item;
                int nesting = 0;
                for (auto up = parent.parent(); up; up = up.parent()) {
                    const auto u = lower(std::string(local(up.name())));
                    if (u == "ul" || u == "ol") ++nesting;
                }
                const int first = list == "ol" && !attr(parent, "start").empty() ? std::max(0, std::atoi(attr(parent, "start").c_str())) : 1;
                listMark = std::string(static_cast<std::size_t>(nesting) * 2, ' ') + (list == "ol" ? std::to_string(first + item - 1) + ". " : "- ");
            }
            const int outer = heading;
            if (isHeading) heading = name[1] - '0';
            walk(n, isHeading ? false : bold2, italic2, depth + 1);
            flush();
            heading = outer;
            if (name == "li") listMark.clear();
        }
    }
};

// The table of contents' entries, in its order. A nested entry inside its parent's own file is a section, not a chapter.
void navList(const pugi::xml_node& ol, const std::string& navPath, const std::string& parentFile, std::vector<Mark>& out) {
    for (auto li : ol.children()) {
        if (local(li.name()) != "li") continue;
        std::string mine = parentFile;
        for (auto c : li.children()) {
            if (local(c.name()) == "a" && !attr(c, "href").empty()) {
                const std::string href = attr(c, "href");
                const auto hash = href.find('#');
                Mark m{packagePath(navPath, href), hash == std::string::npos ? std::string{} : href.substr(hash + 1), Book::plainText(c)};
                if (parentFile.empty() || m.file != parentFile) out.push_back(m);
                mine = m.file;
            } else if (local(c.name()) == "ol") {
                navList(c, navPath, mine, out);
            }
        }
    }
}

void ncxPoints(const pugi::xml_node& parent, const std::string& ncxPath, const std::string& parentFile, std::vector<Mark>& out) {
    for (auto p : parent.children()) {
        if (local(p.name()) != "navPoint") continue;
        std::string mine = parentFile, title, src;
        for (auto c : p.children()) {
            if (local(c.name()) == "navLabel") title = Book::plainText(c);
            if (local(c.name()) == "content") src = attr(c, "src");
        }
        if (!src.empty()) {
            const auto hash = src.find('#');
            Mark m{packagePath(ncxPath, src), hash == std::string::npos ? std::string{} : src.substr(hash + 1), title};
            if (parentFile.empty() || m.file != parentFile) out.push_back(m);
            mine = m.file;
        }
        ncxPoints(p, ncxPath, mine, out);
    }
}

// `.name { font-style: italic }` — commercial books slant and weigh words with classes, not <em>.
void readStyles(const std::string& css, Book& book) {
    std::size_t at = 0;
    while (true) {
        const auto open = css.find('{', at);
        if (open == std::string::npos) return;
        const auto close = std::min(css.find('}', open), css.size());
        const std::string body = lower(css.substr(open + 1, close - open - 1));
        const bool slanted = body.find("font-style") != std::string::npos &&
                             (body.find("italic") != std::string::npos || body.find("oblique") != std::string::npos);
        const auto weight = body.find("font-weight");
        const std::string value = weight == std::string::npos ? "" : trimmed(body.substr(std::min(body.find(':', weight), body.size() - 1) + 1, 8));
        const bool heavy = value.starts_with("bold") || (!value.empty() && value[0] >= '6' && value[0] <= '9');
        if (slanted || heavy) {
            std::string selectors = css.substr(at, open - at);
            std::ranges::replace(selectors, ',', ' ');
            std::size_t s = 0;
            while (s < selectors.size()) {
                const auto end = std::min(selectors.find_first_of(" \t\r\n", s), selectors.size());
                const std::string one = selectors.substr(s, end - s);
                const auto dot = one.find('.');
                if (dot != std::string::npos && one.find_first_of(":#[>+", dot) == std::string::npos && one.find('.', dot + 1) == std::string::npos) {
                    if (slanted) book.italic.insert(one.substr(dot + 1));
                    if (heavy) book.bold.insert(one.substr(dot + 1));
                }
                s = end + 1;
            }
        }
        at = close + 1;
        if (at >= css.size()) return;
    }
}

}  // namespace

bool looksLikeEpub(std::string_view bytes) {
    if (!looksLikeZip(bytes)) return false;
    Zip zip(bytes);
    return zip.has("META-INF/container.xml");
}

Result<ImportedManuscript> importEpub(std::string_view bytes) {
    using R = Result<ImportedManuscript>;
    auto facts = arcade::readEpub(bytes);
    if (!facts.ok()) return R::failure(facts.error());
    if (facts.value().isProtected)
        return R::failure(Error{ErrorCode::invalidArgument,
                                "This book is copy-protected, so it can’t be read as a manuscript.", {}, "protected"});
    Zip zip(bytes);
    std::string opfPath;
    pugi::xml_document opf;
    if (!openPackage(zip, opfPath, opf))
        return R::failure(Error{ErrorCode::invalidArgument, "the file is not a readable EPUB", {}, "notEpub"});

    Book book{.zip = zip};
    std::map<std::string, std::string> paths;       // manifest id → path
    std::map<std::string, std::string> markedPages;   // path → which page the book says it is
    std::string navPath, ncxPath, coverID;
    std::vector<std::string> spine;
    for (auto m : descendants(opf, "meta")) if (attr(m, "name") == "cover") coverID = attr(m, "content");
    for (auto item : descendants(opf, "item")) {
        const std::string path = packagePath(opfPath, attr(item, "href")), media = attr(item, "media-type"), props = attr(item, "properties");
        paths[attr(item, "id")] = path;
        if (hasWord(props, {"nav"})) navPath = path;
        if (hasWord(props, {"cover-image"}) || (!coverID.empty() && attr(item, "id") == coverID && book.coverPath.empty())) book.coverPath = path;
        if (media == "application/x-dtbncx+xml") ncxPath = path;
        if (media == "text/css") if (const auto css = zip.read(path)) readStyles(*css, book);
    }
    for (auto ref : descendants(opf, "itemref")) {
        const auto it = paths.find(attr(ref, "idref"));
        if (it == paths.end()) continue;
        if (attr(ref, "linear") == "no") { book.leftOut("pages outside the reading order"); continue; }
        spine.push_back(it->second);
    }
    for (auto r : descendants(opf, "reference")) {   // EPUB 2's guide
        const std::string href = attr(r, "href");
        if (const auto page = bookPage(attr(r, "type")); !page.empty() && href.find('#') == std::string::npos)
            markedPages[packagePath(opfPath, href)] = page;
    }

    std::vector<Mark> toc;
    pugi::xml_document navDoc;
    if (const auto xml = navPath.empty() ? std::nullopt : zip.read(navPath); xml && parse(navDoc, *xml)) {
        markedPages[navPath] = "contents";
        for (auto nav : descendants(navDoc, "nav")) {
            if (hasWord(attr(nav, "type"), {"toc"})) {
                for (auto ol : nav.children()) if (local(ol.name()) == "ol") navList(ol, navPath, {}, toc);
            } else if (hasWord(attr(nav, "type"), {"landmarks"})) {
                for (auto a : descendants(nav, "a")) {
                    const std::string href = attr(a, "href");
                    if (const auto page = bookPage(attr(a, "type")); !page.empty() && href.find('#') == std::string::npos)
                        markedPages[packagePath(navPath, href)] = page;
                }
            }
        }
    }
    if (toc.empty() && !ncxPath.empty()) {
        pugi::xml_document ncx;
        if (const auto xml = zip.read(ncxPath); xml && parse(ncx, *xml))
            for (auto map : descendants(ncx, "navMap")) ncxPoints(map, ncxPath, {}, toc);
    }
    std::erase_if(toc, [&](const Mark& m) { return std::ranges::find(spine, m.file) == spine.end(); });

    book.chapters.emplace_back();   // what comes before the first entry
    for (const auto& path : spine) {
        if (const auto it = markedPages.find(path); it != markedPages.end()) { book.leftOut(it->second); continue; }
        const auto xml = zip.read(path);
        pugi::xml_document doc;
        if (!xml || !doc.load_buffer(xml->data(), xml->size(), pugi::parse_default | pugi::parse_ws_pcdata)) {
            book.note("unreadablePart", path);
            continue;
        }
        book.file = path;
        book.marks.clear();
        std::optional<std::string> atTop;
        for (const auto& m : toc) {
            if (m.file != path) continue;
            const bool found = !m.id.empty() && doc.find_node([&](const pugi::xml_node& n) { return m.id == n.attribute("id").value(); });
            if (found) book.marks.try_emplace(m.id, m.title);
            else if (!atTop) atTop = m.title;
        }
        if (atTop) book.open(*atTop, true);
        else if (toc.empty()) book.open({}, false);
        book.walk(doc, false, false, 0);
        book.flush();
    }

    ImportedManuscript out;
    out.encoding = "utf-8";
    const auto& md = facts.value().metadata;
    out.title = md.getString("title");
    out.subtitle = md.getString("subtitle");
    for (std::size_t i = 0; i < md.arraySize("contributors"); ++i) {
        const auto c = md.arrayItem("contributors", i);
        if (c.getString("role") == "author") out.authors.push_back(c.getString("name"));
    }
    if (facts.value().cover) out.cover = std::move(facts.value().cover->bytes);

    for (std::size_t ci = 0; ci < book.chapters.size(); ++ci) {
        auto& c = book.chapters[ci];
        // The page's own heading says the title again: "Chapter 1" and "The Road" of "Chapter 1: The Road".
        std::size_t first = 0;
        while (first < c.blocks.size() && c.blocks[first].heading > 0) {
            const std::string h = letters(c.blocks[first].plain), t = letters(c.title);
            if (!c.named && first == 0) c.title = c.blocks[first].plain;   // no contents: a file's first heading names it
            else if (h.empty() || (t.find(h) == std::string::npos && h.find(t) == std::string::npos)) break;
            ++first;
        }
        std::string body;
        for (std::size_t i = first; i < c.blocks.size(); ++i) {
            const bool sameList = i > first && c.blocks[i].item && c.blocks[i - 1].item;
            body += (body.empty() ? "" : sameList ? "\n" : "\n\n") + c.blocks[i].md;
        }
        auto read = importManuscript(body, true, false);
        if (!read.ok()) return R::failure(read.error());
        auto& entries = read.value().range.entries();
        if (entries.empty()) {
            if (!c.named && c.title.empty()) continue;   // nothing on it: a picture, a blank page
            entries.emplace_back();                 // a part's name stands as a chapter
        }
        ++out.chapterCount;
        if (out.chapterCount == 1) out.opensChapter = !c.title.empty();
        for (auto& e : entries) {
            e.chapterID = ChapterID{"~import-" + std::to_string(ci)};
            e.chapterTitle = c.title;
            out.range.append(std::move(e));
        }
    }
    if (std::ranges::all_of(out.range.entries(), [](const RangeEntry& e) { return e.text.empty(); }))
        return R::failure(Error{ErrorCode::invalidArgument, "there is no text to read in this book", {}, "notText"});
    if (book.pageCount > 0) {
        std::string names;
        for (const auto& p : book.pages) names += (names.empty() ? "" : ", ") + p;
        out.report.push_back({"bookPages", book.pageCount, names});
    }
    for (const auto& k : book.order) out.report.push_back(book.notes[k]);
    return R::success(std::move(out));
}

}  // namespace scrivi::manuscript
