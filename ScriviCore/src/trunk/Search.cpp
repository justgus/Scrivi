// [SP-295] T-0904: see Search.hpp.
#include "trunk/Search.hpp"
#include "trunk/Unicode.hpp"

#include <algorithm>
#include <functional>
#include <iterator>
#include <set>
#include <tuple>

namespace scrivi::trunk {
namespace {

// Sets of events as sorted, disjoint [from, to) runs of depth-first positions: a subtree is one run.
using Runs = std::vector<std::pair<std::uint32_t, std::uint32_t>>;

Runs unite(const Runs& a, const Runs& b) {
    Runs all = a;
    all.insert(all.end(), b.begin(), b.end());
    std::ranges::sort(all);
    Runs out;
    for (const auto& r : all) {
        if (!out.empty() && r.first <= out.back().second) out.back().second = std::max(out.back().second, r.second);
        else out.push_back(r);
    }
    return out;
}

Runs intersect(const Runs& a, const Runs& b) {
    Runs out;
    std::size_t i = 0, j = 0;
    while (i < a.size() && j < b.size()) {
        const std::uint32_t lo = std::max(a[i].first, b[j].first), hi = std::min(a[i].second, b[j].second);
        if (lo < hi) out.push_back({lo, hi});
        (a[i].second < b[j].second) ? ++i : ++j;
    }
    return out;
}

Runs complement(const Runs& a, std::uint32_t n) {
    Runs out;
    std::uint32_t at = 0;
    for (const auto& r : a) { if (r.first > at) out.push_back({at, r.first}); at = r.second; }
    if (at < n) out.push_back({at, n});
    return out;
}

// Where a match lives: the subtree of its birth, less the subtrees of the events that ended it (one per branch).
Runs lifetime(const TreeView& t, std::uint32_t birth, std::vector<std::uint32_t> deaths) {
    Runs cut;
    for (std::uint32_t d : deaths) cut.push_back({t.tin[d], t.tout[d]});
    std::ranges::sort(cut);
    Runs out;
    std::uint32_t at = t.tin[birth];
    for (const auto& c : cut) { if (c.first > at) out.push_back({at, c.first}); at = std::max(at, c.second); }
    if (at < t.tout[birth]) out.push_back({at, t.tout[birth]});
    return out;
}

std::size_t sizeOf(const Runs& r) { std::size_t n = 0; for (const auto& x : r) n += x.second - x.first; return n; }
bool holds(const Runs& r, std::uint32_t p) {
    auto it = std::upper_bound(r.begin(), r.end(), p, [](std::uint32_t v, const auto& x) { return v < x.first; });
    return it != r.begin() && p < (it - 1)->second;
}

char32_t charBefore(const std::string& s, std::size_t at, std::size_t& start) {
    if (at == 0) { start = 0; return 0; }
    std::size_t i = at - 1;
    while (i > 0 && (static_cast<unsigned char>(s[i]) & 0xC0) == 0x80 && at - i < 4) --i;
    start = i;
    return decodeUtf8(std::string_view(s).substr(i, at - i)).front();
}
char32_t charAt(const std::string& s, std::size_t at, std::size_t& len) {
    if (at >= s.size()) { len = 0; return 0; }
    const auto b = static_cast<unsigned char>(s[at]);
    if (b < 0x80) { len = 1; return b; }
    len = std::min<std::size_t>(b < 0x80 ? 1 : (b >> 5) == 6 ? 2 : (b >> 4) == 14 ? 3 : (b >> 3) == 30 ? 4 : 1, s.size() - at);
    return decodeUtf8(std::string_view(s).substr(at, len)).front();
}
bool isJoiner(char32_t c) { return c == U'\'' || c == U'’' || c == U'-'; }

// True if a word goes on across `at` (a letter or digit just before it, or a joiner then one).
bool wordBefore(const std::string& s, std::size_t at) {
    std::size_t p = 0;
    const char32_t c = charBefore(s, at, p);
    if (isWordChar(c)) return true;
    if (!isJoiner(c)) return false;
    std::size_t q = 0;
    return isWordChar(charBefore(s, p, q));
}
bool wordAfter(const std::string& s, std::size_t at) {
    std::size_t len = 0;
    const char32_t c = charAt(s, at, len);
    if (isWordChar(c)) return true;
    if (!isJoiner(c) || len == 0) return false;
    std::size_t len2 = 0;
    return isWordChar(charAt(s, at + len, len2));
}

// Where a sentence begins before `at`, and ends after `end`, within `reach` bytes; at a character's edge.
std::size_t backTo(const std::string& s, std::size_t at, std::size_t reach) {
    const std::size_t floor = at > reach ? at - reach : 0;
    std::size_t i = at;
    while (i > floor) {
        const char c = s[i - 1];
        if (c == '\n' || ((c == '.' || c == '!' || c == '?') && i < at && s[i] == ' ')) break;
        --i;
    }
    while (i < at && (static_cast<unsigned char>(s[i]) & 0xC0) == 0x80) ++i;
    while (i < at && s[i] == ' ') ++i;
    return i;
}
std::size_t onTo(const std::string& s, std::size_t end, std::size_t reach) {
    const std::size_t ceiling = std::min(s.size(), end + reach);
    std::size_t i = end;
    while (i < ceiling) {
        const char c = s[i++];
        if (c == '\n') { --i; break; }
        if (c == '.' || c == '!' || c == '?') break;
    }
    while (i < s.size() && i > end && (static_cast<unsigned char>(s[i]) & 0xC0) == 0x80) --i;
    return i;
}

struct Hit {
    std::uint32_t scene;   // the index's scene number
    std::uint32_t birth;
    std::uint32_t start, end;
    PassageKey passage;
    std::vector<std::uint32_t> deaths;
};

void collectLeaves(const QueryNode& n, bool negated, std::vector<std::pair<const QueryNode*, bool>>& out) {
    if (n.kind == QueryNode::Kind::word || n.kind == QueryNode::Kind::phrase) { out.push_back({&n, !negated}); return; }
    for (const auto& k : n.kids) collectLeaves(k, negated != (n.kind == QueryNode::Kind::none), out);
}

std::string sceneTextAt(const TreeView& t, std::uint32_t event, const std::string& sceneID) {
    std::vector<std::uint32_t> path;
    for (std::int32_t e = static_cast<std::int32_t>(event); e >= 0; e = t.parent[static_cast<std::size_t>(e)]) {
        path.push_back(static_cast<std::uint32_t>(e));
    }
    std::string text;
    if (auto f = t.floors.find(sceneID); f != t.floors.end()) text = f->second;
    for (auto it = path.rbegin(); it != path.rend(); ++it) {
        if (*it == t.root) continue;
        const auto& n = t.events[*it];
        if (n.kind == history::EventKind::Barrier || n.kind == history::EventKind::Structural) {
            for (const auto& [id, s] : n.sceneTexts) if (id == sceneID) text = s;
        } else if (n.sceneID == sceneID) {
            text = applyDiffText(text, n.diff);
        }
    }
    return text;
}

}  // namespace

void findPhrases(const std::string& text, std::size_t from, std::size_t to, const std::vector<std::u32string>& keys,
                 bool matchCase, std::vector<Found>& out) {
    // The region as units — a character with its marks, or a run of white space as one space — each with its key.
    struct Unit { std::size_t begin, end; };
    std::vector<Unit> units;
    std::u32string key;
    std::vector<std::uint32_t> unitOf;   // key position → unit
    std::vector<bool> unitStart;         // key position starts a unit
    std::size_t i = from;
    while (i < to) {
        std::size_t len = 0;
        char32_t c = charAt(text, i, len);
        if (len == 0) break;
        const std::size_t begin = i;
        // ASCII followed by ASCII: its own unit, no marks to gather.
        if (c < 0x80 && !isSpaceChar(c) && (i + 1 >= to || static_cast<unsigned char>(text[i + 1]) < 0x80)) {
            ++i;
            units.push_back({begin, i});
            key += (!matchCase && c >= U'A' && c <= U'Z') ? c - U'A' + U'a' : c;
            unitOf.push_back(static_cast<std::uint32_t>(units.size() - 1));
            unitStart.push_back(true);
            continue;
        }
        std::u32string cps{c};
        i += len;
        if (isSpaceChar(c)) {
            while (i < to) { const char32_t d = charAt(text, i, len); if (!isSpaceChar(d) || len == 0) break; i += len; }
            cps = U" ";
        } else {
            while (i < to) { const char32_t d = charAt(text, i, len); if (isStarter(d) || len == 0) break; cps += d; i += len; }
            cps = nfc(cps);
            if (!matchCase) cps = nfc(caseFold(cps));
        }
        units.push_back({begin, i});
        for (std::size_t k = 0; k < cps.size(); ++k) {
            key += cps[k];
            unitOf.push_back(static_cast<std::uint32_t>(units.size() - 1));
            unitStart.push_back(k == 0);
        }
    }
    for (std::uint32_t id = 0; id < keys.size(); ++id) {
        const std::u32string& k = keys[id];
        if (k.empty()) continue;
        std::size_t pos = 0;
        while ((pos = key.find(k, pos)) != std::u32string::npos) {
            const std::size_t last = pos + k.size();
            bool ok = unitStart[pos] && (last == key.size() || unitStart[last]);
            const std::size_t start = units[unitOf[pos]].begin, end = units[unitOf[last - 1]].end;
            if (ok && isWordChar(k.front()) && wordBefore(text, start)) ok = false;
            if (ok && isWordChar(k.back()) && wordAfter(text, end)) ok = false;
            if (ok) { out.push_back({start, end, id, 0}); pos = last; }
            else ++pos;
        }
    }
}

bool couldMatch(const QueryNode& q, const std::vector<std::string>& table,
                const std::unordered_map<std::string, std::uint32_t>& at, bool matchCase) {
    switch (q.kind) {
    case QueryNode::Kind::word: {
        const std::u32string pk = patternKey(q.text, matchCase);
        if (!hasWildcard(pk)) return at.contains(encodeUtf8(pk));
        for (const auto& w : table) if (patternMatches(pk, decodeUtf8(w))) return true;
        return false;
    }
    case QueryNode::Kind::phrase: {
        const std::string phrase = encodeUtf8(q.text);
        for (const auto& w : words(phrase)) {
            if (!at.contains(wordKey(std::string_view(phrase).substr(w.begin, w.end - w.begin), matchCase))) return false;
        }
        return true;
    }
    case QueryNode::Kind::all:
        for (const auto& k : q.kids) if (!couldMatch(k, table, at, matchCase)) return false;
        return true;
    case QueryNode::Kind::any:
        for (const auto& k : q.kids) if (couldMatch(k, table, at, matchCase)) return true;
        return false;
    case QueryNode::Kind::none:
        return true;
    }
    return true;
}

SearchOutcome search(const TreeView& tree, WordIndex& index,
                     const std::map<std::string, SceneInfo>& manuscript, const SearchRequest& request) {
    SearchOutcome outcome;
    const auto parsed = parseQuery(request.query);
    if (!parsed.ok) { outcome.error = parsed.error; return outcome; }
    index.prepare();
    const bool mc = request.matchCase;
    const std::uint32_t n = static_cast<std::uint32_t>(tree.ids.size());

    std::vector<std::pair<const QueryNode*, bool>> leaves;
    collectLeaves(parsed.root, false, leaves);
    std::vector<std::vector<Hit>> hitsOf(leaves.size());
    auto indexHit = [&](std::uint32_t i) {
        const auto& w = index.hits[i];
        const auto d = index.deathsOf(i);
        return Hit{w.scene, w.birth, w.start, w.end, w.passage, {d.begin(), d.end()}};
    };
    for (std::size_t l = 0; l < leaves.size(); ++l) {
        const QueryNode& q = *leaves[l].first;
        if (q.kind == QueryNode::Kind::word) {
            const std::u32string pk = patternKey(q.text, mc);
            const auto& table = mc ? index.exacts : index.words;
            const auto& by = mc ? index.byExact : index.byWord;
            if (!hasWildcard(pk)) {
                const auto& at = mc ? index.exactAt : index.wordAt;
                if (auto it = at.find(encodeUtf8(pk)); it != at.end()) for (auto i : by[it->second]) hitsOf[l].push_back(indexHit(i));
            } else {
                for (std::uint32_t e = 0; e < table.size(); ++e) {
                    if (patternMatches(pk, decodeUtf8(table[e]))) for (auto i : by[e]) hitsOf[l].push_back(indexHit(i));
                }
            }
            continue;
        }
        // A phrase: only the scenes where every one of its words ever was; then followed through the history.
        const std::string phrase = encodeUtf8(q.text);
        const auto ws = words(phrase);
        if (ws.empty()) {
            outcome.error = {"A phrase needs at least one letter or digit", q.offsetUtf8, 0};
            return outcome;
        }
        std::set<std::uint32_t> scenes;
        bool first = true, possible = true;
        for (const auto& w : ws) {
            const std::string k = wordKey(std::string_view(phrase).substr(w.begin, w.end - w.begin), mc);
            const auto& at = mc ? index.exactAt : index.wordAt;
            auto it = at.find(k);
            if (it == at.end()) { possible = false; break; }
            std::set<std::uint32_t> here;
            for (auto i : (mc ? index.byExact : index.byWord)[it->second]) here.insert(index.hits[i].scene);
            if (first) scenes = std::move(here);
            else { std::set<std::uint32_t> both; std::ranges::set_intersection(scenes, here, std::inserter(both, both.end())); scenes = both; }
            first = false;
        }
        if (!possible || scenes.empty()) continue;
        std::set<std::string> sceneIDs;
        for (auto s : scenes) sceneIDs.insert(index.scenes[s]);
        const std::vector<std::u32string> keys{phraseKey(q.text, mc)};
        std::vector<Hit>& hits = hitsOf[l];
        ReplaySink sink;
        Replay* rp = nullptr;
        sink.onBirth = [&](std::uint32_t scene, std::uint32_t event, const Found& f, const PassageKey& key) {
            hits.push_back({index.sceneAt.at(rp->scenes[scene]), event, static_cast<std::uint32_t>(f.start),
                            static_cast<std::uint32_t>(f.end), key, {}});
            return static_cast<std::uint32_t>(hits.size() - 1);
        };
        sink.onDeath = [&](std::uint32_t hit, std::uint32_t event) { hits[hit].deaths.push_back(event); };
        Replay replay(tree, [&](const std::string& t, std::size_t a, std::size_t b, std::vector<Found>& out) {
            findPhrases(t, a, b, keys, mc, out);
        }, sink);
        rp = &replay;
        replay.wanted = [&](const std::string& id) { return sceneIDs.contains(id); };
        replay.runAll(tree.root, nullptr);
    }

    // Per scene: where each leaf holds, then the query's set.
    std::set<std::uint32_t> candidates;
    for (std::size_t l = 0; l < leaves.size(); ++l) if (leaves[l].second) for (const auto& hit : hitsOf[l]) candidates.insert(hit.scene);
    std::vector<std::map<std::uint32_t, Runs>> leafRuns(leaves.size());
    std::vector<std::vector<Runs>> lives(leaves.size());
    for (std::size_t l = 0; l < leaves.size(); ++l) {
        for (const auto& hit : hitsOf[l]) {
            lives[l].push_back(lifetime(tree, hit.birth, hit.deaths));
            auto& r = leafRuns[l][hit.scene];
            r = unite(r, lives[l].back());
        }
    }
    std::map<const QueryNode*, std::size_t> leafNumber;
    for (std::size_t l = 0; l < leaves.size(); ++l) leafNumber[leaves[l].first] = l;
    std::function<Runs(const QueryNode&, std::uint32_t)> eval = [&](const QueryNode& q, std::uint32_t scene) -> Runs {
        switch (q.kind) {
            case QueryNode::Kind::word:
            case QueryNode::Kind::phrase: {
                const auto& m = leafRuns[leafNumber.at(&q)];
                auto it = m.find(scene);
                return it == m.end() ? Runs{} : it->second;
            }
            case QueryNode::Kind::none: return complement(eval(q.kids.front(), scene), n);
            case QueryNode::Kind::all: {
                Runs r = eval(q.kids.front(), scene);
                for (std::size_t k = 1; k < q.kids.size() && !r.empty(); ++k) r = intersect(r, eval(q.kids[k], scene));
                return r;
            }
            case QueryNode::Kind::any: {
                Runs r;
                for (const auto& k : q.kids) r = unite(r, eval(k, scene));
                return r;
            }
        }
        return {};
    };
    std::map<std::uint32_t, Runs> holdsIn;
    for (auto s : candidates) holdsIn[s] = eval(parsed.root, s);

    // One result per (scene, passage key): the occurrences of every hit there, under the query.
    struct Acc { const Hit* shown = nullptr; Runs occ; };
    std::map<std::tuple<std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t>, Acc> acc;
    auto time = [&](std::uint32_t e) -> const std::string& { return tree.events[e].timestamp; };
    for (std::size_t l = 0; l < leaves.size(); ++l) {
        if (!leaves[l].second) continue;
        for (std::size_t k = 0; k < hitsOf[l].size(); ++k) {
            const Hit& hit = hitsOf[l][k];
            Runs occ = intersect(lives[l][k], holdsIn[hit.scene]);
            if (occ.empty()) continue;
            Acc& a = acc[{hit.scene, hit.passage.event, hit.passage.hunk, hit.passage.offset}];
            a.occ = unite(a.occ, occ);
            // Ties broken by ID, not by number: a tree grown from the open history numbers its events differently.
            if (!a.shown || std::pair(time(hit.birth), tree.ids[hit.birth]) < std::pair(time(a.shown->birth), tree.ids[a.shown->birth])) {
                a.shown = &hit;
            }
        }
    }
    std::vector<const std::pair<const std::tuple<std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t>, Acc>*> order;
    for (const auto& e : acc) {
        if (request.scenes && !request.scenes->contains(index.scenes[std::get<0>(e.first)])) continue;
        if (!request.goneOnly || !holds(e.second.occ, tree.tin[tree.current])) order.push_back(&e);
    }
    std::ranges::sort(order, [&](auto* a, auto* b) {
        const auto& ta = time(std::get<1>(a->first));
        const auto& tb = time(std::get<1>(b->first));
        if (ta != tb) return ta > tb;   // newest passage first
        const auto& [sa, ea, ha, oa] = a->first;
        const auto& [sb, eb, hb, ob] = b->first;
        return std::tie(index.scenes[sa], tree.ids[ea], ha, oa) < std::tie(index.scenes[sb], tree.ids[eb], hb, ob);
    });
    outcome.ok = true;
    outcome.total = order.size();

    // The page's details. Time order of events, for the first and last of each result's occurrences.
    std::vector<std::uint32_t> byTime(n);
    for (std::uint32_t e = 0; e < n; ++e) byTime[e] = e;
    std::ranges::sort(byTime, [&](std::uint32_t a, std::uint32_t b) {
        return std::pair(time(a), tree.ids[a]) < std::pair(time(b), tree.ids[b]);
    });
    std::vector<std::uint32_t> rankAtTin(n);
    for (std::uint32_t r = 0; r < n; ++r) rankAtTin[tree.tin[byTime[r]]] = r;
    std::vector<std::uint32_t> leavesByTin;
    for (std::uint32_t t = 0; t < n; ++t) if (tree.children[tree.byTin[t]].empty()) leavesByTin.push_back(t);
    auto branchRoot = [&](std::uint32_t e) {
        while (tree.parent[e] >= 0 && tree.children[static_cast<std::size_t>(tree.parent[e])].size() == 1) e = static_cast<std::uint32_t>(tree.parent[e]);
        return e;
    };
    for (std::size_t r = request.offset; r < order.size() && outcome.results.size() < request.limit; ++r) {
        const auto& [key, a] = *order[r];
        const Hit& shown = *a.shown;
        SearchResult res;
        res.sceneID = index.scenes[shown.scene];
        if (auto m = manuscript.find(res.sceneID); m != manuscript.end()) {
            res.inManuscript = true;
            res.sceneTitle = m->second.title;
            res.chapterTitle = m->second.chapterTitle;
        }
        res.passageEventID = tree.ids[shown.passage.event];
        res.writtenAt = time(shown.passage.event);
        res.passageHunk = shown.passage.hunk;
        res.passageOffset = shown.passage.offset;
        res.shownAtEventID = tree.ids[shown.birth];
        res.shownAt = time(shown.birth);
        const std::string text = sceneTextAt(tree, shown.birth, res.sceneID);
        if (shown.end <= text.size()) {
            res.startUtf8 = shown.start;
            res.endUtf8 = shown.end;
            const std::size_t b = backTo(text, shown.start, 240), e = onTo(text, shown.end, 240);
            res.before = text.substr(b, shown.start - b);
            res.text = text.substr(shown.start, shown.end - shown.start);
            res.after = text.substr(shown.end, e - shown.end);
        }
        res.occurrences = sizeOf(a.occ);
        std::uint32_t lo = UINT32_MAX, hi = 0;
        for (const auto& run : a.occ) {
            for (std::uint32_t t = run.first; t < run.second; ++t) { lo = std::min(lo, rankAtTin[t]); hi = std::max(hi, rankAtTin[t]); }
        }
        res.firstEventID = tree.ids[byTime[lo]];
        res.firstAt = time(byTime[lo]);
        res.lastEventID = tree.ids[byTime[hi]];
        res.lastAt = time(byTime[hi]);
        res.inCurrentText = holds(a.occ, tree.tin[tree.current]);
        std::set<std::string> branches;
        for (const auto& run : a.occ) {
            auto it = std::lower_bound(leavesByTin.begin(), leavesByTin.end(), run.first);
            for (; it != leavesByTin.end() && *it < run.second; ++it) branches.insert(tree.ids[branchRoot(tree.byTin[*it])]);
        }
        res.branches.assign(branches.begin(), branches.end());
        outcome.results.push_back(std::move(res));
    }
    return outcome;
}

SearchOutcome searchTexts(const std::vector<std::string>& texts, const SearchRequest& request, std::vector<TextMatch>& matches) {
    SearchOutcome outcome;
    const auto parsed = parseQuery(request.query);
    if (!parsed.ok) { outcome.error = parsed.error; return outcome; }
    const bool mc = request.matchCase;
    std::vector<std::pair<const QueryNode*, bool>> leaves;
    collectLeaves(parsed.root, false, leaves);
    for (std::size_t t = 0; t < texts.size(); ++t) {
        const std::string& text = texts[t];
        std::vector<std::u32string> keys;
        for (const auto& w : words(text)) keys.push_back(decodeUtf8(wordKey(std::string_view(text).substr(w.begin, w.end - w.begin), mc)));
        const auto spans = words(text);
        std::map<const QueryNode*, std::pair<bool, std::pair<std::size_t, std::size_t>>> found;   // leaf → (found, first span)
        for (const auto& [q, positive] : leaves) {
            auto& f = found[q];
            if (q->kind == QueryNode::Kind::word) {
                const std::u32string pk = patternKey(q->text, mc);
                for (std::size_t k = 0; k < keys.size() && !f.first; ++k) {
                    if (patternMatches(pk, keys[k])) f = {true, {spans[k].begin, spans[k].end}};
                }
            } else {
                std::vector<Found> hits;
                findPhrases(text, 0, text.size(), {phraseKey(q->text, mc)}, mc, hits);
                if (!hits.empty()) f = {true, {hits.front().start, hits.front().end}};
            }
        }
        std::function<bool(const QueryNode&)> eval = [&](const QueryNode& q) -> bool {
            switch (q.kind) {
                case QueryNode::Kind::word:
                case QueryNode::Kind::phrase: return found[&q].first;
                case QueryNode::Kind::none: return !eval(q.kids.front());
                case QueryNode::Kind::all: for (const auto& k : q.kids) if (!eval(k)) return false; return true;
                case QueryNode::Kind::any: for (const auto& k : q.kids) if (eval(k)) return true; return false;
            }
            return false;
        };
        if (!eval(parsed.root)) continue;
        std::size_t s = SIZE_MAX, e = 0;
        for (const auto& [q, positive] : leaves) {
            if (positive && found[q].first && found[q].second.first < s) { s = found[q].second.first; e = found[q].second.second; }
        }
        if (s != SIZE_MAX) matches.push_back({t, s, e});
    }
    outcome.ok = true;
    outcome.total = matches.size();
    return outcome;
}

}  // namespace scrivi::trunk
