#include "arcade/ArcadeArrangement.hpp"

#include "hall/HallStore.hpp"   // foldForSearch: the Hall's folding (Q13); refeatured (SP-269 Q7)

#include <algorithm>
#include <map>
#include <set>

namespace scrivi::arcade {

namespace {

constexpr const char* kSchema = "scrivi.arcade.v1";

using R = Result<util::JsonDoc>;

R refused(const std::string& why) { return R::failure(Error{ErrorCode::invalidArgument, why}); }

const ArcadeWork* workIn(const std::vector<ArcadeWork>& works, const std::string& id) {
    const auto it = std::ranges::find(works, id, &ArcadeWork::id);
    return it == works.end() ? nullptr : &*it;
}

bool isCollection(const std::string& id) { return id.starts_with("collection_"); }

std::size_t clamped(const util::JsonDoc& op, std::size_t size, std::size_t otherwise) {
    if (!op.contains("index")) return otherwise;
    const int i = op.getInt("index", 0);
    return i < 0 ? 0 : std::min(static_cast<std::size_t>(i), size);
}

bool validSpacing(const std::string& s) { return s == "compact" || s == "balanced" || s == "spacious"; }

bool inAnyCollection(const Collections& c, const std::string& work) {
    return std::ranges::any_of(c, [&](const auto& kv) { return std::ranges::find(kv.second.members, work) != kv.second.members.end(); });
}

void erase(std::vector<std::string>& v, const std::string& id) { std::erase(v, id); }

util::JsonDoc featuredJson(const std::map<std::string, std::string>& featured) {
    util::JsonDoc d = std::move(util::parseJson("{}").value());
    for (const auto& [c, w] : featured) d.setString(c, w);
    return d;
}

std::map<std::string, std::string> featuredFrom(const util::JsonDoc& d) {
    std::map<std::string, std::string> out;
    for (const auto& c : d.objectKeys()) if (const auto w = d.getString(c); !w.empty()) out[c] = w;
    return out;
}

// Q13: Title is a Collection's name; Last Accessed its latest member's (SP-271 Q14); every other key is its first member's. Unknown values sort last either way.
void organize(ArcadeState& s, const Collections& c, const std::vector<ArcadeWork>& works, const std::string& key, bool ascending) {
    struct Key { bool known; std::string text; int64_t number; };
    const auto keyOf = [&](const std::string& arch) -> Key {
        const ArcadeWork* w = nullptr;
        if (isCollection(arch)) {
            const auto it = c.find(arch);
            if (it == c.end()) return {false, {}, 0};
            if (key == "title") return {true, hall::foldForSearch(it->second.name), 0};
            if (key == "accessed") {   // SP-271 Q14: a Collection was last accessed when any of its works was
                std::string latest;
                for (const auto& m : it->second.members) if (const auto* mw = workIn(works, m)) latest = std::max(latest, mw->lastOpenedAt);
                return {!latest.empty(), latest, 0};
            }
            if (!it->second.members.empty()) w = workIn(works, it->second.members.front());
        } else {
            w = workIn(works, arch);
        }
        if (w == nullptr) return {false, {}, 0};
        if (key == "title") return {true, hall::foldForSearch(w->title), 0};
        if (key == "author") return {!w->contributors.empty(), w->contributors.empty() ? "" : hall::foldForSearch(w->contributors.front()), 0};
        if (key == "added") return {!w->addedAt.empty(), w->addedAt, 0};
        if (key == "accessed") return {!w->lastOpenedAt.empty(), w->lastOpenedAt, 0};
        return {w->bytes >= 0, {}, w->bytes};
    };
    std::map<std::string, Key> keys;
    for (const auto& a : s.arches) keys.emplace(a, keyOf(a));
    std::ranges::stable_sort(s.arches, [&](const std::string& x, const std::string& y) {
        const Key& a = keys.at(x);
        const Key& b = keys.at(y);
        if (a.known != b.known) return a.known;
        if (!a.known) return false;
        const int cmp = key == "size" ? (a.number > b.number) - (a.number < b.number) : a.text.compare(b.text);
        return ascending ? cmp < 0 : cmp > 0;
    });
}

Result<void> apply(ArcadeState& s, Collections& c, const util::JsonDoc& op, const std::vector<ArcadeWork>& works,
                   const std::string& now, const std::function<std::string()>& newID, std::vector<util::JsonDoc>& colInverses,
                   std::string* created) {
    const auto fail = [](const std::string& why) { return Result<void>::failure(Error{ErrorCode::invalidArgument, why}); };
    const std::string kind = op.getString("op");
    if (kind == "place") {
        const std::string arch = op.getString("arch");
        if (std::ranges::find(s.arches, arch) == s.arches.end()) return fail("no such arch: " + arch);
        erase(s.arches, arch);
        s.arches.insert(s.arches.begin() + static_cast<std::ptrdiff_t>(clamped(op, s.arches.size(), s.arches.size())), arch);
        return Result<void>::success();
    }
    if (kind == "standAlone") {
        const std::string work = op.getString("work");
        if (workIn(works, work) == nullptr) return fail("not a collected work: " + work);
        erase(s.arches, work);
        s.arches.insert(s.arches.begin() + static_cast<std::ptrdiff_t>(clamped(op, s.arches.size(), 0)), work);
        return Result<void>::success();
    }
    if (kind == "unstand") {
        const std::string work = op.getString("work");
        if (std::ranges::find(s.arches, work) == s.arches.end()) return fail("the work has no arch of its own");
        if (!inAnyCollection(c, work)) return fail("a work in no Collection keeps its own arch");
        erase(s.arches, work);
        return Result<void>::success();
    }
    if (kind == "organize") {
        const std::string key = op.getString("key");
        if (key != "manual" && key != "title" && key != "author" && key != "added" && key != "accessed" && key != "size")
            return fail("organize by manual, title, author, added, accessed or size");
        if (key != "manual") organize(s, c, works, key, op.getBool("ascending", true));
        return Result<void>::success();
    }
    if (kind == "setSpacing") {
        const std::string spacing = op.getString("spacing");
        if (!validSpacing(spacing)) return fail("spacing is compact, balanced or spacious");
        s.spacing = spacing;
        return Result<void>::success();
    }
    if (kind == "restore") {
        s.arches = op.getStringArray("arches");
        if (op.contains("spacing")) {
            if (!validSpacing(op.getString("spacing"))) return fail("spacing is compact, balanced or spacious");
            s.spacing = op.getString("spacing");
        }
        if (op.contains("featured")) s.featured = featuredFrom(op.getSubDoc("featured"));
        return Result<void>::success();
    }
    if (kind == "setFeatured") {
        const std::string col = op.getString("collection"), work = op.getString("work");
        const auto it = c.find(col);
        if (it == c.end()) return fail("no such Collection: " + col);
        if (std::ranges::find(it->second.members, work) == it->second.members.end()) return fail("not in the Collection: " + work);
        s.featured[col] = work;
        return Result<void>::success();
    }
    if (kind == "collection") {
        const Collections before = c;
        std::set<std::string> ids;
        for (const auto& w : works) ids.insert(w.id);
        auto inv = applyCollectionOp(c, op.getSubDoc("collectionOp"), ids, now, newID);
        if (!inv.ok()) return Result<void>::failure(inv.error());
        // A Collection the op brought into being (create, or restore of a deleted one) goes at `index`, else the front.
        for (const auto& [id, col] : c) {
            if (before.contains(id) || std::ranges::find(s.arches, id) != s.arches.end()) continue;
            s.arches.insert(s.arches.begin() + static_cast<std::ptrdiff_t>(clamped(op, s.arches.size(), 0)), id);
            if (created != nullptr && !inv.value().getString("collectionID").empty()) *created = id;
        }
        inv.value().erase("collectionID");
        colInverses.push_back(std::move(inv.value()));
        // A work this left in no Collection and no arch takes its own where its Collection's arch stood (before it).
        std::set<std::string> placed;
        for (const auto& arch : std::vector<std::string>(s.arches)) {
            const auto was = before.find(arch);
            if (was == before.end()) continue;
            std::size_t at = static_cast<std::size_t>(std::ranges::find(s.arches, arch) - s.arches.begin());
            for (const auto& m : was->second.members) {
                if (placed.contains(m) || inAnyCollection(c, m) || std::ranges::find(s.arches, m) != s.arches.end()) continue;
                s.arches.insert(s.arches.begin() + static_cast<std::ptrdiff_t>(at++), m);
                placed.insert(m);
            }
        }
        return Result<void>::success();
    }
    if (kind == "batch") {
        for (std::size_t i = 0; i < op.arraySize("ops"); ++i) {
            if (auto r = apply(s, c, op.arrayItem("ops", i), works, now, newID, colInverses, created); !r.ok()) return r;
        }
        return Result<void>::success();
    }
    return fail("unknown arrangement op: " + kind);
}

std::string haystack(const ArcadeWork& w) {
    std::string hay = w.title + "\n" + w.subtitle;
    for (const auto& n : w.contributors) hay += "\n" + n;
    return hay;
}

}  // namespace

Result<ArcadeState> parseArcade(std::string_view json) {
    auto parsed = util::parseJson(json);
    if (!parsed.ok()) return Result<ArcadeState>::failure(parsed.error());
    const auto& d = parsed.value();
    const auto bad = [](std::string m) { return Result<ArcadeState>::failure({.code = ErrorCode::validationError, .message = std::move(m)}); };
    if (!d.isObject()) return bad("arcade.json is not a JSON object");
    if (const auto schema = d.getString("schema"); schema != kSchema) return bad("arcade.json has an unknown schema: " + schema);
    ArcadeState s;
    s.arches = d.getStringArray("arches");
    s.spacing = d.getString("spacing", "balanced");
    if (!validSpacing(s.spacing)) s.spacing = "balanced";
    s.featured = featuredFrom(d.getSubDoc("featured"));   // SP-269 Q7: absent in an S2 file — the first member is in front
    return Result<ArcadeState>::success(std::move(s));
}

std::string serializeArcade(const ArcadeState& state) {
    util::JsonDoc d;
    d.setString("schema", kSchema);
    d.setString("spacing", state.spacing);
    if (!state.featured.empty()) d.setSubDoc("featured", featuredJson(state.featured));
    for (const auto& a : state.arches) d.appendStringToArray("arches", a);
    if (state.arches.empty()) d.copyMember("arches", util::parseJson(R"({"a":[]})").value(), "a");
    return d.dump(2);
}

void normalizeArcade(ArcadeState& state, const Collections& collections, const std::vector<ArcadeWork>& works) {
    std::vector<std::string> arches;
    std::set<std::string> seen;
    for (const auto& a : state.arches) {
        const bool exists = isCollection(a) ? collections.contains(a) : workIn(works, a) != nullptr;
        if (exists && seen.insert(a).second) arches.push_back(a);
    }
    // To the front, newest first: Collections by when made, works by when added.
    std::vector<std::pair<std::string, std::string>> unplaced;   // (when, id)
    for (const auto& [id, c] : collections) if (!seen.contains(id)) unplaced.emplace_back(c.createdAt, id);
    for (const auto& w : works) if (!seen.contains(w.id) && !inAnyCollection(collections, w.id)) unplaced.emplace_back(w.addedAt, w.id);
    std::ranges::sort(unplaced, std::greater{});
    std::vector<std::string> front;
    for (const auto& [when, id] : unplaced) front.push_back(id);
    arches.insert(arches.begin(), front.begin(), front.end());
    state.arches = std::move(arches);
    std::erase_if(state.featured, [&](const auto& kv) {
        const auto it = collections.find(kv.first);
        return it == collections.end() || std::ranges::find(it->second.members, kv.second) == it->second.members.end();
    });
}

Result<util::JsonDoc> applyArrangementOp(ArcadeState& state, Collections& collections, const util::JsonDoc& op,
                                         const std::vector<ArcadeWork>& works, const std::string& now,
                                         const std::function<std::string()>& newCollectionID, std::string* createdCollection) {
    ArcadeState s = state;
    Collections c = collections;
    std::vector<util::JsonDoc> colInverses;
    std::string created;
    if (auto r = apply(s, c, op, works, now, newCollectionID, colInverses, &created); !r.ok()) return R::failure(r.error());
    // SP-269 Q7: a featured work taken out of its Collection gives the front to its neighbour.
    for (auto& [col, work] : s.featured) {
        const auto was = collections.find(col);
        const auto after = c.find(col);
        if (was != collections.end() && after != c.end()) work = hall::refeatured(work, was->second.members, after->second.members);
    }
    normalizeArcade(s, c, works);

    util::JsonDoc back;   // the arches (and spacing) as they were
    back.setString("op", "restore");
    for (const auto& a : state.arches) back.appendStringToArray("arches", a);
    if (state.arches.empty()) back.copyMember("arches", util::parseJson(R"({"a":[]})").value(), "a");
    back.setString("spacing", state.spacing);
    back.setSubDoc("featured", featuredJson(state.featured));
    util::JsonDoc inverse;
    if (colInverses.empty()) {
        inverse = std::move(back);
    } else {
        inverse.setString("op", "batch");
        for (auto it = colInverses.rbegin(); it != colInverses.rend(); ++it) {
            util::JsonDoc wrap;
            wrap.setString("op", "collection");
            wrap.setSubDoc("collectionOp", std::move(*it));
            inverse.appendToArray("ops", std::move(wrap));
        }
        inverse.appendToArray("ops", std::move(back));
    }
    state = std::move(s);
    collections = std::move(c);
    if (createdCollection != nullptr) *createdCollection = created;
    return R::success(std::move(inverse));
}

util::JsonDoc arrangementView(const ArcadeState& state, const Collections& collections) {
    util::JsonDoc d;
    d.setString("spacing", state.spacing);
    d.setSubDoc("featured", featuredJson(state.featured));
    d.copyMember("arches", util::parseJson(R"({"a":[]})").value(), "a");
    for (const auto& a : state.arches) {
        if (const auto it = collections.find(a); it != collections.end()) {
            d.appendToArray("arches", collectionView(it->second));
        } else {
            util::JsonDoc w;
            w.setString("collectedID", a);
            d.appendToArray("arches", std::move(w));
        }
    }
    return d;
}

std::vector<ArcadeMatch> arcadeFind(const ArcadeState& state, const Collections& collections, const std::vector<ArcadeWork>& works,
                                    std::string_view query) {
    std::vector<std::string> words;
    const std::string q = hall::foldForSearch(query);
    for (std::size_t i = 0; i < q.size();) {
        const auto b = q.find_first_not_of(" \t\r\n", i);
        if (b == std::string::npos) break;
        const auto e = q.find_first_of(" \t\r\n", b);
        words.push_back(q.substr(b, e == std::string::npos ? std::string::npos : e - b));
        i = e == std::string::npos ? q.size() : e;
    }
    std::vector<ArcadeMatch> out;
    if (words.empty()) return out;
    const auto all = [&](const std::string& hay) {
        const auto folded = hall::foldForSearch(hay);
        return std::ranges::all_of(words, [&](const std::string& w) { return folded.find(w) != std::string::npos; });
    };
    for (const auto& arch : state.arches) {
        if (const auto c = collections.find(arch); c != collections.end()) {
            if (c->second.members.empty() && all(c->second.name)) out.push_back({arch, ""});
            for (const auto& m : c->second.members) {
                if (const auto* w = workIn(works, m); w != nullptr && all(haystack(*w) + "\n" + c->second.name)) out.push_back({arch, m});
            }
        } else if (const auto* w = workIn(works, arch); w != nullptr && all(haystack(*w))) {
            out.push_back({arch, arch});
        }
    }
    return out;
}

}  // namespace scrivi::arcade
