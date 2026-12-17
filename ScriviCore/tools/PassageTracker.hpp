#pragma once
// PassageTracker.hpp — the SPIKE for [SP-294] T-0901 (EP-065 Q5). ⚠️ NOT PRODUCT CODE: the probe tool and its unit tests share it.
//
// The question: can the core follow a passage — the text one event inserted — through every later edit of its scene, on
// every branch, archived ones included? A passage is named by the event that wrote it. Each later diff of the scene keeps,
// cuts, splits or deletes its bytes; a barrier or structural op that rewrites a scene starts that scene over as ONE new
// passage (the op's). The tracker also carries each scene's text and checks every diff against it, so a wrong offset shows.

#include "history/HistoryService.hpp"

#include <algorithm>
#include <cstdint>
#include <map>
#include <set>
#include <tuple>
#include <string>
#include <utility>
#include <vector>

namespace scrivi::spike {

struct Segment {
    std::uint32_t passage;   // index into Tracker::origins
    std::size_t start, end;  // bytes in the scene's text, [start, end)
};

struct SceneState {
    std::string text;
    std::vector<Segment> segs;   // ascending, contiguous, covering text exactly
};

using State = std::map<std::string, SceneState>;

// How a passage stands at a leaf.
enum class Fate { whole, cut, split, gone };

struct Report {
    std::size_t events = 0, leaves = 0, passages = 0, rewrites = 0;
    std::size_t badDiffs = 0;       // a diff whose removed bytes are not at its offset in the tracked text
    std::size_t badCoverage = 0;    // a scene whose segments did not cover its text exactly
    std::size_t maxSegments = 0;    // the most segments one scene held at once
    std::size_t maxForkCopies = 0;  // the most saved states alive at once
    std::vector<std::string> badDiffIDs;
    std::map<Fate, std::size_t> atHead;   // each passage's fate at the current node
};

// The product's applyForward is private to HistoryService.cpp; this is the same clamped forward application.
inline std::string applyText(const std::string& old, const history::Diff& d) {
    std::vector<std::tuple<std::size_t, std::size_t, const std::string*>> cs{{d.offsetUtf8, d.removed.size(), &d.inserted}};
    for (const auto& h : d.more) cs.emplace_back(h.offsetUtf8, h.removed.size(), &h.inserted);
    std::string out;
    std::size_t pos = 0;
    for (const auto& [o, r, ins] : cs) {
        const std::size_t off = std::min(std::max(o, pos), old.size());
        out.append(old, pos, off - pos);
        out.append(*ins);
        pos = std::min(off + r, old.size());
    }
    out.append(old, pos, std::string::npos);
    return out;
}

class Tracker {
public:
    std::vector<std::string> origins;        // passage → the event that wrote it
    std::vector<std::size_t> bytes;          // passage → bytes it was written with

    std::uint32_t newPassage(const std::string& eventID, std::size_t n) {
        origins.push_back(eventID);
        bytes.push_back(n);
        return static_cast<std::uint32_t>(origins.size() - 1);
    }

    // One scene's whole text becomes one passage written by `eventID`.
    void reset(SceneState& s, std::string text, const std::string& eventID) {
        s.text = std::move(text);
        s.segs.clear();
        if (!s.text.empty()) s.segs.push_back({newPassage(eventID, s.text.size()), 0, s.text.size()});
    }

    // Applies one diff (all its changes, offsets in the OLD text, ascending) to the scene's segments and text.
    // Returns false if the diff does not match the tracked text.
    bool apply(SceneState& s, const history::Diff& d, const std::string& eventID) {
        struct Change { std::size_t o, r; const std::string* ins; const std::string* rem; };
        std::vector<Change> cs;
        cs.push_back({d.offsetUtf8, d.removed.size(), &d.inserted, &d.removed});
        for (const auto& h : d.more) cs.push_back({h.offsetUtf8, h.removed.size(), &h.inserted, &h.removed});
        for (const auto& c : cs) {
            if (c.o + c.r > s.text.size() || s.text.compare(c.o, c.r, *c.rem) != 0) return false;
        }

        // The surviving pieces of each segment, in old coordinates: minus every removed range, split at every insertion
        // strictly inside it.
        std::vector<Segment> pieces;
        for (const auto& g : s.segs) {
            std::size_t from = g.start;
            for (const auto& c : cs) {
                if (c.o >= g.end) break;
                const std::size_t cutEnd = c.o + c.r;
                if (cutEnd <= from && !(c.r == 0 && c.o > from)) continue;
                if (c.o > from) pieces.push_back({g.passage, from, std::min(c.o, g.end)});
                from = std::max(from, cutEnd);
                if (from >= g.end) break;
            }
            if (from < g.end) pieces.push_back({g.passage, from, g.end});
        }
        // Old → new positions. A start moves past every change ending at or before it; an end past every change that
        // starts before it and ends at or before it (an insertion exactly at a piece's end stays after the piece).
        auto shift = [&](std::size_t p, bool isStart) {
            std::ptrdiff_t delta = 0;
            for (const auto& c : cs) {
                const bool before = isStart ? c.o + c.r <= p : (c.o < p && c.o + c.r <= p);
                if (!before) break;
                delta += static_cast<std::ptrdiff_t>(c.ins->size()) - static_cast<std::ptrdiff_t>(c.r);
            }
            return static_cast<std::size_t>(static_cast<std::ptrdiff_t>(p) + delta);
        };
        std::vector<Segment> out;
        out.reserve(pieces.size() + cs.size());
        for (const auto& p : pieces) out.push_back({p.passage, shift(p.start, true), shift(p.end, false)});
        std::ptrdiff_t delta = 0;
        for (const auto& c : cs) {   // the inserted text: one new passage per change, written by this event
            const std::size_t at = static_cast<std::size_t>(static_cast<std::ptrdiff_t>(c.o) + delta);
            if (!c.ins->empty()) out.push_back({newPassage(eventID, c.ins->size()), at, at + c.ins->size()});
            delta += static_cast<std::ptrdiff_t>(c.ins->size()) - static_cast<std::ptrdiff_t>(c.r);
        }
        std::ranges::sort(out, {}, &Segment::start);
        s.segs = std::move(out);
        s.text = applyText(s.text, d);
        return true;
    }

    static bool covers(const SceneState& s) {
        std::size_t at = 0;
        for (const auto& g : s.segs) {
            if (g.start != at || g.end <= g.start) return false;
            at = g.end;
        }
        return at == s.text.size();
    }

    // The fate in `state` of each passage written on the path to it (`path`: the events from the root).
    std::map<Fate, std::size_t> fates(const State& state, const std::set<std::string>& path) const {
        std::vector<std::size_t> segs(origins.size(), 0), kept(origins.size(), 0);
        for (const auto& [id, s] : state) {
            for (const auto& g : s.segs) { ++segs[g.passage]; kept[g.passage] += g.end - g.start; }
        }
        std::map<Fate, std::size_t> out;
        for (std::size_t p = 0; p < origins.size(); ++p) {
            if (!path.contains(origins[p])) continue;
            const Fate f = segs[p] == 0 ? Fate::gone : segs[p] > 1 ? Fate::split : kept[p] == bytes[p] ? Fate::whole : Fate::cut;
            ++out[f];
        }
        return out;
    }

    // Walks the whole tree from the root, every branch, carrying the state. At a fork it keeps ONE copy for the children not
    // yet walked and takes the largest subtree last (moving the copy, not copying it), so at most O(log n) copies are alive.
    Report run(const history::HistoryService& h) {
        Report rep;
        std::set<std::string> headPath;   // the current node and its ancestors
        for (std::string id = h.currentNodeID(); !id.empty();) {
            headPath.insert(id);
            const auto it = h.nodes().find(id);
            id = it != h.nodes().end() && it->second.parentID ? *it->second.parentID : std::string{};
        }
        const auto& nodes = h.nodes();
        std::map<std::string, std::size_t> size;   // subtree sizes, children before parents
        {
            std::vector<std::string> order{h.rootID()};
            for (std::size_t i = 0; i < order.size(); ++i) {
                if (const auto it = nodes.find(order[i]); it != nodes.end()) for (const auto& c : it->second.childIDs) order.push_back(c);
            }
            for (auto it = order.rbegin(); it != order.rend(); ++it) {
                std::size_t n = 1;
                if (const auto f = nodes.find(*it); f != nodes.end()) for (const auto& c : f->second.childIDs) n += size[c];
                size[*it] = n;
            }
        }
        struct Fork { State saved; std::vector<std::string> rest; };   // rest: children still to walk, the largest last
        std::vector<Fork> forks;
        State state;
        for (const auto& [scene, text] : h.floorTexts()) reset(state[scene], text, h.rootID());
        std::string id = h.rootID();
        while (true) {
            bool leaf = true;
            if (const auto it = nodes.find(id); it != nodes.end()) {
                const history::EventNode& n = it->second;
                ++rep.events;
                if (n.eventID != h.rootID()) {
                    if (n.kind == history::EventKind::Barrier || n.kind == history::EventKind::Structural) {
                        for (const auto& [scene, text] : n.sceneTexts) { reset(state[scene], text, n.eventID); ++rep.rewrites; }
                    } else if (!apply(state[n.sceneID], n.diff, n.eventID)) {
                        ++rep.badDiffs;
                        rep.badDiffIDs.push_back(n.eventID);
                        reset(state[n.sceneID], applyText(state[n.sceneID].text, n.diff), n.eventID);
                    }
                    if (!n.sceneID.empty()) {
                        const auto& s = state[n.sceneID];
                        if (!covers(s)) ++rep.badCoverage;
                        rep.maxSegments = std::max(rep.maxSegments, s.segs.size());
                    }
                }
                if (n.eventID == h.currentNodeID()) rep.atHead = fates(state, headPath);
                if (n.childIDs.size() == 1) { id = n.childIDs.front(); continue; }
                if (n.childIDs.size() > 1) {
                    std::vector<std::string> kids = n.childIDs;
                    std::ranges::sort(kids, [&](const std::string& a, const std::string& b) { return size[a] > size[b]; });
                    id = kids.back();   // the smallest now; the largest waits at the front, walked last
                    kids.pop_back();
                    forks.push_back({state, std::move(kids)});
                    rep.maxForkCopies = std::max(rep.maxForkCopies, forks.size());
                    leaf = false;
                }
            }
            if (!leaf) continue;
            ++rep.leaves;
            if (forks.empty()) break;
            Fork& f = forks.back();
            id = f.rest.back();
            f.rest.pop_back();
            if (f.rest.empty()) { state = std::move(f.saved); forks.pop_back(); }   // the last child takes the copy itself
            else state = f.saved;
        }
        rep.passages = origins.size();
        return rep;
    }
};

}  // namespace scrivi::spike
