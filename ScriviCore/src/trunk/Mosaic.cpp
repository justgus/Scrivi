#include "trunk/Mosaic.hpp"
#include "scrivi/ObjectTypes.hpp"

#include <algorithm>
#include <cmath>
#include <set>

namespace scrivi::trunk {
namespace {

using util::JsonDoc;
using R = Result<MosaicEdit>;

JsonDoc copy(const JsonDoc& d) { return std::move(util::parseJson(d.dump(0)).value()); }

struct State {
    std::string name;
    std::vector<JsonDoc> tiles, links;
    std::vector<std::string> order;

    explicit State(const JsonDoc& d) : name(d.getString("name")), order(d.getStringArray("order")) {
        for (std::size_t i = 0; i < d.arraySize("tiles"); ++i) tiles.push_back(d.arrayItem("tiles", i));
        for (std::size_t i = 0; i < d.arraySize("links"); ++i) links.push_back(d.arrayItem("links", i));
    }
    static JsonDoc* find(std::vector<JsonDoc>& in, const std::string& id) {
        auto it = std::ranges::find_if(in, [&](const JsonDoc& d) { return d.getString("id") == id; });
        return it == in.end() ? nullptr : &*it;
    }
    JsonDoc doc() {
        JsonDoc d;
        d.setString("name", name);
        for (auto& t : tiles) d.appendToArray("tiles", std::move(t));
        for (auto& l : links) d.appendToArray("links", std::move(l));
        for (const auto& o : order) d.appendStringToArray("order", o);
        return d;
    }
};

R refuse(const std::string& why) { return R::failure(Error{ErrorCode::invalidArgument, why}); }

// Whole points: a drag's fractions would only make the History's changes longer.
bool place(JsonDoc& tile, const JsonDoc& from) {
    if (!from.contains("x") || !from.contains("y")) return false;
    const double x = from.getDouble("x"), y = from.getDouble("y");
    if (!std::isfinite(x) || !std::isfinite(y) || std::abs(x) > 1e9 || std::abs(y) > 1e9) return false;
    tile.setInt64("x", std::llround(x));
    tile.setInt64("y", std::llround(y));
    return true;
}

// Name and note: kept when not empty.
void words(JsonDoc& link, const JsonDoc& from) {
    for (const char* k : {"name", "note"}) {
        if (!from.contains(k)) continue;
        link.erase(k);
        if (const auto v = from.getString(k); !v.empty()) link.setString(k, v);
    }
}

bool direction(const std::string& d) { return d == "none" || d == "forward" || d == "both"; }

// A passage's words and where they came from.
std::string passage(JsonDoc& tile, const JsonDoc& in) {
    const auto p = in.getSubDoc("provenance");
    if (in.getString("text").empty()) return "a passage needs its text";
    if (p.getString("projectID").empty() || p.getString("eventID").empty() || p.getString("sceneID").empty())
        return "a passage needs its provenance: projectID, eventID, sceneID";
    tile.setString("text", in.getString("text"));
    tile.setSubDoc("provenance", copy(p));
    return {};
}

// A tile as the writer adds it (Q1): a passage carries its own text and where it came from; a work is named by its ID.
std::string newTile(JsonDoc& tile, const JsonDoc& in) {
    const std::string kind = in.getString("kind");
    if (kind == "passage") {
        if (auto why = passage(tile, in); !why.empty()) return why;
    } else if (kind == "work") {
        if (in.getString("projectID").empty()) return "a work needs its projectID";
        tile.setString("projectID", in.getString("projectID"));
        tile.setString("title", in.getString("title"));
        if (const auto v = in.getString("version"); !v.empty()) tile.setString("version", v);   // [SP-314]: the one placed, when it has several
    } else if (kind == "note") {
        tile.setString("text", in.getString("text"));
    } else if (kind == "object") {   // [SP-301] Q8: a World object, by reference: nothing of it is copied but its name
        const auto k = objectKindFromName(in.getString("objectKind"));
        if (in.getString("objectID").empty() || in.getString("worldID").empty() || in.getString("projectID").empty() || !k || !objectKindIsWorldScoped(*k))
            return "a World object needs its objectID, objectKind, worldID and projectID";
        for (const char* f : {"objectID", "objectKind", "displayName", "worldID", "projectID"}) tile.setString(f, in.getString(f));
    } else {
        return "a tile's kind is passage, work, note or object";
    }
    tile.setString("kind", kind);
    return place(tile, in) ? std::string{} : "a tile needs x and y";
}

}  // namespace

JsonDoc emptyMosaic(const std::string& name) {
    JsonDoc d;
    d.setString("name", name);
    return d;
}

R applyMosaicOps(const JsonDoc& state, const JsonDoc& ops, const std::function<std::string(const char*)>& mint) {
    State s(state);
    MosaicEdit out;
    const auto n = ops.arraySize("ops");
    if (n == 0) return refuse("ops is empty");
    for (std::size_t i = 0; i < n; ++i) {
        const JsonDoc op = ops.arrayItem("ops", i);
        const std::string what = op.getString("op");
        if (i == 0) out.act = what;
        if (what == "add") {
            if (op.arraySize("tiles") == 0) return refuse("add needs tiles");
            for (std::size_t j = 0; j < op.arraySize("tiles"); ++j) {
                JsonDoc tile;
                if (const auto why = newTile(tile, op.arrayItem("tiles", j)); !why.empty()) return refuse(why);
                out.made.push_back(mint("tile_"));
                tile.setString("id", out.made.back());
                s.tiles.push_back(std::move(tile));
            }
        } else if (what == "remove") {
            const auto ids = op.getStringArray("ids");
            if (ids.empty()) return refuse("remove needs ids");
            const std::set<std::string> gone(ids.begin(), ids.end());
            for (const auto& id : gone)
                if (!State::find(s.tiles, id) && !State::find(s.links, id)) return refuse("nothing here has that id: " + id);
            std::erase_if(s.tiles, [&](const JsonDoc& t) { return gone.contains(t.getString("id")); });
            std::erase_if(s.links, [&](const JsonDoc& l) {
                return gone.contains(l.getString("id")) || gone.contains(l.getString("from")) || gone.contains(l.getString("to"));
            });
            std::erase_if(s.order, [&](const std::string& o) { return gone.contains(o); });
        } else if (what == "move") {
            if (op.arraySize("tiles") == 0) return refuse("move needs tiles");
            for (std::size_t j = 0; j < op.arraySize("tiles"); ++j) {
                const auto to = op.arrayItem("tiles", j);
                JsonDoc* t = State::find(s.tiles, to.getString("id"));
                if (!t) return refuse("no tile with that id: " + to.getString("id"));
                if (!place(*t, to)) return refuse("a tile needs x and y");
            }
        } else if (what == "note") {
            JsonDoc* t = State::find(s.tiles, op.getString("id"));
            if (!t || t->getString("kind") != "note") return refuse("only a note's words can be edited");   // AC-T20
            t->setString("text", op.getString("text"));
        } else if (what == "annotate") {   // [SP-302] Q14, Q15: each list given replaces the tile's
            JsonDoc* t = State::find(s.tiles, op.getString("id"));
            if (!t || (t->getString("kind") != "passage" && t->getString("kind") != "note")) return refuse("only a passage or a note has tags and To Dos");
            if (op.contains("tags")) {
                t->erase("tags");
                std::set<std::string> seen;
                for (const auto& tag : op.getStringArray("tags"))
                    if (!tag.empty() && seen.insert(tag).second) t->appendStringToArray("tags", tag);
            }
            if (op.contains("todo")) {
                t->erase("todo");
                for (std::size_t j = 0; j < op.arraySize("todo"); ++j) {
                    const auto from = op.arrayItem("todo", j);
                    if (from.getString("text").empty()) continue;
                    JsonDoc item;
                    item.setString("text", from.getString("text"));
                    item.setBool("done", from.getBool("done"));
                    t->appendToArray("todo", std::move(item));
                }
            }
        } else if (what == "follow" || what == "adopt") {   // [SP-301] Q1, Q6
            JsonDoc* t = State::find(s.tiles, op.getString("id"));
            if (!t || t->getString("kind") != "passage") return refuse("only a passage follows its work");
            if (what == "adopt") {
                if (!t->getBool("follow")) return refuse("this passage does not follow its work");
                if (const auto why = passage(*t, op); !why.empty()) return refuse(why);
                t->erase("seen");
            } else {
                t->erase("follow");
                t->erase("seen");
                if (op.getBool("on")) {
                    t->setBool("follow", true);
                    if (const auto seen = op.getString("seen"); !seen.empty()) t->setString("seen", seen);
                }
            }
        } else if (what == "link") {
            const std::string from = op.getString("from"), to = op.getString("to"), way = op.getString("direction", "none");
            if (from == to || !State::find(s.tiles, from) || !State::find(s.tiles, to))
                return refuse("a connection joins two different tiles");
            if (!direction(way)) return refuse("a connection's direction is none, forward or both");
            JsonDoc l;
            out.made.push_back(mint("link_"));
            l.setString("id", out.made.back());
            l.setString("from", from);
            l.setString("to", to);
            l.setString("direction", way);
            words(l, op);
            s.links.push_back(std::move(l));
        } else if (what == "editLink") {
            JsonDoc* l = State::find(s.links, op.getString("id"));
            if (!l) return refuse("no connection with that id: " + op.getString("id"));
            if (op.getBool("reverse")) {
                const std::string from = l->getString("from");
                l->setString("from", l->getString("to"));
                l->setString("to", from);
            }
            if (op.contains("direction")) {
                if (!direction(op.getString("direction"))) return refuse("a connection's direction is none, forward or both");
                l->setString("direction", op.getString("direction"));
            }
            words(*l, op);
        } else if (what == "order") {
            const auto ids = op.getStringArray("ids");
            std::set<std::string> seen;
            for (const auto& id : ids) {
                const JsonDoc* t = State::find(s.tiles, id);
                if (!t || !seen.insert(id).second) return refuse("the order names each tile once: " + id);
                if (t->getString("kind") == "object") return refuse("a World object has no place in the order");   // [SP-301] Q9
            }
            s.order = ids;
        } else if (what == "rename") {
            s.name = op.getString("name");
        } else {
            return refuse("no such op: " + what);
        }
    }
    out.state = s.doc();
    return R::success(std::move(out));
}

}  // namespace scrivi::trunk
