#pragma once

// HistoryStore — durable persistence for the undo/redo history (EP-019, SP-054).
//
// Owns the on-disk `history/` store for one project and keeps a HistoryService
// in sync with it:
//   history/log-000001.jsonl   append-only records: rec:"floor" | "event" | "ctl"
//   history/state.json         atomic checkpoint (load accelerator, §6.a/A.2)
//
// The log is the source of truth (Appendix A.1). On load the store reads the
// log, truncates a torn final line, and replays records to rebuild the in-memory
// tree. state.json is written as an accelerator + to carry pointers/session; on
// any inconsistency the log wins.
//
// Design: docs/Scrivi_UndoRedo_History_and_Copy_Buffers_Design_v0_1.md §6, §5,
// Appendix A. Head-hash validation (§6.b) is performed by the ABI layer, which
// owns the scene files; the store exposes the pieces it needs.

#include "history/HistoryService.hpp"
#include "scrivi/Services.hpp"
#include "scrivi/Types.hpp"

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>

namespace scrivi::history {

// Settings persisted alongside the history (mirrors project.json historySettings,
// Trade T1). project.json is canonical; state.json mirrors for self-containment.
struct HistorySettings {
    int capacityEvents   = 20000;
    int staleBranchDays  = 7;
    int idleRolloverHours = 8;
};

class HistoryStore {
public:
    // `historyDir` is <projectRoot>/history. `fs`/`clock` are borrowed (owned by
    // the ABI singleton). Does not touch disk until open() or a record call.
    HistoryStore(AbsolutePath historyDir, FileSystem* fs, Clock* clock);

    // Loads an existing history from disk (replaying the log) or creates a fresh
    // one. On return, `service()` is a valid tree. `newSessionID` is minted for
    // this open. Returns false only on unrecoverable I/O (caller then runs
    // in-memory only). `outLoaded` is set true if an existing history was read.
    bool openOrCreate(const std::string& newSessionID,
                      const std::string& nowTimestamp, bool& outLoaded);

    HistoryService& service() { return *service_; }

    // Persist operations — call AFTER the corresponding HistoryService mutation
    // so the on-disk log mirrors the in-memory tree.
    void persistFloor(const std::string& sceneID, const std::string& text,
                      const std::string& reason);
    void persistEvent(const EventNode& node);
    void persistCtl(const std::string& op, const std::string& nodeID);
    // [I-0299]: the session closed cleanly — written by `scrivi_history_close`, before its final checkpoint.
    void recordClose() { persistCtl("close", ""); }
    // [I-0299]: a save's bytes (their hash) recorded in the log as they are written; replayed at open over state.json.
    void persistPersisted(const std::string& sceneID, const std::string& sha256);

    // Persists a ctl:setPrimary record (branch re-selection, §5/§10 T2). Call
    // after HistoryService::selectBranch succeeds so a re-primaried branch
    // survives close/reopen (Appendix A.1.c).
    void persistSetPrimary(const std::string& forkNodeID, const std::string& childEventID);

    // Persists the branch-aware eviction that a record() just performed (§4.1):
    // a ctl:purge per dropped non-primary subtree, then a ctl:evict per root
    // promotion, in order. Replay honors these so an evicted branch does NOT
    // resurrect from the log on reload. No-op when nothing was evicted.
    void persistEviction(const EvictionDetail& detail);

    // Persists a user-confirmed branch purge (§5, T-0212) as a ctl:purge record —
    // the same record eviction emits, so replay drops the subtree identically and
    // a purged branch does NOT resurrect on reload. Call after
    // HistoryService::purgeBranch succeeds.
    // [SP-292]: `reason` is why it went — "purged" (archived at the next compaction), "inconsistent", or "" for Delete
    // Permanently (`permanent: true`, never archived).
    void persistPurge(const std::string& branchRootEventID, const std::string& reason = "purged");

    // Writes the state.json checkpoint (pointers, session, settings, seq, heads).
    void checkpoint();

    // Head-hash validation (§6.b). Compares `currentDiskText` for `sceneID`
    // against the head text hash persisted at the last close. On mismatch (the
    // scene was edited outside Scrivi between sessions) records an
    // `externalChange` barrier and re-seeds that scene's cached text from disk —
    // history is never silently wrong and the manuscript is never modified.
    // Returns true if a mismatch was detected (a barrier was recorded).
    bool validateSceneHead(const std::string& sceneID, const std::string& currentDiskText,
                           const std::string& nowTimestamp, const std::string& barrierEventID);

    // Record the exact bytes just written to a scene file (I-0104). The save
    // path calls this immediately after persisting `sceneID`, so the hash we
    // carry forward describes what is actually on disk rather than the replayed
    // history head. Without it `persistState` would hash `headTextForScene()` —
    // a different artifact that diverges from the file whenever a save lands
    // after the last recorded event, making `externalChange` fire on every open.
    void noteScenePersisted(const std::string& sceneID, const std::string& diskText);

    // EP-052 (T-0624): when set, the log's appends and the state.json checkpoint are handed to `writer` (the project's
    // write queue), which writes them in order off the caller's thread, instead of being written here. `append` false is
    // a whole-file replacement. The held-back appends of [I-0268] are then the writer's to keep.
    using Writer = std::function<void(const AbsolutePath& path, const std::string& text, bool append)>;
    void setWriter(Writer writer) { writer_ = std::move(writer); }

    const HistorySettings& settings() const { return settings_; }
    // [SP-293] Q4: the bytes in history/archive/ — counted once at open, grown by each archive written.
    std::int64_t archiveBytes() const { return archiveBytes_; }
    void setArchiveBytes(std::int64_t n) { archiveBytes_ = n; }
    void setSettings(const HistorySettings& s) { settings_ = s; }

    std::int64_t lastSeq() const { return lastSeq_; }

    // T-0400 (SP-200, design `Scrivi_History_Load_Design_v0_1.md` §2): writes the live tree to `log-(N+1).jsonl` and moves
    // `state.json` to it when the active segment is worth compacting (Q1: more than 2,000 records not in the live tree,
    // or more than 10,000 written since the last compaction). Called at open (after the load) and at close.
    // `sessionID` is the session the compacted segment records as the last one (closed).
    // Returns true if it compacted.
    bool compactIfWorthIt(const std::string& sessionID);
    // The same, unconditionally (tests).
    void compact(const std::string& sessionID);
    const std::string& activeSegment() const { return activeSegment_; }

    // [SP-292] (EP-062 AC2): the WHOLE history as the disk holds it — every `history/archive/arch-*.jsonl` in order, then
    // the active segment — with nothing evicted or purged except what was deleted permanently. Read-only, never at open.
    struct WholeHistory {
        std::unique_ptr<HistoryService> service;
        std::map<std::string, std::string> archived;   // eventID → why it left the live tree (evicted, purged, inconsistent)
    };
    static WholeHistory loadWhole(const AbsolutePath& historyDir, FileSystem* fs);
    // T-0647: the bytes of the active segment, kept as it is read, appended to and compacted — what the next open reads.
    std::int64_t segmentBytes() const { return segmentBytes_; }

private:
    // One log line for `node`, stamped `seq` (persistEvent and compact share it).
    std::string eventLine(const EventNode& node, std::int64_t seq, const std::string& archivedReason = {}) const;
    // [SP-292]: writes what was dropped since the last compaction to `archive/arch-<this segment's number>.jsonl`.
    // False if it could not (the compaction then does not happen, so nothing is lost).
    bool writeArchive();
    // The segment `state.json` names, or the highest-numbered `log-*.jsonl` present; other segments are removed (§2.2).
    void resolveActiveSegment();
    AbsolutePath logPath() const;
    AbsolutePath statePath() const;
    void appendLine(const std::string& jsonLine);

    AbsolutePath historyDir_;
    FileSystem*  fs_    = nullptr;
    Clock*       clock_ = nullptr;

    std::unique_ptr<HistoryService> service_;
    HistorySettings settings_;
    std::int64_t lastSeq_ = 0;
    std::string  activeSegment_ = "log-000001.jsonl";
    int recordsSinceCheckpoint_ = 0;
    // T-0400: records in the active segment, and how many of them its compaction wrote (0 if never compacted).
    std::int64_t segmentRecords_ = 0;
    std::int64_t compactedRecords_ = 0;
    std::int64_t segmentBytes_ = 0;   // T-0647
    // [SP-292]: the scenes whose first floor an archive file already holds (state.json `archivedFloorScenes`). Only the
    // first is ever read, so each scene's is written once — every file repeating the manuscript cost ~2 MB a compaction.
    std::set<std::string> archivedFloorScenes_;
    std::int64_t archiveBytes_ = 0;
    // Records whose append failed (volume gone), written ahead of the next (I-0268).
    std::string unwrittenLines_;
    Writer writer_;

    // sceneID → head-text sha256 persisted at last close (state.json sceneHeads).
    // Loaded at open for §6.b validation; empty for a fresh history.
    std::map<std::string, std::string> loadedHeadHashes_;

    // sceneID → sha256 of the bytes last written to that scene file this session
    // (I-0104), fed by noteScenePersisted(). persistState prefers these over a
    // head-derived hash so the next open compares disk-to-disk. A scene absent
    // here was never saved this session, so its loaded baseline still stands.
    std::map<std::string, std::string> persistedDiskHashes_;

    // [I-0299]: the log's last session recorded that it would write `close`, and did not — it ended without closing (a
    // force-quit, a debugger stop, a crash). Set at open.
    bool previousSessionEndedUncleanly_ = false;
};

} // namespace scrivi::history
