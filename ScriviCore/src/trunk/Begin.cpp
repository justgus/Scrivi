#include "trunk/Begin.hpp"

#include <algorithm>
#include <map>
#include <set>
#include <string_view>

namespace scrivi::trunk {
namespace {

using util::JsonDoc;

struct Span { std::string sceneID; std::size_t offset = 0, length = 0; };
struct Part { bool heading = false; std::string title, text; };

constexpr std::string_view kBreak = "* * *\n\n";   // between scenes in a work's text
// A copy balances emphasis cut at a scene's edge, so a part may be a few marks longer than the span it was taken from.
constexpr std::size_t kMarks = 3;

// Q3: a passage's text as the Trunk joined it — each scene's words, a blank line between, `# Title` before one that opened its
// chapter — taken apart again. False when it does not divide exactly so.
bool divide(const std::string& text, const std::vector<Span>& spans, std::size_t i, std::size_t at, std::vector<Part>& out,
            std::set<std::pair<std::size_t, std::size_t>>& failed) {
    if (i == spans.size()) return false;
    if (failed.contains({i, at})) return false;
    const auto words = [&](std::size_t from, bool heading, const std::string& title) {
        const std::size_t want = spans[i].length;
        if (i + 1 == spans.size()) {
            if (text.size() < from + want || text.size() - from > want + kMarks) return false;
            out.push_back({heading, title, text.substr(from)});
            return true;
        }
        for (std::size_t n = want; n <= want + kMarks; ++n) {
            if (from + n + 2 > text.size() || text.compare(from + n, 2, "\n\n") != 0) continue;
            out.push_back({heading, title, text.substr(from, n)});
            const auto next = from + n + 2;   // a passage from the Spyglass is the work's text: a scene break is written in it
            if (text.compare(next, kBreak.size(), kBreak) == 0 && divide(text, spans, i + 1, next + kBreak.size(), out, failed)) return true;
            if (divide(text, spans, i + 1, next, out, failed)) return true;
            out.pop_back();
        }
        return false;
    };
    if (text.compare(at, 2, "# ") == 0) {
        const auto end = text.find("\n\n", at);
        if (end != std::string::npos && text.find('\n', at) == end && words(end + 2, true, text.substr(at + 2, end - at - 2))) return true;
    }
    if (words(at, false, {})) return true;
    failed.insert({i, at});
    return false;
}

void join(std::string& outline, const std::string& more) {
    if (more.empty()) return;
    if (!outline.empty()) outline += "\n\n";
    outline += more;
}

void addTags(BeginScene& s, const JsonDoc& tile) {
    for (auto& t : tile.getStringArray("tags"))
        if (std::ranges::find(s.tags, t) == s.tags.end()) s.tags.push_back(t);
}
void addTodo(BeginScene& s, const JsonDoc& tile) {
    for (std::size_t i = 0; i < tile.arraySize("todo"); ++i) {
        const auto t = tile.arrayItem("todo", i);
        s.todo.push_back({t.getString("text"), t.getBool("done")});
    }
}

std::vector<BeginScene> scenesOf(const JsonDoc& tile) {
    const auto p = tile.getSubDoc("provenance");
    const std::string text = tile.getString("text");
    const auto span = [](const JsonDoc& d) {
        return Span{d.getString("sceneID"), static_cast<std::size_t>(std::max<int64_t>(d.getInt64("offsetUtf8"), 0)),
                    static_cast<std::size_t>(std::max<int64_t>(d.getInt64("length"), 0))};
    };
    std::vector<Span> spans;
    for (std::size_t i = 0; i < p.arraySize("scenes"); ++i)
        if (auto s = span(p.arrayItem("scenes", i)); s.length > 0) spans.push_back(std::move(s));   // a scene break's empty side has no words
    if (spans.empty()) spans.push_back(span(p));
    std::vector<Part> parts;
    std::set<std::pair<std::size_t, std::size_t>> failed;
    if (!divide(text, spans, 0, 0, parts, failed)) {   // it cannot be told: one scene, every word kept
        parts = {{false, {}, text}};
        spans.resize(1);
    }
    std::vector<BeginScene> out;
    for (std::size_t i = 0; i < parts.size(); ++i) {
        BeginScene s;
        s.opensChapter = parts[i].heading;
        s.chapterTitle = parts[i].title;
        s.text = parts[i].text;
        s.projectID = p.getString("projectID");
        s.workTitle = p.getString("workTitle");
        s.eventID = p.getString("eventID");
        s.sceneID = spans[i].sceneID;
        s.offset = spans[i].offset;
        s.length = spans[i].length;
        if (i == 0) {
            s.chapterFrom = p.getString("chapterTitle");
            s.sceneFrom = p.getString("sceneTitle");
        } else {   // the entry names only its first scene; the headings say when the chapter changes
            s.chapterFrom = parts[i].heading ? parts[i].title : out.back().chapterFrom;
        }
        addTags(s, tile);
        out.push_back(std::move(s));
    }
    return out;
}

}  // namespace

std::string workKey(const JsonDoc& tile) {
    auto version = tile.getString("version");
    return version.empty() ? tile.getString("projectID") : version;
}

BeginPlan planBegin(const JsonDoc& mosaic, const std::map<std::string, std::vector<BeginScene>>& works) {
    std::map<std::string, JsonDoc> tiles;
    for (std::size_t i = 0; i < mosaic.arraySize("tiles"); ++i) {
        auto t = mosaic.arrayItem("tiles", i);
        auto id = t.getString("id");
        tiles.emplace(std::move(id), std::move(t));
    }
    const auto order = mosaic.getStringArray("order");
    const std::set<std::string> ordered(order.begin(), order.end());
    // Q13: a note connected to an ordered passage, note or work, itself outside the order, belongs to that scene.
    std::map<std::string, std::set<std::string>> notesOf;
    std::set<std::string> used;
    for (std::size_t i = 0; i < mosaic.arraySize("links"); ++i) {
        const auto l = mosaic.arrayItem("links", i);
        const std::string a = l.getString("from"), b = l.getString("to");
        for (const auto& [note, of] : {std::pair{a, b}, std::pair{b, a}}) {
            const auto n = tiles.find(note), t = tiles.find(of);
            if (n == tiles.end() || t == tiles.end() || n->second.getString("kind") != "note" || ordered.contains(note) || !ordered.contains(of)) continue;
            if (const auto k = t->second.getString("kind"); k != "passage" && k != "note" && k != "work") continue;
            notesOf[of].insert(note);
            used.insert(note);
        }
    }
    BeginPlan plan;
    bool afterWork = false;
    for (const auto& id : order) {
        const auto it = tiles.find(id);
        if (it == tiles.end()) continue;
        const JsonDoc& tile = it->second;
        std::vector<BeginScene> made;
        if (const auto kind = tile.getString("kind"); kind == "passage") {
            made = scenesOf(tile);
        } else if (kind == "note") {
            made.emplace_back();
            made[0].outline = tile.getString("text");
            addTags(made[0], tile);
            ++plan.planned;
        } else {
            const auto work = works.find(workKey(tile));
            if (work == works.end() || work->second.empty()) { plan.unread.push_back(tile.getString("title")); continue; }
            made = work->second;
            for (auto& s : made) { s.workTitle = tile.getString("title"); s.source = work->first; }
            ++plan.works;
        }
        // [SP-312] Q4: what follows a whole work is not in its last chapter.
        if (afterWork) made[0].opensChapter = true;
        afterWork = tile.getString("kind") == "work";
        addTodo(made[0], tile);
        std::vector<const JsonDoc*> notes;
        for (const auto& n : notesOf[id]) notes.push_back(&tiles.at(n));
        std::ranges::stable_sort(notes, [](const JsonDoc* a, const JsonDoc* b) {   // as they lie
            return std::pair{a->getInt64("y"), a->getInt64("x")} < std::pair{b->getInt64("y"), b->getInt64("x")};
        });
        for (const auto* n : notes) {
            join(made[0].outline, n->getString("text"));
            addTags(made[0], *n);
            addTodo(made[0], *n);
        }
        for (auto& s : made) plan.scenes.push_back(std::move(s));
    }
    for (const auto& [id, t] : tiles)
        if (t.getString("kind") == "note" && !ordered.contains(id) && !used.contains(id)) ++plan.notesLeft;
    return plan;
}

}  // namespace scrivi::trunk
