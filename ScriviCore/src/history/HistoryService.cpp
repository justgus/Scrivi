#include "history/HistoryService.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <optional>
#include <string_view>
#include <vector>
#include <cstdio>
#include <ctime>
#include <deque>      // getTree — breadth-first descendant walk (T-0394)
#include <limits>
#include <stdexcept>

namespace scrivi::history {

namespace {

// Parses an ISO-8601 UTC timestamp of the form "YYYY-MM-DDTHH:MM:SSZ" (the format
// minted by the ABI clock) into a Unix epoch second count. Returns nullopt on any
// parse failure, so callers treat unparseable stamps as "unknown age". Used only
// for relative age comparisons (stale-branch detection, §5/T-0212).
std::optional<std::int64_t> parseIso8601Utc(const std::string& s) {
    int y, mo, d, h, mi, se;
    if (std::sscanf(s.c_str(), "%d-%d-%dT%d:%d:%dZ", &y, &mo, &d, &h, &mi, &se) != 6)
        return std::nullopt;
    std::tm tm{};
    tm.tm_year = y - 1900;
    tm.tm_mon  = mo - 1;
    tm.tm_mday = d;
    tm.tm_hour = h;
    tm.tm_min  = mi;
    tm.tm_sec  = se;
#if defined(_WIN32)
    const std::int64_t epoch = static_cast<std::int64_t>(_mkgmtime(&tm));
#else
    const std::int64_t epoch = static_cast<std::int64_t>(timegm(&tm));
#endif
    if (epoch == -1) return std::nullopt;
    return epoch;
}

// True when a node carries an applicable scene-local diff (i.e. is a textual event).
// The root anchor, hard barriers, and reversible structural nodes (T-0356) carry no
// diff, so eviction/promotion/prune/head-rebuild must NOT fold or match a diff for them.
bool carriesDiff(EventKind kind) {
    return kind != EventKind::Barrier && kind != EventKind::Structural;
}

// True if byte `b` is a UTF-8 continuation byte (0b10xxxxxx). A scalar boundary
// is any position whose byte is NOT a continuation byte (or end-of-string).
bool isContinuation(unsigned char b) { return (b & 0xC0) == 0x80; }

bool isBoundary(const std::string& s, std::size_t i) {
    if (i == 0 || i >= s.size()) return true;
    return !isContinuation(static_cast<unsigned char>(s[i]));
}

// Backs `i` up to the nearest scalar boundary at or below it.
std::size_t floorToBoundary(const std::string& s, std::size_t i) {
    while (i > 0 && !isBoundary(s, i)) --i;
    return i;
}

// Computes a minimal diff turning `oldText` into `newText`: trim the common
// prefix and common suffix (on scalar boundaries), leaving the changed middle.
// Design §3.a. T-0643 (b1, design `Scrivi_History_Load_Design_v0_1.md` Q3): a changed middle over 4 KB is split into
// separate changes when a bounded diff finds at most 64 — a Replace All across a long scene.
Diff singleChange(const std::string& oldText, const std::string& newText) {
    // Common prefix length (byte-wise), then floored to a scalar boundary.
    std::size_t prefix = 0;
    const std::size_t maxPrefix = std::min(oldText.size(), newText.size());
    while (prefix < maxPrefix && oldText[prefix] == newText[prefix]) ++prefix;
    prefix = floorToBoundary(oldText, prefix);

    // Common suffix length, not overlapping the prefix in either string.
    std::size_t suffix = 0;
    const std::size_t oldRemain = oldText.size() - prefix;
    const std::size_t newRemain = newText.size() - prefix;
    const std::size_t maxSuffix = std::min(oldRemain, newRemain);
    while (suffix < maxSuffix &&
           oldText[oldText.size() - 1 - suffix] == newText[newText.size() - 1 - suffix]) {
        ++suffix;
    }
    // Floor the suffix boundary in oldText so we don't split a scalar.
    std::size_t oldSuffixStart = oldText.size() - suffix;
    oldSuffixStart = floorToBoundary(oldText, oldSuffixStart);
    suffix = oldText.size() - oldSuffixStart;
    // Clamp suffix so removed/inserted regions stay non-negative.
    suffix = std::min(suffix, std::min(oldText.size() - prefix, newText.size() - prefix));

    Diff d;
    d.offsetUtf8 = prefix;
    d.removed = oldText.substr(prefix, oldText.size() - prefix - suffix);
    d.inserted = newText.substr(prefix, newText.size() - prefix - suffix);
    return d;
}

constexpr std::size_t kSplitAboveBytes = 4096;   // Q3
constexpr std::size_t kMaxHunks        = 64;     // Q3
constexpr std::size_t kMergeGapBytes   = 8;      // changes this close are one
constexpr int         kMaxEditDistance = 1000;   // in words: the diff's trace is ~distance² ints

// A changed span: a[a0, a1) becomes b[b0, b1). Between two spans the bytes are equal in both texts.
struct Span { std::size_t a0, a1, b0, b1; };

// Words: a run of letters, digits or non-ASCII bytes (so a UTF-8 character is never split), or any other single byte.
std::vector<std::string_view> words(std::string_view t) {
    auto inWord = [](unsigned char c) { return c >= 0x80 || std::isalnum(c); };
    std::vector<std::string_view> out;
    for (std::size_t i = 0; i < t.size();) {
        std::size_t j = i + 1;
        if (inWord(static_cast<unsigned char>(t[i]))) {
            while (j < t.size() && inWord(static_cast<unsigned char>(t[j]))) ++j;
        }
        out.push_back(t.substr(i, j - i));
        i = j;
    }
    return out;
}

// Myers' O(ND) diff of a and b by WORD (design Q3, by word rather than by character: a Replace All of 300 short words
// is ~600 word edits, ~1,800 character edits): the changed byte spans in order, or nothing past kMaxEditDistance.
std::optional<std::vector<Span>> myersSpans(std::string_view at, std::string_view bt) {
    const auto a = words(at), b = words(bt);
    std::vector<std::size_t> aOff{0}, bOff{0};   // byte offset of each word, and of the end
    for (const auto& w : a) aOff.push_back(aOff.back() + w.size());
    for (const auto& w : b) bOff.push_back(bOff.back() + w.size());
    const int n = static_cast<int>(a.size()), m = static_cast<int>(b.size()), off = kMaxEditDistance + 1;
    std::vector<int> v(2 * static_cast<std::size_t>(off) + 1, 0);
    std::vector<std::vector<int>> trace;   // trace[d] = v before step d
    int found = -1;
    for (int d = 0; d <= kMaxEditDistance && found < 0; ++d) {
        trace.push_back(v);
        for (int k = -d; k <= d; k += 2) {
            int x = (k == -d || (k != d && v[off + k - 1] < v[off + k + 1])) ? v[off + k + 1] : v[off + k - 1] + 1;
            int y = x - k;
            while (x < n && y < m && a[static_cast<std::size_t>(x)] == b[static_cast<std::size_t>(y)]) { ++x; ++y; }
            v[off + k] = x;
            if (x >= n && y >= m) { found = d; break; }
        }
    }
    if (found < 0) return std::nullopt;
    std::vector<Span> spans;   // in words, collected last-first
    int x = n, y = m;
    for (int d = found; d > 0; --d) {
        const auto& pv = trace[static_cast<std::size_t>(d)];
        const int k = x - y;
        const bool down = (k == -d || (k != d && pv[off + k - 1] < pv[off + k + 1]));   // down = an insertion
        const int pk = down ? k + 1 : k - 1;
        const int px = pv[off + pk], py = px - pk;
        const auto ux = static_cast<std::size_t>(px), uy = static_cast<std::size_t>(py);
        const Span e = down ? Span{ux, ux, uy, uy + 1} : Span{ux, ux + 1, uy, uy};
        if (!spans.empty() && spans.back().a0 == e.a1 && spans.back().b0 == e.b1) {
            spans.back().a0 = e.a0;   // no equal words between: one span
            spans.back().b0 = e.b0;
        } else {
            spans.push_back(e);
        }
        x = px;
        y = py;
    }
    std::reverse(spans.begin(), spans.end());
    for (auto& s : spans) s = Span{aOff[s.a0], aOff[s.a1], bOff[s.b0], bOff[s.b1]};   // words → bytes
    return spans;
}

Diff computeDiff(const std::string& oldText, const std::string& newText) {
    Diff single = singleChange(oldText, newText);
    if (single.removed.size() + single.inserted.size() <= kSplitAboveBytes) return single;
    auto found = myersSpans(single.removed, single.inserted);
    if (!found || found->empty()) return single;
    const std::string& a = single.removed;
    const std::string& b = single.inserted;
    // Merge spans within kMergeGapBytes (the bytes between two spans are equal in both texts, so a merged span is the
    // first's start to the second's end in both).
    std::vector<Span> spans;
    for (const Span& s : *found) {
        if (!spans.empty() && s.a0 <= spans.back().a1 + kMergeGapBytes) {
            spans.back().a1 = s.a1;
            spans.back().b1 = s.b1;
        } else {
            spans.push_back(s);
        }
    }
    // Q3: at most kMaxHunks — merge across the smallest gaps.
    while (spans.size() > kMaxHunks) {
        std::size_t best = 0;
        for (std::size_t i = 1; i + 1 < spans.size(); ++i) {
            if (spans[i + 1].a0 - spans[i].a1 < spans[best + 1].a0 - spans[best].a1) best = i;
        }
        spans[best].a1 = spans[best + 1].a1;
        spans[best].b1 = spans[best + 1].b1;
        spans.erase(spans.begin() + static_cast<std::ptrdiff_t>(best) + 1);
    }
    if (spans.size() < 2) return single;
    Diff d;
    for (std::size_t i = 0; i < spans.size(); ++i) {
        const Span& s = spans[i];
        Diff::Hunk h{single.offsetUtf8 + s.a0, a.substr(s.a0, s.a1 - s.a0), b.substr(s.b0, s.b1 - s.b0)};
        if (i == 0) {
            d.offsetUtf8 = h.offsetUtf8;
            d.removed = std::move(h.removed);
            d.inserted = std::move(h.inserted);
        } else {
            d.more.push_back(std::move(h));
        }
    }
    return d;
}

// Every change of `d` in order, as (offset in the OLD text, removed, inserted).
template <typename Fn>
void forEachChange(const Diff& d, Fn&& fn) {
    fn(d.offsetUtf8, d.removed, d.inserted);
    for (const auto& h : d.more) fn(h.offsetUtf8, h.removed, h.inserted);
}

// Applies a diff forward: old scene text → new scene text.
//
// Defensive against a diff that does not match `oldText` — e.g. a persisted history
// event replayed against a scene whose baseline has since changed (deleted/edited
// externally), or a corrupt log. Such a mismatch must NOT crash: previously
// `reserve(oldText.size() - removed.size() + ...)` underflowed (unsigned) to a huge
// value and threw std::length_error, and `append(oldText, offset+removed, npos)`
// could throw std::out_of_range. Both are now clamped so replay degrades to a
// best-effort result instead of terminating the process (I-0065). The offset and the
// removed span are clamped into `oldText`; the tail is whatever remains after them.
std::string applyForward(const std::string& oldText, const Diff& d) {
    std::string out;
    std::size_t pos = 0;   // in oldText
    forEachChange(d, [&](std::size_t offset, const std::string& removed, const std::string& inserted) {
        const std::size_t off = std::min(std::max(offset, pos), oldText.size());
        const std::size_t cut = std::min(off + removed.size(), oldText.size());
        out.append(oldText, pos, off - pos);
        out.append(inserted);
        pos = cut;
    });
    out.append(oldText, pos, std::string::npos);
    return out;
}

// Applies a diff in reverse: new scene text → old scene text. Same clamping as
// applyForward (I-0065): the offset and the inserted span are clamped into `newText`
// so a mismatched/stale diff yields a best-effort result rather than throwing.
// T-0643: each change's offset in the NEW text is its old offset plus what the changes before it added.
std::string applyReverse(const std::string& newText, const Diff& d) {
    std::string out;
    std::size_t pos = 0;           // in newText
    std::int64_t shift = 0;        // new - old, from the changes before
    forEachChange(d, [&](std::size_t offset, const std::string& removed, const std::string& inserted) {
        const auto inNew = static_cast<std::size_t>(std::max<std::int64_t>(0, static_cast<std::int64_t>(offset) + shift));
        const std::size_t off = std::min(std::max(inNew, pos), newText.size());
        const std::size_t cut = std::min(off + inserted.size(), newText.size());
        out.append(newText, pos, off - pos);
        out.append(removed);
        pos = cut;
        shift += static_cast<std::int64_t>(inserted.size()) - static_cast<std::int64_t>(removed.size());
    });
    out.append(newText, pos, std::string::npos);
    return out;
}

// [I-0287]: a barrier that rewrote scenes resets them to the text it recorded — and so does a structural node, read
// forward ([I-0293]). A no-op for every text event.
void applyBarrierTexts(const EventNode& n, std::map<std::string, std::string>& texts) {
    if (n.kind != EventKind::Barrier && n.kind != EventKind::Structural) return;
    for (const auto& [sceneID, text] : n.sceneTexts) texts[sceneID] = text;
}

// True iff diff `d` is self-consistent against `oldText`: its offset lies within
// the text and the bytes it claims to remove actually appear there. A false result
// means the diff cannot have been produced from `oldText` — the log is corrupt or
// the node is an orphan of a deleted/changed scene (I-0065 / I-0066). applyForward
// clamps such a diff to a best-effort result; this predicate is how load-time
// pruning *detects* it so the bad node can be dropped rather than silently mangled.
// T-0644 (b2): fills `n`'s persisted forms from its full texts, against `heads` (the history's text at its parent). A
// scene with no head keeps its full text. One change per scene (`singleChange`): an op rewrites a region, and the word
// diff's cost is not wanted at every load.
void persistableBarrierTexts(EventNode& n, const std::map<std::string, std::string>& heads) {
    for (const auto& [sceneID, text] : n.sceneTexts) {
        if (auto h = heads.find(sceneID); h != heads.end() && !n.sceneTextDiffs.contains(sceneID)) {
            n.sceneTextDiffs[sceneID] = singleChange(h->second, text);
        }
    }
    for (const auto& [sceneID, text] : n.sceneTextsBefore) {
        auto h = heads.find(sceneID);
        if (h == heads.end() || n.sceneTextsBeforeSame.contains(sceneID) || n.sceneTextsBeforeDiffs.contains(sceneID)) continue;
        if (h->second == text) n.sceneTextsBeforeSame.insert(sceneID);
        else n.sceneTextsBeforeDiffs[sceneID] = singleChange(h->second, text);
    }
}

// T-0644: the reverse, at load — the full texts from the persisted forms, against `heads` at the parent.
void expandBarrierTexts(EventNode& n, const std::map<std::string, std::string>& heads) {
    auto base = [&](const std::string& sceneID) {
        auto h = heads.find(sceneID);
        return h != heads.end() ? h->second : std::string{};
    };
    for (const auto& [sceneID, d] : n.sceneTextDiffs) n.sceneTexts.try_emplace(sceneID, applyForward(base(sceneID), d));
    for (const auto& sceneID : n.sceneTextsBeforeSame) n.sceneTextsBefore.try_emplace(sceneID, base(sceneID));
    for (const auto& [sceneID, d] : n.sceneTextsBeforeDiffs) {
        n.sceneTextsBefore.try_emplace(sceneID, applyForward(base(sceneID), d));
    }
}

bool diffMatches(const std::string& oldText, const Diff& d) {
    bool ok = true;
    std::size_t pos = 0;
    forEachChange(d, [&](std::size_t offset, const std::string& removed, const std::string&) {
        if (!ok) return;
        ok = offset >= pos && offset <= oldText.size() && offset + removed.size() <= oldText.size()
          && oldText.compare(offset, removed.size(), removed) == 0;
        pos = offset + removed.size();
    });
    return ok;
}

// Max bytes of a fork-child preview shown in the popover (§10 T2). Truncated on a
// scalar boundary so we never split a UTF-8 sequence.
constexpr std::size_t kForkPreviewMaxBytes = 60;

// A short, single-line preview of what a branch child changed: prefer its inserted
// text (typing/paste), fall back to what it removed (delete/cut). Newlines are
// collapsed to spaces; truncated to a scalar boundary <= kForkPreviewMaxBytes.
std::string forkPreview(const EventNode& child) {
    std::string src = !child.diff.inserted.empty() ? child.diff.inserted
                                                    : child.diff.removed;
    for (char& c : src) { if (c == '\n' || c == '\r' || c == '\t') c = ' '; }
    if (src.size() > kForkPreviewMaxBytes) {
        std::size_t cut = floorToBoundary(src, kForkPreviewMaxBytes);
        src.resize(cut);
    }
    return src;
}

// T-0397 — classify an all-whitespace change so the UI can NAME it.
//
// forkPreview() rewrites \n/\r/\t to spaces and the card then trims, so a
// newline-only event arrived at the UI indistinguishable from an empty one and
// rendered as "(no text)" — the writer saw three such rows and could not tell what
// they were. The kind has to survive the diff rather than being flattened at preview
// time, so it travels as its own field.
//
// Returns "" for anything containing a non-whitespace byte (the overwhelmingly
// common case, where the preview text speaks for itself), otherwise the dominant
// whitespace kind plus its run length: "newline:2", "tab:1", "space:3".
// Mixed runs report whichever kind occurs most, ties resolving newline > tab > space
// — the coarser boundary is the more meaningful thing to name.
std::string whitespaceKind(const EventNode& node) {
    const std::string& src = !node.diff.inserted.empty() ? node.diff.inserted
                                                         : node.diff.removed;
    if (src.empty()) return {};

    std::size_t newlines = 0, tabs = 0, spaces = 0;
    for (const char c : src) {
        switch (c) {
            case '\n': ++newlines; break;
            case '\r': break;               // CRLF counts once, via the \n
            case '\t': ++tabs;    break;
            case ' ':  ++spaces;  break;
            default: return {};             // real text — nothing to name
        }
    }

    if (newlines > 0 && newlines >= tabs && newlines >= spaces)
        return "newline:" + std::to_string(newlines);
    if (tabs > 0 && tabs >= spaces)
        return "tab:" + std::to_string(tabs);
    if (spaces > 0)
        return "space:" + std::to_string(spaces);
    return {};                              // e.g. a lone \r
}

} // namespace

HistoryService::HistoryService(std::string sessionID, std::string rootTimestamp)
    : sessionID_(std::move(sessionID)), undoSession_(sessionID_) {
    EventNode root;
    root.eventID = "evt_root";
    root.kind = EventKind::Barrier;   // the root is a non-textual anchor
    root.barrierKind = "root";
    root.timestamp = std::move(rootTimestamp);
    root.sessionID = sessionID_;
    rootID_ = root.eventID;
    currentNodeID_ = root.eventID;
    nodes_.emplace(root.eventID, std::move(root));
}

EventNode& HistoryService::nodeRef(const std::string& id) {
    auto it = nodes_.find(id);
    if (it == nodes_.end()) throw std::logic_error("HistoryService: unknown node " + id);
    return it->second;
}

const EventNode& HistoryService::nodeRef(const std::string& id) const {
    auto it = nodes_.find(id);
    if (it == nodes_.end()) throw std::logic_error("HistoryService: unknown node " + id);
    return it->second;
}

std::string HistoryService::headTextForScene(const std::string& sceneID) const {
    auto it = headText_.find(sceneID);
    return it == headText_.end() ? std::string{} : it->second;
}

void HistoryService::seedSceneBaseline(const std::string& sceneID, const std::string& text) {
    // Only seed a scene we have not seen yet — never clobber an established head.
    if (headText_.find(sceneID) == headText_.end()) {
        headText_[sceneID] = text;
        floorTexts_[sceneID] = text;   // immutable baseline for persistence/replay
    }
}


RecordResult HistoryService::record(const RecordParams& p, std::string eventID) {
    const std::string oldText = headTextForScene(p.sceneID);
    if (oldText == p.newSceneText) {
        RecordResult r;
        r.noOp = true;
        return r;
    }

    EventNode node;
    node.eventID = std::move(eventID);
    node.parentID = currentNodeID_;
    node.kind = p.kind;
    node.sceneID = p.sceneID;
    node.diff = computeDiff(oldText, p.newSceneText);
    node.cursorBefore = p.cursorBefore;
    node.cursorAfter = p.cursorAfter;
    node.timestamp = p.timestamp;
    node.sessionID = sessionID_;
    node.bufferID = p.bufferID;   // cut-into-buffer provenance (Trade T3)
    node.groupID = p.groupID;     // edit group (I-0270)

    const std::string newID = node.eventID;
    EventNode& parent = nodeRef(currentNodeID_);
    // Branching (§5): recording while the current node already has a child means
    // we forked — the parent kept the old chain(s) under childIDs; the new node
    // becomes the primary child (the new work is now "the" history). This falls
    // out of appending + re-primarying; the old branches remain fully navigable.
    const bool forked = !parent.childIDs.empty();
    parent.childIDs.push_back(newID);
    parent.primaryChildID = newID;
    undoSession_ = sessionID_;   // [I-0319]: a new change — the next undo starts in this session

    nodes_.emplace(newID, std::move(node));
    currentNodeID_ = newID;
    headText_[p.sceneID] = p.newSceneText;

    RecordResult r;
    r.eventID = newID;
    r.createdBranch = forked;
    r.evictedCount = evictToCapacity(r.eviction);
    return r;
}

RecordResult HistoryService::recordBarrier(const BarrierParams& p, std::string eventID) {
    EventNode node;
    node.eventID = std::move(eventID);
    node.parentID = currentNodeID_;
    // A non-empty structuralPayload makes this a REVERSIBLE structural node (EP-029 AC6 /
    // T-0356) that undo/redo step across, instead of a hard barrier that blocks undo.
    node.kind = p.structuralPayload.empty() ? EventKind::Barrier : EventKind::Structural;
    node.barrierKind = p.barrierKind;
    node.barrierNote = p.barrierNote;
    // BarrierParams has always carried sceneID, but recordBarrier never copied it —
    // so every barrier node (624 of 947 in a real project) had an EMPTY sceneID and
    // could not be attributed to a scene. That is what makes a 900-row history card
    // unreadable and blocks per-scene filtering. Fixed 2026-08-06 (I-0102).
    node.sceneID = p.sceneID;
    node.structuralPayload = p.structuralPayload;
    node.timestamp = p.timestamp;
    node.sessionID = sessionID_;
    // [I-0287]: the node carries the text the op left in each scene it rewrote; from here those scenes read it.
    // [I-0293]: a structural node too, with what each existing scene held BEFORE the op (undo crosses it).
    node.sceneTexts = p.sceneTexts;
    if (node.kind == EventKind::Structural) node.sceneTextsBefore = p.sceneTextsBefore;
    persistableBarrierTexts(node, headText_);   // T-0644: against the heads BEFORE the op
    applyBarrierTexts(node, headText_);
    // A scene the op brings into history gets its floor here, as a first-edit seed would have made it — so the save
    // path's hash covers it and an outside edit to it is still detected. A scene that existed before a structural op
    // takes its BEFORE text: undo walks back past this node, and the floor is the oldest state history can reach.
    for (const auto& [sceneID, text] : node.sceneTexts) {
        const auto b = node.sceneTextsBefore.find(sceneID);
        floorTexts_.try_emplace(sceneID, b != node.sceneTextsBefore.end() ? b->second : text);
    }

    const std::string newID = node.eventID;
    EventNode& parent = nodeRef(currentNodeID_);
    parent.childIDs.push_back(newID);
    parent.primaryChildID = newID;
    undoSession_ = sessionID_;   // [I-0319]: a new change — the next undo starts in this session

    nodes_.emplace(newID, std::move(node));
    currentNodeID_ = newID;

    RecordResult r;
    r.eventID = newID;
    return r;
}

bool HistoryService::canUndo() const {
    // Can undo when the current node is a text node OR a reversible structural node
    // (has a parent and is not the root). A hard Barrier blocks undo; a Structural node
    // (EP-029 AC6 / T-0356) is steppable — undo replays its inverse op.
    if (currentNodeID_ == rootID_) return false;
    const EventNode& cur = nodeRef(currentNodeID_);
    return cur.kind != EventKind::Barrier && cur.parentID.has_value();
}

bool HistoryService::atBarrier() const {
    if (currentNodeID_ == rootID_) return false;
    return nodeRef(currentNodeID_).kind == EventKind::Barrier;
}

bool HistoryService::canRedo() const {
    const EventNode& cur = nodeRef(currentNodeID_);
    if (!cur.primaryChildID.has_value()) return false;
    // Redo re-applies text nodes and reversible structural nodes; a hard barrier ahead
    // is not redoable, but a Structural node (T-0356) is (redo re-runs its forward op).
    return nodeRef(*cur.primaryChildID).kind != EventKind::Barrier;
}

// [I-0319] (user, 2026-10-24): asked at every session BORDER an undo crosses, going back — the undo of a change from a
// session other than the one the undos are in (`undoSession_`: this session after a new change or on open; the session
// of the last change undone or redone). Undoing today's first change lands on yesterday's last and is not a crossing.
std::optional<std::string> HistoryService::undoEntersEarlierSession() const {
    if (!canUndo()) return std::nullopt;
    const EventNode& cur = nodeRef(currentNodeID_);
    if (cur.sessionID == undoSession_) return std::nullopt;
    return cur.timestamp;
}

void HistoryService::noteSessionCrossing(const EventNode& departed, StepResult& r) {
    if (departed.sessionID != undoSession_) {
        r.crossedSessionBoundary = true;
        r.boundaryTimestamp = departed.timestamp;
    }
    undoSession_ = departed.sessionID;
}

StepResult HistoryService::undo() {
    StepResult r;
    const EventNode& cur = nodeRef(currentNodeID_);

    // At the root: nothing to undo. The root is the FLOOR of recorded history —
    // the oldest retained state, whose per-scene snapshot is either the empty
    // scene (project typed from scratch) or the pre-existing text captured when
    // history was first created (§5). Undo restores up TO the floor but never
    // below it; this is a hard stop with a clear notice. Note this is the history
    // *floor*, NOT a per-session wall — crossing session boundaries *within*
    // recorded history warns and continues (crossedSessionBoundary), it does not
    // stop here. (Session-spanning persistence: SP-054.)
    if (currentNodeID_ == rootID_ || !cur.parentID.has_value()) {
        r.stoppedAtBarrier = true;
        r.barrierKind = "historyStart";
        r.barrierNote = "Can't undo past the start of the recorded history.";
        r.nodeID = currentNodeID_;
        r.canUndo = false;
        r.canRedo = canRedo();
        return r;
    }

    // A barrier blocks undo with a notice; the pointer does not move (§4.5).
    if (cur.kind == EventKind::Barrier) {
        r.stoppedAtBarrier = true;
        r.barrierKind = cur.barrierKind;
        r.barrierNote = cur.barrierNote;
        r.nodeID = currentNodeID_;
        r.canUndo = false;
        r.canRedo = canRedo();
        return r;
    }

    // A reversible structural node (EP-029 AC6 / T-0356): step across it and hand the
    // app the inverse-op payload to replay (undo direction). No SceneChange — the app
    // runs the inverse fragment op + reloads the manuscript from disk. The pointer moves
    // to the parent so a subsequent undo continues into the pre-structural history.
    if (cur.kind == EventKind::Structural) {
        currentNodeID_ = *cur.parentID;
        // [I-0293]: the app's inverse op puts the pre-op text back — the heads follow.
        for (const auto& [sceneID, text] : cur.sceneTextsBefore) headText_[sceneID] = text;
        r.moved = true;
        r.crossedStructural = true;
        r.structuralDirection = "undo";
        r.structuralPayload = cur.structuralPayload;
        r.nodeID = currentNodeID_;
        r.canUndo = canUndo();
        r.canRedo = canRedo();
        noteSessionCrossing(cur, r);
        r.forkAhead = forkAheadAt(currentNodeID_);
        return r;
    }

    // Reverse the departed node's diff to get the parent's scene text.
    const std::string sceneID = cur.sceneID;
    const std::string curText = headTextForScene(sceneID);
    const std::string parentText = applyReverse(curText, cur.diff);

    const std::string parentID = *cur.parentID;
    currentNodeID_ = parentID;
    headText_[sceneID] = parentText;

    SceneChange change;
    change.sceneID = sceneID;
    change.newText = parentText;
    change.cursorAfter = cur.cursorBefore;   // restore where the cursor was
    r.change = change;

    // Edit group (I-0270): keep undoing while the node we land on belongs to the same
    // group, so one undo restores every scene the edit touched. Stops at the root, a
    // barrier, a structural node, or the first node outside the group.
    const std::string group = cur.groupID;
    while (!group.empty()) {
        const EventNode& n = nodeRef(currentNodeID_);
        if (currentNodeID_ == rootID_ || !n.parentID.has_value() ||
            n.kind == EventKind::Barrier || n.kind == EventKind::Structural ||
            n.groupID != group) break;
        SceneChange gc;
        gc.sceneID = n.sceneID;
        gc.newText = applyReverse(headTextForScene(n.sceneID), n.diff);
        gc.cursorAfter = n.cursorBefore;
        currentNodeID_ = *n.parentID;
        headText_[gc.sceneID] = gc.newText;
        r.groupChanges.push_back(std::move(gc));
    }

    r.moved = true;
    r.nodeID = currentNodeID_;
    r.canUndo = canUndo();
    r.canRedo = canRedo();

    noteSessionCrossing(cur, r);

    // If undo landed on a fork (>= 2 children), surface the branches (§10 T2.1).
    r.forkAhead = forkAheadAt(currentNodeID_);
    return r;
}

StepResult HistoryService::redo() {
    StepResult r;
    const EventNode& cur = nodeRef(currentNodeID_);

    if (!cur.primaryChildID.has_value()) {
        r.nodeID = currentNodeID_;
        r.canUndo = canUndo();
        r.canRedo = false;
        return r;
    }

    const EventNode& child = nodeRef(*cur.primaryChildID);
    if (child.kind == EventKind::Barrier) {
        // Redo never crosses a barrier automatically.
        r.nodeID = currentNodeID_;
        r.canUndo = canUndo();
        r.canRedo = false;
        return r;
    }

    // A reversible structural node (EP-029 AC6 / T-0356): step onto it and hand the app
    // the inverse-op payload to replay forward (redo direction). No SceneChange — the app
    // re-runs the structural op + reloads. The pointer advances onto the structural node.
    if (child.kind == EventKind::Structural) {
        currentNodeID_ = child.eventID;
        undoSession_ = child.sessionID;   // [I-0319]: the undos are back in the redone change's session
        applyBarrierTexts(child, headText_);   // [I-0293]: the app re-runs the op — the heads read what it leaves
        r.moved = true;
        r.crossedStructural = true;
        r.structuralDirection = "redo";
        r.structuralPayload = child.structuralPayload;
        r.nodeID = currentNodeID_;
        r.canUndo = canUndo();
        r.canRedo = canRedo();
        r.forkAhead = forkAheadAt(currentNodeID_);
        return r;
    }

    const std::string sceneID = child.sceneID;
    const std::string curText = headTextForScene(sceneID);
    const std::string childText = applyForward(curText, child.diff);

    currentNodeID_ = child.eventID;
    undoSession_ = child.sessionID;   // [I-0319]: the undos are back in the redone change's session
    headText_[sceneID] = childText;

    SceneChange change;
    change.sceneID = sceneID;
    change.newText = childText;
    change.cursorAfter = child.cursorAfter;
    r.change = change;

    // Edit group (I-0270): keep redoing along the primary chain while the next node
    // belongs to the same group, so one redo re-applies every scene the edit touched.
    const std::string group = child.groupID;
    while (!group.empty()) {
        const EventNode& n = nodeRef(currentNodeID_);
        if (!n.primaryChildID.has_value()) break;
        const EventNode& next = nodeRef(*n.primaryChildID);
        if (next.kind == EventKind::Barrier || next.kind == EventKind::Structural ||
            next.groupID != group) break;
        SceneChange gc;
        gc.sceneID = next.sceneID;
        gc.newText = applyForward(headTextForScene(next.sceneID), next.diff);
        gc.cursorAfter = next.cursorAfter;
        currentNodeID_ = next.eventID;
        headText_[gc.sceneID] = gc.newText;
        r.groupChanges.push_back(std::move(gc));
    }
    r.moved = true;
    r.nodeID = currentNodeID_;
    r.canUndo = canUndo();
    r.canRedo = canRedo();

    // If redo reached a fork (>= 2 children), surface the branches (§10 T2.4).
    r.forkAhead = forkAheadAt(currentNodeID_);
    return r;
}

// [I-0321] (user, 2026-10-24): *"the writer is always presented with text to choose from."* A change is TEXT when it
// inserted or removed something other than whitespace; a structural step always is.
static bool changesText(const EventNode& node) {
    if (node.kind == EventKind::Structural) return true;
    const std::string& src = !node.diff.inserted.empty() ? node.diff.inserted : node.diff.removed;
    return src.find_first_not_of(" \t\r\n") != std::string::npos;
}

std::optional<ForkAhead> HistoryService::forkAheadAt(const std::string& nodeID) const {
    const EventNode& n = nodeRef(nodeID);
    if (n.childIDs.size() < 2) return std::nullopt;   // not a fork

    // [I-0321]: a branch with no text anywhere in it (spaces typed, then undone) is folded into its siblings — not
    // offered; the others show the first text down their primary path (a branch can start with whitespace).
    const auto anyText = [&](const std::string& id, const auto& self) -> bool {
        const EventNode& e = nodeRef(id);
        if (changesText(e)) return true;
        for (const std::string& c : e.childIDs) if (self(c, self)) return true;
        return false;
    };
    ForkAhead fa;
    fa.nodeID = nodeID;
    for (const std::string& childID : n.childIDs) {
        if (!anyText(childID, anyText)) continue;
        const EventNode& child = nodeRef(childID);
        const EventNode* shown = &child;
        while (!changesText(*shown) && shown->primaryChildID.has_value()) shown = &nodeRef(*shown->primaryChildID);
        ForkChild fc;
        fc.eventID   = child.eventID;
        fc.preview   = forkPreview(*shown);
        const auto first = fc.preview.find_first_not_of(' '), last = fc.preview.find_last_not_of(' ');
        fc.preview   = first == std::string::npos ? std::string{} : fc.preview.substr(first, last - first + 1);
        fc.timestamp = child.timestamp;
        fc.isPrimary = n.primaryChildID.has_value() && *n.primaryChildID == childID;
        fc.sceneID   = child.sceneID;
        fc.changeOffsetUtf8 = child.kind == EventKind::Structural ? 0 : child.diff.offsetUtf8;
        fa.children.push_back(std::move(fc));
    }
    if (fa.children.size() < 2) return std::nullopt;   // one branch with text: nothing to choose
    return fa;
}

SelectBranchResult HistoryService::selectBranch(const std::string& forkNodeID,
                                                const std::string& childEventID) {
    SelectBranchResult r;
    r.forkNodeID = forkNodeID;
    r.childEventID = childEventID;

    auto it = nodes_.find(forkNodeID);
    if (it == nodes_.end()) return r;   // unknown fork → ok stays false
    EventNode& fork = it->second;
    const bool isChild =
        std::find(fork.childIDs.begin(), fork.childIDs.end(), childEventID) != fork.childIDs.end();
    if (!isChild) return r;             // not a child of this fork → reject

    fork.primaryChildID = childEventID;
    r.ok = true;
    // canRedo reflects whether the pointer (unchanged) can now redo onto the
    // re-primaried branch: true when the current node is the fork itself.
    r.canRedo = (currentNodeID_ == forkNodeID) && canRedo();
    return r;
}

std::vector<StaleBranch> HistoryService::listStaleBranches(const std::string& nowIso,
                                                           int staleBranchDays) const {
    std::vector<StaleBranch> out;
    if (staleBranchDays <= 0) return out;             // stale detection disabled

    std::optional<std::int64_t> nowEpoch = parseIso8601Utc(nowIso);
    if (!nowEpoch.has_value()) return out;            // no clock reference → report nothing
    const std::int64_t staleBefore = *nowEpoch - static_cast<std::int64_t>(staleBranchDays) * 86400;

    // The set of nodes on the root→current path — never report a branch that
    // holds the live state.
    std::set<std::string> onPath;
    {
        std::string id = currentNodeID_;
        while (true) {
            onPath.insert(id);
            const EventNode& n = nodeRef(id);
            if (!n.parentID.has_value()) break;
            id = *n.parentID;
        }
    }

    // A branch is a non-primary child subtree: for every node with >= 2 children,
    // each child other than the primary roots a candidate branch.
    for (const auto& [nodeID, node] : nodes_) {
        if (node.childIDs.size() < 2) continue;       // not a fork
        for (const std::string& childID : node.childIDs) {
            const bool isPrimary =
                node.primaryChildID.has_value() && *node.primaryChildID == childID;
            if (isPrimary) continue;                  // the primary line is not a stale branch
            if (onPath.count(childID)) continue;      // holds the live pointer

            // Newest timestamp anywhere in the subtree is the branch's "tip".
            std::string tip;
            std::int64_t tipEpoch = std::numeric_limits<std::int64_t>::min();
            std::vector<std::string> stack{childID};
            while (!stack.empty()) {
                const std::string id = stack.back();
                stack.pop_back();
                auto it = nodes_.find(id);
                if (it == nodes_.end()) continue;
                if (auto e = parseIso8601Utc(it->second.timestamp); e && *e > tipEpoch) {
                    tipEpoch = *e;
                    tip = it->second.timestamp;
                }
                for (const std::string& c : it->second.childIDs) stack.push_back(c);
            }
            // Unparseable timestamps throughout → treat as not stale (skip).
            if (tipEpoch == std::numeric_limits<std::int64_t>::min()) continue;
            if (tipEpoch >= staleBefore) continue;    // tip newer than threshold → not stale

            StaleBranch sb;
            sb.branchRootEventID = childID;
            sb.forkNodeID        = nodeID;
            sb.preview           = forkPreview(nodeRef(childID));
            sb.tipTimestamp      = tip;
            sb.nodeCount         = subtreeNodeCount(childID);
            out.push_back(std::move(sb));
        }
    }
    return out;
}

PurgeResult HistoryService::purgeBranch(const std::string& branchRootEventID, bool permanent) {
    PurgeResult r;
    r.branchRootEventID = branchRootEventID;

    auto it = nodes_.find(branchRootEventID);
    if (it == nodes_.end() || branchRootEventID == rootID_) {
        // Unknown node or the root itself is never purgeable.
        r.canUndo = canUndo();
        r.canRedo = canRedo();
        return r;
    }
    // Reject purging anything on the root→current path: it would strand the live
    // pointer inside a deleted subtree.
    {
        std::string id = currentNodeID_;
        while (true) {
            if (id == branchRootEventID) {
                r.canUndo = canUndo();
                r.canRedo = canRedo();
                return r;                             // on-path → reject (ok stays false)
            }
            const EventNode& n = nodeRef(id);
            if (!n.parentID.has_value()) break;
            id = *n.parentID;
        }
    }

    // Detach from the parent's child list, then erase the subtree.
    const std::optional<std::string> parentID = it->second.parentID;
    if (parentID.has_value()) {
        EventNode& parent = nodeRef(*parentID);
        auto& kids = parent.childIDs;
        kids.erase(std::remove(kids.begin(), kids.end(), branchRootEventID), kids.end());
        if (parent.primaryChildID.has_value() && *parent.primaryChildID == branchRootEventID) {
            // The purged branch was primary — fall back to the first surviving
            // child (or none), so redo still has a defined primary line.
            parent.primaryChildID = kids.empty() ? std::optional<std::string>{} : kids.front();
        }
    }
    r.purgedCount = eraseSubtree(branchRootEventID, permanent ? nullptr : "purged");
    r.ok = true;
    r.canUndo = canUndo();
    r.canRedo = canRedo();
    return r;
}

// --- Windowed tree projection (EP-030 SP-092, T-0394) ----------------------

namespace {

std::string treeKindToStr(EventKind k) {
    switch (k) {
        case EventKind::Typing:     return "typing";
        case EventKind::Delete:     return "delete";
        case EventKind::Replace:    return "replace";
        case EventKind::Paste:      return "paste";
        case EventKind::Cut:        return "cut";
        case EventKind::Barrier:    return "barrier";
        case EventKind::Structural: return "structural";
    }
    return "typing";
}

// Default window size. Large enough that a card shows meaningful context without
// scrolling for it, small enough that a pathological history never serializes whole.
constexpr int kDefaultMaxNodes = 200;

} // namespace

std::string eventKindName(EventKind k) { return treeKindToStr(k); }

TreeWindow HistoryService::getTree(const std::string& aroundNodeID, int maxNodes) const {
    TreeWindow out;
    out.rootID         = rootID_;
    out.currentNodeID  = currentNodeID_;
    out.totalNodeCount = static_cast<int>(nodes_.size());

    const int cap = maxNodes > 0 ? maxNodes : kDefaultMaxNodes;

    // An unknown anchor (e.g. a node purged since the card last rendered) falls back
    // to the current node rather than erroring — the card should still draw.
    std::string anchor = aroundNodeID;
    if (anchor.empty() || nodes_.find(anchor) == nodes_.end()) {
        anchor = currentNodeID_;
    }

    // The primary spine: root→current following primaryChildID. Used to flag nodes so
    // the card can draw the spine distinctly from side branches.
    std::set<std::string> spine;
    {
        // Walk UP from current to root — parentID is always single-valued, so this is
        // the unambiguous direction. (Walking down via primaryChildID can diverge from
        // the current pointer after a branch selection.)
        std::string id = currentNodeID_;
        while (!id.empty()) {
            spine.insert(id);
            auto it = nodes_.find(id);
            if (it == nodes_.end() || !it->second.parentID.has_value()) break;
            id = *it->second.parentID;
        }
    }

    // I-0107 — rebase each spine node's change offset onto the CURRENT text.
    //
    // diff.offsetUtf8 records where an edit landed at the moment it was recorded. Every
    // later edit in the same scene shifts that position, but the stored offset never
    // moves — so the card was testing the caret against historical coordinates. The
    // writer saw entries bold two characters late (their two leading newlines), and
    // entries whose stale span had drifted out of reach never bold at all.
    //
    // A later edit moves an older one ONLY IF it happened at or before the older
    // position — text inserted *after* a node leaves that node exactly where it was.
    // Each older node is therefore transformed through every newer edit individually,
    // oldest-first, the way operational transforms compose.
    //
    // ⚠️ A single running total is WRONG and was the first attempt: it shifted every
    // node by the full length of all later edits regardless of position, so an entry
    // followed by seven typed sentences was displaced by all seven (user-reported
    // 2026-08-10 — "highlights only when the cursor is six lines below"). The earlier
    // tests missed it because they only ever inserted at offset 0, which is always
    // "before" and so happens to look correct.
    //
    // Side branches are deliberately not rebased: their text is not in the current
    // document at all, so no caret position corresponds to them.
    // Collect outward from the anchor: ancestors first (the writer's spine is the most
    // valuable context), then descendants breadth-first.
    std::vector<std::string> ordered;
    std::set<std::string> seen;

    for (std::string id = anchor; !id.empty(); ) {
        if (!seen.insert(id).second) break;
        ordered.push_back(id);
        auto it = nodes_.find(id);
        if (it == nodes_.end() || !it->second.parentID.has_value()) break;
        id = *it->second.parentID;
    }

    std::deque<std::string> queue{anchor};
    while (!queue.empty() && static_cast<int>(ordered.size()) < cap) {
        const std::string id = queue.front();
        queue.pop_front();
        auto it = nodes_.find(id);
        if (it == nodes_.end()) continue;
        for (const std::string& childID : it->second.childIDs) {
            if (!seen.insert(childID).second) continue;
            ordered.push_back(childID);
            queue.push_back(childID);
            if (static_cast<int>(ordered.size()) >= cap) break;
        }
    }

    if (static_cast<int>(ordered.size()) > cap) { ordered.resize(static_cast<std::size_t>(cap)); }

    // [I-0331]: rebased for the returned window only. Every node over the whole spine was O(spine²): 1.9 s on dumas.
    const std::set<std::string> inWindow(ordered.begin(), ordered.end());
    std::map<std::string, std::size_t> rebasedOffset;
    {
        // The spine, oldest → newest, so each node can be transformed through the
        // edits that follow it in the order they actually happened.
        std::vector<std::string> spineOldestFirst;
        for (std::string id = currentNodeID_; !id.empty();) {
            auto it = nodes_.find(id);
            if (it == nodes_.end()) break;
            spineOldestFirst.push_back(id);
            if (!it->second.parentID.has_value()) break;
            id = *it->second.parentID;
        }
        std::reverse(spineOldestFirst.begin(), spineOldestFirst.end());

        for (std::size_t i = 0; i < spineOldestFirst.size(); ++i) {
            auto it = nodes_.find(spineOldestFirst[i]);
            if (it == nodes_.end()) continue;
            const EventNode& node = it->second;
            if (!carriesDiff(node.kind) || node.sceneID.empty()) continue;
            if (!inWindow.count(node.eventID)) continue;   // [I-0331]: only what is returned

            std::int64_t pos = static_cast<std::int64_t>(node.diff.offsetUtf8);

            // Transform through each SUBSEQUENT edit in the same scene.
            for (std::size_t j = i + 1; j < spineOldestFirst.size(); ++j) {
                auto jt = nodes_.find(spineOldestFirst[j]);
                if (jt == nodes_.end()) continue;
                const EventNode& later = jt->second;
                if (!carriesDiff(later.kind) || later.sceneID != node.sceneID) continue;

                // T-0643: through each of the later edit's changes in order; `shift` is what the changes before added.
                std::int64_t shift = 0;
                bool collapsed = false;
                forEachChange(later.diff, [&](std::size_t offset, const std::string& removed, const std::string& inserted) {
                    if (collapsed) return;
                    const auto lOff = static_cast<std::int64_t>(offset);
                    const auto lIns = static_cast<std::int64_t>(inserted.size());
                    const auto lDel = static_cast<std::int64_t>(removed.size());
                    // Strictly after this node's position → no effect on it.
                    if (lOff > pos) return;
                    // A removal spanning this position collapses it back to the cut point;
                    // otherwise the net change applies in full.
                    if (lDel > 0 && lOff + lDel > pos) {
                        pos = lOff + shift;
                        collapsed = true;
                    } else {
                        shift += lIns - lDel;
                    }
                });
                if (!collapsed) pos += shift;
                if (pos < 0) pos = 0;
            }

            rebasedOffset[node.eventID] = static_cast<std::size_t>(pos);
        }
    }


    out.nodes.reserve(ordered.size());
    for (const std::string& id : ordered) {
        auto it = nodes_.find(id);
        if (it == nodes_.end()) continue;
        const EventNode& n = it->second;

        TreeNode t;
        t.eventID        = n.eventID;
        t.parentID       = n.parentID.value_or("");
        t.primaryChildID = n.primaryChildID.value_or("");
        t.childIDs       = n.childIDs;
        t.kind           = treeKindToStr(n.kind);
        t.sceneID        = n.sceneID;
        t.preview        = forkPreview(n);
        t.timestamp      = n.timestamp;
        t.sessionID      = n.sessionID;
        t.bufferID       = n.bufferID;
        t.barrierKind    = n.barrierKind;
        t.barrierNote    = n.barrierNote;
        t.onPrimarySpine = spine.count(n.eventID) > 0;
        t.isCurrent      = (n.eventID == currentNodeID_);
        // I-0107: report the offset this event's text occupies in the CURRENT scene,
        // not where it landed when recorded. Off-spine nodes keep their stored offset —
        // their text is not in the document, so no caret can be inside them anyway.
        {
            auto rb = rebasedOffset.find(n.eventID);
            t.changeOffsetUtf8 = (rb != rebasedOffset.end()) ? rb->second : n.diff.offsetUtf8;
        }
        t.changeLength     = n.diff.inserted.size();
        t.removedLength    = n.diff.removed.size();   // I-0106 / T-0398
        t.whitespaceKind   = whitespaceKind(n);       // T-0397
        out.nodes.push_back(std::move(t));
    }

    out.truncated = static_cast<int>(out.nodes.size()) < out.totalNodeCount;
    return out;
}

int HistoryService::subtreeNodeCount(const std::string& subtreeRootID) const {
    int count = 0;
    std::vector<std::string> stack{subtreeRootID};
    while (!stack.empty()) {
        const std::string id = stack.back();
        stack.pop_back();
        auto it = nodes_.find(id);
        if (it == nodes_.end()) continue;
        ++count;
        for (const std::string& c : it->second.childIDs) stack.push_back(c);
    }
    return count;
}

void HistoryService::rebuildHeadCache() {
    (void)nodeRef(currentNodeID_);   // an unknown current node throws, as it always has
    headText_ = textsAt(currentNodeID_);
}

std::map<std::string, std::string> HistoryService::textsAt(const std::string& nodeID) const {
    if (!nodes_.contains(nodeID)) return {};
    // Walk root→node collecting the path, then apply diffs forward per scene.
    std::vector<const EventNode*> path;
    const std::string* id = &nodeID;
    while (true) {
        const EventNode& n = nodeRef(*id);
        path.push_back(&n);
        if (!n.parentID.has_value()) break;
        id = &(*n.parentID);
    }
    std::reverse(path.begin(), path.end());

    // Start each scene from its floor snapshot (empty if never seeded), then
    // apply the diffs along the root→current path. The ROOT node's own diff is
    // NOT applied: the root represents the floor state (its diff was folded into
    // floorTexts_ at eviction, or it is the original empty anchor).
    std::map<std::string, std::string> texts = floorTexts_;
    for (const EventNode* n : path) {
        if (n->eventID == rootID_) continue;
        applyBarrierTexts(*n, texts);          // [I-0287]: a barrier resets the scenes it rewrote
        if (!carriesDiff(n->kind)) continue;   // root/barrier/structural carry no diff
        auto& text = texts[n->sceneID];
        text = applyForward(text, n->diff);
    }
    return texts;
}

// Returns the root's child that lies on the root→current path (i.e. is current
// or an ancestor of current), or empty if current IS the root. This child must
// be promoted — never evicted — so the current state stays reachable (§5).
std::string HistoryService::rootChildTowardCurrent() const {
    if (currentNodeID_ == rootID_) return {};
    // Walk up from current to the node whose parent is the root.
    std::string id = currentNodeID_;
    while (true) {
        const EventNode& n = nodeRef(id);
        if (!n.parentID.has_value()) return {};   // reached an orphan; shouldn't happen
        if (*n.parentID == rootID_) return id;     // this child is on the path
        id = *n.parentID;
    }
}

// Erases `subtreeRootID` and its entire descendant subtree from nodes_. Used to
// auto-purge a non-primary branch hanging off the root at eviction (§5), and by
// user-confirmed purge (T-0212). Returns the number of nodes removed.
int HistoryService::eraseSubtree(const std::string& subtreeRootID, const char* reason) {
    int removed = 0;
    std::vector<std::string> stack{subtreeRootID};
    while (!stack.empty()) {
        const std::string id = stack.back();
        stack.pop_back();
        auto it = nodes_.find(id);
        if (it == nodes_.end()) continue;
        for (const std::string& childID : it->second.childIDs) stack.push_back(childID);
        if (reason && archiving_) { archivePending_.nodes.emplace_back(std::move(it->second), reason); }
        nodes_.erase(it);
        ++removed;
    }
    return removed;
}

void HistoryService::promoteRoot(const std::string& keepID) {
    if (keepID == rootID_) return;
    EventNode& keep = nodeRef(keepID);
    if (archiving_) {
        // The floor each scene had before this archive's first fold: what the archive's oldest events start from.
        auto keepFloor = [&](const std::string& sceneID) {
            const auto f = floorTexts_.find(sceneID);
            archivePending_.floors.try_emplace(sceneID, f != floorTexts_.end() ? f->second : std::string{});
        };
        if (carriesDiff(keep.kind)) keepFloor(keep.sceneID);
        for (const auto& [sceneID, _] : keep.sceneTexts) keepFloor(sceneID);
        archivePending_.links.emplace_back(keepID, rootID_);   // the parent `keep` loses below
    }
    if (carriesDiff(keep.kind)) {
        auto& floor = floorTexts_[keep.sceneID];
        floor = applyForward(floor, keep.diff);
    }
    applyBarrierTexts(keep, floorTexts_);   // [I-0287]: a promoted barrier's texts become the floor
    keep.parentID.reset();
    auto old = nodes_.find(rootID_);
    if (old != nodes_.end()) {
        // The constructor's anchor holds no edit; every other old root is an event the writer made.
        if (archiving_ && old->first != "evt_root") archivePending_.nodes.emplace_back(std::move(old->second), "evicted");
        nodes_.erase(old);
    }
    rootID_ = keepID;
}

int HistoryService::evictToCapacity(EvictionDetail& detail) {
    if (capacityEvents_ <= 0) return 0;   // unlimited
    int evicted = 0;
    while (eventCount() > capacityEvents_) {
        // The child that must survive: the one on the root→current path. If the
        // current pointer IS the root, there is nothing safe to promote — DEFER
        // (the current state must always remain reachable; §5).
        EventNode& root = nodeRef(rootID_);
        // [I-0332]: a root with ONE child (a history's old end is nearly always linear) leads to current unless current IS
        // the root; only a fork at the root needs the walk from current, which is O(history).
        const std::string keepChildID = (root.childIDs.size() == 1 && currentNodeID_ != rootID_)
                                            ? root.childIDs.front()
                                            : rootChildTowardCurrent();
        if (keepChildID.empty()) break;

        // Auto-purge every OTHER child subtree hanging off the root — a branch
        // dies when its branch point falls off the history limit (§5). Collect
        // first (mutating childIDs while iterating is unsafe).
        std::vector<std::string> purgeRoots;
        for (const std::string& childID : root.childIDs) {
            if (childID != keepChildID) purgeRoots.push_back(childID);
        }
        for (const std::string& p : purgeRoots) {
            evicted += eraseSubtree(p, "evicted");
            detail.purgedBranchRoots.push_back(p);   // record for ctl:purge
        }

        // Promote the surviving child to the new root, folding its diff into the
        // per-scene floor so replay from the new root reproduces the same text.
        promoteRoot(keepChildID);
        detail.promotedRoots.push_back(keepChildID);   // record for ctl:evict
        ++evicted;
    }
    // [I-0332]: no head-cache rebuild. Promoting the root folds its diff (or barrier texts) into the floor — what the walk
    // root→current would add back — and the purged branches are off that path, so every head is unchanged. The rebuild was
    // a whole-history walk on EVERY event once the history is at capacity (~16 ms per sentence at 25,000 events).
    return evicted;
}

void HistoryService::addLoadedFloor(const std::string& sceneID, std::string text) {
    floorTexts_[sceneID] = text;
    headText_[sceneID]   = std::move(text);
}

void HistoryService::attachLoadedBarrierText(const std::string& eventID, const std::string& sceneID, std::string text) {
    auto it = nodes_.find(eventID);
    if (it == nodes_.end()) return;
    it->second.sceneTexts.try_emplace(sceneID, std::move(text));   // a text the barrier already carries wins
}

void HistoryService::addLoadedNode(EventNode node) {
    const std::string id = node.eventID;
    nodes_[id] = std::move(node);
}

void HistoryService::setPointers(std::string rootID, std::string currentNodeID,
                                 std::string sessionID) {
    rootID_        = std::move(rootID);
    // T-0400: a compacted segment names its own root (`ctl:root`); the constructor's anchor is then not part of the tree.
    if (rootID_ != "evt_root") nodes_.erase("evt_root");
    currentNodeID_ = std::move(currentNodeID);
    sessionID_     = std::move(sessionID);
    undoSession_   = sessionID_;
}

template <typename Before>
void HistoryService::walkWithTexts(Before before) {
    std::map<std::string, std::string> text = floorTexts_;
    struct Step { std::string id; bool exit = false; std::vector<std::pair<std::string, std::optional<std::string>>> saved; };
    std::vector<Step> stack;
    stack.push_back({rootID_});
    while (!stack.empty()) {
        Step step = std::move(stack.back());
        stack.pop_back();
        if (step.exit) {
            for (auto it = step.saved.rbegin(); it != step.saved.rend(); ++it) {
                if (it->second) text[it->first] = std::move(*it->second);
                else text.erase(it->first);
            }
            continue;
        }
        auto nit = nodes_.find(step.id);
        if (nit == nodes_.end()) continue;
        Step exit{step.id, true, {}};
        if (step.id != rootID_) {
            if (!before(nit->second, text)) continue;
            nit = nodes_.find(step.id);
            if (nit == nodes_.end()) continue;
            const EventNode& n = nit->second;
            auto save = [&](const std::string& sceneID) {
                auto t = text.find(sceneID);
                exit.saved.emplace_back(sceneID, t != text.end() ? std::optional<std::string>(t->second) : std::nullopt);
            };
            if (n.kind == EventKind::Barrier || n.kind == EventKind::Structural) {
                for (const auto& [sceneID, _] : n.sceneTexts) save(sceneID);
            }
            if (carriesDiff(n.kind)) save(n.sceneID);
            applyBarrierTexts(n, text);
            if (carriesDiff(n.kind)) {
                auto& t = text[n.sceneID];
                t = applyForward(t, n.diff);
            }
        }
        const std::vector<std::string> kids = nit->second.childIDs;
        stack.push_back(std::move(exit));
        for (auto k = kids.rbegin(); k != kids.rend(); ++k) stack.push_back({*k});
    }
}

void HistoryService::finalizeLoad(const std::vector<std::string>& currentTrail) {
    // Derive childIDs from parent links, in eventID (map) order. Records replay in
    // append (seq) order, and eventIDs are minted monotonically, so this preserves
    // creation order. The last-recorded child is the DEFAULT primary — correct for
    // a single-child chain, and the correct fallback for a fork with no persisted
    // override. Real fork overrides (ctl:setPrimary / state.json primaryChildren)
    // are applied AFTER this by HistoryStore via applyPrimaryOverride() (D4/SP-055),
    // so a re-primaried branch survives close/reopen instead of snapping back to
    // "last child wins".
    for (auto& [id, node] : nodes_) { node.childIDs.clear(); node.primaryChildID.reset(); }
    for (auto& [id, node] : nodes_) {
        if (node.parentID.has_value()) {
            auto it = nodes_.find(*node.parentID);
            if (it != nodes_.end()) {
                it->second.childIDs.push_back(id);
                it->second.primaryChildID = id;   // default: last child wins
            }
        }
    }

    // I-0268: drop orphans — a node whose parent record is not in the log.
    //
    // Reported 2026-10-01 on the writer's real project: the USB drive holding it
    // dropped off the bus while it was open, an event recorded during the outage never
    // reached the log, and the next event (recorded after the drive came back) named
    // it as its parent. rebuildHeadCache() walked current→root, hit the missing parent
    // and threw `unknown node`, so every open failed. A subtree hanging off a missing
    // parent cannot be replayed (its diffs assume text that was never recorded), so it
    // goes, exactly as an inconsistent subtree does in pruneInconsistentNodes().
    std::vector<std::string> orphans;
    for (const auto& [id, node] : nodes_) {
        if (id != rootID_ && node.parentID.has_value() && !nodes_.contains(*node.parentID)) {
            orphans.push_back(id);
        }
    }
    for (const std::string& o : orphans) eraseSubtree(o);

    // The current pointer may have been inside a dropped subtree. It has no surviving
    // ancestor, so fall back to where the log pointed last before it — the state the
    // scenes on disk most nearly match — and only then to the root.
    if (!nodes_.contains(currentNodeID_)) {
        currentNodeID_ = rootID_;
        for (auto it = currentTrail.rbegin(); it != currentTrail.rend(); ++it) {
            if (nodes_.contains(*it)) { currentNodeID_ = *it; break; }
        }
    }
    // T-0644 (b2): a barrier stored as changes gets its full texts back, and one stored whole (an older log) gets its
    // changes, so a compaction writes it in the new shape. Before the head rebuild and the eviction replay, which read
    // the full texts.
    walkWithTexts([](EventNode& n, const std::map<std::string, std::string>& texts) {
        if (n.kind == EventKind::Barrier || n.kind == EventKind::Structural) {
            expandBarrierTexts(n, texts);
            persistableBarrierTexts(n, texts);
        }
        return true;
    });
    // [I-0424]: the walk starts below the root, so a barrier that is the root (a compacted segment's, promoted by eviction)
    // was never expanded and held no text — and a compaction or the archive then wrote it without one. Its promotion made
    // its texts the floor, so the floor gives them back; its changes stay as they were, against its old parent.
    if (auto r = nodes_.find(rootID_); r != nodes_.end()) {
        EventNode& n = r->second;
        for (const auto& [sceneID, _] : n.sceneTextDiffs) {
            if (auto f = floorTexts_.find(sceneID); f != floorTexts_.end()) n.sceneTexts.try_emplace(sceneID, f->second);
        }
    }
    rebuildHeadCache();
}

void HistoryService::applyLoadedEviction(const std::vector<std::string>& purgedBranchRoots,
                                         const std::vector<std::string>& promotedRoots,
                                         const std::map<std::string, std::string>& purgeReasons) {
    if (purgedBranchRoots.empty() && promotedRoots.empty()) return;

    // Drop each purged non-primary subtree (childIDs are already derived).
    // Detach the subtree root from its parent's child list FIRST so no stale
    // child reference is left behind — otherwise a surviving parent (a user
    // purge with no accompanying root promotion, T-0212) would still list the
    // erased branch and rebuildHeadCache would walk into an unknown node.
    for (const std::string& branchRoot : purgedBranchRoots) {
        auto it = nodes_.find(branchRoot);
        if (it == nodes_.end()) continue;
        if (it->second.parentID.has_value()) {
            auto pit = nodes_.find(*it->second.parentID);
            if (pit != nodes_.end()) {
                auto& kids = pit->second.childIDs;
                kids.erase(std::remove(kids.begin(), kids.end(), branchRoot), kids.end());
                if (pit->second.primaryChildID.has_value() &&
                    *pit->second.primaryChildID == branchRoot) {
                    pit->second.primaryChildID =
                        kids.empty() ? std::optional<std::string>{} : kids.back();
                }
            }
        }
        // [SP-292]: what the log dropped is archived at the next compaction, unless it was deleted permanently.
        const auto reason = purgeReasons.find(branchRoot);
        const std::string why = reason != purgeReasons.end() ? reason->second : std::string("purged");
        eraseSubtree(branchRoot, why.empty() ? nullptr : why.c_str());
    }

    // Advance the root along each promotion, mirroring evictToCapacity(): fold
    // the promoted child's diff into the floor, detach it, erase the old root.
    for (const std::string& newRoot : promotedRoots) {
        if (!nodes_.contains(newRoot)) continue;   // already gone — nothing to promote
        promoteRoot(newRoot);
    }

    // I-0110: the current pointer may have been INSIDE a subtree we just erased.
    //
    // Replaying a ctl:purge whose branch root is an ancestor of the loaded
    // currentNodeID deletes that node along with the subtree, leaving the pointer
    // dangling. The very next nodeRef() then threw `unknown node <id>`, which
    // propagated out of scrivi_history_open as an unhandled exception — so the
    // project opened with NO undo/redo at all, not merely a degraded history.
    //
    // Reported 2026-08-11 on the writer's real project: a purge record (of a branch
    // that was an ancestor of the newest node) sat at the very end of the log, so
    // every open replayed it and immediately failed.
    //
    // `pruneInconsistentNodes` already handles exactly this case at line ~1084; the
    // eviction path simply never got the same guard. Walk back to the nearest
    // surviving ancestor, root at worst — the same rule, so the two paths agree.
    if (nodes_.find(currentNodeID_) == nodes_.end()) {
        currentNodeID_ = rootID_;
    }

    rebuildHeadCache();
}

std::vector<std::string> HistoryService::pruneInconsistentNodes() {
    std::vector<std::string> droppedRoots;   // subtree roots detached (for the log)
    bool anyDropped = false;

    // DFS from the root carrying the per-scene replayed text down each path. A node
    // whose diff does not match its scene's text at that point cannot have been
    // produced from it (orphan of a deleted/changed scene, or corrupt record) — drop
    // it and its whole subtree, and do not recurse into it. childIDs must already be
    // derived (finalizeLoad ran). `walkWithTexts` gives each branch the pre-fork state ([I-0332]).
    walkWithTexts([&](EventNode& node, std::map<std::string, std::string>& text) {
        // Validate this node's diff against its scene's text at the parent (the root/barriers/structural carry none).
        // A mismatch on a textual node → prune the subtree.
        if (!carriesDiff(node.kind)) return true;
        auto t = text.find(node.sceneID);
        if (diffMatches(t != text.end() ? t->second : std::string{}, node.diff)) return true;
        // Detach from parent so no stale child ref survives, then erase the
        // subtree. Record every erased eventID (subtree included) for the log.
        if (node.parentID.has_value()) {
            auto pit = nodes_.find(*node.parentID);
            if (pit != nodes_.end()) {
                auto& kids = pit->second.childIDs;
                kids.erase(std::remove(kids.begin(), kids.end(), node.eventID), kids.end());
                if (pit->second.primaryChildID.has_value() && *pit->second.primaryChildID == node.eventID) {
                    pit->second.primaryChildID = kids.empty() ? std::optional<std::string>{} : kids.back();
                }
            }
        }
        // Record just this subtree ROOT — one ctl:purge replays the whole
        // subtree drop. eraseSubtree removes the root + all descendants.
        const std::string id = node.eventID;
        droppedRoots.push_back(id);
        anyDropped = true;
        eraseSubtree(id, "inconsistent");   // [SP-292]: an edit the disk never kept is still the writer's
        return false;   // do not recurse into an erased subtree
    });

    if (anyDropped) {
        // The current pointer may have been inside a dropped subtree — walk it back
        // to the nearest surviving ancestor (root at worst) so the tree stays valid.
        if (nodes_.find(currentNodeID_) == nodes_.end()) {
            currentNodeID_ = rootID_;
        }
        rebuildHeadCache();
    }
    return droppedRoots;
}

void HistoryService::applyPrimaryOverride(const std::string& forkNodeID,
                                          const std::string& childEventID) {
    auto it = nodes_.find(forkNodeID);
    if (it == nodes_.end()) return;
    EventNode& fork = it->second;
    const bool isChild =
        std::find(fork.childIDs.begin(), fork.childIDs.end(), childEventID) != fork.childIDs.end();
    if (!isChild) return;
    fork.primaryChildID = childEventID;
    // [I-0332]: no head-cache rebuild. The heads follow root→current through parentIDs (`rebuildHeadCache`), which a
    // fork's primary child never changes — it only decides where REDO goes. The rebuild here was a whole-history walk per
    // `setPrimary` record at every open: 11 s of a 25,000-event history's open with 906 branches.
}

} // namespace scrivi::history
