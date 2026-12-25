// [SP-295] T-0903: see Replay.hpp.
#include "trunk/Replay.hpp"

#include <algorithm>
#include <map>
#include <string_view>

namespace scrivi::trunk {
namespace {

// A change can join or split a word, or move a phrase's edge, from up to one character away (a joiner is 3 bytes).
constexpr std::size_t kMargin = 4;

struct Change { std::size_t o, r; std::string_view ins, rem; };

std::vector<Change> changesOf(const history::Diff& d) {
    std::vector<Change> cs;
    // [SP-308] Italic or bold put on words, or taken off, is recorded as the words written over ("Saffron …" → "*Saffron* …"), often with what
    // was typed beside them. Both are walked from each end, only marks skipped: the words that match stay the passage they were.
    struct Part { std::size_t r0, r1, i0, i1; };   // removed [r0, r1), inserted [i0, i1)
    const auto mark = [](char c) { return c == '*' || c == '_'; };
    const auto inside = [](std::string_view t, std::size_t at) { return at < t.size() && (static_cast<unsigned char>(t[at]) & 0xC0) == 0x80; };   // a character
    const auto add = [&](std::size_t o, std::string_view rem, std::string_view ins) {
        std::vector<Part> front, back;
        std::size_t r = 0, i = 0, rEnd = rem.size(), iEnd = ins.size();
        const auto next = [&](std::string_view t, std::size_t at) { do { ++at; } while (inside(t, at)); return at; };
        const auto last = [&](std::string_view t, std::size_t at) { do { --at; } while (at > 0 && inside(t, at)); return at; };
        while (true) {
            if (r < rEnd && i < iEnd && rem.substr(r, next(rem, r) - r) == ins.substr(i, next(ins, i) - i)) { r = next(rem, r); i = next(ins, i); }
            else if (i < iEnd && mark(ins[i])) { front.push_back({r, r, i, i + 1}); ++i; }
            else if (r < rEnd && mark(rem[r])) { front.push_back({r, r + 1, i, i}); ++r; }
            else break;
        }
        while (true) {
            if (r < rEnd && i < iEnd && rem.substr(last(rem, rEnd), rEnd - last(rem, rEnd)) == ins.substr(last(ins, iEnd), iEnd - last(ins, iEnd))) {
                rEnd = last(rem, rEnd); iEnd = last(ins, iEnd);
            }
            else if (i < iEnd && mark(ins[iEnd - 1])) { back.push_back({rEnd, rEnd, iEnd - 1, iEnd}); --iEnd; }
            else if (r < rEnd && mark(rem[rEnd - 1])) { back.push_back({rEnd - 1, rEnd, iEnd, iEnd}); --rEnd; }
            else break;
        }
        if (r < rEnd || i < iEnd) front.push_back({r, rEnd, i, iEnd});
        front.insert(front.end(), back.rbegin(), back.rend());
        std::vector<Part> parts;
        for (const auto& p : front) {
            if (!parts.empty() && parts.back().r1 == p.r0 && parts.back().i1 == p.i0) { parts.back().r1 = p.r1; parts.back().i1 = p.i1; }
            else parts.push_back(p);
        }
        for (const auto& p : parts) cs.push_back({o + p.r0, p.r1 - p.r0, ins.substr(p.i0, p.i1 - p.i0), rem.substr(p.r0, p.r1 - p.r0)});
    };
    add(d.offsetUtf8, d.removed, d.inserted);
    for (const auto& h : d.more) add(h.offsetUtf8, h.removed, h.inserted);
    return cs;
}

// The core's own forward application (history/HistoryService.cpp's applyForward is private to it): clamped the same way.
std::string applyText(const std::string& old, const std::vector<Change>& cs) {
    std::string out;
    std::size_t pos = 0;
    for (const auto& c : cs) {
        const std::size_t off = std::min(std::max(c.o, pos), old.size());
        out.append(old, pos, off - pos);
        out.append(c.ins);
        pos = std::min(off + c.r, old.size());
    }
    out.append(old, pos, std::string::npos);
    return out;
}

}  // namespace

std::string applyDiffText(const std::string& old, const history::Diff& d) { return applyText(old, changesOf(d)); }

void TreeView::add(const std::string& id, const history::EventNode& n) {
    at.emplace(id, static_cast<std::uint32_t>(ids.size()));
    ids.push_back(id);
    TrunkEvent e{n.kind, n.sceneID, n.diff, {}, n.timestamp};
    if (n.kind == history::EventKind::Barrier || n.kind == history::EventKind::Structural) {
        e.sceneTexts.assign(n.sceneTexts.begin(), n.sceneTexts.end());
    }
    events.push_back(std::move(e));
}

TreeView::TreeView(const history::HistoryService& h) {
    events.reserve(h.nodes().size());
    for (const auto& [id, n] : h.nodes()) add(id, n);
    floors = h.floorTexts();
    parent.assign(ids.size(), -1);
    children.resize(ids.size());
    for (const auto& [id, n] : h.nodes()) {
        const std::uint32_t i = at.at(id);
        if (n.parentID) if (auto p = at.find(*n.parentID); p != at.end()) parent[i] = static_cast<std::int32_t>(p->second);
        for (const auto& c : n.childIDs) if (auto k = at.find(c); k != at.end()) children[i].push_back(k->second);
    }
    root = at.at(h.rootID());
    current = at.contains(h.currentNodeID()) ? at.at(h.currentNodeID()) : root;
    order();
}

bool TreeView::addFrom(const history::HistoryService& live) {
    const std::size_t before = ids.size();
    std::vector<std::string> stack{live.rootID()};   // parents first, so each new event's parent is already numbered
    while (!stack.empty()) {
        const std::string id = stack.back();
        stack.pop_back();
        const auto it = live.nodes().find(id);
        if (it == live.nodes().end()) continue;
        const history::EventNode& n = it->second;
        if (!at.contains(id)) {
            const auto p = n.parentID ? at.find(*n.parentID) : at.end();
            if (p == at.end()) return false;
            add(id, n);
            parent.push_back(static_cast<std::int32_t>(p->second));
            children.emplace_back();
            children[p->second].push_back(static_cast<std::uint32_t>(ids.size() - 1));
        }
        stack.insert(stack.end(), n.childIDs.rbegin(), n.childIDs.rend());
    }
    for (const auto& [sceneID, text] : live.floorTexts()) floors.try_emplace(sceneID, text);   // a scene new this session
    if (auto c = at.find(live.currentNodeID()); c != at.end()) current = c->second;
    if (ids.size() != before) order();
    return true;
}

void TreeView::order() {
    tin.assign(ids.size(), 0);
    tout.assign(ids.size(), 0);
    byTin.clear();
    std::uint32_t t = 0;
    std::vector<std::pair<std::uint32_t, bool>> stack{{root, false}};
    while (!stack.empty()) {
        auto [n, exit] = stack.back();
        stack.pop_back();
        if (exit) { tout[n] = t; continue; }
        tin[n] = t++;
        byTin.push_back(n);
        stack.push_back({n, true});
        for (auto it = children[n].rbegin(); it != children[n].rend(); ++it) stack.push_back({*it, false});
    }
}

Replay::Replay(const TreeView& tree, Finder finder, ReplaySink sink)
    : tree_(tree), find_(std::move(finder)), sink_(std::move(sink)) {}

std::uint32_t Replay::sceneNumber(const std::string& sceneID) {
    auto [it, added] = sceneAt_.emplace(sceneID, static_cast<std::uint32_t>(scenes.size()));
    if (added) scenes.push_back(sceneID);
    return it->second;
}

namespace {

PassageKey keyAt(const ReplayScene& s, std::size_t pos) {
    auto it = std::upper_bound(s.segs.begin(), s.segs.end(), pos, [](std::size_t p, const ReplaySegment& g) { return p < g.start; });
    if (it == s.segs.begin()) return {};
    --it;
    return {it->event, it->hunk, static_cast<std::uint32_t>(it->origin + (pos - it->start))};
}

}  // namespace

void Replay::runAll(std::uint32_t keepAt, ReplayState* kept) {
    ReplayState state;
    state.at = tree_.root;
    for (const auto& [sceneID, text] : tree_.floors) {
        if (wanted && !wanted(sceneID)) continue;
        const std::uint32_t num = sceneNumber(sceneID);
        ReplayScene& s = state.scenes[num];
        s.text = text;
        if (!text.empty()) s.segs.push_back({tree_.root, 0, 0, 0, text.size()});
        std::vector<Found> found;
        find_(s.text, 0, s.text.size(), found);
        for (const auto& f : found) s.live.push_back({sink_.onBirth(num, tree_.root, f, keyAt(s, f.start)), f.start, f.end});
    }
    if (kept && keepAt == tree_.root) *kept = state;
    walk(std::move(state), false, keepAt, kept);
}

void Replay::continueFrom(ReplayState state, std::uint32_t keepAt, ReplayState* kept, const std::vector<bool>* only) {
    only_ = only;
    walk(std::move(state), false, keepAt, kept);
    only_ = nullptr;
}

void Replay::walk(ReplayState state, bool includeStart, std::uint32_t keepAt, ReplayState* kept) {
    // At a fork, ONE saved copy for the children not yet walked; the largest subtree last takes the copy itself (the
    // spike's measure: at most 3–4 copies alive on 100,000 events).
    struct Fork { ReplayState saved; std::vector<std::uint32_t> rest; };
    std::vector<Fork> forks;
    auto size = [&](std::uint32_t n) { return tree_.tout[n] - tree_.tin[n]; };
    std::uint32_t id = state.at;
    bool visitIt = includeStart;
    while (true) {
        if (visitIt) {
            visit(id, state);
            state.at = id;
            if (kept && id == keepAt) *kept = state;
        }
        visitIt = true;
        std::vector<std::uint32_t> kids = tree_.children[id];
        if (only_) std::erase_if(kids, [&](std::uint32_t k) { return !(*only_)[k]; });
        if (kids.size() == 1) { id = kids.front(); continue; }
        if (kids.size() > 1) {
            std::vector<std::uint32_t> order = std::move(kids);
            std::ranges::sort(order, [&](std::uint32_t a, std::uint32_t b) { return size(a) > size(b); });
            id = order.back();
            order.pop_back();
            forks.push_back({state, std::move(order)});
            continue;
        }
        if (forks.empty()) break;
        Fork& f = forks.back();
        id = f.rest.back();
        f.rest.pop_back();
        if (f.rest.empty()) { state = std::move(f.saved); forks.pop_back(); }
        else state = f.saved;
    }
}

void Replay::visit(std::uint32_t event, ReplayState& state) {
    const TrunkEvent& n = tree_.events[event];
    auto rewrite = [&](std::uint32_t num, ReplayScene& s, std::string text) {
        for (const auto& l : s.live) sink_.onDeath(l.match, event);
        s.live.clear();
        s.text = std::move(text);
        s.segs.clear();
        if (!s.text.empty()) s.segs.push_back({event, 0, 0, 0, s.text.size()});
        std::vector<Found> found;
        find_(s.text, 0, s.text.size(), found);
        for (const auto& f : found) s.live.push_back({sink_.onBirth(num, event, f, keyAt(s, f.start)), f.start, f.end});
    };
    if (n.kind == history::EventKind::Barrier || n.kind == history::EventKind::Structural) {
        for (const auto& [sceneID, text] : n.sceneTexts) {
            if (wanted && !wanted(sceneID)) continue;
            const std::uint32_t num = sceneNumber(sceneID);
            rewrite(num, state.scenes[num], text);
        }
        return;
    }
    if (wanted && !wanted(n.sceneID)) return;
    const std::uint32_t num = sceneNumber(n.sceneID);
    ReplayScene& s = state.scenes[num];
    const auto cs = changesOf(n.diff);
    for (const auto& c : cs) {
        if (c.o + c.r > s.text.size() || s.text.compare(c.o, c.r, c.rem) != 0) {
            ++badDiffs;
            rewrite(num, s, applyText(s.text, cs));
            return;
        }
    }
    auto delta = [&](std::size_t upTo) {   // the length change of every change ending at or before `upTo`
        std::ptrdiff_t d = 0;
        for (const auto& c : cs) {
            if (c.o + c.r > upTo) break;
            d += static_cast<std::ptrdiff_t>(c.ins.size()) - static_cast<std::ptrdiff_t>(c.r);
        }
        return d;
    };
    auto moved = [](std::size_t p, std::ptrdiff_t d) { return static_cast<std::size_t>(static_cast<std::ptrdiff_t>(p) + d); };

    // Passages: what survives of each segment, moved; then each change's insertion, a passage of its own.
    {
        std::vector<ReplaySegment> pieces;
        for (const auto& g : s.segs) {
            std::size_t from = g.start;
            for (const auto& c : cs) {
                if (c.o >= g.end) break;
                const std::size_t cutEnd = c.o + c.r;
                if (cutEnd <= from && !(c.r == 0 && c.o > from)) continue;
                if (c.o > from) pieces.push_back({g.event, g.hunk, static_cast<std::uint32_t>(g.origin + (from - g.start)), from, std::min(c.o, g.end)});
                from = std::max(from, cutEnd);
                if (from >= g.end) break;
            }
            if (from < g.end) pieces.push_back({g.event, g.hunk, static_cast<std::uint32_t>(g.origin + (from - g.start)), from, g.end});
        }
        auto shiftEnd = [&](std::size_t p) {   // an insertion exactly at a piece's end stays after it
            std::ptrdiff_t d = 0;
            for (const auto& c : cs) {
                if (!(c.o < p && c.o + c.r <= p)) break;
                d += static_cast<std::ptrdiff_t>(c.ins.size()) - static_cast<std::ptrdiff_t>(c.r);
            }
            return moved(p, d);
        };
        std::vector<ReplaySegment> out;
        out.reserve(pieces.size() + cs.size());
        for (const auto& p : pieces) out.push_back({p.event, p.hunk, p.origin, moved(p.start, delta(p.start)), shiftEnd(p.end)});
        std::ptrdiff_t d = 0;
        for (std::uint32_t k = 0; k < cs.size(); ++k) {
            const auto& c = cs[k];
            const std::size_t at = moved(c.o, d);
            if (!c.ins.empty()) out.push_back({event, k, 0, at, at + c.ins.size()});
            d += static_cast<std::ptrdiff_t>(c.ins.size()) - static_cast<std::ptrdiff_t>(c.r);
        }
        std::ranges::sort(out, {}, &ReplaySegment::start);
        s.segs = std::move(out);
    }

    // Matches: a change touches one within kMargin of its edges; the rest move. Then the text between the surviving
    // matches around each change is searched again.
    std::vector<ReplayLive> survivors;
    survivors.reserve(s.live.size());
    for (const auto& l : s.live) {
        bool touched = false;
        for (const auto& c : cs) {
            if (c.o <= l.end + kMargin && c.o + c.r + kMargin >= l.start) { touched = true; break; }
        }
        if (touched) sink_.onDeath(l.match, event);
        else survivors.push_back(l);   // still in OLD positions
    }
    std::vector<std::pair<std::size_t, std::size_t>> regions;   // in NEW positions
    std::vector<std::size_t> furthest(survivors.size());           // the furthest end among survivors[0..i]
    for (std::size_t i = 0; i < survivors.size(); ++i) furthest[i] = std::max(i ? furthest[i - 1] : 0, survivors[i].end);
    for (const auto& c : cs) {
        auto after = std::upper_bound(survivors.begin(), survivors.end(), c.o + c.r,
                                      [](std::size_t p, const ReplayLive& l) { return p < l.start; });
        std::size_t fromNew = 0, toNew = std::string::npos;
        if (after != survivors.begin()) {   // every survivor starting before the change ends before it (untouched)
            const std::size_t end = furthest[static_cast<std::size_t>(after - survivors.begin()) - 1];
            fromNew = moved(end, delta(end));
        }
        if (after != survivors.end()) toNew = moved(after->start, delta(after->start));
        regions.push_back({fromNew, toNew});
    }
    s.text = applyText(s.text, cs);
    for (auto& l : survivors) { const auto d = delta(l.start); l.start = moved(l.start, d); l.end = moved(l.end, d); }
    for (auto& r : regions) if (r.second == std::string::npos) r.second = s.text.size();
    std::ranges::sort(regions);
    std::vector<std::pair<std::size_t, std::size_t>> merged;
    for (const auto& r : regions) {
        if (!merged.empty() && r.first <= merged.back().second) merged.back().second = std::max(merged.back().second, r.second);
        else merged.push_back(r);
    }
    std::vector<Found> found;
    for (const auto& r : merged) find_(s.text, r.first, r.second, found);
    for (const auto& f : found) survivors.push_back({sink_.onBirth(num, event, f, keyAt(s, f.start)), f.start, f.end});
    std::ranges::sort(survivors, {}, &ReplayLive::start);
    s.live = std::move(survivors);
}

}  // namespace scrivi::trunk
