#include "arcade/ArcadeMarks.hpp"

#include <algorithm>
#include <array>
#include <utility>
#include <vector>

namespace scrivi::arcade {

namespace {

using R = Result<MarkChange>;

R refused(const std::string& why, const std::string& detail = {}) {
    return R::failure(Error{ErrorCode::invalidArgument, why, {}, detail});
}

util::JsonDoc copy(const util::JsonDoc& d) { return std::move(util::parseJson(d.dump(0)).value()); }

constexpr std::array<std::string_view, 5> kKinds{"bookmark", "highlight", "annotation", "quotation", "citation"};
constexpr std::array<std::string_view, 3> kEditable{"kind", "note", "label"};
std::size_t characters(const std::string& s) {
    return static_cast<std::size_t>(std::ranges::count_if(s, [](char c) { return (static_cast<unsigned char>(c) & 0xC0) != 0x80; }));
}

// Q3: an excerpt keeps its first 1,000 characters, cut between characters, never inside one.
std::string firstCharacters(const std::string& s, std::size_t n) {
    std::size_t seen = 0;
    for (std::size_t i = 0; i < s.size(); ++i) {
        if ((static_cast<unsigned char>(s[i]) & 0xC0) != 0x80 && seen++ == n) return s.substr(0, i);
    }
    return s;
}

void note(util::JsonDoc& changes, std::string_view field, const util::JsonDoc* before, const util::JsonDoc* after) {
    if (before && after && before->sameMember(field, *after)) return;
    if (before && !before->contains(field) && after && !after->contains(field)) return;
    util::JsonDoc change;
    if (before) change.copyMember("before", *before, field);
    if (after) change.copyMember("after", *after, field);
    if (change.objectKeys().empty()) return;
    changes.setSubDoc(field, std::move(change));
}

util::JsonDoc allChanges(const util::JsonDoc* before, const util::JsonDoc* after) {
    util::JsonDoc changes;
    for (auto f : {"kind", "locator", "fraction", "excerpt", "note", "label"}) note(changes, f, before, after);
    return changes;
}

}  // namespace

bool isMarkKind(std::string_view kind) { return std::ranges::find(kKinds, kind) != kKinds.end(); }

std::string markIDOf(const util::JsonDoc& op) {
    const auto kind = op.getString("op");
    if (kind == "restore") return op.getSubDoc("state").getString("markID");
    return op.getString("markID");
}

Result<MarkChange> applyMarkOp(const std::optional<util::JsonDoc>& current, const util::JsonDoc& op,
                               const std::set<std::string>& works, const std::string& now,
                               const std::function<std::string()>& newID) {
    const std::string kind = op.getString("op");
    MarkChange out;
    if (kind == "create") {
        util::JsonDoc m;
        std::string id = op.getString("markID");
        if (id.empty()) id = newID();
        if (current) return refused("a mark with that ID exists");
        const auto work = op.getString("collectedID");
        if (!works.contains(work)) return refused("no collected work with that ID: " + work, "notFound");
        const auto k = op.getString("kind");
        if (!isMarkKind(k)) return refused("not a kind of mark: " + k, "invalidKind");
        const auto locator = op.getSubDoc("locator");
        if (!locator.isObject() || locator.objectKeys().empty()) return refused("a mark needs its place", "missingLocator");
        m.setString("markID", id);
        m.setString("collectedID", work);
        m.setString("kind", k);
        m.setSubDoc("locator", copy(locator));
        m.setDouble("fraction", std::clamp(op.getDouble("fraction"), 0.0, 1.0));
        std::string excerpt = op.getString("excerpt");
        if (characters(excerpt) > 1000) excerpt = firstCharacters(excerpt, 1000);
        if (!excerpt.empty()) m.setString("excerpt", excerpt);
        for (auto f : {"note", "label"}) {
            if (const auto v = op.getString(f); !v.empty()) m.setString(f, v);
        }
        m.setString("createdAt", now);
        m.setString("modifiedAt", now);
        out.inverse.setString("op", "delete");
        out.inverse.setString("markID", id);
        out.historyOp = "create";
        out.changes = allChanges(nullptr, &m);
        out.after = std::move(m);
        return R::success(std::move(out));
    }
    if (kind == "update") {
        if (!current) return refused("no mark with that ID", "notFound");
        util::JsonDoc m = copy(*current);
        if (op.contains("kind")) {
            const auto k = op.getString("kind");
            if (!isMarkKind(k)) return refused("not a kind of mark: " + k, "invalidKind");
            m.setString("kind", k);
        }
        for (auto f : {"note", "label"}) {
            if (!op.contains(f)) continue;
            if (const auto v = op.getString(f); v.empty()) m.erase(f); else m.setString(f, v);
        }
        out.inverse.setString("op", "update");
        out.inverse.setString("markID", current->getString("markID"));
        for (auto f : kEditable) {
            if (f == "kind") out.inverse.copyMember("kind", *current, "kind");
            else out.inverse.setString(f, current->getString(f));   // absent before → "" clears it again
        }
        out.historyOp = "update";
        out.changes = allChanges(&*current, &m);
        if (!out.changes.objectKeys().empty()) m.setString("modifiedAt", now);
        out.after = std::move(m);
        return R::success(std::move(out));
    }
    if (kind == "delete") {
        if (!current) return refused("no mark with that ID", "notFound");
        out.inverse.setString("op", "restore");
        out.inverse.setSubDoc("state", copy(*current));
        out.historyOp = "delete";
        return R::success(std::move(out));
    }
    if (kind == "restore") {
        const auto state = op.getSubDoc("state");
        if (current) return refused("a mark with that ID exists");
        if (!works.contains(state.getString("collectedID")))
            return refused("no collected work with that ID: " + state.getString("collectedID"), "notFound");
        if (!isMarkKind(state.getString("kind"))) return refused("not a kind of mark", "invalidKind");
        if (state.getSubDoc("locator").objectKeys().empty()) return refused("a mark needs its place", "missingLocator");
        out.inverse.setString("op", "delete");
        out.inverse.setString("markID", state.getString("markID"));
        out.historyOp = "restore";
        out.after = copy(state);
        return R::success(std::move(out));
    }
    return refused("not a mark op: " + kind);
}

Quotation quotationText(const std::string& excerpt, const util::JsonDoc& work, const std::string& label) {
    std::vector<std::string> names;
    for (std::size_t i = 0; i < work.arraySize("contributors"); ++i) {
        const auto c = work.arrayItem("contributors", i);
        const auto role = c.getString("role");
        if (const auto n = c.getString("name"); !n.empty() && role == "author") names.push_back(n);
    }
    std::string authors;
    for (std::size_t i = 0; i < names.size(); ++i) {
        if (i > 0) authors += i + 1 == names.size() ? " and " : ", ";
        authors += names[i];
    }
    const auto title = work.getString("title");
    auto tail = [&](const std::string& t) {
        std::string out;
        for (const auto& part : {authors, t, label}) {
            if (part.empty()) continue;
            out += out.empty() ? part : ", " + part;
        }
        return out;
    };
    std::string escaped;
    for (const char c : title) { if (c == '*' || c == '_') escaped += '\\'; escaped += c; }
    const std::string open = "\xE2\x80\x9C" + excerpt + "\xE2\x80\x9D";   // “ ”
    const auto plain = tail(title), marked = tail(title.empty() ? "" : "*" + escaped + "*");
    return {plain.empty() ? open : open + " \xE2\x80\x94 " + plain, marked.empty() ? open : open + " \xE2\x80\x94 " + marked};
}

}  // namespace scrivi::arcade
