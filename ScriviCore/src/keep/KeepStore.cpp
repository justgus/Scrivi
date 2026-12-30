#include "keep/KeepStore.hpp"

#include "keep/KeepTunables.hpp"
#include "util/Hash.hpp"

#include <algorithm>
#include <cmath>

namespace scrivi::keep {

namespace {

constexpr const char* kSchema = "scrivi.keep.v1";

template <typename T>
Result<T> refuse(std::string message) {
    return Result<T>::failure({.code = ErrorCode::validationError, .message = std::move(message)});
}

KeepWork* find(KeepState& s, const std::string& id) {
    const auto it = std::ranges::find(s.works, id, &KeepWork::projectID);
    return it == s.works.end() ? nullptr : &*it;
}

// The version named by `id`; by projectID alone, the one set aside last.
std::vector<KeepWork>::iterator findAside(KeepState& s, const std::string& id, const std::string& projectID) {
    if (!id.empty()) { return std::ranges::find(s.trunk, id, &KeepWork::id); }
    auto best = s.trunk.end();
    for (auto it = s.trunk.begin(); it != s.trunk.end(); ++it) {
        if (it->projectID == projectID && (best == s.trunk.end() || it->setAsideAt >= best->setAsideAt)) { best = it; }
    }
    return best;
}

bool holds(const KeepState& s, const std::string& id) {
    return std::ranges::find(s.works, id, &KeepWork::id) != s.works.end() || std::ranges::find(s.trunk, id, &KeepWork::id) != s.trunk.end();
}

// From where the package is, so the same one added again is the same version to whatever remembers it (a Mosaic's Folio).
std::string versionID(const KeepState& s, const KeepWork& w) {
    const std::string base = w.projectID + "~" + util::sha256Hex(w.lastPath).substr(0, 12);
    std::string id = base;
    for (int n = 2; holds(s, id); ++n) { id = base + "-" + std::to_string(n); }
    return id;
}

// An inverse says where in its list an entry stood (`at`); any other op adds it at the end.
void put(std::vector<KeepWork>& list, KeepWork w, const util::JsonDoc& op) {
    const int64_t n = static_cast<int64_t>(list.size());
    list.insert(list.begin() + std::clamp<int64_t>(op.getInt64("at", n), 0, n), std::move(w));
}

std::ptrdiff_t shelfIndex(const KeepState& s, const std::string& id) {
    const auto it = std::ranges::find(s.shelf, id);
    return it == s.shelf.end() ? -1 : it - s.shelf.begin();
}

bool finite(double v) { return std::isfinite(v); }

util::JsonDoc opWith(const char* name, const std::string& projectID) {
    util::JsonDoc d;
    d.setString("op", name);
    if (!projectID.empty()) { d.setString("projectID", projectID); }
    return d;
}

Result<util::JsonDoc> applyOne(KeepState& s, const util::JsonDoc& op, const std::string& now);

Result<util::JsonDoc> applyBatch(KeepState& s, const util::JsonDoc& op, const std::string& now) {
    KeepState trial = s;
    std::vector<util::JsonDoc> inverses;
    for (std::size_t i = 0; i < op.arraySize("ops"); ++i) {
        auto r = applyOne(trial, op.arrayItem("ops", i), now);
        if (!r.ok()) { return r; }
        inverses.push_back(std::move(r.value()));
    }
    s = std::move(trial);
    util::JsonDoc inv;
    inv.setString("op", "batch");
    for (auto it = inverses.rbegin(); it != inverses.rend(); ++it) { inv.appendToArray("ops", std::move(*it)); }
    return Result<util::JsonDoc>::success(std::move(inv));
}

Result<util::JsonDoc> applyOne(KeepState& s, const util::JsonDoc& op, const std::string& now) {
    using R = Result<util::JsonDoc>;
    if (!op.isObject()) { return refuse<util::JsonDoc>("an op must be a JSON object"); }
    const std::string name = op.getString("op");
    if (name == "batch") { return applyBatch(s, op, now); }
    if (name == "setShelfSide") {
        const std::string side = op.getString("side");
        if (side != "left" && side != "right") { return refuse<util::JsonDoc>("the Shelf's side is left or right"); }
        auto inv = opWith("setShelfSide", "");
        inv.setString("side", s.shelfSide);
        s.shelfSide = side;
        return R::success(std::move(inv));
    }

    const std::string id = op.getString("projectID");
    const std::string version = op.getString("id");   // SP-314: a set-aside version's own ID
    if (id.empty() && version.empty()) { return refuse<util::JsonDoc>("the op has no projectID: " + name); }
    KeepWork* w = find(s, id);

    if (name == "admit") {
        const bool aside = !op.getString("setAsideAt").empty();   // remove's inverse, for a version in the Trunk
        if (w != nullptr && !aside) { return refuse<util::JsonDoc>("the work is already in the Keep: " + id); }
        KeepWork n;
        n.projectID = id;
        n.lastPath  = op.getString("lastPath");
        n.x         = op.getDouble("x");
        n.y         = op.getDouble("y");
        n.scale     = op.contains("scale") ? op.getDouble("scale") : 1.0;
        int64_t top = 0;
        for (const auto& o : s.works) { top = std::max(top, o.z); }
        n.z = op.contains("z") ? op.getInt64("z") : top + 1;   // a newcomer arrives in front
        if (!finite(n.x) || !finite(n.y)) { return refuse<util::JsonDoc>("a position must be a finite number"); }
        if (!(n.scale >= kMinScale && n.scale <= kMaxScale)) { return refuse<util::JsonDoc>("the scale is out of range"); }
        if (op.contains("shelfIndex")) {
            const int64_t at = op.getInt64("shelfIndex");
            if (at < 0 || at > static_cast<int64_t>(s.shelf.size())) { return refuse<util::JsonDoc>("no such Shelf slot"); }
            s.shelf.insert(s.shelf.begin() + at, id);
            n.shelvedAt = op.getString("shelvedAt", now);
        }
        if (!version.empty() && holds(s, version)) { return refuse<util::JsonDoc>("that version is already held: " + version); }
        n.id = version.empty() ? versionID(s, n) : version;
        if (aside) {
            if (op.contains("shelfIndex")) { return refuse<util::JsonDoc>("a work set aside is not on the Shelf"); }
            n.setAsideAt = op.getString("setAsideAt");
            auto inv = opWith("remove", id);
            inv.setString("id", n.id);
            put(s.trunk, std::move(n), op);
            return R::success(std::move(inv));
        }
        put(s.works, std::move(n), op);
        return R::success(opWith("remove", id));
    }
    if (name == "resume") {
        const auto it = findAside(s, version, id);
        if (it == s.trunk.end()) { return refuse<util::JsonDoc>("the work is not set aside: " + (version.empty() ? id : version)); }
        KeepWork back = *it;
        if (find(s, back.projectID) != nullptr) {   // SP-314 Q10: set that one aside in the same batch
            return refuse<util::JsonDoc>("another version of the work is in the Keep: " + back.projectID);
        }
        if (op.contains("shelfIndex")) {
            const int64_t at = op.getInt64("shelfIndex");
            if (at < 0 || at > static_cast<int64_t>(s.shelf.size())) { return refuse<util::JsonDoc>("no such Shelf slot"); }
            s.shelf.insert(s.shelf.begin() + at, back.projectID);
            back.shelvedAt = op.getString("shelvedAt", now);
        } else if (op.contains("x") || op.contains("y")) {
            const double x = op.getDouble("x"), y = op.getDouble("y");
            if (!op.contains("x") || !op.contains("y") || !finite(x) || !finite(y)) {
                return refuse<util::JsonDoc>("a resume needs a finite x and y");
            }
            back.x = x;
            back.y = y;
        }
        auto inv = opWith("setAside", back.projectID);
        inv.setString("setAsideAt", back.setAsideAt);
        inv.setInt64("at", it - s.trunk.begin());
        s.trunk.erase(it);
        back.setAsideAt.clear();
        put(s.works, std::move(back), op);
        return R::success(std::move(inv));
    }
    if (name == "remove" || name == "setPath") {   // a version in the Trunk: named by its ID, or alone in having the projectID
        if (const auto it = version.empty() && w != nullptr ? s.trunk.end() : findAside(s, version, id); it != s.trunk.end()) {
            auto inv = opWith(name == "remove" ? "admit" : "setPath", it->projectID);
            inv.setString("id", it->id);
            inv.setString("lastPath", it->lastPath);
            if (name == "setPath") {
                it->lastPath = op.getString("lastPath");
                return R::success(std::move(inv));
            }
            inv.setDouble("x", it->x);
            inv.setDouble("y", it->y);
            inv.setDouble("scale", it->scale);
            inv.setInt64("z", it->z);
            inv.setString("setAsideAt", it->setAsideAt);
            inv.setInt64("at", it - s.trunk.begin());
            s.trunk.erase(it);
            return R::success(std::move(inv));
        }
        if (!version.empty()) { return refuse<util::JsonDoc>("that version is not in the Trunk: " + version); }
    }
    if (w == nullptr) { return refuse<util::JsonDoc>("the work is not in the Keep: " + id); }

    if (name == "remove") {
        auto inv = opWith("admit", id);
        inv.setString("id", w->id);
        inv.setString("lastPath", w->lastPath);
        inv.setDouble("x", w->x);
        inv.setDouble("y", w->y);
        inv.setDouble("scale", w->scale);
        inv.setInt64("z", w->z);
        if (const auto at = shelfIndex(s, id); at >= 0) {
            inv.setInt64("shelfIndex", at);
            inv.setString("shelvedAt", w->shelvedAt);
            s.shelf.erase(s.shelf.begin() + at);
        }
        std::erase_if(s.works, [&](const KeepWork& o) { return o.projectID == id; });
        return R::success(std::move(inv));
    }
    if (name == "setPath") {
        auto inv = opWith("setPath", id);
        inv.setString("lastPath", w->lastPath);
        w->lastPath = op.getString("lastPath");
        return R::success(std::move(inv));
    }
    if (name == "move") {
        const double x = op.getDouble("x"), y = op.getDouble("y");
        if (!op.contains("x") || !op.contains("y") || !finite(x) || !finite(y)) {
            return refuse<util::JsonDoc>("a move needs a finite x and y");
        }
        auto inv = opWith("move", id);
        inv.setDouble("x", w->x);
        inv.setDouble("y", w->y);
        w->x = x;
        w->y = y;
        return R::success(std::move(inv));
    }
    if (name == "scale") {
        const double scale = op.getDouble("scale");
        if (!(scale >= kMinScale && scale <= kMaxScale)) { return refuse<util::JsonDoc>("the scale is out of range"); }
        auto inv = opWith("scale", id);
        inv.setDouble("scale", w->scale);
        w->scale = scale;
        return R::success(std::move(inv));
    }
    if (name == "restack") {
        if (!op.contains("z")) { return refuse<util::JsonDoc>("a restack needs z"); }
        auto inv = opWith("restack", id);
        inv.setInt64("z", w->z);
        w->z = op.getInt64("z");
        return R::success(std::move(inv));
    }
    if (name == "setAside") {
        KeepWork away = *w;
        away.setAsideAt = op.getString("setAsideAt", now);
        auto inv = opWith("resume", id);
        inv.setString("id", away.id);
        inv.setInt64("at", w - s.works.data());
        if (const auto at = shelfIndex(s, id); at >= 0) {
            inv.setInt64("shelfIndex", at);
            inv.setString("shelvedAt", w->shelvedAt);
            s.shelf.erase(s.shelf.begin() + at);
            away.shelvedAt.clear();
        } else {
            inv.setDouble("x", w->x);
            inv.setDouble("y", w->y);
        }
        s.works.erase(s.works.begin() + (w - s.works.data()));
        put(s.trunk, std::move(away), op);
        return R::success(std::move(inv));
    }
    if (name == "shelve") {
        if (shelfIndex(s, id) >= 0) { return refuse<util::JsonDoc>("the work is already on the Shelf: " + id); }
        const int64_t at = op.contains("index") ? op.getInt64("index") : 0;   // K23: last in, first
        if (at < 0 || at > static_cast<int64_t>(s.shelf.size())) { return refuse<util::JsonDoc>("no such Shelf slot"); }
        s.shelf.insert(s.shelf.begin() + at, id);
        w->shelvedAt = op.getString("shelvedAt", now);
        return R::success(opWith("unshelve", id));
    }
    if (name == "unshelve") {
        const auto at = shelfIndex(s, id);
        if (at < 0) { return refuse<util::JsonDoc>("the work is not on the Shelf: " + id); }
        s.shelf.erase(s.shelf.begin() + at);
        auto inv = opWith("shelve", id);
        inv.setInt64("index", at);
        inv.setString("shelvedAt", w->shelvedAt);
        w->shelvedAt.clear();
        return R::success(std::move(inv));
    }
    if (name == "reorderShelf") {
        const auto from = shelfIndex(s, id);
        if (from < 0) { return refuse<util::JsonDoc>("the work is not on the Shelf: " + id); }
        const int64_t to = op.getInt64("index", -1);
        if (to < 0 || to >= static_cast<int64_t>(s.shelf.size())) { return refuse<util::JsonDoc>("no such Shelf slot"); }
        s.shelf.erase(s.shelf.begin() + from);
        s.shelf.insert(s.shelf.begin() + to, id);
        auto inv = opWith("reorderShelf", id);
        inv.setInt64("index", from);
        return R::success(std::move(inv));
    }
    return refuse<util::JsonDoc>("unknown op: " + name);
}

}  // namespace

Result<KeepState> parseKeep(std::string_view json) {
    auto parsed = util::parseJson(json);
    if (!parsed.ok()) { return Result<KeepState>::failure(parsed.error()); }
    const auto& d = parsed.value();
    if (!d.isObject()) { return refuse<KeepState>("keep.json is not a JSON object"); }
    KeepState s;
    s.shelfSide = d.getString("shelfSide", "right");
    const auto read = [](const util::JsonDoc& w) {
        KeepWork k;
        k.id        = w.getString("id");
        k.projectID = w.getString("projectID");
        k.lastPath  = w.getString("lastPath");
        k.x         = w.getDouble("x");
        k.y         = w.getDouble("y");
        k.scale     = w.getDouble("scale", 1.0);
        k.z         = w.getInt64("z");
        k.shelvedAt = w.getString("shelvedAt");
        k.setAsideAt = w.getString("setAsideAt");
        return k;
    };
    const auto aside = [&s](KeepWork k) {
        if (k.projectID.empty()) { return; }
        if (k.id.empty()) { k.id = versionID(s, k); }
        s.trunk.push_back(std::move(k));
    };
    for (std::size_t i = 0; i < d.arraySize("trunk"); ++i) { aside(read(d.arrayItem("trunk", i))); }
    for (std::size_t i = 0; i < d.arraySize("works"); ++i) {
        KeepWork k = read(d.arrayItem("works", i));
        // Before SP-314 a work set aside stayed in `works`, marked: it belongs to the Trunk's list.
        if (!k.setAsideAt.empty()) { aside(std::move(k)); }
        else if (!k.projectID.empty()) {
            if (k.id.empty()) { k.id = versionID(s, k); }
            s.works.push_back(std::move(k));
        }
    }
    for (const auto& id : d.getStringArray("shelf")) {
        const auto it = std::ranges::find(s.works, id, &KeepWork::projectID);
        if (it != s.works.end()) { s.shelf.push_back(id); }
    }
    return Result<KeepState>::success(std::move(s));
}

util::JsonDoc keepJson(const KeepState& state) {
    util::JsonDoc d;
    d.setString("schema", kSchema);
    d.setString("shelfSide", state.shelfSide);
    const auto entry = [](const KeepWork& w) {
        util::JsonDoc j;
        if (!w.id.empty()) { j.setString("id", w.id); }
        j.setString("projectID", w.projectID);
        j.setString("lastPath", w.lastPath);
        j.setDouble("x", w.x);
        j.setDouble("y", w.y);
        j.setDouble("scale", w.scale);
        j.setInt64("z", w.z);
        if (!w.shelvedAt.empty()) { j.setString("shelvedAt", w.shelvedAt); }   // SP-249: only while shelved
        if (!w.setAsideAt.empty()) { j.setString("setAsideAt", w.setAsideAt); } // SP-294: only while set aside
        return j;
    };
    for (const auto& w : state.works) { d.appendToArray("works", entry(w)); }
    for (const auto& w : state.trunk) { d.appendToArray("trunk", entry(w)); }
    for (const auto& id : state.shelf) { d.appendStringToArray("shelf", id); }
    return d;
}

std::string serializeKeep(const KeepState& state) { return keepJson(state).dump(2); }

Result<util::JsonDoc> applyKeepOp(KeepState& state, const util::JsonDoc& op, const std::string& now) {
    KeepState trial = state;
    auto r = applyOne(trial, op, now);
    if (r.ok()) { state = std::move(trial); }
    return r;
}

}  // namespace scrivi::keep
