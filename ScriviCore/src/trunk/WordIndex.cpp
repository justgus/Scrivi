// [SP-295] T-0903: see WordIndex.hpp.
#include "trunk/WordIndex.hpp"
#include "trunk/Unicode.hpp"

#include <algorithm>
#include <cstring>
#include <set>

namespace scrivi::trunk {
namespace {

constexpr char kMagic[] = "INKWYN-TRUNK-INDEX";
constexpr std::uint32_t kVersion = 2;   // 2: words made italic or bold stay the passage they were [SP-308]
constexpr char kTrailer[] = "END-OF-INDEX";

struct Writer {
    std::string out;
    void u32(std::uint32_t v) { char b[4]; std::memcpy(b, &v, 4); out.append(b, 4); }
    void str(const std::string& s) { u32(static_cast<std::uint32_t>(s.size())); out += s; }
};

struct Reader {
    const std::string& in;
    std::size_t pos = 0;
    bool ok = true;
    std::uint32_t u32() {
        if (pos + 4 > in.size()) { ok = false; return 0; }
        std::uint32_t v;
        std::memcpy(&v, in.data() + pos, 4);
        pos += 4;
        return v;
    }
    std::string str() {
        const std::uint32_t n = u32();
        if (!ok || pos + n > in.size()) { ok = false; return {}; }
        std::string s = in.substr(pos, n);
        pos += n;
        return s;
    }
    // A count no bigger than the bytes left could hold (`each` bytes apiece): a torn file never allocates wildly.
    std::uint32_t count(std::size_t each) {
        const std::uint32_t n = u32();
        if (!ok || static_cast<std::size_t>(n) * each > in.size() - pos) { ok = false; return 0; }
        return n;
    }
};

}  // namespace

std::uint32_t WordIndex::intern(std::vector<std::string>& table, std::unordered_map<std::string, std::uint32_t>& at, std::string s) {
    auto [it, added] = at.emplace(s, static_cast<std::uint32_t>(table.size()));
    if (added) table.push_back(std::move(s));
    return it->second;
}

void WordIndex::run(const TreeView& tree, std::optional<ReplayState> from, const std::vector<bool>* only) {
    Finder finder = [this](const std::string& text, std::size_t a, std::size_t b, std::vector<Found>& out) {
        const std::string_view part(text.data() + a, b - a);
        for (const auto& w : trunk::words(part)) {
            const std::string_view word = part.substr(w.begin, w.end - w.begin);
            Found f{a + w.begin, a + w.end, intern(words, wordAt, wordKey(word, false)), 0};
            f.id2 = intern(exacts, exactAt, wordKey(word, true));
            out.push_back(f);
        }
    };
    ReplaySink sink;
    Replay* replayPtr = nullptr;
    sink.onBirth = [&](std::uint32_t scene, std::uint32_t event, const Found& f, const PassageKey& key) {
        const std::uint32_t s = intern(scenes, sceneAt, replayPtr->scenes[scene]);
        hits.push_back({f.id, f.id2, s, event, static_cast<std::uint32_t>(f.start), static_cast<std::uint32_t>(f.end), key});
        return static_cast<std::uint32_t>(hits.size() - 1);
    };
    sink.onDeath = [&](std::uint32_t hit, std::uint32_t event) { deaths.emplace_back(hit, event); };
    Replay replay(tree, finder, sink);
    replayPtr = &replay;
    // The replay numbers scenes as it meets them; this index's numbers are its own, so the state is renumbered both ways.
    ReplayState kept;
    kept.at = UINT32_MAX;
    if (!from) {
        replay.runAll(tree.current, &kept);
    } else {
        ReplayState s;
        s.at = from->at;
        for (auto& [num, scene] : from->scenes) s.scenes.emplace(replay.sceneNumber(scenes[num]), std::move(scene));
        kept = s;   // if the head is not below it, the old head stays the one to continue from
        replay.continueFrom(std::move(s), tree.current, &kept, only);
    }
    badDiffs += replay.badDiffs;
    prepared = false;
    head = {};
    head.at = kept.at;
    for (auto& [num, scene] : kept.scenes) head.scenes.emplace(intern(scenes, sceneAt, replay.scenes[num]), std::move(scene));
}

WordIndex WordIndex::build(const TreeView& tree) {
    WordIndex index;
    index.run(tree, std::nullopt, nullptr);
    return index;
}

WordIndex WordIndex::catchUp(std::optional<WordIndex> loaded, const std::vector<std::string>& loadedEvents,
                             const TreeView& tree, bool& rebuilt, bool& changed) {
    rebuilt = changed = false;
    auto full = [&] { rebuilt = changed = true; return build(tree); };
    if (!loaded) return full();
    if (loadedEvents == tree.ids) return std::move(*loaded);   // the same tree, numbered the same: nothing to do
    // Renumber the loaded index's events to this tree's; an event it holds that the tree does not (Delete Permanently, a
    // replaced history) means building again.
    std::vector<std::uint32_t> map(loadedEvents.size());
    std::vector<bool> known(tree.ids.size(), false);
    for (std::size_t i = 0; i < loadedEvents.size(); ++i) {
        auto it = tree.at.find(loadedEvents[i]);
        if (it == tree.at.end()) return full();
        map[i] = it->second;
        known[it->second] = true;
    }
    WordIndex index = std::move(*loaded);
    for (auto& hit : index.hits) {
        hit.birth = map[hit.birth];
        hit.passage.event = map[hit.passage.event];
    }
    for (auto& d : index.deaths) d.second = map[d.second];
    index.head.at = map[index.head.at];
    for (auto& [_, scene] : index.head.scenes) for (auto& g : scene.segs) g.event = map[g.event];

    std::vector<std::uint32_t> fresh;
    for (std::uint32_t i = 0; i < tree.ids.size(); ++i) if (!known[i]) fresh.push_back(i);
    return continueBelowHead(std::move(index), tree, fresh, rebuilt, changed);
}

WordIndex WordIndex::extend(WordIndex index, const TreeView& tree, std::uint32_t firstNew, bool& rebuilt, bool& changed) {
    rebuilt = changed = false;
    std::vector<std::uint32_t> fresh;
    for (std::uint32_t i = firstNew; i < tree.ids.size(); ++i) fresh.push_back(i);
    return continueBelowHead(std::move(index), tree, fresh, rebuilt, changed);
}

WordIndex WordIndex::continueBelowHead(WordIndex index, const TreeView& tree, const std::vector<std::uint32_t>& fresh,
                                       bool& rebuilt, bool& changed) {
    if (fresh.empty()) return index;
    // Continue only if every new event is below the head (Sprint Q3); the replay walks the new events alone.
    const std::uint32_t head = index.head.at;
    std::vector<bool> only(tree.ids.size(), false);
    for (std::uint32_t e : fresh) {
        if (tree.tin[e] < tree.tin[head] || tree.tin[e] >= tree.tout[head]) { rebuilt = changed = true; return build(tree); }
        only[e] = true;
    }
    changed = true;
    ReplayState state = std::move(index.head);
    index.run(tree, std::move(state), &only);
    return index;
}

std::string WordIndex::serialize(const TreeView& tree) const {
    // Only the events this index names, by ID, in the tree's order.
    std::set<std::uint32_t> used;
    for (const auto& hit : hits) { used.insert(hit.birth); used.insert(hit.passage.event); }
    for (const auto& d : deaths) used.insert(d.second);
    used.insert(head.at);
    for (const auto& [_, s] : head.scenes) for (const auto& g : s.segs) used.insert(g.event);
    // Every event the tree holds is written: a catch-up must know which ones are new, even those that wrote no word.
    for (std::uint32_t i = 0; i < tree.ids.size(); ++i) used.insert(i);
    std::unordered_map<std::uint32_t, std::uint32_t> num;
    Writer w;
    w.out.append(kMagic, sizeof kMagic - 1);
    w.u32(kVersion);
    w.str(unicodeVersion());
    w.u32(static_cast<std::uint32_t>(used.size()));
    for (std::uint32_t e : used) { num.emplace(e, static_cast<std::uint32_t>(num.size())); w.str(tree.ids[e]); }
    for (const auto* table : {&scenes, &words, &exacts}) {
        w.u32(static_cast<std::uint32_t>(table->size()));
        for (const auto& s : *table) w.str(s);
    }
    w.u32(static_cast<std::uint32_t>(hits.size()));
    for (const auto& hit : hits) {
        for (std::uint32_t v : {hit.word, hit.exact, hit.scene, num.at(hit.birth), hit.start, hit.end, num.at(hit.passage.event),
                                hit.passage.hunk, hit.passage.offset}) w.u32(v);
    }
    w.u32(static_cast<std::uint32_t>(deaths.size()));
    for (const auto& d : deaths) { w.u32(d.first); w.u32(num.at(d.second)); }
    w.u32(num.at(head.at));
    w.u32(static_cast<std::uint32_t>(head.scenes.size()));
    for (const auto& [scene, s] : head.scenes) {
        w.u32(scene);
        w.str(s.text);
        w.u32(static_cast<std::uint32_t>(s.segs.size()));
        for (const auto& g : s.segs) {
            for (std::uint32_t v : {num.at(g.event), g.hunk, g.origin, static_cast<std::uint32_t>(g.start), static_cast<std::uint32_t>(g.end)}) w.u32(v);
        }
        w.u32(static_cast<std::uint32_t>(s.live.size()));
        for (const auto& l : s.live) { w.u32(l.match); w.u32(static_cast<std::uint32_t>(l.start)); w.u32(static_cast<std::uint32_t>(l.end)); }
    }
    w.u32(static_cast<std::uint32_t>(badDiffs));
    w.out.append(kTrailer, sizeof kTrailer - 1);
    return w.out;
}

std::optional<WordIndex> WordIndex::deserialize(const std::string& bytes, std::vector<std::string>& events) {
    const std::size_t magic = sizeof kMagic - 1, trailer = sizeof kTrailer - 1;
    if (bytes.size() < magic + trailer || bytes.compare(0, magic, kMagic) != 0 ||
        bytes.compare(bytes.size() - trailer, trailer, kTrailer) != 0) {
        return std::nullopt;   // not an index, or torn
    }
    Reader r{bytes, magic};
    if (r.u32() != kVersion || r.str() != unicodeVersion()) return std::nullopt;
    WordIndex x;
    events.clear();
    const std::uint32_t ne = r.count(4);
    for (std::uint32_t i = 0; i < ne && r.ok; ++i) events.push_back(r.str());
    auto table = [&](std::vector<std::string>& t, std::unordered_map<std::string, std::uint32_t>& at) {
        const std::uint32_t n = r.count(4);
        for (std::uint32_t i = 0; i < n && r.ok; ++i) { t.push_back(r.str()); at.emplace(t.back(), i); }
    };
    table(x.scenes, x.sceneAt);
    table(x.words, x.wordAt);
    table(x.exacts, x.exactAt);
    const std::uint32_t nh = r.count(36);
    x.hits.resize(nh);
    for (auto& hit : x.hits) {
        hit.word = r.u32(); hit.exact = r.u32(); hit.scene = r.u32(); hit.birth = r.u32(); hit.start = r.u32(); hit.end = r.u32();
        hit.passage = {r.u32(), r.u32(), r.u32()};
    }
    const std::uint32_t nd = r.count(8);
    x.deaths.resize(nd);
    for (auto& d : x.deaths) { d.first = r.u32(); d.second = r.u32(); }
    x.head.at = r.u32();
    const std::uint32_t ns = r.count(12);
    for (std::uint32_t i = 0; i < ns && r.ok; ++i) {
        const std::uint32_t scene = r.u32();
        ReplayScene s;
        s.text = r.str();
        const std::uint32_t ng = r.count(20);
        for (std::uint32_t k = 0; k < ng && r.ok; ++k) {
            ReplaySegment g;
            g.event = r.u32(); g.hunk = r.u32(); g.origin = r.u32(); g.start = r.u32(); g.end = r.u32();
            s.segs.push_back(g);
        }
        const std::uint32_t nl = r.count(12);
        for (std::uint32_t k = 0; k < nl && r.ok; ++k) {
            ReplayLive l;
            l.match = r.u32(); l.start = r.u32(); l.end = r.u32();
            s.live.push_back(l);
        }
        x.head.scenes.emplace(scene, std::move(s));
    }
    x.badDiffs = r.u32();
    if (!r.ok || r.pos != bytes.size() - trailer) return std::nullopt;
    // Every number in range, or the file is not one this code wrote.
    for (const auto& hit : x.hits) {
        if (hit.word >= x.words.size() || hit.exact >= x.exacts.size() || hit.scene >= x.scenes.size() ||
            hit.birth >= ne || hit.passage.event >= ne) return std::nullopt;
    }
    for (const auto& d : x.deaths) if (d.first >= nh || d.second >= ne) return std::nullopt;
    if (x.head.at >= ne) return std::nullopt;
    for (const auto& [scene, s] : x.head.scenes) {
        if (scene >= x.scenes.size()) return std::nullopt;
        for (const auto& g : s.segs) if (g.event >= ne || g.end > s.text.size() || g.start > g.end) return std::nullopt;
        for (const auto& l : s.live) if (l.match >= nh || l.end > s.text.size()) return std::nullopt;
    }
    return x;
}

std::string WordIndex::canonical(const TreeView& tree) const {
    std::vector<std::vector<std::string>> deathIDs(hits.size());
    for (const auto& [hit, event] : deaths) deathIDs[hit].push_back(tree.ids[event]);
    std::vector<std::string> lines;
    lines.reserve(hits.size());
    for (std::size_t i = 0; i < hits.size(); ++i) {
        const auto& hit = hits[i];
        auto& d = deathIDs[i];
        std::ranges::sort(d);
        std::string line = words[hit.word] + "|" + exacts[hit.exact] + "|" + scenes[hit.scene] + "|" + tree.ids[hit.birth] + "|" +
                           std::to_string(hit.start) + "-" + std::to_string(hit.end) + "|" + tree.ids[hit.passage.event] + "/" +
                           std::to_string(hit.passage.hunk) + "/" + std::to_string(hit.passage.offset) + "|";
        for (const auto& id : d) line += id + ",";
        lines.push_back(std::move(line));
    }
    std::ranges::sort(lines);
    std::string out;
    for (const auto& l : lines) out += l + "\n";
    return out;
}

namespace {

// Counts, then places: `each(add)` calls add(key, item) for every pair, twice.
template <class Each>
FlatLists flatLists(std::size_t keys, Each each) {
    FlatLists out;
    out.first.assign(keys + 1, 0);
    each([&](std::uint32_t k, std::uint32_t) { ++out.first[k + 1]; });
    for (std::size_t k = 0; k < keys; ++k) out.first[k + 1] += out.first[k];
    out.items.resize(out.first[keys]);
    std::vector<std::uint32_t> at(out.first.begin(), out.first.end() - 1);
    each([&](std::uint32_t k, std::uint32_t v) { out.items[at[k]++] = v; });
    return out;
}

}  // namespace

void WordIndex::prepare() {
    if (prepared) return;
    prepared = true;
    const auto n = static_cast<std::uint32_t>(hits.size());
    byWord = flatLists(words.size(), [&](auto add) { for (std::uint32_t i = 0; i < n; ++i) add(hits[i].word, i); });
    byExact = flatLists(exacts.size(), [&](auto add) { for (std::uint32_t i = 0; i < n; ++i) add(hits[i].exact, i); });
    deathLists = flatLists(n, [&](auto add) { for (const auto& [hit, event] : deaths) add(hit, event); });
}

}  // namespace scrivi::trunk
