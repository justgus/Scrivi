// [SP-301] T-0926: see Follow.hpp.
#include "trunk/Follow.hpp"
#include "trunk/Replay.hpp"

#include <algorithm>
#include <string_view>
#include <utility>

namespace scrivi::trunk {
namespace {

using Texts = std::map<std::string, std::string>;
using State = Followed::State;

struct Part {
    FollowSpan at;
    std::string words;            // its words when last seen
    State state = State::same;    // same: still followed · gone · unresolved
};

struct Trace {
    std::vector<Part> parts;
    std::string first, last;      // its words when taken, and now
    std::string changedAt;
    std::vector<FollowSpan> spans;   // at changedAt
    bool started = false;
};

std::string joined(const std::vector<Part>& parts) {
    std::string out;
    for (const auto& p : parts) {
        if (p.state != State::same) continue;
        if (!out.empty()) out += "\n\n";
        out += p.words;
    }
    return out;
}

// Where `words` stands in `text`, if exactly once.
std::size_t once(const std::string& text, const std::string& words) {
    const auto a = text.find(words);
    return a == std::string::npos || text.find(words, a + 1) != std::string::npos ? std::string::npos : a;
}

// Its words in the scenes just rewritten: its own first, else the only one that has them.
void relocate(Part& p, const Texts& texts, const std::map<std::string, std::string>& rewritten) {
    std::vector<std::string> among{p.at.sceneID};
    if (!rewritten.contains(p.at.sceneID) || once(texts.at(p.at.sceneID), p.words) == std::string::npos) {
        among.clear();
        for (const auto& [id, t] : rewritten) if (t.find(p.words) != std::string::npos) among.push_back(id);
    }
    if (among.size() == 1) {
        if (const auto at = once(texts.at(among[0]), p.words); at != std::string::npos) {
            p.at = {among[0], at, p.words.size()};
            return;
        }
    }
    // Neither half of it anywhere: removed. Otherwise it was divided, or stands twice: no telling.
    if (p.words.empty()) { p.state = State::unresolved; return; }
    const auto half = p.words.size() / 2;
    const bool some = std::ranges::any_of(rewritten, [&](const auto& s) {
        return s.second.find(p.words.substr(0, half)) != std::string::npos || s.second.find(p.words.substr(half)) != std::string::npos;
    });
    p.state = some && half > 0 ? State::unresolved : State::gone;
}

// One change of the scene's text: `d`'s offsets are in `old`, the text before it, ascending.
void edited(Part& p, const history::Diff& d, const std::string& old) {
    const std::size_t from = p.at.offset, to = from + p.at.length;
    // A change is recorded as far right as it can stand: "The dog ran. " written or cut before "The cat sat." reads as a change
    // after its "The ". Where the same change can stand wholly before the passage, it does.
    std::size_t first = d.offsetUtf8;
    if (d.more.empty() && first > from) {
        if (d.removed.empty() && first < to && d.inserted.ends_with(std::string_view(old).substr(from, first - from))) first = from;
    }
    if (d.more.empty() && d.inserted.empty() && !d.removed.empty()) {
        const std::size_t e = first + d.removed.size();
        if (e > from && e - from <= first && e <= to &&
            std::string_view(old).substr(first - (e - from), e - from) == std::string_view(old).substr(from, e - from) && first - (e - from) < from)
            first -= e - from;
    }
    std::ptrdiff_t start = static_cast<std::ptrdiff_t>(from), end = static_cast<std::ptrdiff_t>(to);
    const auto apply = [&](std::size_t o, std::size_t removed, std::size_t inserted) {
        const std::size_t e = o + removed;
        const auto grown = static_cast<std::ptrdiff_t>(inserted) - static_cast<std::ptrdiff_t>(removed);
        if (e <= from) { start += grown; end += grown; return; }         // before it, or up against its start
        if (o >= to) return;                                             // after it, or up against its end
        const bool allOfItAndMore = o <= from && e >= to && removed > to - from;
        if (allOfItAndMore) { end = start; return; }                     // its place was written over
        if (o < from) start -= static_cast<std::ptrdiff_t>(from - o);    // across its start: the new words count as its own
        end += grown;
        if (e > to) end += static_cast<std::ptrdiff_t>(e - to);          // across its end: only its own part was removed
        // `start` moved back by what was removed before it, which `grown` has already taken from `end`.
    };
    apply(first, d.removed.size(), d.inserted.size());
    for (const auto& m : d.more) apply(m.offsetUtf8, m.removed.size(), m.inserted.size());
    if (end <= start) { p.state = State::gone; return; }
    p.at.offset = static_cast<std::size_t>(start);
    p.at.length = static_cast<std::size_t>(end - start);
}

bool fits(const std::string& text, const history::Diff& d) {
    const auto ok = [&](std::size_t o, const std::string& r) { return o + r.size() <= text.size() && text.compare(o, r.size(), r) == 0; };
    return ok(d.offsetUtf8, d.removed) && std::ranges::all_of(d.more, [&](const auto& m) { return ok(m.offsetUtf8, m.removed); });
}

}  // namespace

std::vector<Followed> follow(const history::HistoryService& h, const std::string& to, const std::vector<FollowAsk>& asks,
                             const std::set<std::string>& present) {
    std::vector<const history::EventNode*> path;
    for (auto it = h.nodes().find(to); it != h.nodes().end();) {
        path.push_back(&it->second);
        if (!it->second.parentID) break;
        it = h.nodes().find(*it->second.parentID);
    }
    std::ranges::reverse(path);

    std::vector<Trace> traces(asks.size());
    std::multimap<std::string, std::size_t> starts;
    for (std::size_t i = 0; i < asks.size(); ++i) starts.emplace(asks[i].eventID, i);
    Texts texts = h.floorTexts();
    for (const auto* n : path) {
        const bool whole = n->kind == history::EventKind::Barrier || n->kind == history::EventKind::Structural;
        const bool root = n->eventID == h.rootID();
        std::map<std::string, std::string> rewritten;
        std::string before;   // the changed scene's text, before the change
        if (!root) {
            if (whole) rewritten = n->sceneTexts;
            else {
                auto& text = texts[n->sceneID];
                const bool fit = fits(text, n->diff);
                std::string next = applyDiffText(text, n->diff);
                before = std::exchange(text, std::move(next));
                if (!fit) rewritten[n->sceneID] = text;   // a change that does not fit its text: as a rewrite
            }
            for (const auto& [id, t] : rewritten) texts[id] = t;
        }
        for (auto& t : traces) {
            if (!t.started || root) continue;
            bool touched = false;
            for (auto& p : t.parts) {
                if (p.state != State::same) continue;
                if (!rewritten.empty()) {
                    // A scene the act removed (a merge's second) is named only among the texts before it.
                    if (!rewritten.contains(p.at.sceneID) && !n->sceneTextsBefore.contains(p.at.sceneID)) continue;
                    relocate(p, texts, rewritten);
                } else if (!whole && n->sceneID == p.at.sceneID) {
                    edited(p, n->diff, before);
                } else {
                    continue;
                }
                if (p.state == State::same) p.words = texts.at(p.at.sceneID).substr(p.at.offset, p.at.length);
                touched = true;
            }
            if (!touched) continue;
            auto now = joined(t.parts);
            if (now == t.last) continue;
            t.last = std::move(now);
            t.changedAt = n->eventID;
            t.spans.clear();
            for (const auto& p : t.parts) if (p.state == State::same) t.spans.push_back(p.at);
        }
        for (auto [it, end] = starts.equal_range(n->eventID); it != end; ++it) {
            auto& t = traces[it->second];
            t.started = true;
            for (const auto& s : asks[it->second].spans) {
                Part p{s, {}, State::same};
                // A scene the history has never written is as it always was: nothing to read, nothing changed.
                if (const auto text = texts.find(s.sceneID); text != texts.end()) {
                    if (s.length == 0 || s.offset + s.length > text->second.size()) p.state = State::unresolved;
                    else p.words = text->second.substr(s.offset, s.length);
                }
                t.parts.push_back(std::move(p));
            }
            t.first = t.last = joined(t.parts);
        }
    }

    std::vector<Followed> out;
    for (auto& t : traces) {
        Followed f;
        std::size_t gone = 0, lost = t.started ? 0 : 1;
        for (auto& p : t.parts) {
            if (p.state == State::same && !present.empty() && !present.contains(p.at.sceneID)) p.state = State::gone;
            if (p.state != State::same && !p.words.empty()) {   // cut from here and put back elsewhere, as it was: it is not gone
                std::size_t places = 0;
                for (const auto& [id, text] : texts)
                    if (present.empty() || present.contains(id)) places += text.find(p.words) == std::string::npos ? 0 : once(text, p.words) == std::string::npos ? 2 : 1;
                if (places == 1) p.state = State::same;
            }
            gone += p.state == State::gone;
            lost += p.state == State::unresolved;
        }
        if (lost > 0) f.state = State::unresolved;
        else if (gone == t.parts.size()) f.state = State::gone;
        else if (auto now = joined(t.parts); now != t.first) {
            f.state = State::newer;
            // Back where it was cut, or a scene deleted with no edit: the passage as it last stood is what can be cited.
            f.eventID = t.changedAt.empty() ? to : t.changedAt;
            f.spans = t.spans;
            f.text = now;
            if (f.text != t.last || f.spans.empty()) f.state = State::unresolved;
        }
        out.push_back(std::move(f));
    }
    return out;
}

}  // namespace scrivi::trunk
