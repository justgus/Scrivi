#pragma once
// EP-052 (SP-194, T-0624) — one write queue per project: docs/Scrivi_Background_Writes_Design_v0_1.md W1–W7, v0.2 §3.
//
// ONE writer thread per project, started by the first job, takes jobs first-in-first-out, so one project's writes land in
// the order they were made. Every job has a TICKET (increasing); `waitFor` blocks until a ticket has landed.
//
// - Saves and structural jobs are functions that call the synchronous endpoint (`scrivi_save_scene`, `scrivi_range_*`),
//   which takes the disk lock itself. Their envelope is the job's outcome (W4; a structural delta inside it, W7-Q1 (a)).
// - History writes are data: the log's appends join the job at the tail when it is a not-yet-started append to the same
//   log, and the writer writes them under the disk lock. An append that fails is kept and written ahead of the next
//   ([I-0268]), as `HistoryStore::appendLine` did.
// - A save or structural job that fails because the project cannot be written (an I/O or permission error: the drive is
//   pulled, the share drops) HOLDS the queue ([SP-195] Q1 (a)): it stays at the head, every later job waits, and the
//   writer retries it every `retryInterval`. Its first failure is reported; its success, when it comes, is reported too.
//   While held, a wait returns at once, so nothing hangs behind it; a close leaves the held jobs to land when the project
//   is back. Any other failure (a refused range) is reported and the queue goes on.
// - A save queued again before its write starts replaces the earlier one, at the tail (W1); never across a structural
//   job (W7e). The replaced ticket's outcome says `supersededBy`.
//
// - T-0628 (SP-315): what waits can be KEPT in a file on this computer (`keepIn`), so the app can quit: every job carries
//   its request as data, and the file also holds what each touched file last was, as the core last read or wrote it. While
//   it is kept, the file follows the queue; it goes when everything has landed. `scrivi_restore_kept_writes` replays it.
//
// ⚠️ Lock order: a job runs with NO lock held by the writer except the disk lock for a history write. The queue's own
// mutex is a leaf: nothing is called while it is held.

#include "scrivi/Result.hpp"
#include "scrivi/Services.hpp"
#include "util/Json.hpp"

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace scrivi::abi {

class WriteQueue {
public:
    explicit WriteQueue(std::mutex& disk) : disk_(disk) {}
    ~WriteQueue();
    WriteQueue(const WriteQueue&) = delete;
    WriteQueue& operator=(const WriteQueue&) = delete;

    // `run` returns the endpoint's parsed envelope ({ok, result} or {ok:false, error}).
    // `request` is the same job as data (JSON), for `keepIn`.
    int64_t enqueueSave(const std::string& sceneID, std::string request, std::function<util::JsonDoc()> run);
    int64_t enqueueStructural(std::string request, std::function<util::JsonDoc()> run);
    void enqueueHistoryAppend(FileSystem* fs, const AbsolutePath& log, const std::string& lines);
    void enqueueHistoryState(FileSystem* fs, const AbsolutePath& state, const std::string& json);

    int64_t lastTicket();
    // Blocks until every job with a ticket <= `ticket` has landed (ticket <= 0: every job queued so far), or the time runs
    // out. True when landed. A negative timeout waits for as long as it takes.
    // A held queue returns at once, false.
    bool waitFor(int64_t ticket, std::chrono::milliseconds timeout);
    struct State { bool held = false; std::string reason; int64_t pending = 0; };
    State state();
    void setRetryInterval(std::chrono::milliseconds interval);   // tests
    // Every save and structural outcome, and every failed history write, since the last call.
    std::vector<util::JsonDoc> takeOutcomes();

    // T-0628. A text the core has just read from or written to a scene's file, as a fingerprint.
    static std::string markOf(std::string_view text);
    void noteSceneOnDisk(const std::string& sceneID, std::string_view text);
    void noteFileSize(const AbsolutePath& file, int64_t bytes);
    std::string sceneMark(const std::string& sceneID);
    void clearSceneMarks();   // before a replayed edit, so what it wrote can be told

    // Writing kept from an earlier time that could not be saved over what the project holds now.
    struct KeptText { std::string sceneID, title, text; };
    // Writes what waits to `file` (its earlier conflicts stay in it) and keeps it current. The number of saves and
    // structural edits kept; 0 writes nothing.
    Result<int64_t> keepIn(const AbsolutePath& file, const AbsolutePath& root);
    [[nodiscard]] bool keeping();
    void forgetKeptConflicts();
    void retryNow();   // a held job is tried at once
    static Result<void> writeKept(const AbsolutePath& file, util::JsonDoc doc, const std::vector<KeptText>& conflicts);

    static bool onWriterThread();
    // In a forked child: the parent's writer thread does not exist here, and its jobs are the parent's to write.
    void resetInForkedChild();

private:
    enum class Kind { save, structural, historyAppend, historyState };
    struct Job {
        int64_t ticket = 0;
        Kind kind = Kind::save;
        std::string key;   // sceneID for a save, the file for a history write
        std::function<util::JsonDoc()> run;
        FileSystem* fs = nullptr;
        std::string text;
        std::string request;
    };

    int64_t push(Job job);   // under mutex_
    void startIfNeeded();    // under mutex_
    void loop();
    util::JsonDoc runHistory(const Job& job);
    [[nodiscard]] int64_t keptCountLocked() const;
    util::JsonDoc keptLocked() const;
    Result<void> writeKeptNow();   // no lock held
    bool landedLocked(int64_t ticket) const;

    std::mutex& disk_;
    std::mutex mutex_;
    std::condition_variable changed_;
    std::deque<Job> pending_;
    int64_t nextTicket_ = 1;
    int64_t running_ = 0;   // the ticket being written, 0 when idle
    bool stopping_ = false;
    bool held_ = false;              // the head job failed to reach the disk and is retried
    std::string heldReason_;
    int64_t reportedFailure_ = 0;    // the held ticket whose failure is already in outcomes_
    std::chrono::milliseconds retryInterval_{5000};
    std::thread thread_;
    std::vector<util::JsonDoc> outcomes_;
    std::map<std::string, std::string> unwritten_;   // log appends that failed, by log path; changed under mutex_
    std::optional<Job> current_;                     // the job being written, without its `run`
    std::map<std::string, std::string> sceneMarks_;  // T-0628: sceneID → its file's text as last read or written
    std::map<std::string, int64_t> fileSizes_;       // T-0628: a history log's bytes on disk
    std::mutex keptMutex_;                           // orders the writes of the kept file; taken before mutex_, never after
    AbsolutePath keptFile_, keptRoot_;               // empty: nothing is kept
    std::vector<KeptText> keptConflicts_;
    bool keptStale_ = false;                         // the queue changed since the file was written
    // Writer thread only: the scenes a structural job removed (until one puts them back). [SP-196] rig: a save of one,
    // queued after the job, can never land, and holding for it held the queue for good.
    std::set<std::string> removedScenes_;
};

}  // namespace scrivi::abi
