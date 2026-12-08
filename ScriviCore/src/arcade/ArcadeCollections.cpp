#include "arcade/ArcadeCollections.hpp"

#include <algorithm>
#include <utility>

namespace scrivi::arcade {

namespace {

using R = Result<util::JsonDoc>;

R refused(const std::string& why) { return R::failure(Error{ErrorCode::invalidArgument, why}); }

std::string trimmed(const std::string& s) {
    const auto b = s.find_first_not_of(" \t\r\n");
    return b == std::string::npos ? std::string{} : s.substr(b, s.find_last_not_of(" \t\r\n") - b + 1);
}

// An insertion index: absent or past the end = the end.
std::size_t at(const util::JsonDoc& op, std::size_t size) {
    if (!op.contains("index")) return size;
    const int i = op.getInt("index", static_cast<int>(size));
    return i < 0 ? 0 : std::min(static_cast<std::size_t>(i), size);
}

util::JsonDoc opNamed(const char* name) {
    util::JsonDoc d;
    d.setString("op", name);
    return d;
}

std::ptrdiff_t indexOf(const Collection& c, const std::string& work) {
    const auto it = std::ranges::find(c.members, work);
    return it == c.members.end() ? -1 : it - c.members.begin();
}

R apply(Collections& state, const util::JsonDoc& op, const std::set<std::string>& works, const std::string& now,
        const std::function<std::string()>& newID) {
    const std::string kind = op.getString("op");
    auto find = [&](const std::string& key) -> Collection* {
        auto it = state.find(op.getString(key));
        return it == state.end() ? nullptr : &it->second;
    };
    if (kind == "create") {
        Collection c;
        c.id = op.getString("collectionID");
        if (c.id.empty()) c.id = newID();
        if (state.contains(c.id)) return refused("a Collection with that ID exists");
        c.name = trimmed(op.getString("name"));
        if (c.name.empty()) return refused("a Collection needs a name");
        c.description = op.getString("description");
        c.createdBy = op.getString("createdBy");
        c.createdAt = now;
        for (const auto& w : op.getStringArray("members")) {
            if (!works.contains(w)) return refused("not a collected work: " + w);
            if (std::ranges::find(c.members, w) == c.members.end()) c.members.push_back(w);
        }
        auto inverse = opNamed("delete");
        inverse.setString("collection", c.id);
        inverse.setString("collectionID", c.id);   // the created Collection, for the caller
        state.emplace(c.id, std::move(c));
        return R::success(std::move(inverse));
    }
    if (kind == "rename" || kind == "describe") {
        Collection* c = find("collection");
        if (c == nullptr) return refused("no such Collection");
        auto inverse = opNamed(kind.c_str());
        inverse.setString("collection", c->id);
        if (kind == "rename") {
            const std::string name = trimmed(op.getString("name"));
            if (name.empty()) return refused("a Collection needs a name");
            inverse.setString("name", c->name);
            c->name = name;
        } else {
            inverse.setString("description", c->description);
            c->description = op.getString("description");
        }
        return R::success(std::move(inverse));
    }
    if (kind == "add" || kind == "copy") {
        Collection* c = find(kind == "add" ? "collection" : "to");
        const std::string work = op.getString("work");
        if (c == nullptr) return refused("no such Collection");
        if (!works.contains(work)) return refused("not a collected work: " + work);
        if (indexOf(*c, work) >= 0) return refused("the work is already in that Collection");
        c->members.insert(c->members.begin() + static_cast<std::ptrdiff_t>(at(op, c->members.size())), work);
        auto inverse = opNamed("removeMember");
        inverse.setString("collection", c->id);
        inverse.setString("work", work);
        return R::success(std::move(inverse));
    }
    if (kind == "removeMember") {
        Collection* c = find("collection");
        const std::string work = op.getString("work");
        if (c == nullptr) return refused("no such Collection");
        const auto i = indexOf(*c, work);
        if (i < 0) return refused("the work is not in that Collection");
        c->members.erase(c->members.begin() + i);
        auto inverse = opNamed("add");
        inverse.setString("collection", c->id);
        inverse.setString("work", work);
        inverse.setInt("index", static_cast<int>(i));
        return R::success(std::move(inverse));
    }
    if (kind == "reorder") {
        Collection* c = find("collection");
        const std::string work = op.getString("work");
        if (c == nullptr) return refused("no such Collection");
        const auto i = indexOf(*c, work);
        if (i < 0) return refused("the work is not in that Collection");
        c->members.erase(c->members.begin() + i);
        c->members.insert(c->members.begin() + static_cast<std::ptrdiff_t>(at(op, c->members.size())), work);
        auto inverse = opNamed("reorder");
        inverse.setString("collection", c->id);
        inverse.setString("work", work);
        inverse.setInt("index", static_cast<int>(i));
        return R::success(std::move(inverse));
    }
    if (kind == "move") {
        Collection* from = find("from");
        Collection* to = find("to");
        const std::string work = op.getString("work");
        if (from == nullptr || to == nullptr) return refused("no such Collection");
        if (from == to) return refused("a move needs two Collections; reorder within one");
        const auto i = indexOf(*from, work);
        if (i < 0) return refused("the work is not in that Collection");
        if (indexOf(*to, work) >= 0) return refused("the work is already in that Collection");
        from->members.erase(from->members.begin() + i);
        to->members.insert(to->members.begin() + static_cast<std::ptrdiff_t>(at(op, to->members.size())), work);
        auto inverse = opNamed("move");
        inverse.setString("from", to->id);
        inverse.setString("to", from->id);
        inverse.setString("work", work);
        inverse.setInt("index", static_cast<int>(i));
        return R::success(std::move(inverse));
    }
    if (kind == "delete") {
        Collection* c = find("collection");
        if (c == nullptr) return refused("no such Collection");
        auto inverse = opNamed("restore");
        inverse.setSubDoc("state", collectionView(*c));
        state.erase(c->id);
        return R::success(std::move(inverse));
    }
    if (kind == "restore") {
        Collection c = collectionFrom(op.getSubDoc("state"));
        if (c.id.empty() || trimmed(c.name).empty()) return refused("a restored Collection needs its ID and name");
        for (const auto& w : c.members) if (!works.contains(w)) return refused("not a collected work: " + w);
        util::JsonDoc inverse;
        if (auto it = state.find(c.id); it != state.end()) {
            inverse = opNamed("restore");
            inverse.setSubDoc("state", collectionView(it->second));
        } else {
            inverse = opNamed("delete");
            inverse.setString("collection", c.id);
        }
        state.insert_or_assign(c.id, std::move(c));
        return R::success(std::move(inverse));
    }
    if (kind == "batch") {
        std::vector<util::JsonDoc> inverses;
        for (std::size_t i = 0; i < op.arraySize("ops"); ++i) {
            auto r = apply(state, op.arrayItem("ops", i), works, now, newID);
            if (!r.ok()) return r;
            inverses.push_back(std::move(r.value()));
        }
        auto inverse = opNamed("batch");
        for (auto it = inverses.rbegin(); it != inverses.rend(); ++it) inverse.appendToArray("ops", std::move(*it));
        return R::success(std::move(inverse));
    }
    return refused("unknown Collection op: " + kind);
}

}  // namespace

Result<util::JsonDoc> applyCollectionOp(Collections& state, const util::JsonDoc& op, const std::set<std::string>& works,
                                        const std::string& now, const std::function<std::string()>& newID) {
    Collections trial = state;   // all or nothing: a batch refused part-way leaves nothing changed
    auto r = apply(trial, op, works, now, newID);
    if (r.ok()) state = std::move(trial);
    return r;
}

util::JsonDoc collectionView(const Collection& c) {
    util::JsonDoc d;
    d.setString("collectionID", c.id);
    d.setString("name", c.name);
    d.setString("description", c.description);
    for (const auto& m : c.members) d.appendStringToArray("members", m);
    if (c.members.empty()) d.copyMember("members", util::parseJson(R"({"m":[]})").value(), "m");
    d.setString("createdBy", c.createdBy);
    d.setString("createdAt", c.createdAt);
    if (!c.provenance.empty()) {
        if (auto p = util::parseJson(c.provenance); p.ok()) d.setSubDoc("provenance", std::move(p.value()));
    }
    return d;
}

Collection collectionFrom(const util::JsonDoc& view) {
    Collection c;
    c.id = view.getString("collectionID");
    c.name = view.getString("name");
    c.description = view.getString("description");
    c.members = view.getStringArray("members");
    c.createdBy = view.getString("createdBy");
    c.createdAt = view.getString("createdAt");
    if (view.contains("provenance")) c.provenance = view.getSubDoc("provenance").dump(-1);
    return c;
}

util::JsonDoc collectionChanges(const Collection* before, const Collection* after) {
    util::JsonDoc changes;
    const auto b = before ? collectionView(*before) : util::JsonDoc{};
    const auto a = after ? collectionView(*after) : util::JsonDoc{};
    for (const char* field : {"name", "description", "members"}) {
        if (b.sameMember(field, a)) continue;
        util::JsonDoc change;
        change.copyMember("before", b, field);
        change.copyMember("after", a, field);
        changes.setSubDoc(field, std::move(change));
    }
    return changes;
}

}  // namespace scrivi::arcade
