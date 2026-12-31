#include "public_api/WriteQueue.hpp"

#include "util/AtomicWrite.hpp"

#include <algorithm>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <new>
#include <sstream>
#include <utility>

namespace scrivi::abi {

namespace {
thread_local bool tlsWriter = false;

// The project's files cannot be reached or written: worth holding for and retrying. Anything else will fail again.
bool unreachable(const util::JsonDoc& outcome) {
    if (outcome.getBool("ok") || !outcome.contains("error")) { return false; }
    const int code = outcome.getSubDoc("error").getInt("code");
    return code == static_cast<int>(ErrorCode::ioError) || code == static_cast<int>(ErrorCode::permissionDenied);
}

const char* kindName(int k) {
    static const char* names[] = {"save", "structural", "history", "history"};
    return names[k];
}
}  // namespace

bool WriteQueue::onWriterThread() { return tlsWriter; }

void WriteQueue::resetInForkedChild() {
    // Only the forking thread survives a fork, so the mutex and condition may be in any state: make them new. The
    // parent's std::thread names a thread that is not here; it is overwritten, never joined.
    new (&mutex_) std::mutex();
    new (&changed_) std::condition_variable();
    new (&thread_) std::thread();
    pending_.clear();
    outcomes_.clear();
    unwritten_.clear();
    running_ = 0;
    held_ = false;
    current_.reset();
    new (&keptMutex_) std::mutex();
    keptFile_.clear();
}

WriteQueue::~WriteQueue() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        stopping_ = true;
    }
    changed_.notify_all();
    if (thread_.joinable()) { thread_.join(); }
}

void WriteQueue::startIfNeeded() {
    if (!thread_.joinable()) { thread_ = std::thread([this] { loop(); }); }
}

int64_t WriteQueue::push(Job job) {
    job.ticket = nextTicket_++;
    const int64_t ticket = job.ticket;
    pending_.push_back(std::move(job));
    keptStale_ = true;
    startIfNeeded();
    return ticket;
}

int64_t WriteQueue::enqueueSave(const std::string& sceneID, std::string request, std::function<util::JsonDoc()> run) {
    int64_t ticket = 0;
    int64_t superseded = 0;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        // W1 coalescing, never across a structural job (W7e).
        for (auto it = pending_.rbegin(); it != pending_.rend(); ++it) {
            if (it->kind == Kind::structural) { break; }
            if (it->kind == Kind::save && it->key == sceneID) {
                superseded = it->ticket;
                pending_.erase(std::next(it).base());
                break;
            }
        }
        ticket = push(Job{0, Kind::save, sceneID, std::move(run), nullptr, {}, std::move(request)});
        if (superseded != 0) {
            util::JsonDoc o;
            o.setInt64("ticket", superseded);
            o.setString("kind", "save");
            o.setString("sceneID", sceneID);
            o.setBool("ok", true);
            o.setInt64("supersededBy", ticket);
            outcomes_.push_back(std::move(o));
        }
    }
    changed_.notify_all();
    return ticket;
}

int64_t WriteQueue::enqueueStructural(std::string request, std::function<util::JsonDoc()> run) {
    int64_t ticket = 0;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        ticket = push(Job{0, Kind::structural, {}, std::move(run), nullptr, {}, std::move(request)});
    }
    changed_.notify_all();
    return ticket;
}

void WriteQueue::enqueueHistoryAppend(FileSystem* fs, const AbsolutePath& log, const std::string& lines) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!pending_.empty() && pending_.back().kind == Kind::historyAppend && pending_.back().key == log) {
            pending_.back().text += lines;   // the tail has not started: one append carries both
            keptStale_ = true;
        } else {
            push(Job{0, Kind::historyAppend, log, {}, fs, lines, {}});
        }
    }
    changed_.notify_all();
}

void WriteQueue::enqueueHistoryState(FileSystem* fs, const AbsolutePath& state, const std::string& json) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        push(Job{0, Kind::historyState, state, {}, fs, json, {}});
    }
    changed_.notify_all();
}

int64_t WriteQueue::lastTicket() {
    std::lock_guard<std::mutex> lock(mutex_);
    return nextTicket_ - 1;
}

bool WriteQueue::landedLocked(int64_t ticket) const {
    if (running_ != 0 && running_ <= ticket) { return false; }
    return pending_.empty() || pending_.front().ticket > ticket;
}

bool WriteQueue::waitFor(int64_t ticket, std::chrono::milliseconds timeout) {
    {   // T-0628: a wait is where a kept file catches up with the jobs queued since (a close's last history records)
        std::unique_lock<std::mutex> lock(mutex_);
        const bool write = !keptFile_.empty() && keptStale_;
        lock.unlock();
        if (write) { (void)writeKeptNow(); }
    }
    std::unique_lock<std::mutex> lock(mutex_);
    if (ticket <= 0) { ticket = nextTicket_ - 1; }
    const auto landed = [&] { return held_ || landedLocked(ticket); };
    if (timeout.count() < 0) {
        changed_.wait(lock, landed);
    } else {
        changed_.wait_for(lock, timeout, landed);
    }
    return landedLocked(ticket);
}

WriteQueue::State WriteQueue::state() {
    std::lock_guard<std::mutex> lock(mutex_);
    return {held_, heldReason_, static_cast<int64_t>(pending_.size()) + (running_ != 0 ? 1 : 0)};
}

void WriteQueue::setRetryInterval(std::chrono::milliseconds interval) {
    std::lock_guard<std::mutex> lock(mutex_);
    retryInterval_ = interval;
}

std::vector<util::JsonDoc> WriteQueue::takeOutcomes() {
    std::lock_guard<std::mutex> lock(mutex_);
    return std::exchange(outcomes_, {});
}

util::JsonDoc WriteQueue::runHistory(const Job& job) {
    std::lock_guard<std::mutex> disk(disk_);
    util::JsonDoc o;
    // A held-back append goes first, so the log stays in order once the volume is back ([I-0268]); a checkpoint is its
    // last chance, as `HistoryStore::checkpoint` was.
    if (job.kind == Kind::historyState) {
        for (auto& [path, lines] : unwritten_) {
            if (!lines.empty() && job.fs->appendTextFile(path, lines).ok()) {
                std::lock_guard<std::mutex> lock(mutex_);
                fileSizes_[path] += static_cast<int64_t>(lines.size());
                lines.clear();
            }
        }
        const auto r = job.fs->atomicWriteTextFile(job.key, job.text);
        if (r.ok()) { noteFileSize(job.key, static_cast<int64_t>(job.text.size())); }
        o.setBool("ok", r.ok());
        if (!r.ok()) { o.setString("message", r.error().message); }
        return o;
    }
    std::unique_lock<std::mutex> lock(mutex_);
    std::string& held = unwritten_[job.key];
    held += job.text;
    if (current_) { current_->text.clear(); }   // now `unwritten_`'s
    lock.unlock();
    const auto r = job.fs->appendTextFile(job.key, held);
    if (r.ok()) {
        lock.lock();
        fileSizes_[job.key] += static_cast<int64_t>(held.size());
        held.clear();
        lock.unlock();
    }
    o.setBool("ok", r.ok());
    if (!r.ok()) { o.setString("message", r.error().message); }
    return o;
}

void WriteQueue::loop() {
    tlsWriter = true;
    std::unique_lock<std::mutex> lock(mutex_);
    for (;;) {
        changed_.wait(lock, [&] { return stopping_ || !pending_.empty(); });
        if (pending_.empty()) { return; }   // stopping, and nothing left
        if (held_) {
            changed_.wait_for(lock, retryInterval_, [&] { return stopping_ || !held_; });
            if (stopping_) { return; }   // a held write cannot land: never block the process's exit on it
        }
        Job job = std::move(pending_.front());
        pending_.pop_front();
        running_ = job.ticket;
        current_ = Job{job.ticket, job.kind, job.key, {}, job.fs, job.text, job.request};
        lock.unlock();

        const bool history = job.kind == Kind::historyAppend || job.kind == Kind::historyState;
        util::JsonDoc outcome;
        try {
            if (job.kind == Kind::save && removedScenes_.contains(job.key)) {
                outcome.setBool("ok", false);
                util::JsonDoc error;
                error.setInt("code", static_cast<int>(ErrorCode::invalidArgument));
                error.setString("message", "Scene no longer exists: " + job.key);
                outcome.setSubDoc("error", std::move(error));
            } else {
                outcome = history ? runHistory(job) : job.run();
            }
            if (job.kind == Kind::structural && outcome.getBool("ok")) {
                std::lock_guard<std::mutex> removed(mutex_);
                const auto delta = outcome.getSubDoc("result").getSubDoc("delta");
                for (const auto& id : delta.getStringArray("removedSceneIDs")) { removedScenes_.insert(id); }
                for (std::size_t i = 0; i < delta.arraySize("scenes"); ++i) {
                    removedScenes_.erase(delta.arrayItem("scenes", i).getString("sceneID"));   // a redo puts one back
                }
            }
        } catch (const std::exception& e) {   // the writer thread must outlive any one job
            outcome = util::JsonDoc{};
            outcome.setBool("ok", false);
            outcome.setString("message", e.what());
        }

        lock.lock();
        running_ = 0;
        current_.reset();
        if (!history && unreachable(outcome)) {
            const std::string reason = outcome.getSubDoc("error").getString("message");
            if (job.ticket != reportedFailure_) {   // a retry's repeated failure says nothing new
                reportedFailure_ = job.ticket;
                outcome.setInt64("ticket", job.ticket);
                outcome.setString("kind", kindName(static_cast<int>(job.kind)));
                if (job.kind == Kind::save) { outcome.setString("sceneID", job.key); }
                outcome.setBool("held", true);   // kept and retried: its success will follow
                outcomes_.push_back(std::move(outcome));
            }
            held_ = true;
            heldReason_ = reason;
            pending_.push_front(std::move(job));
            changed_.notify_all();
            continue;
        }
        if (!history) { held_ = false; }
        if (!history || !outcome.getBool("ok")) {
            outcome.setInt64("ticket", job.ticket);
            outcome.setString("kind", kindName(static_cast<int>(job.kind)));
            if (job.kind == Kind::save) { outcome.setString("sceneID", job.key); }
            if (history) {
                outcome.setString("file", job.key);
                // One failed history write per file is enough to report; an outage must not grow this without bound.
                std::erase_if(outcomes_, [&](const util::JsonDoc& d) {
                    return d.getString("kind") == "history" && d.getString("file") == job.key;
                });
            }
            outcomes_.push_back(std::move(outcome));
        }
        changed_.notify_all();
        if (!keptFile_.empty()) {   // T-0628: what landed leaves the kept file; the last to land removes it
            keptStale_ = true;
            lock.unlock();
            (void)writeKeptNow();
            lock.lock();
        }
    }
}

// ---- T-0628 (SP-315): what waits, kept on this computer ------------------------------------------------------------------

std::string WriteQueue::markOf(std::string_view text) {
    // FNV-1a and the length: it tells an outside change from none, it does not defend against a forged one.
    std::uint64_t h = 14695981039346656037ull;
    for (const char c : text) { h = (h ^ static_cast<unsigned char>(c)) * 1099511628211ull; }
    return std::to_string(text.size()) + ":" + std::to_string(h);
}

void WriteQueue::noteSceneOnDisk(const std::string& sceneID, std::string_view text) {
    auto mark = markOf(text);
    std::lock_guard<std::mutex> lock(mutex_);
    sceneMarks_[sceneID] = std::move(mark);
}

void WriteQueue::noteFileSize(const AbsolutePath& file, int64_t bytes) {
    std::lock_guard<std::mutex> lock(mutex_);
    fileSizes_[file] = bytes;
}

std::string WriteQueue::sceneMark(const std::string& sceneID) {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = sceneMarks_.find(sceneID);
    return it == sceneMarks_.end() ? std::string{} : it->second;
}

void WriteQueue::clearSceneMarks() {
    std::lock_guard<std::mutex> lock(mutex_);
    sceneMarks_.clear();
}

bool WriteQueue::keeping() {
    std::lock_guard<std::mutex> lock(mutex_);
    return !keptFile_.empty();
}

void WriteQueue::forgetKeptConflicts() {
    std::lock_guard<std::mutex> lock(mutex_);
    keptConflicts_.clear();
}

void WriteQueue::retryNow() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        held_ = false;
    }
    changed_.notify_all();
}

int64_t WriteQueue::keptCountLocked() const {
    const auto writing = [](const Job& j) { return j.kind == Kind::save || j.kind == Kind::structural; };
    return std::ranges::count_if(pending_, writing) + (current_ && writing(*current_) ? 1 : 0);
}

util::JsonDoc WriteQueue::keptLocked() const {
    util::JsonDoc doc;
    const auto relative = [&](const std::string& path) {
        return std::filesystem::path(path).lexically_relative(keptRoot_).generic_string();
    };
    const auto add = [&](const Job& j) {
        const bool history = j.kind == Kind::historyAppend || j.kind == Kind::historyState;
        if (j.kind == Kind::historyAppend && j.text.empty()) { return; }
        if (j.kind == Kind::save && removedScenes_.contains(j.key)) { return; }
        util::JsonDoc d;
        d.setString("kind", history ? (j.kind == Kind::historyAppend ? "historyAppend" : "historyState") : kindName(static_cast<int>(j.kind)));
        if (history) {
            d.setString("path", relative(j.key));
            d.setString("text", j.text);
        } else if (auto request = util::parseJson(j.request); request.ok()) {
            d.setSubDoc("request", std::move(request.value()));
        }
        doc.appendToArray("jobs", std::move(d));
    };
    for (const auto& [path, lines] : unwritten_) {   // older than anything that waits
        if (!lines.empty()) { add(Job{0, Kind::historyAppend, path, {}, nullptr, lines, {}}); }
    }
    if (current_) { add(*current_); }
    for (const auto& j : pending_) { add(j); }
    for (const auto& [id, mark] : sceneMarks_) {
        util::JsonDoc d;
        d.setString("sceneID", id);
        d.setString("mark", mark);
        doc.appendToArray("scenes", std::move(d));
    }
    for (const auto& [path, bytes] : fileSizes_) {
        util::JsonDoc d;
        d.setString("path", relative(path));
        d.setInt64("bytes", bytes);
        doc.appendToArray("files", std::move(d));
    }
    return doc;
}

Result<void> WriteQueue::writeKept(const AbsolutePath& file, util::JsonDoc doc, const std::vector<KeptText>& conflicts) {
    std::error_code ec;
    if (doc.arraySize("jobs") == 0 && conflicts.empty()) {
        std::filesystem::remove(file, ec);
        return Result<void>::success();
    }
    doc.setString("schema", "scrivi.keptWrites.v1");
    for (const auto& c : conflicts) {
        util::JsonDoc d;
        d.setString("sceneID", c.sceneID);
        d.setString("title", c.title);
        d.setString("text", c.text);
        doc.appendToArray("conflicts", std::move(d));
    }
    std::filesystem::create_directories(std::filesystem::path(file).parent_path(), ec);
    return util::atomicWriteTextFile(file, doc.dump(-1));
}

Result<void> WriteQueue::writeKeptNow() {
    std::lock_guard<std::mutex> order(keptMutex_);
    std::unique_lock<std::mutex> lock(mutex_);
    if (keptFile_.empty()) { return Result<void>::success(); }
    const AbsolutePath file = keptFile_;
    const auto conflicts = keptConflicts_;
    auto doc = keptLocked();
    keptStale_ = false;
    if (keptCountLocked() == 0) {   // everything the writer was promised has landed: history alone is not kept
        doc = util::JsonDoc{};
        keptFile_.clear();
        keptConflicts_.clear();
    }
    lock.unlock();
    return writeKept(file, std::move(doc), conflicts);
}

Result<int64_t> WriteQueue::keepIn(const AbsolutePath& file, const AbsolutePath& root) {
    std::vector<KeptText> earlier;
    if (!keeping()) {
        // ⛔ Never write over writing kept before: its conflicts stay, and jobs that were never replayed become some.
        std::ifstream in(file, std::ios::binary);
        std::stringstream text;
        if (in) { text << in.rdbuf(); }
        if (auto doc = util::parseJson(text.str()); in && doc.ok() && doc.value().isObject()) {
            for (std::size_t i = 0; i < doc.value().arraySize("conflicts"); ++i) {
                const auto c = doc.value().arrayItem("conflicts", i);
                earlier.push_back({c.getString("sceneID"), c.getString("title"), c.getString("text")});
            }
            for (std::size_t i = 0; i < doc.value().arraySize("jobs"); ++i) {
                const auto j = doc.value().arrayItem("jobs", i);
                if (j.getString("kind") != "save") { continue; }
                const auto r = j.getSubDoc("request");
                earlier.push_back({r.getString("sceneID"), {}, r.getString("markdown")});
            }
        }
    }
    int64_t count = 0;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        count = keptCountLocked();
        if (count == 0) { return Result<int64_t>::success(0); }
        if (keptFile_.empty()) { keptConflicts_ = std::move(earlier); }
        keptFile_ = file;
        keptRoot_ = root;
    }
    if (auto r = writeKeptNow(); !r.ok()) {
        std::lock_guard<std::mutex> lock(mutex_);
        keptFile_.clear();
        return Result<int64_t>::failure(r.error());
    }
    return Result<int64_t>::success(count);
}

}  // namespace scrivi::abi
