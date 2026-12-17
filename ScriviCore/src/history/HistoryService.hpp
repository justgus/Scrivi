#pragma once

// HistoryService — the in-memory undo/redo history engine core (EP-019, SP-052).
//
// This is the linear (non-branching) engine per the SP-052 sprint note: every
// event is recorded on a single chain, but each node already carries parentID /
// primaryChildID so full branching (SP-055) drops in without a rewrite. Disk
// persistence (JSONL log + checkpoint) is SP-054; this layer is purely
// in-memory and UI-agnostic.
//
// Design reference: docs/Scrivi_UndoRedo_History_and_Copy_Buffers_Design_v0_1.md
//   §3.a snapshot-diff in C++ (common-prefix/suffix trim on scalar boundaries)
//   §3.b undo/redo return full scene text
//   §4   event model / event record fields
//   §5   history tree model (current pointer, sessions)
//
// No JSON, no nlohmann, no UI types appear here — the C ABI (T-0202) marshals
// to/from the JSON envelopes. Offsets and cursor positions are scene-local
// UTF-8 byte offsets, C++-internal only (Swift never interprets them, §4.b).

#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace scrivi::history {

// Kind of a recorded node. `barrier` is a structural stop (§4.5); the text
// kinds describe how the scene text changed at that node. `structural` is a
// REVERSIBLE structural node (EP-029 AC6, T-0356): unlike a barrier, undo/redo
// step ACROSS it and hand the app an opaque inverse-op payload to run (the app
// executes the inverse fragment op + reload; HistoryService stays filesystem-free).
enum class EventKind {
    Typing,
    Delete,
    Replace,
    Paste,
    Cut,
    Barrier,
    Structural,
};

// A minimal scene-local diff: at `offsetUtf8`, `removed` bytes were replaced by
// `inserted` bytes. Offsets are UTF-8 byte offsets on scalar boundaries.
struct Diff {
    // The first (or only) change: `removed` at `offsetUtf8` in the OLD text becomes `inserted`.
    std::size_t offsetUtf8 = 0;
    std::string removed;
    std::string inserted;
    // T-0643 (b1): further changes, ascending, not overlapping, offsets in the OLD text — a Replace All's matches, instead
    // of one change from the first match to the last (≈ the scene twice). Empty for typing.
    struct Hunk { std::size_t offsetUtf8 = 0; std::string removed; std::string inserted; };
    std::vector<Hunk> more;
};

// One history node. The root is the oldest retained state and has no diff.
struct EventNode {
    std::string eventID;
    std::optional<std::string> parentID;              // null only for the root
    std::optional<std::string> primaryChildID;        // redo follows this child
    std::vector<std::string> childIDs;                // derived order of children

    EventKind kind = EventKind::Typing;
    std::string sceneID;                              // empty for the root
    Diff diff;                                         // empty for the root/barrier

    std::int64_t cursorBefore = 0;
    std::int64_t cursorAfter = 0;
    std::string timestamp;                             // ISO-8601, minted by caller
    std::string sessionID;

    // Copy-buffer provenance (EP-019 SP-056, Trade T3): the slot ("1"-"9") a
    // cut-into-buffer took its text from, so the node records which buffer the cut
    // fed. Empty for ordinary events (typing/delete/paste/plain-cut). Metadata only
    // — nothing in the undo/redo walk consumes it; it is preserved across reload.
    std::string bufferID;

    // Edit group (I-0270): consecutive events sharing a non-empty groupID are ONE edit
    // that touched several scenes (a delete/cut across scene breaks). Undo and redo step
    // across the whole run in one call. Empty for every ordinary event. Persisted.
    std::string groupID;

    // Barrier-only: the structural reason undo stops here (§4.5).
    std::string barrierKind;
    std::string barrierNote;

    // Barrier and structural nodes ([I-0287], [I-0293]): what the op left in each scene it rewrote or created (a
    // merge's surviving scene, a split's head and tail, a structured paste's target and new scenes). From this node on,
    // those scenes read THIS text — replay and redo reset the head here instead of carrying the pre-op text forward.
    // Without it the next edit diffed against the pre-op text, and undoing that edit put the pre-op text back. Empty for
    // a node that rewrote no scene text, and for every text event. Persisted.
    std::map<std::string, std::string> sceneTexts;
    // Structural-only ([I-0293]): what each scene that EXISTED before the op held then (a structured paste's target).
    // Undo across the node resets those heads to it — the app's inverse op puts that text back on disk — and a scene
    // the node brings into history takes it as its floor. Empty for every other node. Persisted.
    std::map<std::string, std::string> sceneTextsBefore;
    // T-0644 (b2): the PERSISTED form of the two maps above, for a scene that had history text when the op ran — a change
    // against that text (the head at the parent), or for a before-text equal to it, nothing but its name. A scene with
    // no history text then keeps its full text. The full maps are rebuilt from these at load (`finalizeLoad`).
    std::map<std::string, Diff> sceneTextDiffs;
    std::map<std::string, Diff> sceneTextsBeforeDiffs;
    std::set<std::string> sceneTextsBeforeSame;

    // Structural-only (EventKind::Structural, EP-029 AC6 / T-0356): an OPAQUE JSON
    // payload the app minted describing how to reverse this structural edit (the
    // inverse fragment op + fragment JSON + caret + created/removed IDs). HistoryService
    // never parses it — undo/redo step across the node and return it verbatim so the app
    // runs the inverse op. Empty for every non-structural node. Persisted + rehydrated.
    std::string structuralPayload;
};

// Parameters for recording a text event. `newSceneText` is the full current
// text of `sceneID`; the service diffs it against its cached head text.
struct RecordParams {
    std::string sceneID;
    std::string newSceneText;
    EventKind kind = EventKind::Typing;
    std::int64_t cursorBefore = 0;
    std::int64_t cursorAfter = 0;
    std::string timestamp;   // caller-supplied ISO-8601; kept verbatim
    std::string bufferID;    // cut-into-buffer provenance ("1"-"9"); empty otherwise
    std::string groupID;     // edit group (I-0270); empty for an ordinary event
};

// What branch-aware eviction did, so the store can persist matching ctl records
// (§4.1/§5). `promotedRoots` are the successive newRootIDs as the root advanced
// along the surviving path; `purgedBranchRoots` are the subtree roots dropped
// (non-primary branches whose branch point fell off the limit). Both empty when
// nothing was evicted. Replay honors these to reproduce eviction after reload.
struct EvictionDetail {
    std::vector<std::string> promotedRoots;      // ctl:evict per new root, in order
    std::vector<std::string> purgedBranchRoots;  // ctl:purge per dropped subtree
};

// [SP-292] (EP-062): what housekeeping dropped since the last compaction, kept for the archive instead of lost. Eviction,
// a purge and replay's drops add to it; `HistoryStore::compact` writes it to `history/archive/` and clears it.
struct ArchivePending {
    std::vector<std::pair<EventNode, std::string>> nodes;    // each dropped node, with why: evicted, purged, inconsistent
    std::vector<std::pair<std::string, std::string>> links;  // a promoted root → the root it replaced (its lost parent)
    std::map<std::string, std::string> floors;               // each scene's floor before the first fold since the last archive
    [[nodiscard]] bool empty() const { return nodes.empty() && links.empty(); }
};

struct RecordResult {
    std::string eventID;
    bool createdBranch = false;   // true when this record forked (§5/D1)
    int evictedCount = 0;         // nodes dropped by capacity eviction (§4.1)
    bool noOp = false;            // true when newSceneText == head (no diff)
    EvictionDetail eviction;      // what eviction purged/promoted (for persistence)
};

struct BarrierParams {
    std::string barrierKind;   // sceneSplit|sceneDelete|sceneMerge|... (§4.5)
    std::string barrierNote;   // human-readable "Can't undo past a scene merge"
    std::string timestamp;

    // The scene this barrier belongs to, when there is one. Optional: some barriers
    // (chapter-level ops) have no single owning scene. Without it a barrier node
    // carries an empty sceneID and cannot be filtered or attributed in the history
    // card — which is what made a 900-event history unreadable (I-0102).
    std::string sceneID;

    // When non-empty, records a REVERSIBLE structural node (EventKind::Structural,
    // EP-029 AC6 / T-0356) instead of a hard barrier: the opaque inverse-op payload
    // the app replays on undo/redo. Empty ⇒ the classic barrier (undo stops here).
    std::string structuralPayload;

    // Optional ([I-0287]): sceneID → the text the structural op left in that scene. Recorded on the node; see
    // EventNode::sceneTexts. ([I-0293]: a structural node too.)
    std::map<std::string, std::string> sceneTexts;
    // Optional, structural nodes only ([I-0293]): sceneID → the text each existing scene held BEFORE the op. See
    // EventNode::sceneTextsBefore. Ignored for a hard barrier (undo never crosses one).
    std::map<std::string, std::string> sceneTextsBefore;
};

// One scene's resulting text after an undo/redo step.
struct SceneChange {
    std::string sceneID;
    std::string newText;
    std::int64_t cursorAfter = 0;
};

// One forward branch at a fork node, for the inline fork popover (§10 T2 / SP-055).
struct ForkChild {
    std::string eventID;      // the child branch's first node
    std::string preview;      // short text preview of that branch's change
    std::string timestamp;    // the child's ISO-8601 timestamp
    bool isPrimary = false;   // true for the current primaryChildID
    // [SP-192]: where the branch parts from the current text — the scene, and the scene-local UTF-8 byte of its first
    // node's change (a structural node changes no text in place: 0). As TreeNode's sceneID / changeOffsetUtf8.
    std::string sceneID;
    std::size_t changeOffsetUtf8 = 0;
};

// Present on a StepResult only when the pointer LANDS ON a node with >= 2
// children (a real fork). Drives the T2 popover; absent otherwise. Design §7/§10.
struct ForkAhead {
    std::string nodeID;                 // the fork node the pointer is at
    std::vector<ForkChild> children;    // forward branches, in childIDs order
};

// Result of an undo or redo step.
struct StepResult {
    bool moved = false;                    // false when nothing to undo/redo
    std::optional<SceneChange> change;     // the scene text to apply (if moved)
    // The REST of an edit group (I-0270), in the order the steps were taken — applied
    // after `change`. Empty unless the step crossed a run of events sharing a groupID.
    std::vector<SceneChange> groupChanges;
    std::string nodeID;                    // the new current node
    bool canUndo = false;
    bool canRedo = false;
    bool crossedSessionBoundary = false;   // [I-0319] this undo undid an earlier session's change (first time this run)
    std::string boundaryTimestamp;         // timestamp of that change

    // Set when undo is blocked by a barrier (§4.5): the step does not move.
    bool stoppedAtBarrier = false;
    std::string barrierKind;
    std::string barrierNote;

    // Set when the step CROSSED a reversible structural node (EventKind::Structural,
    // EP-029 AC6 / T-0356): the pointer moved but there is no SceneChange — instead the
    // app must replay this node's inverse op. `structuralDirection` is "undo" or "redo"
    // (which way the app should run the payload); `structuralPayload` is the node's opaque
    // JSON verbatim. Empty/false on every ordinary text or barrier step.
    bool crossedStructural = false;
    std::string structuralDirection;   // "undo" | "redo"
    std::string structuralPayload;

    // Present when the pointer landed on a fork (>= 2 children) — drives the
    // inline fork popover (§10 T2). Absent (nullopt) otherwise.
    std::optional<ForkAhead> forkAhead;
};

// Result of selecting a branch at a fork (re-primary; does not move the pointer).
struct SelectBranchResult {
    bool ok = false;
    std::string forkNodeID;
    std::string childEventID;
    bool canRedo = false;
};

// One stale branch: a non-primary subtree whose most recent activity (tip) is
// older than the stale threshold (§5, T-0212). `branchRootEventID` is the
// subtree root the user purges; the other fields describe it for the confirm UI.
struct StaleBranch {
    std::string branchRootEventID;  // the non-primary child that roots the subtree
    std::string forkNodeID;         // the fork this branch hangs off (its parent)
    std::string preview;            // short text preview of the branch's first change
    std::string tipTimestamp;       // ISO-8601 of the newest node in the subtree
    int nodeCount = 0;              // nodes in the subtree (what purge removes)
};

// --- History tree, windowed (EP-030 SP-092, T-0394) ------------------------
//
// A read-only projection of the node graph for the history CARD (design §10 Trade T2
// option B, formerly the "history panel"). Windowed because a project may hold 100k
// events and the card renders a neighbourhood, never the whole graph.

struct TreeNode {
    std::string eventID;
    std::string parentID;             // empty for the root
    std::string primaryChildID;       // empty when the node has no children
    std::vector<std::string> childIDs;
    std::string kind;                 // "typing" | "delete" | "paste" | "cut" | "barrier" | "structural"
    std::string sceneID;              // empty for the root
    std::string preview;              // short single-line summary of the change
    std::string timestamp;
    std::string sessionID;
    std::string bufferID;             // copy-buffer provenance; empty for ordinary events
    std::string barrierKind;          // barrier/structural only
    std::string barrierNote;
    bool onPrimarySpine = false;      // node lies on root→current via primaryChildID
    bool isCurrent      = false;

    // Where in the scene this event changed text — a scene-local UTF-8 byte offset
    // and the inserted length. Lets the history card highlight the entry the caret
    // is currently sitting inside (user request, 2026-08-06). Zero for the root and
    // for barriers, which change no text.
    std::size_t changeOffsetUtf8 = 0;
    std::size_t changeLength     = 0;

    // Bytes this event REMOVED (I-0106 / T-0398). Carried alongside changeLength,
    // which counts inserted bytes only. Two consumers need it:
    //   • caret highlighting — a pure deletion has changeLength == 0, so without a
    //     real span it collapsed to "matches its exact offset" and tied with the
    //     adjacent insertion, bolding TWO rows;
    //   • presentation — a deletion rendered identically to an insertion, so the
    //     writer could not tell removed text from added.
    // Zero for the root and for barriers.
    std::size_t removedLength = 0;

    // T-0397 — set when this event's change is ENTIRELY whitespace, so the UI can
    // name it ("new paragraph", "tab") instead of falling through to "(no text)".
    // Format "<kind>:<count>" — "newline:2" | "tab:1" | "space:3". Empty for every
    // event containing real text, which is the common case.
    std::string whitespaceKind;
};

struct TreeWindow {
    std::string rootID;
    std::string currentNodeID;
    std::vector<TreeNode> nodes;
    int totalNodeCount = 0;           // nodes in the WHOLE history, not just the window
    bool truncated     = false;       // true when totalNodeCount > nodes.size()
};

// Result of a user-confirmed purge of a branch subtree (§5, T-0212).
struct PurgeResult {
    bool ok = false;                // false when branchRootEventID is not purgeable
    std::string branchRootEventID;
    int purgedCount = 0;            // nodes removed
    bool canUndo = false;
    bool canRedo = false;
};

// The linear history engine for one open project. In-memory only (SP-052).
// The wire name of an event kind ("typing", "barrier", …), as the tree and the walk give it.
std::string eventKindName(EventKind k);

class HistoryService {
public:
    // Opens a fresh, empty history with a single root node and mints a session.
    // `sessionID` and `timestamp` are supplied by the caller (the ABI layer,
    // which owns UUID/clock providers). `rootTimestamp` stamps the root node.
    HistoryService(std::string sessionID, std::string rootTimestamp);

    // Seeds a scene's ROOT FLOOR text without creating an event: the state undo
    // can restore up to but never below (the empty scene for a from-scratch
    // project, or the pre-existing text for a project that already had content
    // when history was first created). The first recorded event then diffs
    // against this real text, so undo stops at the floor instead of emptying the
    // scene. No-op if the scene already has a cached head text. Design §5.
    //
    // Conceptually this is a ONE-TIME, project-lifetime seed done when history is
    // first created (the root node's per-scene snapshot). In the SP-053 in-memory
    // engine, history opens empty every launch, so the Swift layer seeds on first
    // edit per session as a stand-in — behaviourally identical while history does
    // not persist. When persistence lands (SP-054) the seed moves to
    // history-creation time and is NOT repeated per session; the scene's current
    // on-disk text is then the HEAD (reached by replaying events), not the floor.
    void seedSceneBaseline(const std::string& sceneID, const std::string& text);


    // Records a text event by diffing `p.newSceneText` against the cached head
    // text for `p.sceneID`. If the text is unchanged, returns noOp=true and
    // records nothing. `eventID` is caller-minted.
    RecordResult record(const RecordParams& p, std::string eventID);

    // Records a structural barrier node (§4.5). Always advances the pointer.
    RecordResult recordBarrier(const BarrierParams& p, std::string eventID);

    // Moves the current pointer to the parent, returning the scene text that
    // undoing the departed node produces. Stops (without moving) at a barrier.
    StepResult undo();

    // Moves the current pointer to the primary child, returning that child's
    // resulting scene text.
    StepResult redo();

    // Re-primaries a fork: sets nodeRef(forkNodeID).primaryChildID = childEventID
    // (design §5, T2). Does NOT move the current pointer — the caller walks the
    // now-primary branch via redo(). Fails if childEventID is not a child of the
    // fork. Design §7 scrivi_history_select_branch.
    SelectBranchResult selectBranch(const std::string& forkNodeID,
                                    const std::string& childEventID);

    // Lists stale branches (§5, T-0212): every non-primary subtree whose tip
    // (newest timestamp in the subtree) is older than `staleBranchDays` before
    // `nowIso`. A branch on the root→current path is never reported (it holds the
    // live state). `nowIso` and `staleBranchDays` come from the ABI (which owns
    // the clock/settings); `staleBranchDays <= 0` reports nothing. Timestamps are
    // ISO-8601; unparseable ones are treated as not stale. Design §7
    // scrivi_history_list_stale_branches.
    [[nodiscard]] std::vector<StaleBranch> listStaleBranches(const std::string& nowIso,
                                                             int staleBranchDays) const;

    // Purges a branch subtree with user confirmation (§5, T-0212): erases
    // `branchRootEventID` and all its descendants. Rejects (ok=false) when the
    // node is unknown, IS the root, or lies on the root→current path (purging it
    // would strand the live pointer). Does NOT move the current pointer. Design §7
    // scrivi_history_purge_branch.
    // [SP-292]: the branch is archived (kept for the walk) unless `permanent` (Delete Permanently, EP-062 Q3).
    PurgeResult purgeBranch(const std::string& branchRootEventID, bool permanent = false);

    // A windowed read-only projection of the node graph for the history card
    // (EP-030 SP-092, T-0394; design §10 Trade T2 option B).
    //
    // Windowing walks OUTWARD from `aroundNodeID` (default: the current node) —
    // ancestors first, so the card always has the spine the writer is standing on,
    // then descendants breadth-first — until `maxNodes` is reached. Anchoring on the
    // current node is what makes the window useful: a 100k-event history renders the
    // neighbourhood the writer is actually in, not an arbitrary slice of the root.
    //
    // `maxNodes <= 0` uses the default cap. An unknown `aroundNodeID` falls back to
    // the current node rather than erroring — a card asking about a node that was
    // just purged should still render.
    [[nodiscard]] TreeWindow getTree(const std::string& aroundNodeID,
                                     int maxNodes) const;

    [[nodiscard]] bool canUndo() const;
    // [I-0302]: the newest step is a hard barrier — nothing to undo, but an undo there shows the barrier's notice.
    [[nodiscard]] bool atBarrier() const;
    [[nodiscard]] bool canRedo() const;
    // [I-0319]: when the next undo crosses a session border (undoes a change from another session than the undos are
    // in), that change's timestamp — the platform asks the writer first. nullopt otherwise, at a barrier or the root.
    [[nodiscard]] std::optional<std::string> undoEntersEarlierSession() const;
    // [I-0320]: the branches a redo from here could take (>= 2 children), else nullopt — asked BEFORE a redo.
    [[nodiscard]] std::optional<ForkAhead> redoFork() const { return forkAheadAt(currentNodeID_); }
    [[nodiscard]] const std::string& sessionID() const { return sessionID_; }
    [[nodiscard]] const std::string& currentNodeID() const { return currentNodeID_; }

    // The service's cached head text for a scene (its text at the current node);
    // empty if the scene has never been recorded. Exposed for the ABI's
    // head-hash checkpoint work (SP-054) and for tests.
    [[nodiscard]] std::string headTextForScene(const std::string& sceneID) const;

    // ---- Persistence surface (SP-054, HistoryStore) ----------------------
    // These let HistoryStore serialize the tree to the log/checkpoint and
    // rebuild it on load. No JSON here — the store owns the wire format.

    // All nodes in insertion-independent order (map order by eventID). Used to
    // serialize the tree on checkpoint.
    [[nodiscard]] const std::map<std::string, EventNode>& nodes() const { return nodes_; }
    [[nodiscard]] const std::string& rootID() const { return rootID_; }
    // Per-scene floor (root) text — the baseline snapshots to persist.
    [[nodiscard]] const std::map<std::string, std::string>& floorTexts() const { return floorTexts_; }

    // Rehydration (load): install a node, set pointers, then finalize. The store
    // calls addLoadedFloor/addLoadedNode for each record, then setPointers, then
    // finalizeLoad() which derives childIDs and rebuilds the head cache.
    //
    // I-0268: finalizeLoad() also drops ORPHANS — nodes whose parent record is not in
    // the log (an append that never reached the disk) — with their subtrees. If the
    // current pointer was among them it falls back to the latest entry of
    // `currentTrail` (every node the replay pointed at, in log order) that survived,
    // root at worst. Without this, rebuildHeadCache() threw `unknown node` and the
    // project opened with no history at all.
    void addLoadedFloor(const std::string& sceneID, std::string text);
    void addLoadedNode(EventNode node);
    // [I-0288]: an old log's externalChange `floor` record — its text belongs to the barrier written just before it.
    void attachLoadedBarrierText(const std::string& eventID, const std::string& sceneID, std::string text);
    void setPointers(std::string rootID, std::string currentNodeID, std::string sessionID);
    void finalizeLoad(const std::vector<std::string>& currentTrail = {});

    // Replays persisted branch-aware eviction (§4.1) after finalizeLoad() has
    // derived childIDs. For each purged branch root, erases that subtree; for
    // each promoted root (in order), folds the promoted child's diff into the
    // floor, detaches it as the new root, and erases the old root — reproducing
    // the in-memory eviction so evicted branches do NOT resurrect from the log.
    // Order matches persistEviction: purges first, then promotions. No-op on an
    // unknown ID (the record referenced a node already gone). Rebuilds the head
    // cache at the end. Called by HistoryStore during replay.
    // [SP-292]: `purgeReasons` gives each purged root's archive reason; "" = a permanent delete, not archived. A root
    // absent from it is archived as "purged" (a log from before EP-062).
    void applyLoadedEviction(const std::vector<std::string>& purgedBranchRoots,
                             const std::vector<std::string>& promotedRoots,
                             const std::map<std::string, std::string>& purgeReasons = {});

    // Load-time integrity repair (I-0066): after finalizeLoad() (and any eviction
    // replay), walks the tree in parent→child order applying each event's diff to
    // its scene's replayed text. A node whose diff does NOT match the text it would
    // apply to (offset past end, or removed bytes absent) is an orphan of a deleted
    // /externally-changed scene or a corrupt record — that node and its whole
    // subtree are erased so replay can never produce a mismatched (clamped/mangled)
    // head. If the current pointer fell inside a dropped subtree it is moved back to
    // the nearest surviving ancestor. Returns the detached subtree ROOT eventIDs
    // (empty when the tree was already consistent) — one ctl:purge per root replays
    // the whole drop, so the store keeps the log clean on the next open. The head
    // cache is rebuilt at the end. Idempotent; safe to call once per load.
    [[nodiscard]] std::vector<std::string> pruneInconsistentNodes();

    // Applies a persisted primary-child override for a fork (D4/SP-055): sets
    // nodeRef(forkNodeID).primaryChildID = childEventID if childEventID is a child.
    // Called by HistoryStore during replay for each ctl:setPrimary record and for
    // each state.json primaryChildren entry, AFTER finalizeLoad() derives childIDs.
    // No-op if either node is unknown or the child is not a child of the fork.
    void applyPrimaryOverride(const std::string& forkNodeID, const std::string& childEventID);

    // Replaces the current session id (used on idle rollover / new session at open).
    void setSessionID(std::string sessionID) { sessionID_ = std::move(sessionID); undoSession_ = sessionID_; }

    // Capacity (Trade T1): the max number of event nodes retained. 0 = unlimited.
    // When record() pushes the count above this, the oldest node(s) are evicted
    // from the root (§4.1, branch-aware: non-primary subtrees off the root are
    // auto-purged, then the on-path child becomes the new root with its diff
    // folded into the per-scene floor). Never evicts a node on the root→current
    // path; DEFERS when the current pointer is the root itself.
    void setCapacity(int capacityEvents) { capacityEvents_ = capacityEvents; }
    [[nodiscard]] int capacity() const { return capacityEvents_; }
    // Number of event nodes currently retained (excludes the root anchor).
    [[nodiscard]] int eventCount() const { return static_cast<int>(nodes_.size()) - 1; }

    // [SP-292]: every scene's text as of `nodeID` (its floor, then the diffs from the root to it). Unknown node → empty.
    [[nodiscard]] std::map<std::string, std::string> textsAt(const std::string& nodeID) const;
    // [SP-292]: what was dropped since the last archive; the store writes it at compaction, then clears it.
    [[nodiscard]] const ArchivePending& archivePending() const { return archivePending_; }
    void clearArchivePending() { archivePending_ = {}; }
    // [SP-292]: the walk's own whole tree (`HistoryStore::loadWhole`) must not collect what it never drops.
    void setArchiving(bool on) { archiving_ = on; }

private:
    // [I-0332]: a walk from the root carrying each scene's text down every path — the load's expansion (T-0644) and
    // consistency check. `before(node, texts)` runs with the texts at the node's PARENT, before the node is applied, and
    // returns false to skip the node and its subtree (it may erase them). Changed on the way down and restored on the way
    // up, so a fork costs nothing: a copy per fork was the whole manuscript per branch.
    template <typename Before> void walkWithTexts(Before before);
    EventNode& nodeRef(const std::string& id);
    [[nodiscard]] const EventNode& nodeRef(const std::string& id) const;
    void noteSessionCrossing(const EventNode& departed, StepResult& r);

    // Rebuilds the per-scene head-text cache for `currentNodeID_` by walking the
    // root→current path and applying each node's diff to its scene.
    void rebuildHeadCache();

    // Returns fork data for `nodeID` when it has >= 2 children, else nullopt.
    // Used to populate StepResult.forkAhead after an undo/redo step.
    [[nodiscard]] std::optional<ForkAhead> forkAheadAt(const std::string& nodeID) const;

    // Evicts from the root while eventCount() > capacity (§5, branch-aware): at
    // each step auto-purges the root's non-primary child subtrees, then promotes
    // the child on the root→current path to the new root (folding its diff into
    // the floor). Never evicts a node on the root→current path; DEFERS (stops)
    // when the current pointer is the root itself. Returns the number of nodes
    // evicted and, via `detail`, the promoted roots and purged branch roots so
    // the store can persist matching ctl:evict/ctl:purge records (§4.1).
    int evictToCapacity(EvictionDetail& detail);

    // The root's child that lies on the root→current path (must be promoted, not
    // evicted). Empty when the current pointer IS the root.
    [[nodiscard]] std::string rootChildTowardCurrent() const;

    // Erases a node and its whole descendant subtree from nodes_. Returns the
    // count removed. Used by eviction auto-purge (§5) and user purge (T-0212).
    // [SP-292]: with a `reason`, each erased node goes to the archive pending list; without one it is gone.
    int eraseSubtree(const std::string& subtreeRootID, const char* reason = nullptr);
    // [SP-292]: promotes `keepID` to the root in place of the current root (eviction, and its replay): folds its diff and
    // texts into the floors, keeping each scene's floor from before the first fold, and archives the old root with the
    // link back to it.
    void promoteRoot(const std::string& keepID);

    // Counts the nodes in a subtree without modifying it (for the stale-branch
    // confirm UI's "N steps" — T-0212). Unknown ID → 0.
    [[nodiscard]] int subtreeNodeCount(const std::string& subtreeRootID) const;

    std::map<std::string, EventNode> nodes_;   // eventID → node
    std::string rootID_;
    std::string currentNodeID_;
    std::string sessionID_;

    // sceneID → full text at the current node (the "head text" the next record
    // diffs against, and undo/redo restore to). Mutates as the pointer moves.
    std::map<std::string, std::string> headText_;

    // sceneID → floor (root) text: the baseline the scene entered history with.
    // Immutable after seeding; persisted as rec:"floor" and used as the starting
    // text when replaying the log on load.
    std::map<std::string, std::string> floorTexts_;

    // [I-0319]: the session the undos are in — this one after a new change or on open, else the session of the last
    // change undone or redone. An undo of a change from any other session crosses a border and is asked first.
    std::string undoSession_;

    // Max retained event nodes (Trade T1); 0 = unlimited.
    int capacityEvents_ = 0;

    ArchivePending archivePending_;   // [SP-292]
    bool archiving_ = true;
};

} // namespace scrivi::history
