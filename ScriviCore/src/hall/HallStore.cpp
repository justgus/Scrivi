#include "hall/HallStore.hpp"

#include <algorithm>
#include <cctype>
#include <set>
#include <tuple>

namespace scrivi::hall {

namespace {

constexpr const char* kSchema = "scrivi.hall.v1";

// U+00C0–U+017F folded to a lower-case ASCII letter; '*' keeps the character (× and ÷).
constexpr std::string_view kFold =
    "aaaaaaaceeeeiiiidnooooo*ouuuuytsaaaaaaaceeeeiiiidnooooo*ouuuuytyaaaaaaccccccccddddeeeeeeeeeegggggggghhhhiiiiiiiiiiiijjkkk"
    "llllllllllnnnnnnnnnoooooooorrrrrrssssssssttttttuuuuuuuuuuuuwwyyyzzzzzzs";
static_assert(kFold.size() == 0x180 - 0xC0);

template <typename T>
Result<T> refuse(std::string message) {
    return Result<T>::failure({.code = ErrorCode::validationError, .message = std::move(message)});
}

util::JsonDoc copyOf(const util::JsonDoc& d) { return std::move(util::parseJson(d.dump(0)).value()); }

const HallTabInput* inputFor(const std::vector<HallTabInput>& tabs, const std::string& id) {
    const auto it = std::ranges::find(tabs, id, &HallTabInput::id);
    return it == tabs.end() ? nullptr : &*it;
}

const HallEdition* editionIn(const HallTabInput& tab, const std::string& id) {
    const auto it = std::ranges::find(tab.editions, id, &HallEdition::id);
    return it == tab.editions.end() ? nullptr : &*it;
}

std::string trimmed(const std::string& s) {
    const auto b = s.find_first_not_of(" \t\r\n");
    return b == std::string::npos ? std::string{} : s.substr(b, s.find_last_not_of(" \t\r\n") - b + 1);
}

std::ptrdiff_t indexOf(const std::vector<std::string>& v, const std::string& id) {
    const auto it = std::ranges::find(v, id);
    return it == v.end() ? -1 : it - v.begin();
}

util::JsonDoc tabJson(const HallTabState& t) {
    util::JsonDoc d;
    for (const auto& i : t.items) d.appendStringToArray("items", i);
    for (const auto& [id, g] : t.groups) {
        util::JsonDoc gd;
        gd.setString("groupID", id);
        gd.setString("name", g.name);
        for (const auto& m : g.members) gd.appendStringToArray("members", m);
        if (!g.featured.empty()) gd.setString("featured", g.featured);
        d.appendToArray("groups", std::move(gd));
    }
    d.setString("order", t.order);
    d.setBool("ascending", t.ascending);
    d.setBool("groupEditions", t.groupEditions);
    return d;
}

HallTabState tabFrom(const util::JsonDoc& d) {
    HallTabState t;
    t.items = d.getStringArray("items");
    for (std::size_t i = 0; i < d.arraySize("groups"); ++i) {
        const auto g = d.arrayItem("groups", i);
        if (const auto id = g.getString("groupID"); !id.empty()) t.groups[id] = {g.getString("name"), g.getStringArray("members"), g.getString("featured")};
    }
    t.order = d.getString("order", "manual");
    t.ascending = d.getBool("ascending");
    t.groupEditions = d.getBool("groupEditions");
    return t;
}

util::JsonDoc restoreOp(const std::string& tab, const HallTabState& was) {
    util::JsonDoc inv;
    inv.setString("op", "restoreTab");
    inv.setString("tab", tab);
    inv.setSubDoc("state", tabJson(was));
    return inv;
}

int formRank(const std::string& f) { return f == "shortStory" ? 0 : f == "novella" ? 1 : f == "novel" ? 2 : 3; }

std::string formName(const std::string& f) {
    return f == "shortStory" ? "short story" : f == "novella" ? "novella" : f == "novel" ? "novel" : "";
}

// SP-281 Q9b, Q9c: each work with two or more editions in the tab gathered into one Group, newest first and at the front (so on
// top), named by the newest title. A Group whose members are all one work's is that work's: its loose editions join it. Any other
// Group the writer made is left as it is, and so is an edition in it.
// `only`: just these works (Q12, a new edition's), else every work. `newGroupID` is given the Group's newest edition.
void groupEditions(HallTabState& t, const HallTabInput& tab, const std::function<std::string(const std::string&)>& newGroupID,
                   const std::set<std::string>* only = nullptr) {
    const auto workOf = [&](const std::string& id) { const HallEdition* e = editionIn(tab, id); return e == nullptr ? std::string() : e->workID; };
    const auto newestFirst = [&](std::vector<std::string>& ids) {
        std::ranges::stable_sort(ids, [&](const std::string& x, const std::string& y) {
            const HallEdition* a = editionIn(tab, x);
            const HallEdition* b = editionIn(tab, y);
            return std::tie(a->toldAt, a->id) > std::tie(b->toldAt, b->id);
        });
    };
    std::vector<std::string> works;   // in grid order, so the Groups are made in a stable order
    for (const auto& item : t.items) {
        if (t.groups.contains(item)) continue;
        const std::string w = workOf(item);
        if (!w.empty() && (only == nullptr || only->contains(w)) && std::ranges::find(works, w) == works.end()) works.push_back(w);
    }
    for (const auto& w : works) {
        std::vector<std::string> loose;
        for (const auto& item : t.items) if (!t.groups.contains(item) && workOf(item) == w) loose.push_back(item);
        std::string own;   // the work's own Group: every member this work's
        for (const auto& item : t.items) {
            const auto g = t.groups.find(item);
            if (g != t.groups.end() && std::ranges::all_of(g->second.members, [&](const std::string& m) { return workOf(m) == w; })) { own = item; break; }
        }
        if (!own.empty()) {
            if (loose.empty()) continue;
            HallGroup& g = t.groups[own];
            for (const auto& e : loose) { std::erase(t.items, e); g.members.push_back(e); }
            newestFirst(g.members);
            g.featured = g.members.front();
            continue;
        }
        if (loose.size() < 2) continue;
        newestFirst(loose);
        const std::string id = newGroupID(loose.front());
        const auto at = std::ranges::find_if(t.items, [&](const std::string& item) { return std::ranges::find(loose, item) != loose.end(); });
        *at = id;   // where the work's first edition stood
        for (const auto& e : loose) std::erase(t.items, e);
        t.groups[id] = {editionIn(tab, loose.front())->title, loose, loose.front()};
    }
}

// Q9: the tab ordered by `key`; a Group by its first member; an unknown value (no form, not counted) last either way.
void sortItems(HallTabState& t, const HallTabInput& tab, const std::string& key, bool ascending) {
    const auto lead = [&](const std::string& item) -> const HallEdition* {
        const auto g = t.groups.find(item);
        return editionIn(tab, g == t.groups.end() ? item : g->second.members.front());
    };
    // -1: a before b, 1: after, 0: the same. `known` false puts an item last whichever the direction.
    const auto compare = [&](const HallEdition& a, const HallEdition& b) -> int {
        if (key == "told") {   // the ID breaks a tie: editions told in the same second, in the order told
            const auto x = std::tie(a.toldAt, a.id), y = std::tie(b.toldAt, b.id);
            return x < y ? -1 : x > y ? 1 : 0;
        }
        if (key == "title") {
            const auto fa = foldForSearch(a.title), fb = foldForSearch(b.title);
            return fa < fb ? -1 : fa > fb ? 1 : 0;
        }
        if (key == "form") return (formRank(a.form) > formRank(b.form)) - (formRank(a.form) < formRank(b.form));
        return a.words < b.words ? -1 : a.words > b.words ? 1 : 0;
    };
    const auto known = [&](const HallEdition& e) { return key == "form" ? formRank(e.form) < 3 : key == "length" ? e.words >= 0 : true; };
    std::ranges::stable_sort(t.items, [&](const std::string& x, const std::string& y) {
        const HallEdition* a = lead(x);
        const HallEdition* b = lead(y);
        if (a == nullptr || b == nullptr) return a != nullptr;
        if (known(*a) != known(*b)) return known(*a);
        const int c = compare(*a, *b);
        return ascending ? c < 0 : c > 0;
    });
}

// Q9–Q11: organize, and remember how. "manual" keeps the order as it is.
Result<void> organize(HallTabState& t, const HallTabInput& tab, const std::string& key, bool ascending, bool editions,
                      const std::function<std::string()>& newGroupID) {
    if (key != "manual" && key != "told" && key != "title" && key != "form" && key != "length")
        return refuse<void>("organize by manual, told, title, form or length");
    if (editions) groupEditions(t, tab, [&](const std::string&) { return newGroupID(); });
    if (key != "manual") sortItems(t, tab, key, ascending);
    t.order = key;
    t.ascending = ascending;
    t.groupEditions = editions;
    return Result<void>::success();
}

Result<util::JsonDoc> applyOne(HallState& s, const util::JsonDoc& op, const std::vector<HallTabInput>& tabs,
                               const std::function<std::string()>& newGroupID);

Result<util::JsonDoc> applyBatch(HallState& s, const util::JsonDoc& op, const std::vector<HallTabInput>& tabs,
                                 const std::function<std::string()>& newGroupID) {
    HallState trial = s;
    std::vector<util::JsonDoc> inverses;
    for (std::size_t i = 0; i < op.arraySize("ops"); ++i) {
        auto r = applyOne(trial, op.arrayItem("ops", i), tabs, newGroupID);
        if (!r.ok()) return r;
        normalizeHall(trial, tabs);
        inverses.push_back(std::move(r.value()));
    }
    s = std::move(trial);
    util::JsonDoc inv;
    inv.setString("op", "batch");
    for (auto it = inverses.rbegin(); it != inverses.rend(); ++it) inv.appendToArray("ops", std::move(*it));
    return Result<util::JsonDoc>::success(std::move(inv));
}

Result<util::JsonDoc> applyOne(HallState& s, const util::JsonDoc& op, const std::vector<HallTabInput>& tabs,
                               const std::function<std::string()>& newGroupID) {
    using R = Result<util::JsonDoc>;
    if (!op.isObject()) return refuse<util::JsonDoc>("an op must be a JSON object");
    const std::string name = op.getString("op");
    if (name == "batch") return applyBatch(s, op, tabs, newGroupID);
    if (name == "setSpacing") {
        const std::string spacing = op.getString("spacing");
        if (spacing != "compact" && spacing != "balanced" && spacing != "spacious") return refuse<util::JsonDoc>("spacing is compact, balanced or spacious");
        util::JsonDoc inv;
        inv.setString("op", "setSpacing");
        inv.setString("spacing", s.spacing);
        s.spacing = spacing;
        return R::success(std::move(inv));
    }

    if (name == "withdraw" || name == "unwithdraw") {
        const std::string edition = op.getString("edition");
        bool known = false;
        for (const auto& tab : tabs) known = known || editionIn(tab, edition) != nullptr;
        if (!known) return refuse<util::JsonDoc>("no such edition: " + edition);
        util::JsonDoc inv;
        if (name == "unwithdraw") {
            if (!s.withdrawn.erase(edition)) return refuse<util::JsonDoc>("the edition is not withdrawn: " + edition);
            inv.setString("op", "withdraw");
            inv.setString("edition", edition);
            return R::success(std::move(inv));
        }
        if (!s.withdrawn.insert(edition).second) return refuse<util::JsonDoc>("the edition is already withdrawn: " + edition);
        inv.setString("op", "batch");
        util::JsonDoc back;
        back.setString("op", "unwithdraw");
        back.setString("edition", edition);
        inv.appendToArray("ops", std::move(back));
        for (const auto& tab : tabs) {   // each tab it stood in, exactly as it was
            if (editionIn(tab, edition) == nullptr) continue;
            if (const auto it = s.tabs.find(tab.id); it != s.tabs.end()) inv.appendToArray("ops", restoreOp(tab.id, it->second));
        }
        return R::success(std::move(inv));
    }

    const std::string tabID = op.getString("tab");
    const HallTabInput* tab = inputFor(tabs, tabID);
    if (tab == nullptr) return refuse<util::JsonDoc>("no such tab: " + tabID);
    if (name == "showTab") {
        util::JsonDoc inv;
        inv.setString("op", "showTab");
        inv.setString("tab", s.shownTab.empty() ? tabID : s.shownTab);
        s.shownTab = tabID;
        return R::success(std::move(inv));
    }

    HallTabState& t = s.tabs[tabID];
    const HallTabState was = t;
    const auto topLevelEdition = [&](const std::string& id) { return indexOf(t.items, id) >= 0 && !t.groups.contains(id); };
    const auto groupOf = [&](const std::string& edition) -> std::string {
        for (const auto& [id, g] : t.groups) if (indexOf(g.members, edition) >= 0) return id;
        return {};
    };

    if (name == "restoreTab") {
        if (!op.getSubDoc("state").isObject()) return refuse<util::JsonDoc>("restoreTab needs a state");
        t = tabFrom(op.getSubDoc("state"));
    } else if (name == "reorder") {
        const std::string item = op.getString("item");
        const auto from = indexOf(t.items, item);
        const int64_t to = op.getInt64("index", -1);
        if (from < 0) return refuse<util::JsonDoc>("not in the tab's grid: " + item);
        if (to < 0 || to >= static_cast<int64_t>(t.items.size())) return refuse<util::JsonDoc>("no such place in the grid");
        t.items.erase(t.items.begin() + from);
        t.items.insert(t.items.begin() + to, item);
    } else if (name == "group") {
        const std::string groupName = trimmed(op.getString("name"));
        const auto members = op.getStringArray("members");
        if (groupName.empty()) return refuse<util::JsonDoc>("a Group needs a name");
        if (members.size() < 2) return refuse<util::JsonDoc>("a Group needs two editions");
        if (std::set<std::string>(members.begin(), members.end()).size() != members.size()) return refuse<util::JsonDoc>("an edition is named twice");
        for (const auto& m : members) if (!topLevelEdition(m)) return refuse<util::JsonDoc>("not an edition in the grid: " + m);
        const std::string id = op.getString("groupID").empty() ? newGroupID() : op.getString("groupID");
        if (t.groups.contains(id) || editionIn(*tab, id) != nullptr) return refuse<util::JsonDoc>("the Group's ID is taken: " + id);
        t.items[indexOf(t.items, members.front())] = id;   // Q6: where the cover dropped onto stands
        for (std::size_t i = 1; i < members.size(); ++i) std::erase(t.items, members[i]);
        t.groups[id] = {groupName, members};
    } else if (name == "addToGroup") {
        const std::string id = op.getString("group"), edition = op.getString("edition");
        const auto g = t.groups.find(id);
        if (g == t.groups.end()) return refuse<util::JsonDoc>("no such Group: " + id);
        if (!topLevelEdition(edition)) return refuse<util::JsonDoc>("not an edition in the grid: " + edition);
        const int64_t at = op.getInt64("index", static_cast<int64_t>(g->second.members.size()));
        if (at < 0 || at > static_cast<int64_t>(g->second.members.size())) return refuse<util::JsonDoc>("no such place in the Group");
        std::erase(t.items, edition);
        g->second.members.insert(g->second.members.begin() + at, edition);
    } else if (name == "removeFromGroup") {
        const std::string edition = op.getString("edition"), id = groupOf(edition);
        if (id.empty()) return refuse<util::JsonDoc>("not in a Group: " + edition);
        auto& members = t.groups[id].members;
        const auto before = members;
        std::erase(members, edition);
        t.groups[id].featured = refeatured(t.groups[id].featured, before, members);
        if (members.size() == 1) {   // Q13: a Group of one is its member
            t.items[indexOf(t.items, id)] = members.front();
            t.groups.erase(id);
        }
        const int64_t at = std::clamp<int64_t>(op.getInt64("index", static_cast<int64_t>(t.items.size())), 0, static_cast<int64_t>(t.items.size()));
        t.items.insert(t.items.begin() + at, edition);
    } else if (name == "renameGroup") {
        const std::string id = op.getString("group"), groupName = trimmed(op.getString("name"));
        if (!t.groups.contains(id)) return refuse<util::JsonDoc>("no such Group: " + id);
        if (groupName.empty()) return refuse<util::JsonDoc>("a Group needs a name");
        t.groups[id].name = groupName;
    } else if (name == "ungroup") {
        const std::string id = op.getString("group");
        const auto g = t.groups.find(id);
        if (g == t.groups.end()) return refuse<util::JsonDoc>("no such Group: " + id);
        const auto at = indexOf(t.items, id);
        t.items.erase(t.items.begin() + at);
        t.items.insert(t.items.begin() + at, g->second.members.begin(), g->second.members.end());
        t.groups.erase(g);
    } else if (name == "setFeatured") {   // the carousel's front, not the grid's order: the tab stays as organized
        const std::string id = op.getString("group"), edition = op.getString("edition");
        const auto g = t.groups.find(id);
        if (g == t.groups.end()) return refuse<util::JsonDoc>("no such Group: " + id);
        if (indexOf(g->second.members, edition) < 0) return refuse<util::JsonDoc>("not in the Group: " + edition);
        g->second.featured = edition;
    } else if (name == "organize") {
        if (auto r = organize(t, *tab, op.getString("key"), op.getBool("ascending"), op.getBool("groupEditions"), newGroupID); !r.ok())
            return R::failure(r.error());
    } else {
        return refuse<util::JsonDoc>("unknown op: " + name);
    }
    if (name == "reorder" || name == "group" || name == "addToGroup" || name == "removeFromGroup" || name == "ungroup")
        t.order = "manual";   // Q11: arranged by hand
    // Taking editions apart by hand ends "keep each work's editions together", or the next Tell would gather them again.
    if (name == "removeFromGroup" || name == "ungroup") t.groupEditions = false;
    return R::success(restoreOp(tabID, was));
}

void appendUtf8(std::string& out, char32_t c) {
    if (c < 0x80) { out += static_cast<char>(c); }
    else if (c < 0x800) { out += static_cast<char>(0xC0 | (c >> 6)); out += static_cast<char>(0x80 | (c & 0x3F)); }
    else if (c < 0x10000) {
        out += static_cast<char>(0xE0 | (c >> 12)); out += static_cast<char>(0x80 | ((c >> 6) & 0x3F)); out += static_cast<char>(0x80 | (c & 0x3F));
    } else {
        out += static_cast<char>(0xF0 | (c >> 18)); out += static_cast<char>(0x80 | ((c >> 12) & 0x3F));
        out += static_cast<char>(0x80 | ((c >> 6) & 0x3F)); out += static_cast<char>(0x80 | (c & 0x3F));
    }
}

}  // namespace

std::string refeatured(const std::string& featured, const std::vector<std::string>& before, const std::vector<std::string>& after) {
    if (featured.empty() || indexOf(after, featured) >= 0) return featured;
    const auto at = indexOf(before, featured);
    if (at < 0) return {};
    for (auto i = at + 1; i < static_cast<std::ptrdiff_t>(before.size()); ++i) if (indexOf(after, before[i]) >= 0) return before[i];
    for (auto i = at - 1; i >= 0; --i) if (indexOf(after, before[i]) >= 0) return before[i];
    return {};
}

std::string foldForSearch(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    for (std::size_t i = 0; i < text.size();) {
        const auto b = static_cast<unsigned char>(text[i]);
        const std::size_t n = b < 0x80 ? 1 : (b >> 5) == 0x6 ? 2 : (b >> 4) == 0xE ? 3 : (b >> 3) == 0x1E ? 4 : 1;
        if (n == 1 || i + n > text.size()) {   // ASCII, or a malformed byte kept as it is
            out += static_cast<char>(b < 0x80 ? std::tolower(b) : b);
            ++i;
            continue;
        }
        char32_t c = b & (n == 2 ? 0x1F : n == 3 ? 0x0F : 0x07);
        for (std::size_t k = 1; k < n; ++k) c = (c << 6) | (static_cast<unsigned char>(text[i + k]) & 0x3F);
        if (c >= 0xC0 && c < 0x180 && kFold[c - 0xC0] != '*') out += kFold[c - 0xC0];
        else appendUtf8(out, c);
        i += n;
    }
    return out;
}

Result<HallState> parseHall(std::string_view json) {
    auto parsed = util::parseJson(json);
    if (!parsed.ok()) return Result<HallState>::failure(parsed.error());
    const auto& d = parsed.value();
    if (!d.isObject()) return refuse<HallState>("hall.json is not a JSON object");
    if (const auto schema = d.getString("schema"); schema != kSchema) return refuse<HallState>("hall.json has an unknown schema: " + schema);
    HallState s;
    s.shownTab = d.getString("shownTab");
    s.spacing = d.getString("spacing", "balanced");
    for (const auto& id : d.getStringArray("withdrawn")) s.withdrawn.insert(id);
    const auto tabs = d.getSubDoc("tabs");
    for (const auto& id : tabs.objectKeys()) s.tabs[id] = tabFrom(tabs.getSubDoc(id));
    return Result<HallState>::success(std::move(s));
}

std::string serializeHall(const HallState& state) {
    util::JsonDoc d;
    d.setString("schema", kSchema);
    d.setString("shownTab", state.shownTab);
    d.setString("spacing", state.spacing);
    for (const auto& id : state.withdrawn) d.appendStringToArray("withdrawn", id);
    util::JsonDoc tabs;
    for (const auto& [id, t] : state.tabs) tabs.setSubDoc(id, tabJson(t));
    d.setSubDoc("tabs", std::move(tabs));
    return d.dump(2);
}

void normalizeHall(HallState& state, const std::vector<HallTabInput>& tabs) {
    for (const auto& tab : tabs) {
        HallTabState& t = state.tabs[tab.id];
        std::set<std::string> inTab, seen;
        for (const auto& e : tab.editions) if (!state.withdrawn.contains(e.id)) inTab.insert(e.id);
        std::vector<std::string> items;
        std::map<std::string, HallGroup> groups;
        for (const auto& item : t.items) {
            if (const auto g = t.groups.find(item); g != t.groups.end()) {
                if (groups.contains(item)) continue;
                std::vector<std::string> members;
                for (const auto& m : g->second.members) if (inTab.contains(m) && seen.insert(m).second) members.push_back(m);
                if (members.size() >= 2) {
                    items.push_back(item);
                    const auto front = refeatured(g->second.featured, g->second.members, members);
                    groups[item] = {g->second.name, std::move(members), front};
                }
                else if (members.size() == 1) { items.push_back(members.front()); }
            } else if (inTab.contains(item) && seen.insert(item).second) {
                items.push_back(item);
            }
        }
        std::vector<std::string> unplaced;   // Q4: never arranged — to the front, newest first
        for (const auto& e : tab.editions) if (inTab.contains(e.id) && !seen.contains(e.id)) unplaced.push_back(e.id);
        items.insert(items.begin(), unplaced.begin(), unplaced.end());
        t.items = std::move(items);
        t.groups = std::move(groups);
        if (t.groupEditions && !unplaced.empty()) {   // Q12: a new edition joins its work's Group
            std::set<std::string> works;
            for (const auto& id : unplaced) if (const HallEdition* e = editionIn(tab, id); e != nullptr && !e->workID.empty()) works.insert(e->workID);
            groupEditions(t, tab, [](const std::string& newest) { return "hallgroup_" + newest; }, &works);
        }
        if (t.order != "manual") sortItems(t, tab, t.order, t.ascending);   // Q12: the order stands
    }
}

Result<util::JsonDoc> applyHallOp(HallState& state, const util::JsonDoc& op, const std::vector<HallTabInput>& tabs,
                                  const std::function<std::string()>& newGroupID) {
    HallState trial = state;
    auto r = applyOne(trial, op, tabs, newGroupID);
    if (!r.ok()) return r;
    normalizeHall(trial, tabs);
    state = std::move(trial);
    return r;
}

util::JsonDoc hallView(const HallState& state, const std::vector<HallTabInput>& tabs) {
    util::JsonDoc d;
    d.setString("shownTab", state.shownTab);
    d.setString("spacing", state.spacing);
    for (const auto& id : state.withdrawn) d.appendStringToArray("withdrawn", id);   // SP-294 Q2
    for (const auto& tab : tabs) {
        util::JsonDoc td;
        td.setString("id", tab.id);
        td.setString("name", tab.name);
        const auto it = state.tabs.find(tab.id);
        if (it != state.tabs.end()) {
            td.setString("order", it->second.order);
            td.setBool("ascending", it->second.ascending);
            td.setBool("groupEditions", it->second.groupEditions);
            for (const auto& item : it->second.items) {
                util::JsonDoc i;
                if (const auto g = it->second.groups.find(item); g != it->second.groups.end()) {
                    i.setString("groupID", item);
                    i.setString("name", g->second.name);
                    for (const auto& m : g->second.members) i.appendStringToArray("members", m);
                    if (!g->second.featured.empty()) i.setString("featured", g->second.featured);
                } else {
                    i.setString("editionID", item);
                }
                td.appendToArray("items", std::move(i));
            }
        }
        d.appendToArray("tabs", std::move(td));
    }
    return d;
}

std::vector<std::string> hallFind(const HallTabInput& tab, const HallTabState& state, std::string_view query) {
    std::vector<std::string> words;
    const std::string q = foldForSearch(query);
    for (std::size_t i = 0; i < q.size();) {
        const auto b = q.find_first_not_of(" \t\r\n", i);
        if (b == std::string::npos) break;
        const auto e = q.find_first_of(" \t\r\n", b);
        words.push_back(q.substr(b, e == std::string::npos ? std::string::npos : e - b));
        i = e == std::string::npos ? q.size() : e;
    }
    std::vector<std::string> out;
    if (words.empty()) return out;
    const auto matches = [&](const std::string& id) {
        const HallEdition* e = editionIn(tab, id);
        if (e == nullptr) return false;
        std::string hay = e->title + "\n" + e->subtitle + "\n" + formName(e->form) + "\n" + e->toldAt.substr(0, 4);
        for (const auto& a : e->authors) hay += "\n" + a;
        hay = foldForSearch(hay);
        return std::ranges::all_of(words, [&](const std::string& w) { return hay.find(w) != std::string::npos; });
    };
    for (const auto& item : state.items) {
        if (const auto g = state.groups.find(item); g != state.groups.end()) {
            for (const auto& m : g->second.members) if (matches(m)) out.push_back(m);
        } else if (matches(item)) {
            out.push_back(item);
        }
    }
    return out;
}

}  // namespace scrivi::hall
