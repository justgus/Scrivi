#include "scrivi/scrivi.h"

#include "scrivi/ScriviCore.hpp"
#include "scrivi/Requests.hpp"
#include "scrivi/Results.hpp"
#include "scrivi/Services.hpp"
#include "git/SystemGitProvider.hpp"
#include "markdown/MarkdownAnalyzer.hpp"
#include "markdown/Editing.hpp"
#include "markdown/MarkdownText.hpp"
#include "markdown/ReaderText.hpp"
#include "platform/AppSupportLayout.hpp"
#include "platform/LocalFileSystem.hpp"
#include "platform/SystemUUIDProvider.hpp"
#include "project_package/ProjectArchive.hpp"
#include "schemas/ProjectJson.hpp"
#if defined(SCRIVI_HAS_ENCRYPTED_SECURE_STORE)
#include "platform/EncryptedFileSecureStore.hpp"
#endif
#if defined(SCRIVI_HAS_KEYCHAIN_SECURE_STORE)
#include "platform/KeychainSecureStore.hpp"
#endif
#include "schemas/RepairIssueJson.hpp"
#include "schemas/SceneMetaJson.hpp"   // T-0549 — patch re-reads the one changed sidecar
#include "schemas/ObjectJson.hpp"
#include "objects/ObjectIndex.hpp"
#include "objects/ObjectStore.hpp"
#include "objects/RelationTypes.hpp"
#include "objects/RelationshipStore.hpp"
#include "worlds/WorldStore.hpp"
#include "objects/EndpointResolver.hpp"
#include "schemas/WorldJson.hpp"
#include "identity/AuthorStore.hpp"
#include "history/BufferStore.hpp"
#include "history/CaptureSession.hpp"
#include "history/HistoryService.hpp"
#include "history/HistoryStore.hpp"
#include "manuscript/FragmentCutter.hpp"
#include "manuscript/ProjectIndex.hpp"
#include "manuscript/ManuscriptOrderResolver.hpp"
#include "manuscript/ManuscriptExport.hpp"
#include "manuscript/ManuscriptDocx.hpp"
#include "manuscript/ManuscriptEpub.hpp"
#include "manuscript/ManuscriptScrivener.hpp"
#include "manuscript/ManuscriptImport.hpp"
#include "manuscript/ChapterRenamer.hpp"
#include "domain/Slug.hpp"
#include "manuscript/FragmentExtractor.hpp"
#include "manuscript/FragmentPaster.hpp"
#include "manuscript/RangeOperations.hpp"
#include "workspace/WorkspaceStateService.hpp"
#include "util/PositionClusters.hpp"
#include "util/AtomicWrite.hpp"
#include "util/PathUtils.hpp"
#include "util/ReadThroughCache.hpp"
#include "util/Json.hpp"
#include "util/Hash.hpp"
#include "public_api/ProjectLock.hpp"

#include <chrono>
#include <algorithm>
#include <array>
#include <tuple>
#include <thread>
#include <atomic>
#include <cstdlib>
#include <cctype>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <memory>
#include <mutex>
#include <optional>
#include <sstream>
#include <string>
#include "assets/AssetStore.hpp"
#include "keep/ArtworkGlyph.hpp"
#include "keep/ArtworkStore.hpp"
#include "hall/HallStore.hpp"
#include "hall/HallTree.hpp"
#include "arcade/ArcadeArrangement.hpp"
#include "arcade/ArcadeCollections.hpp"
#include "arcade/ArcadeDocuments.hpp"
#include "arcade/ArcadeMarks.hpp"
#include "arcade/ArcadeSky.hpp"
#include "arcade/GroupGeometry.hpp"
#include "arcade/CollectionPackage.hpp"
#include "keep/FolioConstruction.hpp"
#include "keep/KeepGround.hpp"
#include "keep/KeepWeave.hpp"
#include "keep/KeepOrganize.hpp"
#include "keep/KeepStore.hpp"
#include "keep/ProjectSummary.hpp"
#include "keep/KeepTunables.hpp"
#include "trunk/Search.hpp"
#include "trunk/TrunkGround.hpp"
#include "trunk/Discover.hpp"
#include "domain/TextStats.hpp"
#include "trunk/Begin.hpp"
#include "trunk/Follow.hpp"
#include "trunk/Mosaic.hpp"

#include <map>
#include <set>
#include <unordered_map>
#include <unordered_set>

// ---------------------------------------------------------------------------
// Service implementations
// ---------------------------------------------------------------------------

namespace {

struct PrototypeClock final : public scrivi::Clock {
    scrivi::ISO8601Timestamp nowUTC() override {
        auto now = std::chrono::system_clock::now();
        auto tt  = std::chrono::system_clock::to_time_t(now);
        std::tm tm{};
#if defined(_WIN32)
        gmtime_s(&tm, &tt);
#else
        gmtime_r(&tt, &tm);
#endif
        std::ostringstream ss;
        ss << std::put_time(&tm, "%Y-%m-%dT%H:%M:%SZ");
        return ss.str();
    }
};

struct PrototypeSecureStore final : public scrivi::SecureStore {
    std::unordered_map<std::string, scrivi::SecretBytes> store_;

    scrivi::Result<bool> containsSecret(std::string_view key) override {
        return scrivi::Result<bool>::success(store_.contains(std::string(key)));
    }
    scrivi::Result<void> putSecret(
            std::string_view key, const scrivi::SecretBytes& value) override {
        store_[std::string(key)] = value;
        return scrivi::Result<void>::success();
    }
    scrivi::Result<scrivi::SecretBytes> getSecret(std::string_view key) override {
        auto it = store_.find(std::string(key));
        if (it == store_.end())
            return scrivi::Result<scrivi::SecretBytes>::failure(
                {scrivi::ErrorCode::secureStoreError, "key not found"});
        return scrivi::Result<scrivi::SecretBytes>::success(it->second);
    }
};

// ---------------------------------------------------------------------------
// Singleton core — created once, lives for the process lifetime.
// ---------------------------------------------------------------------------

// Selects the persistent SecureStore where one is available (Linux/POSIX:
// EncryptedFileSecureStore under <appSupportRoot>/secure, so the local identity
// survives process restart — SP-059 / AC4; Apple: the Keychain — [I-0216]).
// Platforms without a persistent store wired here fall back to the in-memory
// PrototypeSecureStore.
static std::unique_ptr<scrivi::SecureStore> makeSecureStore() {
#if defined(SCRIVI_HAS_KEYCHAIN_SECURE_STORE)
    // ⚠️ [I-0216] — Apple minted a NEW identity every launch until this: it fell
    // through to the in-memory store below. ✅ The production service name; tests
    // construct their own store with a different one and never reach this.
    return std::make_unique<scrivi::platform::KeychainSecureStore>();
#endif
#if defined(SCRIVI_HAS_ENCRYPTED_SECURE_STORE)
    auto rootR = scrivi::util::platformDefault();
    if (rootR.ok()) {
        const std::string secureDir =
            (std::filesystem::path{rootR.value()} / "secure").string();
        return std::make_unique<scrivi::platform::EncryptedFileSecureStore>(secureDir);
    }
    // If the app-support root can't be resolved, degrade to in-memory rather
    // than failing construction — identity simply won't persist this run.
#endif
    return std::make_unique<PrototypeSecureStore>();
}

// EP-039 AC1 (SP-131 T-0514) — the ABI's SceneLocator.
//
// ⚠️ Defined here but IMPLEMENTED below `projectIndexRegistry()`, because it reads that
// registry. ✅ Stateless and shared: it holds no index of its own, it only ASKS the
// registry, so one instance serves every project.
//
// ⚠️ It is a HINT SOURCE. Returning std::nullopt means "no hint" and sends the caller to
// a real traversal — ⚠️ it NEVER means "no such scene" (AC5a, I-0183).
class RegistrySceneLocator final : public scrivi::SceneLocator {
public:
    // ✅ [I-0342]: the filesystem an index is BUILT through — the ABI's own by default. `scrivi_open_project` gives its open
    // a locator over the open's read-through cache, so an index the open's passes ask for is built from what the open has
    // already read (the relationship repair built it from disk: 2 of every 3 sidecar reads, ~31 s over the share).
    explicit RegistrySceneLocator(scrivi::FileSystem* buildThrough = nullptr) : buildThrough_(buildThrough) {}
    std::optional<scrivi::RelativePath> locateSceneMeta(
        const scrivi::AbsolutePath& projectRoot, const scrivi::SceneID& sceneID) override;
    std::optional<SceneHint> locateScene(
        const scrivi::AbsolutePath& projectRoot, const scrivi::SceneID& sceneID) override;
    std::optional<SceneTitles> listSceneTitles(const scrivi::AbsolutePath& projectRoot) override;

private:
    scrivi::CoreServices buildServices() const;   // abiServices(), no locator, through `buildThrough_` when set
    scrivi::FileSystem* buildThrough_ = nullptr;
};

static RegistrySceneLocator& registrySceneLocator() {
    static RegistrySceneLocator& l = *new RegistrySceneLocator();   // [I-0359]: never destroyed — a queued write may outlive main
    return l;
}

struct CoreSingleton {
    scrivi::platform::LocalFileSystem    fileSystem;
    scrivi::platform::SystemUUIDProvider uuidProvider;
    PrototypeClock                       clock;
    std::unique_ptr<scrivi::SecureStore> secureStore;
    scrivi::git::SystemGitProvider       gitProvider;
    std::unique_ptr<scrivi::ScriviCore>  core;

    CoreSingleton() : secureStore(makeSecureStore()) {
        scrivi::CoreServices svc;
        svc.fileSystem   = &fileSystem;
        svc.uuidProvider = &uuidProvider;
        svc.secureStore  = secureStore.get();
        svc.clock        = &clock;
        svc.gitProvider  = &gitProvider;
        svc.logger       = nullptr;
        svc.sceneLocator = &registrySceneLocator();
        core = std::make_unique<scrivi::ScriviCore>(svc);
    }
};

CoreSingleton& singleton() {
    static CoreSingleton& s = *new CoreSingleton();   // [I-0359]: never destroyed — a queued write may outlive main
    return s;
}

scrivi::ScriviCore& core() {
    return *singleton().core;
}

// Build a CoreServices view over the singleton for primitives that are constructed
// directly at the ABI boundary (e.g. FragmentExtractor, EP-029) rather than routed
// through a ScriviCore facade method. Mirrors the wiring in CoreSingleton's constructor.
scrivi::CoreServices abiServices() {
    auto& s = singleton();
    scrivi::CoreServices svc;
    svc.fileSystem   = &s.fileSystem;
    svc.uuidProvider = &s.uuidProvider;
    svc.secureStore  = s.secureStore.get();
    svc.clock        = &s.clock;
    svc.gitProvider  = &s.gitProvider;
    svc.logger       = nullptr;
    svc.sceneLocator = &registrySceneLocator();
    return svc;
}

// The current call's project context (SP-173 / I-0285, D1 + D2 — `ProjectLock.hpp`). Every project call reports the project's
// REVISION, and any lock wait, without each endpoint passing it on.
static void addProjectCallFields(scrivi::util::JsonDoc& root) {
    const scrivi::abi::ProjectCallContext* call = scrivi::abi::currentProjectCall();
    if (call == nullptr) { return; }
    root.setInt64("revision", call->revision);
    // Q1 (exclusive lock): the wait is MEASURED, not assumed. Only a wait of 1 ms or more is reported.
    if (call->lockWaitMs > 0) { root.setInt64("lockWaitMs", call->lockWaitMs); }
    // [SP-188] AC11 / EP-052 inventory: what this call was, how long it ran (from the lock to the envelope) and how many
    // file operations it made on its own thread. Names and counts only.
    scrivi::util::JsonDoc trace;
    trace.setString("endpoint", call->endpoint);
    trace.setString("project", call->project);
    trace.setInt64("ms", std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - call->started).count());
    trace.setInt64("fileOps", scrivi::util::fileOperationsOnThisThread() - call->fileOpsAtStart);
    root.setSubDoc("trace", std::move(trace));
}

// ---------------------------------------------------------------------------
// JSON envelope helpers
// ---------------------------------------------------------------------------

static std::string errorEnvelope(const scrivi::Error& e) {
    scrivi::util::JsonDoc err;
    err.setInt("code",    static_cast<int>(e.code));
    err.setString("message", e.message);
    // `detail` carries a machine-readable discriminator when the code alone is
    // too coarse — e.g. "duplicateEdge" (SP-096 §5.3), where the caller must
    // distinguish "already related" from other invalidArgument rejections.
    // Emitted only when set, so existing envelopes are byte-identical.
    if (!e.detail.empty()) { err.setString("detail", e.detail); }
    if (!e.path.empty())   { err.setString("path",   e.path); }
    scrivi::util::JsonDoc root;
    root.setBool("ok",    false);
    root.setSubDoc("error", std::move(err));
    addProjectCallFields(root);
    return root.dump();
}

static std::string okEnvelope(scrivi::util::JsonDoc result) {
    scrivi::util::JsonDoc root;
    root.setBool("ok", true);
    root.setSubDoc("result", std::move(result));
    addProjectCallFields(root);
    return root.dump();
}

static const char* heap(std::string s) {
    char* p = static_cast<char*>(std::malloc(s.size() + 1));
    std::memcpy(p, s.data(), s.size() + 1);
    return p;
}

static const char* S(const char* p) { return p ? p : ""; }

// Error envelope from a raw code+message (for ABI-layer errors that don't
// originate from a scrivi::Result — e.g. "history not open").
static std::string errorEnvelope(scrivi::ErrorCode code, std::string_view message) {
    scrivi::util::JsonDoc err;
    err.setInt("code",    static_cast<int>(code));
    err.setString("message", message);
    scrivi::util::JsonDoc root;
    root.setBool("ok", false);
    root.setSubDoc("error", std::move(err));
    addProjectCallFields(root);
    return root.dump();
}

// I-0191 / AC3: NULL is NOT a valid value for a REQUIRED path parameter.
//
// `S()` maps NULL to "" — that is the documented ABI contract (scrivi.h:20) and
// is correct for the many genuinely optional parameters where "" means "not
// set" (afterSceneID, kindOrNull, fragmentJson, ...). It is WRONG for a required
// path: an empty root is relative, so it resolves against the process working
// directory and the core would create its tree in the CWD while reporting
// success. That is how junk app-support directories landed in the repo root.
//
// `requiredPathError` returns a populated envelope when `p` is unusable, or an
// empty string when it is fine. Deliberately NOT folded into `S()`: silently
// rejecting NULL everywhere would break the optional parameters above.
static std::string requiredPathError(const char* p, const char* name) {
    if (p == nullptr) {
        return errorEnvelope(scrivi::ErrorCode::invalidArgument,
                             std::string(name) + " must not be NULL");
    }
    if (*p == '\0') {
        return errorEnvelope(scrivi::ErrorCode::invalidArgument,
                             std::string(name) + " must not be empty");
    }
    if (scrivi::util::containsControlCharacter(p)) {
        return errorEnvelope(scrivi::ErrorCode::invalidArgument,
                             std::string(name) + " contains unprintable "
                             "characters; this usually means an uninitialised "
                             "or dangling string crossed the C ABI");
    }
    return {};
}

// Guard for the entry points that take an appSupportRoot. Returns a heap error
// envelope to hand straight back to the caller, or nullptr when the root is OK.
#define SCRIVI_REQUIRE_PATH(p, name)                                   \
    do {                                                               \
        std::string _e = requiredPathError((p), (name));               \
        if (!_e.empty()) { return heap(_e); }                          \
    } while (0)

// Exception firewall for the C ABI boundary. A C++ exception must NEVER cross the
// plain-C boundary — doing so calls std::terminate and kills the host app (I-0065:
// a mismatched/stale history diff threw std::length_error out of scrivi_history_open
// and crashed the macOS app before the Swift best-effort catch could run). `guarded`
// runs `fn` (which returns a heap()'d envelope) inside try/catch and converts any
// escape into a heap()'d internalError envelope, so every wrapped endpoint always
// returns a well-formed `{"ok":false,...}` string the caller can handle.
template <typename Fn>
static const char* guarded(Fn&& fn) {
    try {
        return fn();
    } catch (const std::exception& e) {
        return heap(errorEnvelope(scrivi::ErrorCode::internalError,
                                  std::string("unhandled exception: ") + e.what()));
    } catch (...) {
        return heap(errorEnvelope(scrivi::ErrorCode::internalError,
                                  "unhandled non-standard exception"));
    }
}

// D1 + D2 (SP-173 / I-0285): every project endpoint opens with `SCRIVI_PROJECT_READ` or `SCRIVI_PROJECT_WRITE` — see
// `ProjectLock.hpp`; `scripts/check-abi-project-guards.sh` (ctest) fails if one does not.
// SP-173 (I-0285 AC3): how many files the core reads AT ONCE when it reads many (scene texts; the open's sidecars). On a
// network share the cost is per-file latency, so readers divide it.
// ✅ [I-0343] 8 → 64. Measured 2026-11-02, the Linux VM over SMB, dumas's 1,176 scene texts (page cache dropped): 8 readers
// 5,485 ms · 16 2,346 · 32 927 · 64 266. The platforms ask for texts 64 at a time, so each batch is about one round trip.
static constexpr std::size_t kParallelReaders = 64;

// EP-052 [SP-195] Q1 (a): a file endpoint behind a held write queue fails at once, rather than hang the window.
static const char* heldQueueEnvelope(const char* root) {
    const auto state = scrivi::abi::projectLockEntry(root).queue.state();
    return heap(errorEnvelope(scrivi::Error{scrivi::ErrorCode::ioError,
        "the project's earlier writes have not landed yet: " + state.reason, "", "writeQueueHeld"}));
}

#define SCRIVI_PROJECT_READ(root)  scrivi::abi::ProjectCallGuard scriviProjectGuard_((root), scrivi::abi::ProjectCallGuard::Kind::read, __func__); \
    if (scriviProjectGuard_.refusedBehindHeldQueue()) return heldQueueEnvelope(root)
#define SCRIVI_PROJECT_WRITE(root) scrivi::abi::ProjectCallGuard scriviProjectGuard_((root), scrivi::abi::ProjectCallGuard::Kind::write, __func__); \
    if (scriviProjectGuard_.refusedBehindHeldQueue()) return heldQueueEnvelope(root)
// EP-052 (T-0623): an endpoint that touches no file takes only the memory lock, so it never waits for one that does.
#define SCRIVI_PROJECT_MEMORY_READ(root)  scrivi::abi::ProjectCallGuard scriviProjectGuard_((root), scrivi::abi::ProjectCallGuard::Kind::memoryRead, __func__)
#define SCRIVI_PROJECT_MEMORY_WRITE(root) scrivi::abi::ProjectCallGuard scriviProjectGuard_((root), scrivi::abi::ProjectCallGuard::Kind::memoryWrite, __func__)
// EP-052 (T-0624): an endpoint that WAITS for the project's write queue holds no lock while it waits.
#define SCRIVI_PROJECT_UNLOCKED(root) scrivi::abi::ProjectCallGuard scriviProjectGuard_((root), scrivi::abi::ProjectCallGuard::Kind::unlocked, __func__)

// ---------------------------------------------------------------------------
// Undo/Redo history registry (EP-019 SP-052 — T-0202)
// ---------------------------------------------------------------------------
// One HistoryStore (owning a HistoryService + on-disk persistence, SP-054) per
// open project, keyed by projectRootPath. Opened by scrivi_history_open,
// discarded by scrivi_history_close. Guarded by a mutex because ScriviEngine may
// call from arbitrary Swift threads.

struct HistoryRegistry {
    std::mutex mutex;
    std::unordered_map<std::string, std::unique_ptr<scrivi::history::HistoryStore>> byRoot;
    // SP-177 (EP-026 S1): the capture rules' state, one per open history — opened and closed with it.
    std::unordered_map<std::string, scrivi::history::CaptureSession> capture;
};

static HistoryRegistry& historyRegistry() {
    static HistoryRegistry& r = *new HistoryRegistry();   // [I-0359]: never destroyed — a queued write may outlive main
    return r;
}

// ---------------------------------------------------------------------------
// Project index registry (EP-039 AC1-AC3, AC5 — SP-131 T-0511)
// ---------------------------------------------------------------------------
// One ProjectIndex per OPEN PROJECT, keyed by projectRootPath. ⚠️ DELIBERATELY
// MIRRORS HistoryRegistry above rather than inventing a second session
// mechanism — same shape, same mutex, same reason for the mutex.
//
// ⚠️ WHY A REGISTRY AND NOT A ScriviCore MEMBER. `core()` builds a ScriviCore
// per call (`abiServices()`), so an index held as a member would be constructed
// and destroyed inside a single endpoint call — ✅ strictly SLOWER than the
// traversal it replaces. The index must outlive the call, and a project-keyed
// registry is what AC5's "per open project" scope ruling asks for.
//
// ⚠️ WHY KEYED BY PROJECT AND NOT PROCESS-WIDE. A sceneID is unique WITHIN a
// package, so one process-wide map would need every key re-qualified by root.
// ✅ EP-018 R3 already opens a given project once regardless of window count.
//
// ⚠️ Guarded by a mutex because ScriviEngine may call from arbitrary Swift
// threads — the same reason HistoryRegistry carries one.
//
// ⚠️ THE INDEX IS DERIVED AND DISPOSABLE. Any doubt ⇒ erase the entry; the next
// query rebuilds from disk (AC5b). ⚠️ An index update NEVER fails a write
// (AC5c) — a derived accelerator must not be able to block a real user edit.

struct ProjectIndexRegistry {
    std::mutex mutex;
    std::unordered_map<std::string, std::unique_ptr<scrivi::manuscript::ProjectIndex>> byRoot;
};

static ProjectIndexRegistry& projectIndexRegistry() {
    static ProjectIndexRegistry& r = *new ProjectIndexRegistry();   // [I-0359]: never destroyed — a queued write may outlive main
    return r;
}

// Drops a project's index. ✅ Dropping the WHOLE index rather than patching
// entries is AC5b's ruling: per-entry invalidation requires reasoning about
// which entries a partial write could have touched, ⚠️ and getting that wrong
// IS the silent-staleness failure mode. ✅ A rebuild is ONE traversal — the cost
// already paid once at open.
static void invalidateProjectIndex(const std::string& projectRootPath) {
    auto& reg = projectIndexRegistry();
    std::lock_guard<std::mutex> lock(reg.mutex);
    reg.byRoot.erase(projectRootPath);
    // [SP-245] Q3: the summary cache follows the index — dropped ⇒ stale, until the next build writes it fresh.
    scrivi::keep::markSummaryStale(*abiServices().fileSystem, projectRootPath);
}

// [SP-245] Q3: an index entering the registry rewrites the summary cache — exact totals when it knows every scene's count,
// else stale. Through the ABI's own file system, never an open's read-through cache.
static void syncSummaryFromIndex(const std::string& root, const scrivi::manuscript::ProjectIndex& index) {
    auto& fs = *abiServices().fileSystem;
    if (const auto totals = index.totals()) {
        scrivi::keep::writeSummaryCache(fs, root, *totals);
    } else {
        scrivi::keep::markSummaryStale(fs, root);
    }
}

// RAII invalidation for a mutating endpoint. ⚠️ DROPS THE INDEX ON BOTH SIDES OF
// THE WORK, and BOTH ARE LOAD-BEARING:
//
//   * BEFORE — so a write that fails PART-WAY cannot leave a confident index
//     describing a state that no longer exists.
//   * AFTER  — ⚠️ BECAUSE THE WORK ITSELF REPOPULATES THE CACHE. Nearly every
//     mutation calls `findSceneMetaPath` to locate its target, and that goes
//     through the locator, ✅ which REBUILDS the index FROM PRE-WRITE DISK
//     STATE. Invalidating only up front therefore leaves a freshly-built STALE
//     index behind the moment the write lands.
//
// ⚠️ THIS WAS A REAL DEFECT, NOT A HYPOTHETICAL: with before-only invalidation,
// `scrivi_set_scene_story_time` wrote correctly to disk and
// `scrivi_list_story_times` then reported `count:0` — ✅ caught by
// [EP-039] AC5b's test, which is why that test asserts through an INDEX-SERVED
// endpoint rather than through `openScene` (whose validate-on-use fallback
// silently repairs staleness and hides exactly this).
struct ProjectIndexInvalidation {
    std::string root;
    explicit ProjectIndexInvalidation(std::string r) : root(std::move(r)) {
        invalidateProjectIndex(root);
    }
    ~ProjectIndexInvalidation() { invalidateProjectIndex(root); }
    ProjectIndexInvalidation(const ProjectIndexInvalidation&)            = delete;
    ProjectIndexInvalidation& operator=(const ProjectIndexInvalidation&) = delete;
};

// T-0549 (SP-150) — ✅ PATCH-OR-DROP for a write that changes ONE scene's story
// time and nothing else.
//
// ⚠️ MEASURED REASON THIS EXISTS: a structural op costs ~50 filesystem calls, but
// the index rebuild it FORCES costs 866 on a 400-scene project (~17x the op) and
// SCALES with manuscript size while the op does not. ✅ On a warm local page cache
// that is invisible; ⚠️ on the user's USB rig every one of those reads is real.
// ✅ Figures from `StructuralOpIndexRebuildTests.cpp`.
//
// ⛔ THIS DOES NOT WEAKEN AC5b. The index is still dropped AFTER the write by
// default ([I-0329] removed the before-drop: see the constructor); the patch is attempted ONLY after the write has SUCCEEDED and
// ONLY with the sceneID the endpoint itself echoed back. ✅ ANY doubt drops the
// whole index:
//
//   ⚠️ the write failed              → drop (the guard's destructor runs as before)
//   ⚠️ no index cached right now     → drop (nothing to patch; next read builds)
//   ⚠️ the index does not know this scene → drop (it is already wrong about something)
//   ⚠️ the patch returns false       → drop
//
// ⚠️ THE ORDER MATTERS. `patchAfterWrite` must be called while the guard is STILL
// ALIVE, after the work's own locator lookups (which build the index if none was
// cached — from PRE-WRITE disk). ✅ This replaces that index's story-time entry with
// the written one and then CANCELS the destructor's drop. ⛔ Cancelling without patching would
// reintroduce exactly the `count:0` defect AC5b caught.
struct StoryTimePatchGuard {
    std::string root;
    bool        cancelled = false;

    // ⚠️ [I-0329] NO before-drop. It forced the write's own `findSceneMetaPath` to
    // REBUILD the whole index from disk on EVERY call (~1,175 reads on iCloud), and the
    // Timeline makes one call per later scene: ~1.4M reads, a 6-minute freeze. ✅ A
    // story-time write moves no file, so a WARM index locates the target correctly; the
    // written value is re-read by `patchAfterWrite`, and ANY failure still drops in the
    // destructor, so a part-way write never leaves a confident index behind.
    explicit StoryTimePatchGuard(std::string r) : root(std::move(r)) {}
    ~StoryTimePatchGuard() { if (!cancelled) { invalidateProjectIndex(root); } }

    StoryTimePatchGuard(const StoryTimePatchGuard&)            = delete;
    StoryTimePatchGuard& operator=(const StoryTimePatchGuard&) = delete;

    // ✅ Returns true when the cached index now holds the WRITTEN story time for
    // `sceneID` and the end-of-scope drop has been cancelled. ⚠️ False means
    // "dropped" -- correct, just not cheap.
    //
    // ⛔ THE VALUE IS RE-READ FROM THE SIDECAR, NEVER RECONSTRUCTED FROM THE
    // ENDPOINT'S ARGUMENTS. `setSceneStoryTime` PRESERVES fields the caller did not
    // supply -- `bandID`, `bandAssignedAt`, and `durationMs` when the request passes
    // 0 -- so rebuilding the value from the C arguments would write a story time the
    // disk does not hold. ✅ That is the `count:0` failure shape wearing different
    // clothes, and re-reading the ONE file that changed costs ONE read against the
    // 866 a full rebuild costs.
    bool patchAfterWrite(const scrivi::SceneID& sceneID) {
        auto services = abiServices();
        services.sceneLocator = nullptr;   // no recursion through the locator

        auto& reg = projectIndexRegistry();
        std::lock_guard<std::mutex> lock(reg.mutex);

        auto it = reg.byRoot.find(root);
        // ⚠️ NOT an error: no cached index simply means the next read builds a
        // FRESH one, which is already correct. ✅ Nothing to do, nothing to cancel.
        if (it == reg.byRoot.end() || !it->second || !it->second->valid()) {
            return false;
        }

        // ⚠️ The index's OWN record of where this scene lives. ⛔ If it does not know
        // the scene, it is already wrong about something -- drop, do not patch.
        const auto loc = it->second->findScene(sceneID);
        if (!loc) { return false; }

        const auto metaPath = scrivi::util::join(scrivi::AbsolutePath{root},
                                                 loc->metadataPath);
        auto textR = services.fileSystem->readTextFile(metaPath);
        if (!textR.ok()) { return false; }
        auto parsed = scrivi::schemas::parseSceneMeta(textR.value());
        if (!parsed.ok()) { return false; }

        if (!it->second->patchStoryTime(sceneID, parsed.value().storyTime)) {
            return false;
        }

        cancelled = true;
        return true;
    }
};

// T-0550 (SP-150) — ✅ PER-CHAPTER REBUILD for a write that changes manuscript ORDER
// or MEMBERSHIP.
//
// ⚠️ THE SAME PATCH-OR-DROP CONTRACT AS `StoryTimePatchGuard`, with a wider unit of
// work: the index is still dropped on BOTH sides by default, and the partial rebuild
// is attempted ONLY after the write SUCCEEDED, using the chapter ids the endpoint
// ITSELF reported. ✅ Every Class B result already carries them
// (`CreateSceneResult.chapterID`, `MergeChapterResult.survivorChapterID` +
// `mergedChapterID`, and so on), ⛔ so the affected scope is OBSERVED, not inferred.
//
// ⚠️ ANY doubt drops the whole index, exactly as before:
//   ⚠️ the write failed                 → drop
//   ⚠️ no index cached right now        → drop (nothing to update; next read builds)
//   ⚠️ the chapter listing fails        → drop
//   ⚠️ a re-read chapter will not parse → drop
//   ⚠️ a carried-over scene has no story-time entry → drop (already inconsistent)
//
// ⛔ THE CHAPTER LIST IS RE-OBSERVED ON EVERY CALL, never reused from the cached
// index — a Class B op can rename, add or remove a chapter folder, and manuscript
// order is FILESYSTEM-AUTHORITATIVE (EP-027 B3).
// ⛔ FOUR CLASS B ENDPOINTS DELIBERATELY STILL DROP THE WHOLE INDEX, AND THAT IS A
// RULING, NOT AN OVERSIGHT. `rebuildAfterWrite` needs the AFFECTED CHAPTER IDS from
// the write's own result. These do not report them (✅ [I-0297], SP-185, widened
// `scrivi_fragment_paste` and `scrivi_fragment_uncut_paste` to report theirs — the
// honest fix named below):
//
//   `scrivi_delete_scene`      — `DeleteSceneResult` carries sceneID + deleted only.
//   `scrivi_rename_scene`      — `RenameSceneResult` carries a path + title only.
//   `scrivi_rename_chapter`    — `RenameChapterResult` likewise.
//   `scrivi_fragment_cut`      — spans across arbitrary scenes; no chapter scope (neither platform calls it).
//   `scrivi_apply_repair`      — can move, add or remove anything, by design.
//
// ⚠️ THE TEMPTING WRONG FIX IS TO LOOK THE CHAPTER UP FROM THE CACHED INDEX BEFORE
// THE WRITE. ⛔ That is precisely the "reason about which entries the write could
// have touched" trap `invalidateProjectIndex` warns against: the answer would come
// from PRE-WRITE state, which is the same shape as the `count:0` defect AC5b caught.
// ✅ Widening those result structs is the honest fix, and it is a SEPARATE piece of
// work — the structs are public API and `fragment_*`/`apply_repair` genuinely have
// manuscript-wide scope.
//
// ✅ MEANWHILE THEY ARE CORRECT, just not cheap — which is the right default.
struct ChapterRebuildGuard {
    std::string root;
    bool        cancelled = false;

    // ⚠️ THE CONSTRUCTOR TAKES THE INDEX RATHER THAN MERELY ERASING IT.
    //
    // ⛔ MEASURED PROBLEM, FOUND BY PROBE NOT BY READING: the before-drop is
    // load-bearing for AC5b, but it also destroyed the very index the partial
    // rebuild needs. Every structural op therefore saw an EMPTY cache and fell back
    // to a full build — the fast path NEVER RAN on the op it was written for, while
    // the index-layer perf test still reported 13.7x. ✅ A change that looks right,
    // builds clean, and does nothing.
    //
    // ✅ TAKING IT IS EXACTLY AS SAFE AS ERASING IT: the registry is left with NO
    // index for this project either way, so any concurrent reader misses and
    // traverses, and a failure anywhere below simply drops `taken_` on scope exit.
    // ⚠️ The pre-write snapshot is used ONLY as a source of carried-over chapters,
    // and every chapter named by the write is RE-READ FROM POST-WRITE DISK.
    explicit ChapterRebuildGuard(std::string r) : root(std::move(r)) {
        auto& reg = projectIndexRegistry();
        std::lock_guard<std::mutex> lock(reg.mutex);
        auto it = reg.byRoot.find(root);
        if (it != reg.byRoot.end()) {
            taken_ = std::move(it->second);
            reg.byRoot.erase(it);
        }
        scrivi::keep::markSummaryStale(*abiServices().fileSystem, root);   // [SP-245] the manuscript is about to change
    }
    // ⚠️ `taken_` is destroyed with the guard, so a failure path needs no explicit
    // erase — the index is simply gone. ✅ The erase still runs for the case where
    // the WORK ITSELF repopulated the registry through the locator.
    ~ChapterRebuildGuard() { if (!cancelled) { invalidateProjectIndex(root); } }

    // ✅ [I-0297] (SP-185): the index this write took — the PRE-WRITE state, i.e. where the scenes ARE as the write begins,
    // which is exactly what a write needs to find what it touches. ⛔ Never what the write CHANGED (that is
    // `rebuildAfterWrite`'s, from the write's own report). nullptr when none was cached.
    [[nodiscard]] const scrivi::manuscript::ProjectIndex* taken() const {
        return taken_ && taken_->valid() ? taken_.get() : nullptr;
    }

private:
    std::unique_ptr<scrivi::manuscript::ProjectIndex> taken_;

public:

    ChapterRebuildGuard(const ChapterRebuildGuard&)            = delete;
    ChapterRebuildGuard& operator=(const ChapterRebuildGuard&) = delete;

    // ✅ Returns true when the cached index has been brought up to date for `changed`
    // and the end-of-scope drop has been cancelled. ⚠️ False means "dropped".
    bool rebuildAfterWrite(const std::vector<scrivi::ChapterID>& changed) {
        if (changed.empty()) { return false; }   // ⛔ unknown scope ⇒ drop

        auto services = abiServices();
        services.sceneLocator = nullptr;   // no recursion through the locator

        // ⚠️ No pre-write snapshot ⇒ nothing to carry over. ✅ Correct, just not
        // cheap: the drop stands and the next read builds a fresh index.
        if (!taken_ || !taken_->valid()) { return false; }

        if (!taken_->rebuildChapters(scrivi::AbsolutePath{root}, services, changed)) {
            return false;   // ⛔ `taken_` is discarded on scope exit; index dropped
        }

        auto& reg = projectIndexRegistry();
        std::lock_guard<std::mutex> lock(reg.mutex);
        syncSummaryFromIndex(root, *taken_);   // [SP-245]
        reg.byRoot.insert_or_assign(root, std::move(taken_));

        cancelled = true;
        return true;
    }
};

// Runs `fn` against a valid index for `projectRootPath`, building one if this
// project has none yet.
//
// ⚠️ THE FALLBACK IS THE WHOLE POINT (AC5a). If the index cannot be built, `fn`
// is NOT called and the caller performs a REAL TRAVERSAL. ⚠️ A build failure
// must NEVER become a negative answer — *absence is never deletion* (I-0183).
// ✅ Returns false when the caller must fall back.
template <typename Fn>
static bool withProjectIndex(const std::string& projectRootPath,
                             scrivi::CoreServices& services,
                             Fn&& fn) {
    auto& reg = projectIndexRegistry();
    std::lock_guard<std::mutex> lock(reg.mutex);

    auto it = reg.byRoot.find(projectRootPath);
    if (it == reg.byRoot.end()) {
        auto built = scrivi::manuscript::ProjectIndex::build(projectRootPath, services);
        if (!built.ok()) { return false; }   // ⚠️ caller traverses
        it = reg.byRoot.emplace(projectRootPath,
                 std::make_unique<scrivi::manuscript::ProjectIndex>(
                     std::move(built.value()))).first;
        syncSummaryFromIndex(projectRootPath, *it->second);   // [SP-245] a fresh build knows every scene's count
    }
    if (!it->second || !it->second->valid()) { return false; }

    fn(*it->second);
    return true;
}

scrivi::CoreServices RegistrySceneLocator::buildServices() const {
    auto services = abiServices();
    // ⚠️ Do NOT let the locator's own services carry a locator — that would recurse
    // through any core call made during a build.
    services.sceneLocator = nullptr;
    if (buildThrough_ != nullptr) { services.fileSystem = buildThrough_; }
    return services;
}

std::optional<scrivi::RelativePath> RegistrySceneLocator::locateSceneMeta(
    const scrivi::AbsolutePath& projectRoot, const scrivi::SceneID& sceneID) {
    std::optional<scrivi::RelativePath> out;
    auto services = buildServices();
    withProjectIndex(projectRoot, services, [&](const scrivi::manuscript::ProjectIndex& idx) {
        if (auto loc = idx.findScene(sceneID)) { out = loc->metadataPath; }
    });
    return out;   // ⚠️ nullopt ⇒ "no hint", NEVER "no such scene"
}

std::optional<scrivi::SceneLocator::SceneHint> RegistrySceneLocator::locateScene(
    const scrivi::AbsolutePath& projectRoot, const scrivi::SceneID& sceneID) {
    std::optional<SceneHint> out;
    auto services = buildServices();
    withProjectIndex(projectRoot, services, [&](const scrivi::manuscript::ProjectIndex& idx) {
        if (auto loc = idx.findScene(sceneID)) {
            out = SceneHint{loc->metadataPath, loc->contentPath};
        }
    });
    return out;
}

std::optional<scrivi::SceneLocator::SceneTitles> RegistrySceneLocator::listSceneTitles(
    const scrivi::AbsolutePath& projectRoot) {
    std::optional<SceneTitles> out;
    auto services = buildServices();
    withProjectIndex(projectRoot, services, [&](const scrivi::manuscript::ProjectIndex& idx) {
        out.emplace();
        out->reserve(idx.sceneCount());
        for (const auto& loc : idx.scenesInOrder()) { out->emplace_back(loc.sceneID.value, loc.title); }
    });
    return out;   // ⚠️ nullopt ⇒ "no hint" — the caller walks
}

// UTF-8-scalar-safe v7-style ID minter for history nodes/sessions. Kept local
// to the ABI layer so the shared UUIDProvider interface stays untouched; mirror
// of SystemUUIDProvider's format (<prefix>_<uuid-v7>).
static std::string mintHistoryID(std::string_view prefix) {
    // Reuse the process UUID provider via a throwaway SceneID mint, then swap
    // the prefix — cheaper than duplicating makeV7 and keeps one RNG path.
    static scrivi::platform::SystemUUIDProvider provider;
    const std::string raw = provider.newSceneID().value;      // "scene_<uuid>"
    const auto us = raw.find('_');
    const std::string uuid = (us == std::string::npos) ? raw : raw.substr(us + 1);
    return std::string(prefix) + "_" + uuid;
}

static std::string nowTimestamp() {
    static PrototypeClock clock;
    return clock.nowUTC();
}

static scrivi::history::EventKind eventKindFromStr(std::string_view s) {
    using K = scrivi::history::EventKind;
    if (s == "delete")  return K::Delete;
    if (s == "replace") return K::Replace;
    if (s == "paste")   return K::Paste;
    if (s == "cut")     return K::Cut;
    return K::Typing;   // default
}

// Appends the {sceneID,newText,cursorAfter} change (if any) to a "changes"
// array on `doc`, matching the multi-scene envelope shape (v1 emits at most one).
// SP-177: the UTF-16 offset of a UTF-8 byte offset into `text` — so a platform never converts (SP-177 Q2).
static std::int64_t utf16Offset(const std::string& text, std::int64_t byte) {
    std::int64_t units = 0;
    for (std::size_t i = 0; i < text.size() && static_cast<std::int64_t>(i) < byte;) {
        const auto c = static_cast<unsigned char>(text[i]);
        const std::size_t n = c < 0x80 ? 1 : (c >> 5) == 0x6 ? 2 : (c >> 4) == 0xE ? 3 : (c >> 3) == 0x1E ? 4 : 1;
        units += n == 4 ? 2 : 1;
        i += n;
    }
    return units;
}

static void appendStepChanges(scrivi::util::JsonDoc& doc,
                              const scrivi::history::StepResult& step) {
    auto append = [&](const std::string& sceneID, const std::string& newText, std::int64_t cursorAfter) {
        scrivi::util::JsonDoc c;
        c.setString("sceneID",    sceneID);
        c.setString("newText",    newText);
        c.setInt64("cursorAfter", cursorAfter);
        c.setInt64("cursorAfterUtf16", utf16Offset(newText, cursorAfter));   // SP-177 (additive)
        doc.appendToArray("changes", std::move(c));
    };
    if (step.change.has_value()) {
        append(step.change->sceneID, step.change->newText, step.change->cursorAfter);
    }
    // The rest of an edit group (I-0270), in the order the steps were taken.
    for (const auto& g : step.groupChanges) {
        append(g.sceneID, g.newText, g.cursorAfter);
    }
}

// Serializes a reversible structural step (T-0356 / AC6) into the undo/redo envelope:
// structuralInverse:{direction:"undo"|"redo", payload:{…}}. Present only when undo/redo
// stepped across a structural node; the app runs the inverse fragment op from the payload
// and reloads. The payload is re-parsed from its stored string form to a nested object
// (so the Swift decoder sees a real object, not a JSON-in-a-string). Absent otherwise.
static void appendStructuralInverse(scrivi::util::JsonDoc& doc,
                                    const scrivi::history::StepResult& step) {
    if (!step.crossedStructural) return;
    scrivi::util::JsonDoc si;
    si.setString("direction", step.structuralDirection);
    auto payloadR = scrivi::util::parseJson(step.structuralPayload);
    if (payloadR.ok()) {
        si.setSubDoc("payload", std::move(payloadR.value()));
    }
    doc.setSubDoc("structuralInverse", std::move(si));
}

// Serializes step.forkAhead into the undo/redo envelope (§7/§10 T2) when the
// pointer landed on a fork. Absent otherwise, so the Swift popover shows/dismisses
// purely on the field's presence.
static void appendFork(scrivi::util::JsonDoc& doc, const char* key,
                       const std::optional<scrivi::history::ForkAhead>& fork) {
    if (!fork.has_value()) return;
    scrivi::util::JsonDoc fa;
    fa.setString("nodeID", fork->nodeID);
    for (const auto& child : fork->children) {
        scrivi::util::JsonDoc c;
        c.setString("eventID",   child.eventID);
        c.setString("preview",   child.preview);
        c.setString("timestamp", child.timestamp);
        c.setBool("isPrimary",   child.isPrimary);
        c.setString("sceneID",   child.sceneID);
        c.setInt64("changeOffsetUtf8", static_cast<int64_t>(child.changeOffsetUtf8));
        fa.appendToArray("children", std::move(c));
    }
    doc.setSubDoc(key, std::move(fa));
}

static void appendForkAhead(scrivi::util::JsonDoc& doc,
                            const scrivi::history::StepResult& step) {
    appendFork(doc, "forkAhead", step.forkAhead);
}

static scrivi::RepairActionKind repairKindFromStr(std::string_view s) {
    using K = scrivi::RepairActionKind;
    if (s == "relinkToFile")             return K::relinkToFile;
    if (s == "createEmptyContentFile")   return K::createEmptyContentFile;
    if (s == "markMissing")              return K::markMissing;
    if (s == "removeFromProject")        return K::removeFromProject;
    if (s == "moveToInbox")              return K::moveToInbox;
    if (s == "reloadExternalVersion")    return K::reloadExternalVersion;
    if (s == "regenerateMetadata")       return K::regenerateMetadata;
    if (s == "importAsNewScene")         return K::importAsNewScene;
    if (s == "attachToExistingScene")    return K::attachToExistingScene;
    if (s == "restoreFromSnapshot")      return K::restoreFromSnapshot;
    if (s == "keepCurrentVersion")       return K::keepCurrentVersion;
    if (s == "saveCurrentVersionAsCopy") return K::saveCurrentVersionAsCopy;
    if (s == "ignore")                   return K::ignore;
    if (s == "deleteAfterConfirmation")  return K::deleteAfterConfirmation;
    if (s == "openReadOnly")             return K::openReadOnly;
    if (s == "cancelOpen")              return K::cancelOpen;
    return K::none;
}

static std::string_view repairKindToStr(scrivi::RepairActionKind k) {
    using K = scrivi::RepairActionKind;
    switch (k) {
        case K::relinkToFile:             return "relinkToFile";
        case K::createEmptyContentFile:   return "createEmptyContentFile";
        case K::markMissing:              return "markMissing";
        case K::removeFromProject:        return "removeFromProject";
        case K::moveToInbox:              return "moveToInbox";
        case K::reloadExternalVersion:    return "reloadExternalVersion";
        case K::regenerateMetadata:       return "regenerateMetadata";
        case K::importAsNewScene:         return "importAsNewScene";
        case K::attachToExistingScene:    return "attachToExistingScene";
        case K::restoreFromSnapshot:      return "restoreFromSnapshot";
        case K::keepCurrentVersion:       return "keepCurrentVersion";
        case K::saveCurrentVersionAsCopy: return "saveCurrentVersionAsCopy";
        case K::ignore:                   return "ignore";
        case K::deleteAfterConfirmation:  return "deleteAfterConfirmation";
        case K::openReadOnly:             return "openReadOnly";
        case K::cancelOpen:               return "cancelOpen";
        case K::none:                     return "none";
    }
    return "none";
}

// Parses a boundary kind string. Returns nullopt for anything unrecognised.
//
// This used to default to `character`, which silently mis-dispatched every
// unknown string. With 11 kinds at the boundary (SP-095) that default would
// quietly create a character whenever a caller sent a typo or a retired kind
// such as "timeline", so unknown input is now an error envelope instead.
//
// Delegates to objectKindFromName rather than repeating the kind list: SP-098's
// `source` (T-0406) was added to the enum and to every other dispatch site, and
// this second copy silently rejected it — a duplicated list is a list that goes
// out of sync.
static std::optional<scrivi::ObjectKind> objectKindFromStr(std::string_view s) {
    return scrivi::objectKindFromName(s);
}

static scrivi::Error unknownObjectKindError(std::string_view s) {
    return {.code = scrivi::ErrorCode::invalidArgument,
            .message = "unknown object kind: '" + std::string(s) + "'"};
}

} // anonymous namespace

// ---------------------------------------------------------------------------
// C API implementation
// ---------------------------------------------------------------------------

extern "C" {

void scrivi_free(const char* json) {
    std::free(const_cast<char*>(json));
}

const char* scrivi_ensure_local_identity(
    const char* displayName,
    const char* appSupportRoot)
{
    scrivi::EnsureIdentityRequest req;
    req.requestedDisplayName = S(displayName);
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    req.appSupportRoot       = S(appSupportRoot);

    auto r = core().ensureLocalIdentity(req);
    if (!r.ok()) return heap(errorEnvelope(r.error()));

    const auto& v = r.value();
    scrivi::util::JsonDoc doc;
    doc.setString("identityID",       v.identityID.value);
    doc.setString("defaultPersonaID", v.defaultPersonaID.value);
    doc.setString("displayName",      v.displayName);
    doc.setBool("createdNewIdentity", v.createdNewIdentity);
    scrivi::identity::rememberIdentityName(v.displayName);   // SP-209 Q1: the name every early package credits
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_create_project(
    const char* projectRootPath,
    const char* appSupportRoot,
    const char* title,
    const char* slug,
    const char* identityID,
    const char* personaID,
    const char* displayName)
{
    SCRIVI_PROJECT_WRITE(projectRootPath);
    scrivi::CreateProjectRequest req;
    req.projectRootPath = S(projectRootPath);
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    req.appSupportRoot  = S(appSupportRoot);
    req.title           = S(title);
    req.slug            = S(slug);
    req.author = {
        scrivi::IdentityID{S(identityID)},
        scrivi::PersonaID {S(personaID)},
        S(displayName)
    };

    auto r = core().createProject(req);
    if (!r.ok()) return heap(errorEnvelope(r.error()));

    const auto& v = r.value();
    scrivi::util::JsonDoc scene;
    scene.setString("sceneID",      v.firstSceneID.value);
    scene.setString("metadataPath", v.firstSceneMetadataPath);
    scene.setString("contentPath",  v.firstSceneContentPath);
    scrivi::util::JsonDoc doc;
    doc.setString("projectID", v.project.projectID.value);
    doc.setSubDoc("firstScene", std::move(scene));
    return heap(okEnvelope(std::move(doc)));
}

// EP-058 (SP-209): {authors:[{personaID, displayName, unnamed}], writingAs?, authorPrompt} — `authors` is OMITTED when empty.
static void appendAuthorsView(scrivi::util::JsonDoc& doc, const scrivi::identity::AuthorsView& v) {
    auto entry = [](const scrivi::identity::Author& a) {
        scrivi::util::JsonDoc e;
        e.setString("personaID",   a.personaID.value);
        e.setString("displayName", a.displayName);
        e.setBool("unnamed",       a.unnamed);
        return e;
    };
    for (const auto& a : v.authors) { doc.appendToArray("authors", entry(a)); }
    if (v.writingAs) { doc.setSubDoc("writingAs", entry(*v.writingAs)); }
    doc.setString("authorPrompt", v.prompt);
}

const char* scrivi_open_project(
    const char* projectRootPath,
    const char* appSupportRoot,
    const char* identityID)
{
    SCRIVI_PROJECT_WRITE(projectRootPath);
    scrivi::OpenProjectRequest req;
    req.projectRootPath = S(projectRootPath);
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    req.appSupportRoot  = S(appSupportRoot);
    if (identityID && identityID[0] != '\0')
        req.currentIdentityID = scrivi::IdentityID{identityID};

    // SP-173 (I-0285 AC3): ONE read-through cache for the open AND the project index, so the index every bulk scene read
    // locates its scene through is built from what the open has just read. ⛔ Measured on the rig (dumas over the share):
    // the first bulk read built it with a second full traversal of the manuscript — every chapter and scene sidecar again,
    // ~31 s. The cache invalidates per path on a write (the open's repairs), so nothing it serves is stale; it dies with
    // this call (it is not a persistent cache).
    scrivi::util::ReadThroughCache openCache{singleton().fileSystem};
    scrivi::CoreServices openServices = abiServices();
    openServices.fileSystem = &openCache;
    // SP-173 (I-0285 AC3): every manuscript sidecar (manuscript, chapter and scene `.meta.json`) read IN PARALLEL into
    // that cache before the open's passes ask for them one by one. ⛔ Measured on the rig: ~25 s of sequential round trips
    // over the share. The listings go through the cache too, so the passes reuse them.
    {
        const std::string manuscriptDir = scrivi::util::join(req.projectRootPath, "manuscript");
        std::vector<scrivi::AbsolutePath> sidecars;
        if (auto top = openCache.listDirectory(manuscriptDir); top.ok()) {
            for (const auto& entry : top.value()) {
                if (entry.ends_with(".meta.json")) { sidecars.push_back(entry); continue; }
                if (auto dir = openCache.isDirectory(entry); !dir.ok() || !dir.value()) { continue; }
                if (auto inside = openCache.listDirectory(entry); inside.ok()) {
                    for (const auto& f : inside.value()) { if (f.ends_with(".meta.json")) { sidecars.push_back(f); } }
                }
            }
        }
        openCache.prefetch(sidecars, singleton().fileSystem, kParallelReaders);
    }
    RegistrySceneLocator openLocator{&openCache};   // [I-0342]: an index the open's passes need is built from the cache
    openServices.sceneLocator = &openLocator;
    scrivi::ScriviCore openCore{openServices};
    auto r = openCore.openProject(req);
    if (!r.ok()) return heap(errorEnvelope(r.error()));

    const auto& v = r.value();
    if (v.mode != scrivi::OpenMode::repairRequired && v.mode != scrivi::OpenMode::cannotOpen) {
        invalidateProjectIndex(req.projectRootPath);   // the open may have repaired the manuscript: index what is there NOW
        scrivi::CoreServices indexServices = openServices;
        indexServices.sceneLocator = nullptr;           // no recursion through the locator
        (void)withProjectIndex(req.projectRootPath, indexServices, [](const scrivi::manuscript::ProjectIndex&) {});
    }

    if (v.mode == scrivi::OpenMode::cannotOpen) {
        scrivi::Error err;
        err.code    = scrivi::ErrorCode::repairRequired;
        err.message = v.repairIssues.empty()
            ? "Project cannot be opened"
            : v.repairIssues.front().title;
        return heap(errorEnvelope(err));
    }

    if (v.mode == scrivi::OpenMode::repairRequired) {
        scrivi::util::JsonDoc doc;
        doc.setString("projectID", v.project.projectID.value);
        doc.setString("mode", "repairRequired");
        scrivi::schemas::appendRepairIssuesToDoc(doc, "repairIssues", v.repairIssues);
        return heap(okEnvelope(std::move(doc)));
    }

    scrivi::util::JsonDoc scene;
    if (v.activeScene.has_value()) {
        scene.setString("sceneID",      v.activeScene->sceneID.value);
        scene.setString("metadataPath", v.activeScene->metadataPath);
        scene.setString("contentPath",  v.activeScene->contentPath);
    }
    scene.setString("markdown", v.activeSceneMarkdown);
    if (v.activeScene) scrivi::abi::projectLockEntry(projectRootPath).queue.noteSceneOnDisk(v.activeScene->sceneID.value, v.activeSceneMarkdown);

    // Restored cursor selection (scene-local offsets) and scroll fraction (I-0058).
    scrivi::util::JsonDoc restored;
    restored.setInt64("anchor", static_cast<int64_t>(v.restoredSelection.anchor));
    restored.setInt64("focus",  static_cast<int64_t>(v.restoredSelection.focus));
    restored.setDouble("scroll", v.restoredScroll.value);

    scrivi::util::JsonDoc doc;
    doc.setString("projectID", v.project.projectID.value);
    doc.setString("projectTitle", v.project.title);   // I-0093: surface the on-disk title to the UI
    doc.setString("mode", "ready");
    doc.setSubDoc("activeScene", std::move(scene));
    doc.setSubDoc("restored", std::move(restored));
    // SP-226 (T-0657): the Navigator chapters the writer opened on this device. ⚠️ OMITTED when there are none.
    if (v.workspaceState.has_value()) {
        for (const auto& id : v.workspaceState->expandedChapterIDs) { doc.appendStringToArray("expandedChapterIDs", id.value); }
    }
    for (auto& s : v.scenes) {
        scrivi::util::JsonDoc entry;
        entry.setString("sceneID",              s.sceneID.value);
        entry.setString("chapterID",            s.chapterID.value);
        entry.setString("title",                s.title);
        entry.setString("chapterTitle",         s.chapterTitle);
        entry.setString("slug",                 s.slug);
        entry.setString("metadataPath",         s.metadataPath);
        entry.setString("contentPath",          s.contentPath);
        entry.setString("chapterMetadataPath",  s.chapterMetadataPath);
        doc.appendToArray("scenes", std::move(entry));
    }
    // EP-058 (SP-209 Q3): who the work is by, who this identity writes as, and whether the app must ask. ⚠️ A damaged
    // author file never stops the writer opening their work: the three fields are then absent, and get_authors reports it.
    auto authors = scrivi::identity::AuthorStore{abiServices(), req.projectRootPath}.read(
        req.currentIdentityID.value_or(scrivi::IdentityID{}));
    if (authors.ok()) { appendAuthorsView(doc, authors.value()); }
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_close_project(const char* projectRootPath) {
    SCRIVI_PROJECT_UNLOCKED(projectRootPath);
    // EP-052: the queued writes land first. A HELD queue does not stop the close: its jobs stay queued, retried, and land
    // when the project is back ([SP-195] Q1 (a)); asking the writer first is the platform's ([T-0570]).
    // The disk lock is still taken, as the WRITE guard did, so no file call runs while the index is removed.
    std::unique_lock<std::mutex> disk;
    if (*S(projectRootPath) != '\0') {
        auto& entry = scrivi::abi::projectLockEntry(projectRootPath);
        entry.queue.waitFor(0, std::chrono::milliseconds(-1));
        disk = std::unique_lock<std::mutex>(entry.disk);
    }
    // EP-039 AC1-AC3 (SP-131 T-0512). ⚠️ WITHOUT THIS THE REGISTRY LEAKS: an
    // index is built per project root and nothing else ever removes it, so a
    // session that opens two projects holds two indexes for the life of the
    // process. ⚠️ The user's own reported session did exactly that — opened one
    // project, closed it, opened another.
    //
    // ✅ Closing an unopened project is a NO-OP, not an error, so a teardown
    // path can call it unconditionally (mirrors scrivi_history_close).
    const std::string root = S(projectRootPath);
    auto& reg = projectIndexRegistry();
    std::lock_guard<std::mutex> lock(reg.mutex);

    auto it = reg.byRoot.find(root);
    const bool wasOpen = it != reg.byRoot.end();
    if (wasOpen) { reg.byRoot.erase(it); }

    scrivi::util::JsonDoc doc;
    doc.setBool("closed", wasOpen);
    return heap(okEnvelope(std::move(doc)));
}

// ---------------------------------------------------------------------------
// Project archive (EP-054 S1 — SP-205, T-0664)
// ---------------------------------------------------------------------------

// READ: the guard drains the write queue first (EP-052), so the archive is never a half-written state.
const char* scrivi_export_archive(const char* projectRootPath, const char* archivePath, int includeWorlds) {
    SCRIVI_PROJECT_READ(projectRootPath);
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(projectRootPath, "projectRootPath");
    SCRIVI_REQUIRE_PATH(archivePath, "archivePath");
    auto svc = abiServices();
    scrivi::project_package::ProjectArchive archive{svc};
    auto r = archive.exportArchive(S(projectRootPath), S(archivePath), includeWorlds != 0);
    if (!r.ok()) return heap(errorEnvelope(r.error()));

    const auto& v = r.value();
    scrivi::util::JsonDoc doc;
    doc.setString("archivePath", v.archivePath);
    doc.setInt64("files", v.files);
    for (const auto& w : v.worlds) {
        scrivi::util::JsonDoc item;
        item.setString("worldID", w.worldID);
        item.setString("folder", w.folder);
        doc.appendToArray("worlds", std::move(item));
    }
    for (const auto& w : v.skippedWorlds) {
        scrivi::util::JsonDoc item;
        item.setString("worldID", w.worldID);
        item.setString("reason", w.reason);
        doc.appendToArray("skippedWorlds", std::move(item));
    }
    return heap(okEnvelope(std::move(doc)));
  });
}

// True when this process holds `root` open — its history or its index. Compared normalised: a host may pass a
// trailing slash one time and not the next.
static bool projectHeldOpen(const std::string& root) {
    const auto norm = [](const std::string& p) {
        auto n = std::filesystem::path(p).lexically_normal().string();
        while (n.size() > 1 && n.back() == '/') { n.pop_back(); }
        return n;
    };
    const auto want = norm(root);
    {
        auto& reg = historyRegistry();
        std::lock_guard<std::mutex> lock(reg.mutex);
        for (const auto& entry : reg.byRoot) { if (norm(entry.first) == want) return true; }
    }
    auto& reg = projectIndexRegistry();
    std::lock_guard<std::mutex> lock(reg.mutex);
    for (const auto& entry : reg.byRoot) { if (norm(entry.first) == want) return true; }
    return false;
}

const char* scrivi_import_archive(const char* archivePath, const char* destFolderPath, const char* optionsJSON) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(archivePath, "archivePath");
    SCRIVI_REQUIRE_PATH(destFolderPath, "destFolderPath");
    scrivi::project_package::ArchiveImportOptions options;
    if (*S(optionsJSON) != '\0') {
        auto parsed = scrivi::util::parseJson(S(optionsJSON));
        if (!parsed.ok() || !parsed.value().isObject())
            return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "optionsJSON is not a JSON object"));
        const auto& o = parsed.value();
        options.projectFolderName = o.getString("projectFolderName");
        options.replaceProject    = o.getBool("replaceProject");
        const auto names = o.getSubDoc("worldFolderNames");
        for (const auto& id : names.objectKeys()) { options.worldFolderNames[id] = names.getString(id); }
    }
    options.isProjectOpen = projectHeldOpen;

    auto svc = abiServices();
    scrivi::project_package::ProjectArchive archive{svc};
    auto r = archive.importArchive(S(archivePath), S(destFolderPath), options);
    if (!r.ok()) return heap(errorEnvelope(r.error()));

    const auto& v = r.value();
    scrivi::util::JsonDoc doc;
    doc.setBool("imported", v.imported);
    if (!v.imported) {
        scrivi::util::JsonDoc conflict;
        conflict.setString("kind", v.conflict.kind);
        conflict.setString("folderName", v.conflict.folderName);
        if (!v.conflict.worldID.empty()) { conflict.setString("worldID", v.conflict.worldID); }
        doc.setSubDoc("conflict", std::move(conflict));
        return heap(okEnvelope(std::move(doc)));
    }
    doc.setString("projectRoot", v.projectRoot);
    doc.setString("projectID", v.projectID);
    for (const auto& w : v.worlds) {
        scrivi::util::JsonDoc item;
        item.setString("worldID", w.worldID);
        item.setString("packagePath", w.packagePath);
        item.setBool("unpacked", w.unpacked);
        doc.appendToArray("worlds", std::move(item));
    }
    return heap(okEnvelope(std::move(doc)));
  });
}

// Reads each scene's text in parallel (the cost over a network share is per-file latency). Each reader takes the next
// index; results land in their own slots, so the order is the order asked and no slot is shared. A missing path is a
// "scene not found" failure naming ids[i].
static std::vector<scrivi::Result<std::string>> readSceneTextsInParallel(
    const std::string& root, const std::vector<std::optional<scrivi::RelativePath>>& contentPaths,
    const std::vector<std::string>& ids) {
    std::vector<scrivi::Result<std::string>> texts;
    texts.reserve(ids.size());
    for (std::size_t i = 0; i < ids.size(); ++i) {
        texts.push_back(scrivi::Result<std::string>::failure(
            {.code = scrivi::ErrorCode::invalidArgument, .message = "scene not found: " + ids[i]}));
    }
    std::atomic<std::size_t> next{0};
    auto reader = [&]() {
        for (std::size_t i = next++; i < ids.size(); i = next++) {
            if (!contentPaths[i]) { continue; }
            texts[i] = singleton().fileSystem.readTextFile(scrivi::util::join(root, *contentPaths[i]));
        }
    };
    {
        std::vector<std::jthread> pool;
        const std::size_t n = std::min(kParallelReaders, std::max<std::size_t>(ids.size(), 1));
        for (std::size_t t = 1; t < n; ++t) { pool.emplace_back(reader); }
        reader();                                   // this thread reads too
    }                                               // jthreads join here
    return texts;
}

// EP-054 S3 (SP-207, T-0666) — the manuscript as Markdown or HTML; S4 (SP-208, T-0668) as a .docx written to destPath.
// A read: the guard drains the write queue first.
// The work's current artwork (project.json `artwork.image`, SP-250) as the ePub's cover; empty when it has none or it cannot be read.
static std::string epubCover(const std::string& root, const std::string& projectJson) {
    auto doc = scrivi::util::parseJson(projectJson);
    if (!doc.ok() || !doc.value().contains("artwork")) return {};
    const std::string image = doc.value().getSubDoc("artwork").getString("image");
    if (image.empty()) return {};
    auto bytes = abiServices().fileSystem->readTextFile(scrivi::util::join(root, image));
    return bytes.ok() ? std::move(bytes.value()) : std::string{};
}

static std::string uuidOf(const std::string& projectID) {
    constexpr std::string_view prefix = "project_";
    return projectID.starts_with(prefix) ? projectID.substr(prefix.size()) : projectID;
}

const char* scrivi_export_manuscript(const char* projectRootPath, const char* optionsJSON) {
    SCRIVI_PROJECT_READ(projectRootPath);
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(projectRootPath, "projectRootPath");
    const std::string root = S(projectRootPath);
    auto parsed = scrivi::util::parseJson(*S(optionsJSON) != '\0' ? S(optionsJSON) : "{}");
    if (!parsed.ok() || !parsed.value().isObject())
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "optionsJSON is not a JSON object"));
    const auto& o = parsed.value();
    const std::string format = o.getString("format", "markdown");
    const std::string scope = o.getString("scope", "manuscript");
    const std::string document = o.getString("document", "page");
    const std::string chapterID = o.getString("chapterID");
    const std::string destPath = o.getString("destPath");
    if (format != "markdown" && format != "html" && format != "docx" && format != "epub")
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "format must be markdown, html, docx or epub"));
    if ((format == "docx" || format == "epub") && destPath.empty())
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "a " + format + " export needs destPath"));
    if (format == "epub" && scope != "manuscript")   // SP-213 Q7: an ePub is the book
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "an epub export is of the whole manuscript"));
    if (scope != "manuscript" && scope != "chapter")
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "scope must be manuscript or chapter"));
    if (document != "page" && document != "body" && document != "print")
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "document must be page, body or print"));

    auto svc = abiServices();
    auto projectText = svc.fileSystem->readTextFile(scrivi::util::join(root, "project.json"));
    if (!projectText.ok()) return heap(errorEnvelope(projectText.error()));
    auto project = scrivi::schemas::parseProject(projectText.value());
    if (!project.ok()) return heap(errorEnvelope(project.error()));

    scrivi::manuscript::ExportInput in;
    in.title = project.value().title;
    // The face when the project has not chosen one: the app's default (fonts.json, which only the app can read).
    scrivi::manuscript::DocxTypography type{.typeface = o.getString("defaultTypeface")};
    // project-settings.json: absent or unreadable means the defaults (titles shown, no subtitle), as the apps read it.
    if (auto t = svc.fileSystem->readTextFile(scrivi::util::join(root, "project-settings.json")); t.ok()) {
        if (auto settings = scrivi::util::parseJson(t.value()); settings.ok() && settings.value().isObject()) {
            const auto& v = settings.value();
            in.subtitle = v.getString("subtitle");
            in.chapterTitles = v.getBool("showChapterTitles", true);
            // ManuscriptTypography's defaults and ranges (EP-047 P9, P10).
            type.typeface = v.getString("typeface", type.typeface);
            type.size = std::clamp(v.getDouble("textSize", type.size), 10.0, 32.0);
            type.indent = v.getString("paragraphIndent", type.indent);
            if (type.indent != "every" && type.indent != "none") type.indent = "book";
            type.indentEm = std::clamp(v.getDouble("indentEm", type.indentEm), 0.5, 4.0);
        }
    }
    in.titlePage = scope == "manuscript" && (format != "html" || document != "body");
    // SP-213 Q6: the host's language (BCP 47; there is no project setting), kept to the characters a tag may hold.
    std::string language;
    for (char c : o.getString("language")) {
        if (std::isalnum(static_cast<unsigned char>(c)) || c == '-') language += c;
    }
    if (language.empty()) language = "und";   // "undetermined", BCP 47's own word for not knowing
    // AC9 (SP-212): the byline. Unnamed authors ("Scrivi", the host name) are never exported (EP-058 AC4, Q1).
    auto authors = scrivi::identity::AuthorStore{svc, root}.read(scrivi::IdentityID{});
    if (!authors.ok()) return heap(errorEnvelope(authors.error()));
    for (const auto& a : authors.value().authors) {
        if (!a.unnamed) in.authors.push_back(a.displayName);
    }

    scrivi::manuscript::ManuscriptOrderResolver resolver{svc};
    auto resolved = resolver.resolve(root);
    if (!resolved.ok()) return heap(errorEnvelope(resolved.error()));
    std::vector<std::optional<scrivi::RelativePath>> paths;
    std::vector<std::string> ids;
    std::set<std::string> chapters;
    std::string lastChapter;
    int ordinal = 0;
    for (const auto& s : resolved.value()) {
        if (s.chapterID.value != lastChapter) { ++ordinal; lastChapter = s.chapterID.value; }
        if (scope == "chapter" && s.chapterID.value != chapterID) continue;
        // An untitled chapter shows as "Chapter N", N its place in the manuscript ([SP-191] Q10).
        const auto title = s.chapterTitle.find_first_not_of(" \t") == std::string::npos
                               ? "Chapter " + std::to_string(ordinal) : s.chapterTitle;
        in.scenes.push_back({s.chapterID.value, title, {}});
        paths.emplace_back(s.contentPath);
        ids.push_back(s.sceneID.value);
        chapters.insert(s.chapterID.value);
    }
    if (scope == "chapter" && in.scenes.empty())
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "no chapter with scenes: " + chapterID));

    auto texts = readSceneTextsInParallel(root, paths, ids);
    for (std::size_t i = 0; i < texts.size(); ++i) {
        if (!texts[i].ok()) return heap(errorEnvelope(texts[i].error()));   // never an export with a scene missing
        in.scenes[i].text = std::move(texts[i].value());
    }

    scrivi::util::JsonDoc doc;
    if (format == "docx" || format == "epub") {
        const auto bytes = format == "docx"
            ? scrivi::manuscript::exportDocx(in, type)
            // A project ID is "project_<UUID>"; urn:uuid takes the UUID alone.
            : scrivi::manuscript::exportEpub(in, type, {.identifier = "urn:uuid:" + uuidOf(project.value().projectID.value),
                                                        .language = language, .modified = svc.clock->nowUTC(),
                                                        .cover = epubCover(root, projectText.value())});
        if (bytes.empty()) return heap(errorEnvelope(scrivi::ErrorCode::ioError, "could not build the ." + format));
        // Written beside the destination and renamed into place, so a failed export leaves no file at destPath.
        if (auto w = scrivi::util::atomicWriteTextFile(destPath, bytes); !w.ok()) return heap(errorEnvelope(w.error()));
        doc.setString("path", destPath);
    } else if (format == "html" && document == "print") {
        doc.setString("text", scrivi::manuscript::exportPrint(in, type));
        doc.setString("typeface", type.typeface);   // SP-214 Q2: the face the host must hand WebKit (its fonts are not WebKit's)
    } else {
        doc.setString("text", format == "html" ? scrivi::manuscript::exportHtml(in, document == "page")
                                               : scrivi::manuscript::exportMarkdown(in));
    }
    doc.setInt64("chapterCount", static_cast<int64_t>(chapters.size()));
    doc.setInt64("sceneCount", static_cast<int64_t>(in.scenes.size()));
    return heap(okEnvelope(std::move(doc)));
  });
}

static const char* putOpaqueDocument(const char* projectRootPath, const char* fileName, const char* documentJson);

// EP-054 S6a (SP-218): a manuscript from Markdown or plain text. Without newProject it only reads: the Range goes to the
// host's own structured paste (one undo step). With newProject it creates that project and fills it.
const char* scrivi_import_manuscript(const char* sourcePath, const char* optionsJSON) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(sourcePath, "sourcePath");
    auto parsed = scrivi::util::parseJson(*S(optionsJSON) != '\0' ? S(optionsJSON) : "{}");
    if (!parsed.ok() || !parsed.value().isObject())
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "optionsJSON is not a JSON object"));
    const auto& o = parsed.value();
    std::filesystem::path source{S(sourcePath)};
    if (source.filename().empty()) source = source.parent_path();   // a folder named with a trailing `/`
    std::string ext = source.extension().string();
    std::ranges::transform(ext, ext.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    std::string format = o.getString("format");
    if (!format.empty() && format != "markdown" && format != "text" && format != "docx" && format != "scrivener" && format != "epub")
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "format must be markdown, text, docx, epub or scrivener"));

    auto svc = abiServices();
    std::error_code ec;
    // S7 Q6: a Scrivener project is a `.scriv` folder, or a zipped backup holding one.
    const bool folder = std::filesystem::is_directory(source, ec);
    if (folder || ext == ".zip") format = "scrivener";
    std::optional<scrivi::Result<scrivi::manuscript::ImportedManuscript>> read;
    if (format == "scrivener") {
        read = folder ? scrivi::manuscript::importScrivenerFolder(*svc.fileSystem, source.string())
                      : scrivi::manuscript::importScrivenerZip(source.string());
    } else {
        // A manuscript is megabytes; anything far past that is not one, and is never read whole.
        const std::uintmax_t kMaxBytes = ext == ".epub" ? 512u << 20 : 64u << 20;   // an ePub carries its pictures
        const auto size = std::filesystem::file_size(source, ec);
        if (ec) return heap(errorEnvelope(scrivi::ErrorCode::ioError, "the file cannot be read: " + source.string()));
        if (size > kMaxBytes)
            return heap(errorEnvelope(scrivi::Error{scrivi::ErrorCode::invalidArgument,
                                                    "the file is too large to be a manuscript", source.string(), "tooLarge"}));
        auto bytes = svc.fileSystem->readTextFile(source.string());
        if (!bytes.ok()) return heap(errorEnvelope(bytes.error()));
        // S6b Q2: a Word document is found by its bytes, whatever its name; a Word 97–2003 one is refused with what to do.
        if (scrivi::manuscript::looksLikeLegacyDoc(bytes.value()))
            return heap(errorEnvelope(scrivi::Error{scrivi::ErrorCode::invalidArgument,
                                                    "This is a Word 97–2003 document. Save it as .docx in Word or Pages, and "
                                                    "import that.", source.string(), "legacyDoc"}));
        if (format.empty())
            format = scrivi::manuscript::looksLikeEpub(bytes.value()) ? "epub"
                   : scrivi::manuscript::looksLikeZip(bytes.value())  ? "docx"
                   : ext == ".txt" || ext == ".text"                 ? "text"
                                                                     : "markdown";
        read = format == "epub" ? scrivi::manuscript::importEpub(bytes.value())
             : format == "docx" ? scrivi::manuscript::importDocx(bytes.value(), o.getBool("links"))
                                : scrivi::manuscript::importManuscript(bytes.value(), format == "markdown");
    }
    auto& imported = *read;
    if (!imported.ok()) return heap(errorEnvelope(imported.error()));
    auto& m = imported.value();

    scrivi::util::JsonDoc doc;
    if (!m.title.empty()) doc.setString("title", m.title);
    if (!m.subtitle.empty()) doc.setString("subtitle", m.subtitle);
    for (const auto& a : m.authors) doc.appendStringToArray("authors", a);
    doc.setString("encoding", m.encoding);
    for (const auto& n : m.report) {
        scrivi::util::JsonDoc e;
        e.setString("kind", n.kind);
        e.setInt64("count", static_cast<int64_t>(n.count));
        e.setString("example", n.example);
        doc.appendToArray("report", std::move(e));
    }
    doc.setInt64("chapterCount", static_cast<int64_t>(m.chapterCount));
    doc.setInt64("sceneCount", static_cast<int64_t>(m.range.size()));

    const auto np = o.getSubDoc("newProject");
    if (!np.isObject() || np.getString("projectRootPath").empty()) {
        if (m.opensChapter) {   // at a caret the first chapter opens one: an empty first entry stays with the caret scene
            scrivi::manuscript::RangeEntry head;
            head.chapterID = scrivi::ChapterID{"~import-caret"};
            m.range.entries().push_front(std::move(head));
        }
        if (!m.range.empty()) doc.setSubDoc("range", m.range.toJson());
        return heap(okEnvelope(std::move(doc)));
    }

    // A new project: the file's title, else its name; the first chapter is the project's own.
    const std::string root = np.getString("projectRootPath");
    SCRIVI_PROJECT_WRITE(root.c_str());
    if (std::filesystem::exists(root, ec))   // never over a folder already there: the host asked for a new one
        return heap(errorEnvelope(scrivi::Error{scrivi::ErrorCode::invalidArgument, "the folder already exists", root,
                                                "exists"}));
    const std::string title = !m.title.empty() ? m.title : source.stem().string();
    const scrivi::AuthorshipRef author{scrivi::IdentityID{np.getString("identityID")},
                                       scrivi::PersonaID{np.getString("personaID")}, np.getString("displayName")};
    scrivi::CreateProjectRequest req;
    req.projectRootPath = root;
    req.appSupportRoot  = np.getString("appSupportRoot");
    req.title           = title;
    req.slug            = scrivi::util::makeSlug(title);
    req.author          = author;
    auto created = core().createProject(req);
    if (!created.ok()) return heap(errorEnvelope(created.error()));
    const auto& c = created.value();
    if (!m.range.empty()) {
        if (const auto& first = m.range.entries().front(); !first.chapterTitle.empty()) {
            scrivi::manuscript::ChapterRenamer renamer{svc};
            auto path = renamer.findChapterMetadataPath(root, c.firstChapterID);
            if (!path.ok()) return heap(errorEnvelope(path.error()));
            auto renamed = renamer.rename({root, path.value(), first.chapterTitle});
            if (!renamed.ok()) return heap(errorEnvelope(renamed.error()));
        }
        scrivi::manuscript::PasteFragmentRequest paste;
        paste.projectRootPath = root;
        paste.appSupportRoot  = req.appSupportRoot;
        paste.projectID       = c.project.projectID;
        paste.author          = author;
        paste.fragment        = m.range.toFragment();
        paste.caretSceneID    = c.firstSceneID;
        paste.firstPieceNamesTarget = true;   // S7: the first scene's title and seed are the new project's first scene's
        scrivi::manuscript::FragmentPaster paster{svc};
        auto pasted = paster.paste(paste);
        if (!pasted.ok()) return heap(errorEnvelope(pasted.error()));
    }
    if (!m.subtitle.empty()) {
        scrivi::util::JsonDoc settings;
        settings.setString("subtitle", m.subtitle);
        const char* raw = putOpaqueDocument(root.c_str(), "project-settings.json", settings.dump().c_str());
        auto put = scrivi::util::parseJson(raw);
        scrivi_free(raw);
        if (!put.ok() || !put.value().getBool("ok"))
            return heap(errorEnvelope(scrivi::ErrorCode::ioError, "the subtitle could not be written: " + root));
    }
    if (!m.authors.empty()) {   // T-0784: an ePub names its authors
        std::vector<scrivi::identity::AuthorEdit> authors;
        for (const auto& a : m.authors) authors.push_back({.personaID = {}, .displayName = a});
        if (auto r = scrivi::identity::AuthorStore{svc, root}.setAuthors(authors); !r.ok()) return heap(errorEnvelope(r.error()));
    }
    if (!m.cover.empty()) {     // Q6: its cover is the project's artwork
        const auto image = scrivi::util::join(root, ".cover-import");
        if (auto w = svc.fileSystem->atomicWriteTextFile(image, m.cover); !w.ok()) return heap(errorEnvelope(w.error()));
        auto kept = scrivi::keep::commitArtwork(svc, root, "cover", scrivi::util::parseJson("{}").value(), image);
        (void)svc.fileSystem->removeFile(image);
        if (!kept.ok()) return heap(errorEnvelope(kept.error()));
    }
    doc.setString("projectRoot", root);
    doc.setString("projectID", c.project.projectID.value);
    if (m.title.empty()) doc.setString("title", title);
    return heap(okEnvelope(std::move(doc)));
  });
}

// SP-144 — the shared body of scrivi_open_scene and
// scrivi_open_scene_for_bulk_load. ⚠️ ONE implementation so the two cannot drift:
// they differ by a single bool, and a copy-paste pair would diverge the first
// time either envelope gained a field.
static const char* openSceneImpl(
    const char* projectRootPath,
    const char* appSupportRoot,
    const char* projectID,
    const char* sceneID,
    bool        recordAsWritingSurface)
{
    scrivi::OpenSceneRequest req;
    req.projectRootPath = S(projectRootPath);
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    req.appSupportRoot  = S(appSupportRoot);
    req.projectID       = scrivi::ProjectID{S(projectID)};
    req.sceneID         = scrivi::SceneID  {S(sceneID)};
    req.recordAsWritingSurface = recordAsWritingSurface;

    auto r = core().openScene(req);
    if (!r.ok()) return heap(errorEnvelope(r.error()));

    const auto& v = r.value();
    scrivi::util::JsonDoc scene;
    scene.setString("sceneID",      v.scene.sceneID.value);
    scene.setString("chapterID",    v.scene.chapterID.value);
    scene.setString("title",        v.scene.title);
    scene.setString("slug",         v.scene.slug);
    scene.setString("metadataPath", v.scene.metadataPath);
    scene.setString("contentPath",  v.scene.contentPath);
    scrivi::util::JsonDoc doc;
    doc.setSubDoc("scene",    std::move(scene));
    doc.setString("markdown", v.markdown);
    scrivi::abi::projectLockEntry(projectRootPath).queue.noteSceneOnDisk(v.scene.sceneID.value, v.markdown);
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_open_scene(
    const char* projectRootPath,
    const char* appSupportRoot,
    const char* projectID,
    const char* sceneID)
{
    SCRIVI_PROJECT_WRITE(projectRootPath);
    // ✅ Unchanged behaviour: a scene the writer NAVIGATED TO is recorded as the
    // last writing surface, which is what restores their cursor next session.
    return openSceneImpl(projectRootPath, appSupportRoot, projectID, sceneID,
                         /*recordAsWritingSurface=*/true);
}

const char* scrivi_open_scene_for_bulk_load(
    const char* projectRootPath,
    const char* appSupportRoot,
    const char* projectID,
    const char* sceneID)
{
    SCRIVI_PROJECT_WRITE(projectRootPath);
    // ⚠️ SP-144: the viewport's per-scene loop. See the header for the
    // measurement — 61 atomic workspace writes per 61-scene load.
    return openSceneImpl(projectRootPath, appSupportRoot, projectID, sceneID,
                         /*recordAsWritingSurface=*/false);
}

// SP-226 (T-0657): the Navigator's expanded chapters, per device. Under the project's write lock so it cannot interleave
// with open_scene's read-modify-write of the same file.
const char* scrivi_set_expanded_chapters(
    const char* projectRootPath,
    const char* appSupportRoot,
    const char* projectID,
    const char* chapterIDsJSON)
{
    SCRIVI_PROJECT_WRITE(projectRootPath);
    return guarded([&]() -> const char* {
        SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
        if (!projectID || projectID[0] == '\0') {
            return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "projectID is required"));
        }
        auto ids = scrivi::util::parseJson(S(chapterIDsJSON));
        if (!ids.ok() || ids.value().isObject()) {
            return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument,
                                      "chapterIDsJSON must be a JSON array of chapter IDs"));
        }
        auto services = abiServices();
        scrivi::workspace::WorkspaceStateService wsService{services};
        auto loaded = wsService.load(S(appSupportRoot), scrivi::ProjectID{S(projectID)});
        scrivi::WorkspaceState ws;
        if (loaded.ok() && loaded.value().has_value()) { ws = *loaded.value(); }
        ws.projectID = scrivi::ProjectID{S(projectID)};
        ws.expandedChapterIDs.clear();
        for (auto& id : ids.value().rootStringArray()) { ws.expandedChapterIDs.push_back(scrivi::ChapterID{std::move(id)}); }
        if (auto r = wsService.save(S(appSupportRoot), ws); !r.ok()) { return heap(errorEnvelope(r.error())); }
        scrivi::util::JsonDoc doc;
        doc.setInt("count", static_cast<int>(ws.expandedChapterIDs.size()));
        return heap(okEnvelope(std::move(doc)));
    });
}

// SP-173 / I-0285 (AC3, fix 3; user: "3 in this sprint") — the TEXT of many scenes in ONE call, read IN PARALLEL.
//
// ⛔ Measured on the rig (dumas over the share): reading 1,186 scene texts one call at a time cost ~32 ms each — open, read,
// read-to-EOF, close, every one a network round trip, strictly one after another. The cost is LATENCY, not bandwidth, so
// reading several files at once divides it. ⚠️ It must happen INSIDE the core: the platforms cannot issue parallel calls,
// because the project lock (D1, Q1: exclusive) serialises them.
//
// Read-only: each scene is located through the project index (`scrivi_open_project` leaves it built), and only its text
// file is read. A scene the index does not know falls back to a manuscript traversal; one that still cannot be read is
// reported in "failed" — the others are still returned, in the order asked.

const char* scrivi_read_scene_texts(const char* projectRootPath, const char* sceneIDsJson)
{
    SCRIVI_PROJECT_READ(projectRootPath);
    return guarded([&]() -> const char* {
        SCRIVI_REQUIRE_PATH(projectRootPath, "projectRootPath");
        const std::string root = S(projectRootPath);
        auto idsDoc = scrivi::util::parseJson(S(sceneIDsJson));
        if (!idsDoc.ok()) {
            return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument,
                                      "sceneIDsJson must be a JSON array of scene IDs"));
        }
        const std::vector<std::string> ids = idsDoc.value().rootStringArray();

        // 1. Locate every scene (in memory), BEFORE any thread starts: the registry's mutex is not held while reading.
        auto services = abiServices();
        services.sceneLocator = nullptr;
        std::vector<std::optional<scrivi::RelativePath>> contentPaths(ids.size());
        withProjectIndex(root, services, [&](const scrivi::manuscript::ProjectIndex& idx) {
            for (std::size_t i = 0; i < ids.size(); ++i) {
                if (auto loc = idx.findScene(scrivi::SceneID{ids[i]})) { contentPaths[i] = loc->contentPath; }
            }
        });
        for (std::size_t i = 0; i < ids.size(); ++i) {
            if (contentPaths[i]) { continue; }
            scrivi::manuscript::ManuscriptOrderResolver resolver{services};
            if (auto found = resolver.findScene(root, scrivi::SceneID{ids[i]}); found.ok()) {
                contentPaths[i] = found.value().contentPath;
            }
        }

        // 2. Read the texts in parallel.
        std::vector<scrivi::Result<std::string>> texts = readSceneTextsInParallel(root, contentPaths, ids);

        scrivi::util::JsonDoc doc;
        std::size_t failed = 0;
        for (std::size_t i = 0; i < ids.size(); ++i) {
            if (texts[i].ok()) {
                scrivi::util::JsonDoc item;
                item.setString("sceneID",  ids[i]);
                item.setString("markdown", texts[i].value());
                scrivi::abi::projectLockEntry(projectRootPath).queue.noteSceneOnDisk(ids[i], texts[i].value());
                doc.appendToArray("scenes", std::move(item));
            } else {
                scrivi::util::JsonDoc item;
                item.setString("sceneID", ids[i]);
                item.setInt("code",       static_cast<int>(texts[i].error().code));
                item.setString("message", texts[i].error().message);
                doc.appendToArray("failed", std::move(item));
                ++failed;
            }
        }
        // ⚠️ The empty-array trap: "scenes" / "failed" are OMITTED when empty. These counts are ALWAYS present.
        doc.setInt("count",       static_cast<int>(ids.size() - failed));
        doc.setInt("failedCount", static_cast<int>(failed));
        return heap(okEnvelope(std::move(doc)));
    });
}

const char* scrivi_save_scene(
    const char* projectID,
    const char* projectRootPath,
    const char* appSupportRoot,
    const char* sceneID,
    const char* sceneMetadataPath,
    const char* sceneContentPath,
    const char* markdown,
    long long   selectionAnchor,
    long long   selectionFocus,
    double      scroll,
    const char* identityID,
    const char* personaID,
    const char* displayName)
{
    SCRIVI_PROJECT_WRITE(projectRootPath);
    scrivi::SaveSceneRequest req;
    req.projectID         = scrivi::ProjectID{S(projectID)};
    req.projectRootPath   = S(projectRootPath);
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    req.appSupportRoot    = S(appSupportRoot);
    req.sceneID           = scrivi::SceneID{S(sceneID)};
    req.sceneMetadataPath = S(sceneMetadataPath);
    req.sceneContentPath  = S(sceneContentPath);
    req.markdown          = S(markdown);
    req.selection = {
        selectionAnchor < 0 ? 0u : static_cast<std::size_t>(selectionAnchor),
        selectionFocus  < 0 ? 0u : static_cast<std::size_t>(selectionFocus)
    };
    req.scroll = { scroll };
    req.author = {
        scrivi::IdentityID{S(identityID)},
        scrivi::PersonaID {S(personaID)},
        S(displayName)
    };

    auto r = core().saveScene(req);
    if (!r.ok()) return heap(errorEnvelope(r.error()));

    const auto& v = r.value();
    if (v.metadataUpdated) {
        // [SP-245] Q3: the save keeps the summary current — through the index when it holds this project, else on the cache.
        auto& fs = *abiServices().fileSystem;
        auto& reg = projectIndexRegistry();
        std::lock_guard<std::mutex> lock(reg.mutex);
        const auto it = reg.byRoot.find(req.projectRootPath);
        if (it != reg.byRoot.end() && it->second && it->second->valid()) {
            if (it->second->patchWordCount(v.sceneID, v.wordCount, v.modifiedAt)) {
                syncSummaryFromIndex(req.projectRootPath, *it->second);
            } else {
                scrivi::keep::markSummaryStale(fs, req.projectRootPath);
            }
        } else {
            scrivi::keep::applySaveToSummaryCache(fs, req.projectRootPath, v.previousWordCount, v.wordCount, v.modifiedAt);
        }
    }
    scrivi::util::JsonDoc doc;
    doc.setString("sceneID",  v.sceneID.value);
    doc.setBool("saved",      v.saved);
    doc.setInt("wordCount",   static_cast<int>(v.wordCount));
    scrivi::abi::projectLockEntry(projectRootPath).queue.noteSceneOnDisk(req.sceneID.value, req.markdown);
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_scan_for_external_changes(
    const char* projectRootPath,
    const char* appSupportRoot,
    int         includeGitStatus)
{
    SCRIVI_PROJECT_WRITE(projectRootPath);
    scrivi::ExternalChangeScanRequest req;
    req.projectRootPath  = S(projectRootPath);
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    req.appSupportRoot   = S(appSupportRoot);
    req.includeGitStatus = includeGitStatus != 0;

    auto r = core().scanForExternalChanges(req);
    if (!r.ok()) return heap(errorEnvelope(r.error()));

    const auto& v = r.value();
    scrivi::util::JsonDoc doc;
    doc.setString("projectID",             v.projectID.value);
    doc.setBool("indexesDirty",            v.indexesDirty);
    doc.setBool("gitStatusChecked",        v.gitStatusChecked);
    doc.setBool("hasUnsnapshottedChanges", v.hasUnsnapshottedChanges);
    scrivi::schemas::appendRepairIssuesToDoc(doc, "repairIssues", v.repairIssues);
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_apply_repair(
    const char* issueID,
    const char* projectRootPath,
    const char* appSupportRoot,
    const char* actionKind,
    const char* targetPath,
    const char* identityID,
    const char* personaID,
    const char* displayName)
{
    SCRIVI_PROJECT_WRITE(projectRootPath);
    // EP-039 AC5b (SP-131): this can move, add, remove or retime a scene, so the
    // derived index is dropped WHOLE and rebuilt on next use. ⚠️ Dropped on BOTH
    // sides — the work itself re-reads through the locator and would otherwise
    // leave a freshly-built PRE-WRITE index behind. See ProjectIndexInvalidation.
    const ProjectIndexInvalidation scriviIndexGuard{S(projectRootPath)};
    scrivi::ApplyRepairRequest req;
    req.issueID         = S(issueID);
    req.projectRootPath = S(projectRootPath);
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    req.appSupportRoot  = S(appSupportRoot);
    req.actionKind      = repairKindFromStr(S(actionKind));
    req.targetPath      = S(targetPath);
    req.author = {
        scrivi::IdentityID{S(identityID)},
        scrivi::PersonaID {S(personaID)},
        S(displayName)
    };

    auto r = core().applyRepair(req);
    if (!r.ok()) return heap(errorEnvelope(r.error()));

    const auto& v = r.value();
    scrivi::util::JsonDoc doc;
    doc.setString("issueID",       v.issueID);
    doc.setString("actionApplied", std::string(repairKindToStr(v.actionApplied)));
    doc.setBool("resolved",        v.resolved);
    doc.setString("detail",        v.detail);
    scrivi::schemas::appendRepairIssuesToDoc(doc, "warnings", v.warnings);
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_enable_git_snapshots(
    const char* projectRootPath,
    const char* identityID,
    const char* personaID,
    const char* displayName,
    const char* initialSnapshotLabel)
{
    SCRIVI_PROJECT_WRITE(projectRootPath);
    scrivi::EnableGitRequest req;
    req.projectRootPath      = S(projectRootPath);
    req.initialSnapshotLabel = initialSnapshotLabel && initialSnapshotLabel[0]
                               ? initialSnapshotLabel : "Initial project";
    req.author = {
        scrivi::IdentityID{S(identityID)},
        scrivi::PersonaID {S(personaID)},
        S(displayName)
    };

    auto r = core().enableGitSnapshots(req);
    if (!r.ok()) return heap(errorEnvelope(r.error()));

    const auto& v = r.value();
    scrivi::util::JsonDoc doc;
    doc.setBool("gitInitialized",    v.gitInitialized);
    doc.setBool("alreadyRepository", v.alreadyRepository);
    doc.setString("initialSnapshotID", v.initialSnapshotID.value);
    doc.setString("initialCommitID",   v.initialCommitID.value);
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_create_snapshot(
    const char* projectRootPath,
    const char* identityID,
    const char* personaID,
    const char* displayName,
    const char* label,
    const char* note)
{
    SCRIVI_PROJECT_WRITE(projectRootPath);
    scrivi::CreateSnapshotRequest req;
    req.projectRootPath = S(projectRootPath);
    req.label           = S(label);
    req.note            = S(note);
    req.author = {
        scrivi::IdentityID{S(identityID)},
        scrivi::PersonaID {S(personaID)},
        S(displayName)
    };

    auto r = core().createSnapshot(req);
    if (!r.ok()) return heap(errorEnvelope(r.error()));

    const auto& v = r.value();
    scrivi::util::JsonDoc doc;
    doc.setString("snapshotID", v.snapshotID.value);
    doc.setString("commitID",   v.commitID.value);
    doc.setString("createdAt",  v.createdAt);
    doc.setBool("created",      v.created);
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_create_object(
    const char* projectRootPath,
    const char* objectKind,
    const char* displayName,
    const char* slug,
    const char* identityID,
    const char* personaID,
    const char* authorDisplayName,
    const char* worldID)
{
    SCRIVI_PROJECT_WRITE(projectRootPath);
    auto kind = objectKindFromStr(S(objectKind));
    if (!kind) return heap(errorEnvelope(unknownObjectKindError(S(objectKind))));

    scrivi::CreateObjectRequest req;
    req.projectRootPath = S(projectRootPath);
    req.objectKind      = *kind;
    req.displayName     = S(displayName);
    req.slug            = S(slug);
    req.worldID         = S(worldID);
    req.author = {
        scrivi::IdentityID{S(identityID)},
        scrivi::PersonaID {S(personaID)},
        S(authorDisplayName)
    };

    auto r = core().createObject(req);
    if (!r.ok()) return heap(errorEnvelope(r.error()));

    const auto& v = r.value();
    scrivi::util::JsonDoc doc;
    doc.setString("objectID", v.objectID.value);
    doc.setString("slug",     v.slug);
    doc.setString("path",     v.path);
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_open_object(
    const char* projectRootPath,
    const char* objectKind,
    const char* objectID,
    const char* worldID)
{
    SCRIVI_PROJECT_WRITE(projectRootPath);
    auto kind = objectKindFromStr(S(objectKind));
    if (!kind) return heap(errorEnvelope(unknownObjectKindError(S(objectKind))));

    scrivi::OpenObjectRequest req;
    req.projectRootPath = S(projectRootPath);
    req.objectKind      = *kind;
    req.objectID        = scrivi::ObjectID{S(objectID)};
    req.worldID         = S(worldID);

    auto r = core().openObject(req);
    if (!r.ok()) return heap(errorEnvelope(r.error()));

    const auto& v = r.value();
    scrivi::util::JsonDoc doc;
    doc.setString("objectJson", scrivi::schemas::serializeWorldObject(v.object));
    doc.setString("path",       v.path);
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_save_object(
    const char* projectRootPath,
    const char* objectKind,
    const char* objectJson,
    const char* identityID,
    const char* personaID,
    const char* authorDisplayName)
{
    SCRIVI_PROJECT_WRITE(projectRootPath);
    auto kind = objectKindFromStr(S(objectKind));
    if (!kind) return heap(errorEnvelope(unknownObjectKindError(S(objectKind))));

    auto parseR = scrivi::schemas::parseWorldObject(S(objectJson), *kind);
    if (!parseR.ok()) return heap(errorEnvelope(parseR.error()));

    scrivi::SaveObjectRequest req;
    req.projectRootPath = S(projectRootPath);
    req.object          = std::move(parseR.value());
    req.author = {
        scrivi::IdentityID{S(identityID)},
        scrivi::PersonaID {S(personaID)},
        S(authorDisplayName)
    };

    auto r = core().saveObject(req);
    if (!r.ok()) return heap(errorEnvelope(r.error()));

    const auto& v = r.value();
    scrivi::util::JsonDoc doc;
    doc.setString("objectID", v.objectID.value);
    doc.setBool("saved",      v.saved);
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_delete_object(
    const char* projectRootPath,
    const char* objectKind,
    const char* objectID,
    const char* worldID)
{
    SCRIVI_PROJECT_WRITE(projectRootPath);
    auto kind = objectKindFromStr(S(objectKind));
    if (!kind) return heap(errorEnvelope(unknownObjectKindError(S(objectKind))));

    scrivi::DeleteObjectRequest req;
    req.projectRootPath = S(projectRootPath);
    req.objectKind      = *kind;
    req.objectID        = scrivi::ObjectID{S(objectID)};
    req.worldID         = S(worldID);

    auto r = core().deleteObject(req);
    if (!r.ok()) return heap(errorEnvelope(r.error()));

    const auto& v = r.value();
    scrivi::util::JsonDoc doc;
    doc.setString("objectID", v.objectID.value);
    doc.setBool("deleted",    v.deleted);
    return heap(okEnvelope(std::move(doc)));
}

// ---------------------------------------------------------------------------
// Relationship graph (EP-031 SP-096)
// ---------------------------------------------------------------------------

const char* scrivi_create_edge(
    const char* projectRootPath,
    const char* fromID,
    const char* toID,
    const char* relationTypeCode,
    const char* note)
{
    SCRIVI_PROJECT_WRITE(projectRootPath);
    auto svc = abiServices();
    scrivi::objects::RelationshipStore store{svc};
    auto r = store.create(S(projectRootPath), S(fromID), S(toID),
                          S(relationTypeCode), S(note));
    if (!r.ok()) return heap(errorEnvelope(r.error()));

    const auto& e = r.value();
    scrivi::util::JsonDoc doc;
    doc.setString("edgeID",       e.edgeID);
    doc.setString("from",         e.fromID);
    doc.setString("to",           e.toID);
    doc.setString("relationType", e.relationType);
    doc.setString("note",         e.note);
    doc.setDouble("sortIndex",    e.sortIndex);
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_delete_edge(
    const char* projectRootPath,
    const char* edgeID)
{
    SCRIVI_PROJECT_WRITE(projectRootPath);
    auto svc = abiServices();
    scrivi::objects::RelationshipStore store{svc};
    auto r = store.remove(S(projectRootPath), S(edgeID));
    if (!r.ok()) return heap(errorEnvelope(r.error()));

    scrivi::util::JsonDoc doc;
    doc.setString("edgeID", S(edgeID));
    doc.setBool("deleted",  true);
    return heap(okEnvelope(std::move(doc)));
}

// ---------------------------------------------------------------------------
// One read as a PART (SP-173 D3): a standalone endpoint returns one part; a composite (`scrivi_load_timeline`,
// `scrivi_load_scene_inspector`) returns several under ONE project lock, each with its own error. One builder per part,
// shared by both paths: the composite cannot drift from the endpoints it replaces.
// ---------------------------------------------------------------------------
struct EndpointPart {
    bool ok = false;
    scrivi::util::JsonDoc doc;
    scrivi::Error error;
    static EndpointPart failure(scrivi::Error e) { EndpointPart p; p.error = std::move(e); return p; }
    static EndpointPart success(scrivi::util::JsonDoc d) { EndpointPart p; p.ok = true; p.doc = std::move(d); return p; }
};

static const char* partEnvelope(EndpointPart part) {
    return part.ok ? heap(okEnvelope(std::move(part.doc))) : heap(errorEnvelope(part.error));
}

// A composite's part: its result under `key`, or its error under `key` + "Error".
static void addPart(scrivi::util::JsonDoc& doc, const std::string& key, EndpointPart part) {
    if (part.ok) {
        // ⚠️ An empty part (a scene with no edges: the empty-array trap) is a JSON null until a key is set; its endpoint
        // returns it as {} and so must the composite, or a client decoding an object rejects the whole result.
        if (!part.doc.isObject()) { part.doc = std::move(scrivi::util::parseJson("{}").value()); }
        doc.setSubDoc(key, std::move(part.doc));
        return;
    }
    scrivi::util::JsonDoc err;
    err.setInt("code", static_cast<int>(part.error.code));
    err.setString("message", part.error.message);
    if (!part.error.detail.empty()) { err.setString("detail", part.error.detail); }   // as errorEnvelope: a world away
    if (!part.error.path.empty())   { err.setString("path",   part.error.path); }
    doc.setSubDoc(key + "Error", std::move(err));
}

static EndpointPart edgesForPart(const char* projectRootPath, const std::string& endpointID,
                                 scrivi::objects::EndpointResolver* shared = nullptr) {
    auto svc = abiServices();
    scrivi::objects::RelationshipStore store{svc};
    auto r = store.listFor(S(projectRootPath), endpointID, shared);
    if (!r.ok()) return EndpointPart::failure(r.error());

    scrivi::util::JsonDoc doc;
    for (const auto& v : r.value()) {
        scrivi::util::JsonDoc item;
        item.setString("edgeID",           v.edge.edgeID);
        item.setString("from",             v.edge.fromID);
        item.setString("to",               v.edge.toID);
        item.setString("relationType",     v.edge.relationType);
        item.setString("note",             v.edge.note);
        item.setDouble("sortIndex",        v.edge.sortIndex);
        // The projection (§5.2): the SAME stored edge reads as forwardLabel
        // from one endpoint and inverseLabel from the other.
        item.setBool  ("isForward",        v.isForward);
        item.setString("label",            v.label);
        item.setString("otherID",          v.otherID);
        item.setString("otherDisplayName", v.otherDisplayName);
        // ⚠️ I-0124: without this the far endpoint's kind never reaches Swift, and a
        // PENDING edge cannot be attributed to a card. Empty for scene endpoints.
        item.setString("otherKind",        v.otherKind);
        // Pending far endpoint (T-0380): the name is the binding's cache, and
        // the status tells the writer what to actually do about it.
        item.setBool  ("otherPending",     v.otherPending);
        // ⚠️ I-0142: emitted whenever the endpoint has a world, pending or not.
        // Gating it on `otherPending` meant a reachable world object crossed the
        // boundary with no world attributed.
        item.setString("otherWorldID",     v.otherWorldID);
        if (v.otherPending) {
            item.setString("otherWorldStatus", v.otherWorldStatus);
        }
        doc.appendToArray("edges", std::move(item));
    }
    return EndpointPart::success(std::move(doc));
}

const char* scrivi_list_edges_for(
    const char* projectRootPath,
    const char* endpointID)
{
    SCRIVI_PROJECT_READ(projectRootPath);
    return partEnvelope(edgesForPart(projectRootPath, S(endpointID)));
}

const char* scrivi_list_pending_edges(const char* projectRootPath)
{
    SCRIVI_PROJECT_READ(projectRootPath);
    auto svc = abiServices();
    scrivi::objects::RelationshipStore store{svc};
    auto r = store.listPending(S(projectRootPath));
    if (!r.ok()) return heap(errorEnvelope(r.error()));

    scrivi::util::JsonDoc doc;
    for (const auto& p : r.value()) {
        scrivi::util::JsonDoc item;
        item.setString("edgeID",            p.edge.edgeID);
        item.setString("from",              p.edge.fromID);
        item.setString("to",                p.edge.toID);
        item.setString("relationType",      p.edge.relationType);
        item.setString("note",              p.edge.note);
        item.setString("pendingEndpointID", p.pendingEndpointID);
        // AC-A7: a NAME, from binding.cachedIndex — never a bare ID.
        item.setString("displayName",       p.displayName);
        item.setString("worldID",           p.worldID);
        item.setString("worldStatus",       p.worldStatus);
        doc.appendToArray("pending", std::move(item));
    }
    return heap(okEnvelope(std::move(doc)));
}

// [SP-293] T-0663: the package's file facts for the Properties tab, read once per open. See scrivi.h.
// UNLOCKED: a walk of up to 10 s must not hold the project's lock against its own saves; the size is an estimate.
const char* scrivi_get_project_file_info(const char* projectRootPath)
{
    SCRIVI_PROJECT_UNLOCKED(projectRootPath);
    const std::filesystem::path root = std::filesystem::path(S(projectRootPath)).lexically_normal();
    scrivi::util::JsonDoc doc;
    doc.setString("path", S(projectRootPath));
    doc.setString("folderName", (root.has_filename() ? root : root.parent_path()).filename().string());
    if (auto text = abiServices().fileSystem->readTextFile((root / "project.json").string()); text.ok()) {
        if (auto p = scrivi::schemas::parseProject(text.value()); p.ok()) doc.setString("createdAt", p.value().createdAt);
    }
    const auto w = scrivi::util::walkPackage(root, std::chrono::steady_clock::now() + std::chrono::seconds(10));   // Q5
    doc.setBool("complete", w.complete);
    if (w.complete) {
        doc.setInt64("sizeBytes", static_cast<std::int64_t>(w.bytes));
        if (w.newest != std::filesystem::file_time_type::min()) {
            // file_clock → system_clock by the two clocks' "now" (clock_cast is not in every standard library we build on).
            const auto sys = std::chrono::system_clock::now()
                + std::chrono::duration_cast<std::chrono::system_clock::duration>(w.newest - std::filesystem::file_time_type::clock::now());
            const std::time_t tt = std::chrono::system_clock::to_time_t(sys);
            std::tm tm{};
#if defined(_WIN32)
            gmtime_s(&tm, &tt);
#else
            gmtime_r(&tt, &tm);
#endif
            std::ostringstream ss;
            ss << std::put_time(&tm, "%Y-%m-%dT%H:%M:%SZ");
            doc.setString("lastModified", ss.str());
        }
    }
    return heap(okEnvelope(std::move(doc)));
}

// T-0647 (SP-200): the Properties tab's Project and World sections. See scrivi.h.
const char* scrivi_get_project_metrics(const char* projectRootPath)
{
    SCRIVI_PROJECT_READ(projectRootPath);
    const std::string root = S(projectRootPath);
    auto svc = abiServices();
    scrivi::util::JsonDoc doc;

    // Scenes and chapters: the warm project index (built once at open), never a walk.
    std::int64_t scenes = 0;
    std::set<std::string> chapters;
    withProjectIndex(root, svc, [&](const scrivi::manuscript::ProjectIndex& idx) {
        scenes = static_cast<std::int64_t>(idx.sceneCount());
        for (const auto& loc : idx.scenesInOrder()) chapters.insert(loc.chapterID.value);
    });
    doc.setInt64("sceneCount", scenes);
    doc.setInt64("chapterCount", static_cast<std::int64_t>(chapters.size()));

    // Worlds: each bound world's own index (one file), or the binding's cached index while the world is away.
    scrivi::worlds::WorldStore ws{svc};
    scrivi::objects::ObjectIndex index{svc};
    scrivi::worlds::WorldStore::BindingCache bindingCache;
    std::set<std::string> worldObjects;
    auto ids = ws.listBoundWorldIDs(root);
    for (const auto& worldID : ids.ok() ? ids.value() : std::vector<std::string>{}) {
        const auto res = ws.resolve(root, worldID, &bindingCache);
        std::map<scrivi::ObjectKind, std::int64_t> counts;
        bool fromCache = true;
        std::string name;
        if (res.status == scrivi::worlds::WorldStatus::available) {
            bool indeterminate = false;
            if (auto entries = index.loadWorldIndex(res.packagePath, &indeterminate); entries.ok() && !indeterminate) {
                fromCache = false;
                name = res.world.displayName;
                for (const auto& e : entries.value()) { ++counts[e.kind]; worldObjects.insert(e.objectID.value); }
            }
        }
        if (fromCache) {
            if (auto b = ws.loadBinding(root, worldID, &bindingCache); b.ok()) {
                name = b.value().displayName;
                for (const auto& e : b.value().cachedIndex) {
                    if (auto k = scrivi::objectKindFromName(e.kind)) ++counts[*k];
                    worldObjects.insert(e.objectID);
                }
            }
        }
        scrivi::util::JsonDoc w;
        w.setString("worldID", worldID);
        w.setString("displayName", name);
        w.setString("status", scrivi::worlds::worldStatusName(res.status));
        if (res.status == scrivi::worlds::WorldStatus::available) w.setString("path", res.packagePath);   // T-0663 Q4
        w.setBool("fromCache", fromCache);
        std::int64_t total = 0;
        for (const auto kind : scrivi::kAllStorableKinds) {   // the core's kind order; never a restated list
            const auto it = counts.find(kind);
            if (it == counts.end() || it->second == 0) continue;
            scrivi::util::JsonDoc k;
            k.setString("kind", scrivi::objectKindName(kind));
            k.setInt64("count", it->second);
            w.appendToArray("kinds", std::move(k));
            total += it->second;
        }
        w.setInt64("total", total);
        doc.appendToArray("worlds", std::move(w));
    }

    // Links: the relationship log, read once; a link is a world link when either end is a bound world's object.
    std::int64_t links = 0, worldLinks = 0;
    if (auto edges = scrivi::objects::RelationshipStore{svc}.load(root); edges.ok()) {
        for (const auto& e : edges.value()) {
            ++links;
            if (worldObjects.contains(e.fromID) || worldObjects.contains(e.toID)) ++worldLinks;
        }
    }
    scrivi::util::JsonDoc l;
    l.setInt64("total", links);
    l.setInt64("world", worldLinks);
    doc.setSubDoc("links", std::move(l));

    // History: the open store's own counts — memory only.
    scrivi::util::JsonDoc h;
    {
        auto& reg = historyRegistry();
        std::lock_guard<std::mutex> lock(reg.mutex);
        const auto it = reg.byRoot.find(root);
        h.setBool("open", it != reg.byRoot.end());
        if (it != reg.byRoot.end()) {
            h.setInt64("steps", it->second->service().eventCount());
            h.setInt64("bytes", it->second->segmentBytes());
        }
    }
    doc.setSubDoc("history", std::move(h));
    return heap(okEnvelope(std::move(doc)));
}

// ---------------------------------------------------------------------------
// Object discovery (EP-031 SP-098 T-0378) — §5.5
// ---------------------------------------------------------------------------

// ⚠️ C++ HELPERS INSIDE THE FILE'S `extern "C"` BLOCK.
//
// ⚠️ An anonymous namespace does NOT restore C++ linkage, so without this
// `extern "C++"` these inherit C linkage and Clang warns that they return types
// incompatible with C (-Wreturn-type-c-linkage) — here `std::map<std::string,
// std::string>`. ✅ Harmless in practice (nothing calls them across a C boundary),
// ⚠️ but it is a real linkage mismatch and it makes the app build noisy.
//
// ⚠️ SAME DEFECT, SAME FIX as the block below (fixed 2026-08-06) — ✅ this one was
// simply missed. ⚠️ Any future helper added inside this file's `extern "C"` span
// (lines 576-3520) needs the same wrapper.
extern "C++" {
namespace {

// ⚠️ T-0446 (SP-119): assetID → on-disk path, built ONCE per list call.
//
// Assets live at `assets/<category>/<filename>` — keyed by FILENAME, not by
// assetID — so a path is only obtainable by reading the asset sidecars. ⚠️ **That
// resolution is deliberately NOT persisted into the object index**: a path is
// volume-dependent and would go stale the moment a world's drive mounts
// elsewhere, and rebuilding the object index must not depend on the assets
// directory being readable. The index mirrors object files and nothing else.
//
// ⚠️ Built per CALL, never per row. A per-row lookup would be N directory scans
// in a 280pt inspector pane, which is exactly the cost D8 forbids: "a thumbnail
// that hangs the inspector would be a worse defect than no thumbnail at all."
//
// ⚠️ A world that is away simply contributes nothing — its assets are absent from
// the map, so `imagePath` comes back EMPTY rather than wrong. Empty means "not
// resolvable right now", which is the truth, and the caller renders the row
// exactly as it does for an object with no image at all.
std::map<std::string, std::string> assetPathsByID(
    const scrivi::CoreServices& svc,
    const std::string& projectRoot,
    const std::vector<scrivi::objects::ObjectIndexEntry>& entries) {

    std::map<std::string, std::string> byID;

    // Every distinct world touched by these entries, plus the project itself
    // (empty worldID). Each root is scanned at most once.
    std::set<std::string> roots;
    for (const auto& e : entries) {
        if (!e.imageAssetID.empty() || !e.imageThumbnailAssetID.empty()) {
            roots.insert(e.worldID);
        }
    }
    if (roots.empty()) { return byID; }   // no images anywhere: no scan at all

    scrivi::assets::AssetStore store{const_cast<scrivi::CoreServices&>(svc)};
    for (const auto& worldID : roots) {
        scrivi::ListAssetsRequest req;
        req.projectRootPath = projectRoot;
        req.worldID         = worldID;
        req.category        = scrivi::AssetCategory::image;
        auto r = store.list(req);
        if (!r.ok()) { continue; }        // unreadable root → those rows stay empty
        for (const auto& a : r.value().assets) {
            byID[a.meta.assetID] = a.assetPath;
        }
    }
    return byID;
}

void putObjectEntry(scrivi::util::JsonDoc& item,
                    const scrivi::objects::ObjectIndexEntry& e,
                    const std::map<std::string, std::string>* imagePaths = nullptr) {
    item.setString("objectID",    e.objectID.value);
    item.setString("kind",        scrivi::objectKindName(e.kind));
    item.setString("slug",        e.slug);
    item.setString("displayName", e.displayName);
    item.setString("worldID",     e.worldID);   // "" for project-scoped

    // ⚠️ The IDs travel too, but they are PLUMBING — identity for replace/remove.
    // ⚠️ **A writer never sees an assetID**: "the writer is not going to care what
    // the computer calls the image on the inside" (user ruling, 2026-08-23). What
    // the surface draws from is `imagePath`.
    if (!e.imageAssetID.empty()) {
        item.setString("imageAssetID", e.imageAssetID);
    }
    if (!e.imageThumbnailAssetID.empty()) {
        item.setString("imageThumbnailAssetID", e.imageThumbnailAssetID);
    }
    if (imagePaths != nullptr) {
        // ⚠️ Thumbnail PREFERRED for a list row (D8) — a card in a 280pt pane
        // should never decode a full-size image when a thumbnail exists.
        auto pick = [&](const std::string& id) -> std::string {
            if (id.empty()) { return {}; }
            auto it = imagePaths->find(id);
            return it == imagePaths->end() ? std::string{} : it->second;
        };
        auto path = pick(e.imageThumbnailAssetID);
        if (path.empty()) { path = pick(e.imageAssetID); }
        if (!path.empty()) { item.setString("imagePath", path); }
    }
}

} // namespace
} // extern "C++"

// `only`, when given, narrows the listing to those objectIDs (the Inspector's: a scene's far endpoints).
static EndpointPart objectsPart(const char* projectRootPath, std::optional<scrivi::ObjectKind> wanted,
                                const std::set<std::string>* only = nullptr) {
    auto svc = abiServices();
    scrivi::objects::ObjectIndex index{svc};
    auto r = index.loadAllVisible(S(projectRootPath));
    if (!r.ok()) return EndpointPart::failure(r.error());

    // T-0446: resolve image paths ONCE for the whole listing, over only the
    // entries actually being returned — a kind filter therefore also narrows how
    // many asset roots get scanned.
    std::vector<scrivi::objects::ObjectIndexEntry> visible;
    for (const auto& e : r.value()) {
        if (wanted && e.kind != *wanted) { continue; }
        if (only && !only->contains(e.objectID.value)) { continue; }
        visible.push_back(e);
    }
    const auto imagePaths = assetPathsByID(svc, S(projectRootPath), visible);

    scrivi::util::JsonDoc doc;
    for (const auto& e : visible) {
        scrivi::util::JsonDoc item;
        putObjectEntry(item, e, &imagePaths);
        doc.appendToArray("objects", std::move(item));
    }
    return EndpointPart::success(std::move(doc));
}

const char* scrivi_list_objects(const char* projectRootPath, const char* kindOrNull)
{
    SCRIVI_PROJECT_READ(projectRootPath);
    const std::string kindFilter = S(kindOrNull);
    std::optional<scrivi::ObjectKind> wanted;
    if (!kindFilter.empty()) {
        wanted = objectKindFromStr(kindFilter);
        // An unrecognised kind is an error, never an empty listing — silently
        // returning nothing would read as "you have no characters".
        if (!wanted) return heap(errorEnvelope(unknownObjectKindError(kindFilter)));
    }
    return partEnvelope(objectsPart(projectRootPath, wanted));
}

const char* scrivi_list_orphaned_objects(const char* projectRootPath)
{
    SCRIVI_PROJECT_READ(projectRootPath);
    auto svc = abiServices();
    const std::string root = S(projectRootPath);

    scrivi::objects::ObjectIndex index{svc};
    auto objectsR = index.loadAllVisible(root);
    if (!objectsR.ok()) return heap(errorEnvelope(objectsR.error()));

    scrivi::objects::RelationshipStore graph{svc};
    auto edgesR = graph.load(root);
    if (!edgesR.ok()) return heap(errorEnvelope(edgesR.error()));

    // §5.5: orphan = in the index, absent from EVERY endpoint in the edge map.
    // Pure set membership over resident structures — O(n), no I/O.
    std::unordered_set<std::string> related;
    for (const auto& e : edgesR.value()) {
        related.insert(e.fromID);
        related.insert(e.toID);
    }

    scrivi::util::JsonDoc doc;
    for (const auto& e : objectsR.value()) {
        if (related.contains(e.objectID.value)) { continue; }
        scrivi::util::JsonDoc item;
        putObjectEntry(item, e);
        doc.appendToArray("objects", std::move(item));
    }
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_promote_object(const char* projectRootPath,
                                  const char* objectID,
                                  const char* targetKind,
                                  const char* worldIDOrNull)
{
    SCRIVI_PROJECT_WRITE(projectRootPath);
    auto kind = objectKindFromStr(S(targetKind));
    if (!kind) return heap(errorEnvelope(unknownObjectKindError(S(targetKind))));

    auto svc = abiServices();
    scrivi::objects::ObjectStore store{svc};
    auto r = store.promote(S(projectRootPath), scrivi::ObjectID{S(objectID)},
                           *kind, S(worldIDOrNull));
    if (!r.ok()) return heap(errorEnvelope(r.error()));

    const auto& v = r.value();
    scrivi::util::JsonDoc doc;
    // The SAME objectID goes out that came in — callers can assert on it
    // directly rather than having to re-resolve the object.
    doc.setString("objectID", v.objectID.value);
    doc.setString("kind",     scrivi::objectKindName(v.kind));
    doc.setString("worldID",  v.worldID);
    doc.setString("fromPath", v.fromPath);
    doc.setString("path",     v.toPath);
    return heap(okEnvelope(std::move(doc)));
}

// ---------------------------------------------------------------------------
// Worlds (EP-031 SP-097)
// ---------------------------------------------------------------------------

// C++ helper, not part of the C ABI — see the note on the first helper block.
// ⚠️ `putWorld` returns void, so it does NOT trip -Wreturn-type-c-linkage today.
// ✅ Wrapped anyway: the linkage mismatch is real either way, and leaving one block
// unwrapped is how the next helper added here inherits C linkage silently.
extern "C++" {
namespace {

void putWorld(scrivi::util::JsonDoc& doc, const scrivi::worlds::WorldRecord& w) {
    doc.setString("worldID",     w.worldID);
    doc.setString("displayName", w.displayName);
    doc.setString("epochLabel",  w.epochLabel);
    doc.setString("createdAt",   w.createdAt);
    doc.setString("modifiedAt",  w.modifiedAt);
}

} // namespace
} // extern "C++"

const char* scrivi_create_world(const char* projectRootPath,
                                const char* packagePath,
                                const char* displayName,
                                const char* epochLabel)
{
    SCRIVI_PROJECT_WRITE(projectRootPath);
    auto svc = abiServices();
    scrivi::worlds::WorldStore store{svc};
    auto r = store.createWorld(S(projectRootPath), S(packagePath),
                               S(displayName), S(epochLabel));
    if (!r.ok()) return heap(errorEnvelope(r.error()));

    scrivi::util::JsonDoc doc;
    putWorld(doc, r.value());
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_add_world(const char* projectRootPath, const char* packagePath)
{
    SCRIVI_PROJECT_WRITE(projectRootPath);
    auto svc = abiServices();
    scrivi::worlds::WorldStore store{svc};
    auto r = store.addWorld(S(projectRootPath), S(packagePath));
    if (!r.ok()) return heap(errorEnvelope(r.error()));

    scrivi::util::JsonDoc doc;
    putWorld(doc, r.value());
    return heap(okEnvelope(std::move(doc)));
}

static EndpointPart worldsPart(const char* projectRootPath) {
    auto svc = abiServices();
    scrivi::worlds::WorldStore store{svc};
    auto r = store.listWorlds(S(projectRootPath));
    if (!r.ok()) return EndpointPart::failure(r.error());

    scrivi::util::JsonDoc doc;
    for (const auto& w : r.value()) {
        scrivi::util::JsonDoc item;
        item.setString("worldID",       w.worldID);
        item.setString("displayName",   w.displayName);
        item.setString("status",        scrivi::worlds::worldStatusName(w.status));
        // T-0440: WHY, when the core knows. Empty = no further detail.
        item.setString("statusReason",  w.statusReason);
        item.setString("packagePath",   w.packagePath);
        // ⚠️ T-0419 (I-0137): "where we looked", carried regardless of status.
        // NOT a verified path — see WorldResolution in WorldStore.hpp.
        item.setString("lastKnownPackagePath", w.lastKnownPackagePath);
        item.setInt64 ("epochOffsetMs", w.epochOffsetMs);
        doc.appendToArray("worlds", std::move(item));
    }
    return EndpointPart::success(std::move(doc));
}

const char* scrivi_list_worlds(const char* projectRootPath)
{
    SCRIVI_PROJECT_READ(projectRootPath);
    return partEnvelope(worldsPart(projectRootPath));
}

const char* scrivi_get_world_status(const char* projectRootPath, const char* worldID)
{
    SCRIVI_PROJECT_READ(projectRootPath);
    auto svc = abiServices();
    scrivi::worlds::WorldStore store{svc};
    auto res = store.resolve(S(projectRootPath), S(worldID));

    scrivi::util::JsonDoc doc;
    doc.setString("worldID",     S(worldID));
    doc.setString("status",      scrivi::worlds::worldStatusName(res.status));
    doc.setString("statusReason", res.statusReason);   // T-0440
    doc.setString("packagePath", res.packagePath);
    // ⚠️ T-0419 (I-0137): carried regardless of status; NOT a verified path.
    doc.setString("lastKnownPackagePath", res.lastKnownPackagePath);
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_get_world_binding(const char* projectRootPath, const char* worldID)
{
    SCRIVI_PROJECT_READ(projectRootPath);
    auto svc = abiServices();
    scrivi::worlds::WorldStore store{svc};
    auto r = store.loadBinding(S(projectRootPath), S(worldID));
    if (!r.ok()) return heap(errorEnvelope(r.error()));

    const auto& b = r.value();
    scrivi::util::JsonDoc doc;
    doc.setString("worldID",       b.worldID);
    doc.setString("displayName",   b.displayName);
    doc.setInt64 ("epochOffsetMs", b.epochOffsetMs);
    doc.setString("lastKnownPath", b.reference.lastKnownPath);
    doc.setString("lastKnownAbsolutePath", b.reference.lastKnownAbsolutePath);
    for (const auto& e : b.cachedIndex) {
        scrivi::util::JsonDoc item;
        item.setString("objectID",    e.objectID);
        item.setString("kind",        e.kind);
        item.setString("displayName", e.displayName);
        doc.appendToArray("cachedIndex", std::move(item));
    }
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_relink_world(const char* projectRootPath,
                                const char* worldID,
                                const char* newPackagePath)
{
    SCRIVI_PROJECT_WRITE(projectRootPath);
    auto svc = abiServices();
    scrivi::worlds::WorldStore store{svc};
    auto r = store.relink(S(projectRootPath), S(worldID), S(newPackagePath));
    if (!r.ok()) return heap(errorEnvelope(r.error()));

    scrivi::util::JsonDoc doc;
    doc.setString("worldID", S(worldID));
    doc.setBool("relinked",  true);
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_remove_world_reference(const char* projectRootPath, const char* worldID)
{
    SCRIVI_PROJECT_WRITE(projectRootPath);
    auto svc = abiServices();
    scrivi::worlds::WorldStore store{svc};
    auto r = store.removeReference(S(projectRootPath), S(worldID));
    if (!r.ok()) return heap(errorEnvelope(r.error()));

    scrivi::util::JsonDoc doc;
    doc.setString("worldID", S(worldID));
    doc.setBool("removed",   true);
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_set_world_epoch_offset(const char* projectRootPath,
                                          const char* worldID,
                                          long long epochOffsetMs)
{
    SCRIVI_PROJECT_WRITE(projectRootPath);
    auto svc = abiServices();
    scrivi::worlds::WorldStore store{svc};
    auto r = store.setWorldEpochOffset(S(projectRootPath), S(worldID), epochOffsetMs);
    if (!r.ok()) return heap(errorEnvelope(r.error()));

    scrivi::util::JsonDoc doc;
    doc.setString("worldID",       S(worldID));
    doc.setInt64 ("epochOffsetMs", epochOffsetMs);
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_set_timeline_epoch_offset(const char* projectRootPath,
                                             const char* worldID,
                                             const char* timelineID,
                                             long long epochOffsetMs)
{
    SCRIVI_PROJECT_WRITE(projectRootPath);
    auto svc = abiServices();
    scrivi::worlds::WorldStore store{svc};
    auto r = store.setTimelineEpochOffset(S(projectRootPath), S(worldID),
                                          S(timelineID), epochOffsetMs);
    if (!r.ok()) return heap(errorEnvelope(r.error()));

    scrivi::util::JsonDoc doc;
    doc.setString("timelineID",    S(timelineID));
    doc.setInt64 ("epochOffsetMs", epochOffsetMs);
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_resolve_timeline_project_times(const char* projectRootPath,
                                                  const char* worldID,
                                                  const char* timelineID)
{
    SCRIVI_PROJECT_READ(projectRootPath);
    auto svc = abiServices();
    scrivi::worlds::WorldStore store{svc};
    auto r = store.resolveTimelineProjectOffset(S(projectRootPath), S(worldID), S(timelineID));
    if (!r.ok()) return heap(errorEnvelope(r.error()));

    auto tl = store.timelineEpochOffset(S(projectRootPath), S(worldID), S(timelineID));
    auto b  = store.loadBinding(S(projectRootPath), S(worldID));

    scrivi::util::JsonDoc doc;
    doc.setString("worldID",    S(worldID));
    doc.setString("timelineID", S(timelineID));
    // The caller adds an event's own offsetMs to `projectOffsetMs`.
    doc.setInt64("projectOffsetMs",  r.value());
    doc.setInt64("timelineOffsetMs", tl.ok() ? tl.value() : 0);
    doc.setInt64("bindingOffsetMs",  b.ok() ? b.value().epochOffsetMs : 0);
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_list_object_kinds(void)
{
    // T-0429 (D5) — the cure for the restated-kind-list defect class, which has
    // now appeared EIGHT times (I-0113, SP-098's `source` table, SP-103's
    // kScannedKinds, SP-104's world skeleton, SP-104's Swift
    // ObjectCardKind.isWorldScoped, extractSearchableText's caller list, test
    // fixtures, and I-0141's header comment).
    //
    // ⚠️ The root cause was STRUCTURAL, not careless: nothing in the ABI exposed
    // a kind's scope, so Swift could not derive what the boundary never told it,
    // and restated it instead (`kind != "source"`, ObjectCard.swift:46).
    //
    // ⚠️ THIS LIST IS DERIVED AND MUST STAY DERIVED. It iterates
    // kAllStorableKinds and asks objectKindIsWorldScoped() — it does not
    // enumerate kinds, and it must never be "optimised" into a literal. A
    // hardcoded list here would be occurrence nine, inside the fix for
    // occurrence eight.
    //
    // `world` is deliberately absent: it is a container created by
    // scrivi_create_world, not a storable object kind, which is exactly why
    // kAllStorableKinds excludes it.
    scrivi::util::JsonDoc doc;
    for (auto kind : scrivi::kAllStorableKinds) {
        scrivi::util::JsonDoc item;
        item.setString("kind",         scrivi::objectKindName(kind));
        item.setString("subdir",       scrivi::objectKindSubdir(kind));
        item.setBool  ("isWorldScoped", scrivi::objectKindIsWorldScoped(kind));
        item.setBool  ("bibliographyOnly", scrivi::objectKindIsBibliographyOnly(kind));   // SP-260 Q2
        item.setString("home", scrivi::objectKindHomeName(scrivi::objectKindHome(kind)));   // SP-267 Q1
        doc.appendToArray("kinds", std::move(item));
    }
    doc.setInt("count", static_cast<int>(std::size(scrivi::kAllStorableKinds)));
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_list_relation_types(const char* projectRootPath)
{
    SCRIVI_PROJECT_READ(projectRootPath);
    auto svc = abiServices();
    scrivi::objects::RelationTypeStore store{svc};
    auto r = store.load(S(projectRootPath));
    if (!r.ok()) return heap(errorEnvelope(r.error()));

    // [SP-237] Q4: which types edges use, so a surface can say why their kinds are locked.
    scrivi::objects::RelationshipStore edgeStore{svc};
    auto edgesR = edgeStore.load(S(projectRootPath));
    if (!edgesR.ok()) return heap(errorEnvelope(edgesR.error()));
    std::set<std::string> used;
    for (const auto& e : edgesR.value()) { used.insert(e.relationType); }

    scrivi::util::JsonDoc doc;
    for (const auto& t : r.value()) {
        scrivi::util::JsonDoc item;
        item.setString("code",         t.code);
        item.setBool("builtIn", scrivi::objects::RelationTypeStore::isSeeded(t.code));
        item.setBool("inUse",   used.contains(t.code));
        item.setString("forwardLabel", t.forwardLabel);
        item.setString("inverseLabel", t.inverseLabel);
        // Absent key = any kind (never an explicit null — see RelationTypes.cpp).
        if (t.sourceIsScene)   { item.setString("sourceKind", "scene"); }
        else if (t.sourceKind) { item.setString("sourceKind", scrivi::objectKindName(*t.sourceKind)); }
        if (t.targetIsScene)   { item.setString("targetKind", "scene"); }
        else if (t.targetKind) { item.setString("targetKind", scrivi::objectKindName(*t.targetKind)); }
        item.setString("canonicalDirection",
                       t.canonicalDirection == scrivi::objects::CanonicalDirection::lexical
                           ? "lexical" : "source-to-target");
        item.setBool("symmetric", t.symmetric);
        doc.appendToArray("types", std::move(item));
    }
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_upsert_relation_type(
    const char* projectRootPath,
    const char* relationTypeJson)
{
    SCRIVI_PROJECT_WRITE(projectRootPath);
    auto parsedR = scrivi::util::parseJson(S(relationTypeJson));
    if (!parsedR.ok()) return heap(errorEnvelope(parsedR.error()));
    const auto& d = parsedR.value();

    scrivi::objects::RelationType t;
    t.code         = d.getString("code");   // empty = a new type; the core makes its code ([SP-237] Q3)
    t.forwardLabel = d.getString("forwardLabel");
    t.inverseLabel = d.getString("inverseLabel");

    // [SP-237] Q6: absent/empty = any kind; "scene"; or a storable kind. Anything else is REFUSED — `nullopt` from
    // objectKindFromName means "unrecognised", and reading it as "any kind" silently widened a misspelling.
    auto readEnd = [&](const char* key, std::optional<scrivi::ObjectKind>& kind, bool& isScene) {
        const std::string name = d.getString(key);
        isScene = (name == "scene");
        if (name.empty() || isScene) { return true; }
        kind = scrivi::objectKindFromName(name);
        return kind.has_value() && *kind != scrivi::ObjectKind::world;
    };
    if (!readEnd("sourceKind", t.sourceKind, t.sourceIsScene) || !readEnd("targetKind", t.targetKind, t.targetIsScene)) {
        return heap(errorEnvelope({.code = scrivi::ErrorCode::invalidArgument,
                                   .message = "unknown kind: sourceKind '" + d.getString("sourceKind")
                                              + "', targetKind '" + d.getString("targetKind") + "'"}));
    }

    t.canonicalDirection = d.getString("canonicalDirection") == "lexical"
        ? scrivi::objects::CanonicalDirection::lexical
        : scrivi::objects::CanonicalDirection::sourceToTarget;
    t.symmetric = d.getBool("symmetric");

    auto svc = abiServices();
    scrivi::objects::RelationTypeStore store{svc};
    auto r = store.upsert(S(projectRootPath), t);
    if (!r.ok()) return heap(errorEnvelope(r.error()));

    scrivi::util::JsonDoc doc;
    doc.setString("code", r.value().code);
    doc.setBool("saved",  true);
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_import_asset(
    const char* projectRootPath,
    const char* sourcePath,
    const char* category,
    const char* title,
    const char* identityID,
    const char* personaID,
    const char* authorDisplayName,
    const char* worldID,
    const char* projectID)
{
    SCRIVI_PROJECT_WRITE(projectRootPath);
    scrivi::ImportAssetRequest req;
    req.projectRootPath = S(projectRootPath);
    req.sourcePath      = S(sourcePath);
    req.category        = scrivi::assetCategoryFromString(S(category));
    req.title           = S(title);
    req.worldID         = S(worldID);
    req.projectID       = S(projectID);
    req.author = {
        scrivi::IdentityID{S(identityID)},
        scrivi::PersonaID {S(personaID)},
        S(authorDisplayName)
    };

    auto r = core().importAsset(req);
    if (!r.ok()) return heap(errorEnvelope(r.error()));

    const auto& v = r.value();
    scrivi::util::JsonDoc doc;
    doc.setString("assetID",     v.assetID);
    doc.setString("assetPath",   v.assetPath);
    doc.setString("sidecarPath", v.sidecarPath);
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_list_assets(
    const char* projectRootPath,
    const char* category,
    const char* worldID)
{
    SCRIVI_PROJECT_READ(projectRootPath);
    scrivi::ListAssetsRequest req;
    req.projectRootPath = S(projectRootPath);
    req.worldID         = S(worldID);
    std::string catStr  = S(category);
    if (!catStr.empty())
        req.category = scrivi::assetCategoryFromString(catStr);

    auto r = core().listAssets(req);
    if (!r.ok()) return heap(errorEnvelope(r.error()));

    const auto& v = r.value();
    scrivi::util::JsonDoc doc;
    // I-0143 (SP-116 T-0428): this array was built by string concatenation and
    // escaped nothing, so a title or filename containing a quote or backslash
    // emitted a malformed envelope. It is a real JSON array via appendToArray
    // now, like every other list endpoint in this file (see scrivi_list_scenes).
    //
    // T-0427 (D7) adds `assetPath`, which is what made the old form urgent
    // rather than merely latent: a filesystem path is the value most likely to
    // carry a backslash. The core already computed this path and returned it
    // from scrivi_import_asset; it was simply never disclosed again.
    for (const auto& a : v.assets) {
        scrivi::util::JsonDoc item;
        item.setString("assetID",   a.meta.assetID);
        item.setString("filename",  a.meta.filename);
        item.setString("category",  scrivi::assetCategoryString(a.meta.category));
        item.setString("title",     a.meta.title);
        item.setString("assetPath", a.assetPath);
        doc.appendToArray("assets", std::move(item));
    }
    doc.setInt("count", static_cast<int>(v.assets.size()));
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_remove_asset(
    const char* projectRootPath,
    const char* assetID,
    const char* worldID,
    const char* projectID)
{
    SCRIVI_PROJECT_WRITE(projectRootPath);
    scrivi::RemoveAssetRequest req;
    req.projectRootPath = S(projectRootPath);
    req.assetID         = S(assetID);
    req.worldID         = S(worldID);
    req.projectID       = S(projectID);

    auto r = core().removeAsset(req);
    if (!r.ok()) return heap(errorEnvelope(r.error()));

    const auto& v = r.value();
    scrivi::util::JsonDoc doc;
    doc.setString("assetID", v.assetID);
    doc.setBool("deleted",   v.deleted);
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_add_comment(
    const char* projectRootPath,
    const char* scopeKind,
    const char* targetID,
    const char* body,
    const char* identityID,
    const char* personaID,
    const char* authorDisplayName)
{
    SCRIVI_PROJECT_WRITE(projectRootPath);
    scrivi::AddCommentRequest req;
    req.projectRootPath = S(projectRootPath);
    req.scopeKind       = S(scopeKind);
    req.targetID        = S(targetID);
    req.body            = S(body);
    req.author = {
        scrivi::IdentityID{S(identityID)},
        scrivi::PersonaID {S(personaID)},
        S(authorDisplayName)
    };

    auto r = core().addComment(req);
    if (!r.ok()) return heap(errorEnvelope(r.error()));

    const auto& v = r.value();
    scrivi::util::JsonDoc doc;
    doc.setString("commentID", v.commentID);
    doc.setBool("added",       v.added);
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_list_comments(
    const char* projectRootPath,
    const char* scopeKind,
    const char* targetID)
{
    SCRIVI_PROJECT_READ(projectRootPath);
    scrivi::ListCommentsRequest req;
    req.projectRootPath = S(projectRootPath);
    req.scopeKind       = S(scopeKind);
    req.targetID        = S(targetID);

    auto r = core().listComments(req);
    if (!r.ok()) return heap(errorEnvelope(r.error()));

    const auto& v = r.value();
    scrivi::util::JsonDoc doc;
    doc.setString("scopeKind", v.scopeKind);
    doc.setString("targetID",  v.targetID);
    doc.setInt("count",        static_cast<int>(v.comments.size()));
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_resolve_comment(
    const char* projectRootPath,
    const char* scopeKind,
    const char* targetID,
    const char* commentID,
    const char* identityID,
    const char* personaID,
    const char* resolverDisplayName)
{
    SCRIVI_PROJECT_WRITE(projectRootPath);
    scrivi::ResolveCommentRequest req;
    req.projectRootPath = S(projectRootPath);
    req.scopeKind       = S(scopeKind);
    req.targetID        = S(targetID);
    req.commentID       = S(commentID);
    req.resolver = {
        scrivi::IdentityID{S(identityID)},
        scrivi::PersonaID {S(personaID)},
        S(resolverDisplayName)
    };

    auto r = core().resolveComment(req);
    if (!r.ok()) return heap(errorEnvelope(r.error()));

    const auto& v = r.value();
    scrivi::util::JsonDoc doc;
    doc.setString("commentID", v.commentID);
    doc.setBool("resolved",    v.resolved);
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_list_inbox(const char* projectRootPath)
{
    SCRIVI_PROJECT_READ(projectRootPath);
    scrivi::ListInboxRequest req;
    req.projectRootPath = S(projectRootPath);

    auto r = core().listInbox(req);
    if (!r.ok()) return heap(errorEnvelope(r.error()));

    const auto& v = r.value();
    std::string arr = "[";
    bool first = true;
    for (const auto& e : v.entries) {
        if (!first) arr += ",";
        first = false;
        arr += "\"" + e.filename + "\"";
    }
    arr += "]";
    scrivi::util::JsonDoc doc;
    doc.setInt("count",        static_cast<int>(v.entries.size()));
    doc.setString("filenames", arr);
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_import_from_inbox(
    const char* projectRootPath,
    const char* filename,
    const char* action,
    const char* category,
    const char* identityID,
    const char* personaID,
    const char* authorDisplayName)
{
    SCRIVI_PROJECT_WRITE(projectRootPath);
    static const auto actionFromStr = [](std::string_view s) -> scrivi::InboxAction {
        if (s == "ignore")     return scrivi::InboxAction::ignore;
        if (s == "deleteFile") return scrivi::InboxAction::deleteFile;
        return scrivi::InboxAction::importAsAsset;
    };

    scrivi::ImportFromInboxRequest req;
    req.projectRootPath = S(projectRootPath);
    req.filename        = S(filename);
    req.action          = actionFromStr(S(action));
    req.assetCategory   = scrivi::assetCategoryFromString(S(category));
    req.author = {
        scrivi::IdentityID{S(identityID)},
        scrivi::PersonaID {S(personaID)},
        S(authorDisplayName)
    };

    auto r = core().importFromInbox(req);
    if (!r.ok()) return heap(errorEnvelope(r.error()));

    const auto& v = r.value();
    scrivi::util::JsonDoc doc;
    doc.setString("actionTaken", v.actionTaken);
    doc.setString("resultPath",  v.resultPath);
    doc.setString("assetID",     v.assetID);
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_create_scene(
    const char* projectRootPath,
    const char* appSupportRoot,
    const char* projectID,
    const char* chapterID,
    const char* afterSceneID,
    const char* beforeSceneID,
    const char* identityID,
    const char* personaID,
    const char* displayName)
{
    SCRIVI_PROJECT_WRITE(projectRootPath);
    // T-0550 (SP-150) — ✅ per-chapter rebuild instead of a whole-index drop.
    // ⚠️ AC5b's contract is UNCHANGED: dropped on both sides by default, and the
    // partial rebuild is attempted only after the write SUCCEEDED, with the chapter
    // ids the core itself reported. See ChapterRebuildGuard.
    ChapterRebuildGuard scriviIndexGuard{S(projectRootPath)};
    scrivi::CreateSceneRequest req;
    req.projectRootPath = S(projectRootPath);
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    req.appSupportRoot  = S(appSupportRoot);
    req.projectID       = scrivi::ProjectID{S(projectID)};
    req.chapterID       = scrivi::ChapterID{S(chapterID)};
    req.afterSceneID    = scrivi::SceneID  {S(afterSceneID)};
    req.beforeSceneID   = scrivi::SceneID  {S(beforeSceneID)};
    req.author = {
        scrivi::IdentityID{S(identityID)},
        scrivi::PersonaID {S(personaID)},
        S(displayName)
    };

    auto r = core().createScene(req);
    if (!r.ok()) return heap(errorEnvelope(r.error()));

    // ✅ One chapter gained a scene; every other chapter is carried over.
    (void)scriviIndexGuard.rebuildAfterWrite({r.value().chapterID});

    const auto& v = r.value();
    scrivi::util::JsonDoc doc;
    doc.setString("sceneID",      v.sceneID.value);
    doc.setString("chapterID",    v.chapterID.value);
    doc.setString("metadataPath", v.metadataPath);
    doc.setString("contentPath",  v.contentPath);
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_create_chapter(
    const char* projectRootPath,
    const char* appSupportRoot,
    const char* projectID,
    const char* identityID,
    const char* personaID,
    const char* displayName,
    const char* afterChapterID)
{
    SCRIVI_PROJECT_WRITE(projectRootPath);
    // T-0550 (SP-150) — ✅ per-chapter rebuild instead of a whole-index drop.
    // ⚠️ AC5b's contract is UNCHANGED: dropped on both sides by default, and the
    // partial rebuild is attempted only after the write SUCCEEDED, with the chapter
    // ids the core itself reported. See ChapterRebuildGuard.
    ChapterRebuildGuard scriviIndexGuard{S(projectRootPath)};
    scrivi::CreateChapterRequest req;
    req.projectRootPath = S(projectRootPath);
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    req.appSupportRoot  = S(appSupportRoot);
    req.projectID       = scrivi::ProjectID{S(projectID)};
    req.author = {
        scrivi::IdentityID{S(identityID)},
        scrivi::PersonaID {S(personaID)},
        S(displayName)
    };
    // Empty/null afterChapterID → append at the manuscript end (EP-027 P6 create-in-place).
    req.afterChapterID  = scrivi::ChapterID{S(afterChapterID)};

    auto r = core().createChapter(req);
    if (!r.ok()) return heap(errorEnvelope(r.error()));

    // ✅ The NEW chapter is not in the index yet; `rebuildChapters` reads it fresh
    // and carries every other chapter over.
    (void)scriviIndexGuard.rebuildAfterWrite({r.value().chapterID});

    const auto& v = r.value();
    scrivi::util::JsonDoc doc;
    doc.setString("chapterID",              v.chapterID.value);
    doc.setString("chapterMetadataPath",    v.chapterMetadataPath);
    doc.setString("firstSceneID",           v.firstSceneID.value);
    doc.setString("firstSceneMetadataPath", v.firstSceneMetadataPath);
    doc.setString("firstSceneContentPath",  v.firstSceneContentPath);
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_delete_scene(
    const char* projectRootPath,
    const char* sceneID)
{
    SCRIVI_PROJECT_WRITE(projectRootPath);
    // EP-039 AC5b (SP-131): this can move, add, remove or retime a scene, so the
    // derived index is dropped WHOLE and rebuilt on next use. ⚠️ Dropped on BOTH
    // sides — the work itself re-reads through the locator and would otherwise
    // leave a freshly-built PRE-WRITE index behind. See ProjectIndexInvalidation.
    const ProjectIndexInvalidation scriviIndexGuard{S(projectRootPath)};
    scrivi::DeleteSceneRequest req;
    req.projectRootPath = S(projectRootPath);
    req.sceneID         = scrivi::SceneID{S(sceneID)};

    auto r = core().deleteScene(req);
    if (!r.ok()) return heap(errorEnvelope(r.error()));

    const auto& v = r.value();
    scrivi::util::JsonDoc doc;
    doc.setString("sceneID", v.sceneID.value);
    doc.setBool("deleted",   v.deleted);
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_delete_chapter(
    const char* projectRootPath,
    const char* chapterID)
{
    SCRIVI_PROJECT_WRITE(projectRootPath);
    // T-0550 (SP-150) — ✅ per-chapter rebuild instead of a whole-index drop.
    // ⚠️ AC5b's contract is UNCHANGED: dropped on both sides by default, and the
    // partial rebuild is attempted only after the write SUCCEEDED, with the chapter
    // ids the core itself reported. See ChapterRebuildGuard.
    ChapterRebuildGuard scriviIndexGuard{S(projectRootPath)};
    scrivi::DeleteChapterRequest req;
    req.projectRootPath = S(projectRootPath);
    req.chapterID       = scrivi::ChapterID{S(chapterID)};

    auto r = core().deleteChapter(req);
    if (!r.ok()) return heap(errorEnvelope(r.error()));

    // ✅ The chapter is GONE from disk; `listChaptersByOrder` will not return it, so
    // its scenes fall out of the rebuilt vector without being named.
    (void)scriviIndexGuard.rebuildAfterWrite({r.value().chapterID});

    const auto& v = r.value();
    scrivi::util::JsonDoc doc;
    doc.setString("chapterID",    v.chapterID.value);
    doc.setInt("scenesDeleted",   v.scenesDeleted);
    doc.setBool("deleted",        v.deleted);
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_reorder_scene(
    const char* projectRootPath,
    const char* sceneID,
    const char* sourceChapterID,
    const char* targetChapterID,
    const char* afterSceneID)
{
    SCRIVI_PROJECT_WRITE(projectRootPath);
    // T-0550 (SP-150) — ✅ per-chapter rebuild instead of a whole-index drop.
    // ⚠️ AC5b's contract is UNCHANGED: dropped on both sides by default, and the
    // partial rebuild is attempted only after the write SUCCEEDED, with the chapter
    // ids the core itself reported. See ChapterRebuildGuard.
    ChapterRebuildGuard scriviIndexGuard{S(projectRootPath)};
    scrivi::ReorderSceneRequest req;
    req.projectRootPath  = S(projectRootPath);
    req.sceneID          = scrivi::SceneID  {S(sceneID)};
    req.sourceChapterID  = scrivi::ChapterID{S(sourceChapterID)};
    req.targetChapterID  = scrivi::ChapterID{S(targetChapterID)};
    req.afterSceneID     = scrivi::SceneID  {S(afterSceneID)};

    auto r = core().reorderScene(req);
    if (!r.ok()) return heap(errorEnvelope(r.error()));

    // ⚠️ A reorder can MOVE A SCENE BETWEEN CHAPTERS, so BOTH ends must be re-read.
    // ⛔ Naming only the target would leave the source chapter still listing a scene
    // that has left it.
    (void)scriviIndexGuard.rebuildAfterWrite(
        {r.value().sourceChapterID, r.value().targetChapterID});

    const auto& v = r.value();
    scrivi::util::JsonDoc doc;
    doc.setString("sceneID",             v.sceneID.value);
    doc.setString("sourceChapterID",     v.sourceChapterID.value);
    doc.setString("targetChapterID",     v.targetChapterID.value);
    doc.setString("metadataPath",        v.metadataPath);
    doc.setString("contentPath",         v.contentPath);
    doc.setString("chapterMetadataPath", v.chapterMetadataPath);
    doc.setBool("reordered",             v.reordered);
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_reorder_chapter(
    const char* projectRootPath,
    const char* chapterID,
    const char* afterChapterID)
{
    SCRIVI_PROJECT_WRITE(projectRootPath);
    // T-0550 (SP-150) — ✅ per-chapter rebuild instead of a whole-index drop.
    // ⚠️ AC5b's contract is UNCHANGED: dropped on both sides by default, and the
    // partial rebuild is attempted only after the write SUCCEEDED, with the chapter
    // ids the core itself reported. See ChapterRebuildGuard.
    ChapterRebuildGuard scriviIndexGuard{S(projectRootPath)};
    scrivi::ReorderChapterRequest req;
    req.projectRootPath = S(projectRootPath);
    req.chapterID       = scrivi::ChapterID{S(chapterID)};
    req.afterChapterID  = scrivi::ChapterID{S(afterChapterID)};

    auto r = core().reorderChapter(req);
    if (!r.ok()) return heap(errorEnvelope(r.error()));

    // ✅ The folder was renamed, so every scene path inside it changed — that chapter
    // is re-read. ⚠️ Its POSITION change is picked up by re-listing chapters, which
    // `rebuildChapters` always does.
    (void)scriviIndexGuard.rebuildAfterWrite({r.value().chapterID});

    const auto& v = r.value();
    scrivi::util::JsonDoc doc;
    doc.setString("chapterID",    v.chapterID.value);
    doc.setString("metadataPath", v.metadataPath);
    doc.setBool("reordered",      v.reordered);
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_rename_scene(
    const char* projectRootPath,
    const char* metadataPath,
    const char* newTitle)
{
    SCRIVI_PROJECT_WRITE(projectRootPath);
    // EP-039 AC5b (SP-131): this can move, add, remove or retime a scene, so the
    // derived index is dropped WHOLE and rebuilt on next use. ⚠️ Dropped on BOTH
    // sides — the work itself re-reads through the locator and would otherwise
    // leave a freshly-built PRE-WRITE index behind. See ProjectIndexInvalidation.
    const ProjectIndexInvalidation scriviIndexGuard{S(projectRootPath)};
    scrivi::RenameSceneRequest req;
    req.projectRootPath = S(projectRootPath);
    req.metadataPath    = S(metadataPath);
    req.newTitle        = S(newTitle);

    auto r = core().renameScene(req);
    if (!r.ok()) return heap(errorEnvelope(r.error()));

    const auto& v = r.value();
    scrivi::util::JsonDoc doc;
    doc.setString("metadataPath", v.metadataPath);
    doc.setString("newTitle",     v.newTitle);
    doc.setBool("renamed",        v.renamed);
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_rename_chapter(
    const char* projectRootPath,
    const char* metadataPath,
    const char* newTitle)
{
    SCRIVI_PROJECT_WRITE(projectRootPath);
    // EP-039 AC5b (SP-131): this can move, add, remove or retime a scene, so the
    // derived index is dropped WHOLE and rebuilt on next use. ⚠️ Dropped on BOTH
    // sides — the work itself re-reads through the locator and would otherwise
    // leave a freshly-built PRE-WRITE index behind. See ProjectIndexInvalidation.
    const ProjectIndexInvalidation scriviIndexGuard{S(projectRootPath)};
    scrivi::RenameChapterRequest req;
    req.projectRootPath = S(projectRootPath);
    req.metadataPath    = S(metadataPath);
    req.newTitle        = S(newTitle);

    auto r = core().renameChapter(req);
    if (!r.ok()) return heap(errorEnvelope(r.error()));

    const auto& v = r.value();
    scrivi::util::JsonDoc doc;
    doc.setString("metadataPath", v.metadataPath);
    doc.setString("newTitle",     v.newTitle);
    doc.setBool("renamed",        v.renamed);
    return heap(okEnvelope(std::move(doc)));
}

// ---- Merge — ⛔ RETIRED [SP-191] (Q3e): a cut of the break, and `scrivi_range_relabel` ---------------------------------

// ---- Timeline (EP-016 SP-039) -----------------------------------------------

// ---------------------------------------------------------------------------
// The timeline's five reads as PARTS (SP-173 / I-0285, D3). Each standalone endpoint returns one part; `scrivi_load_timeline`
// returns all five under ONE project lock, so they describe one state of the project (L2). One builder per part, shared by
// both paths: the composite cannot drift from the endpoints it replaces.
// ---------------------------------------------------------------------------
static EndpointPart timelineSettingsPart(const char* projectRootPath) {
    scrivi::GetTimelineRequest req;
    req.projectRootPath = S(projectRootPath);
    auto r = core().getTimeline(req);
    if (!r.ok()) return EndpointPart::failure(r.error());
    const auto& v = r.value();
    scrivi::util::JsonDoc doc;
    doc.setString("timelineID", v.timelineID);
    doc.setString("epochLabel", v.epochLabel);
    doc.setString("projectID",  v.projectID);
    doc.setString("createdAt",  v.createdAt);
    return EndpointPart::success(std::move(doc));
}

static EndpointPart storyTimesPart(const char* projectRootPath) {
    // EP-039 AC4 (SP-131 T-0515) — THE SPARSE BULK CALL.
    //
    // ⚠️ WHAT THIS REPLACES: the timeline called `scrivi_get_scene_story_time` ONCE PER
    // SCENE, and each of those resolved the WHOLE manuscript to locate one sidecar.
    // ✅ MEASURED at 234-251 s on a 1,153-scene manuscript — 78% of a ~300 s frozen open.
    //
    // ⚠️ SPARSE BY DESIGN. A record is returned ONLY for a scene whose story time is
    // EXPLICITLY SET. Scenes on the default chain are OMITTED — their offsets are
    // DERIVED (FR-022m) and cost nothing to omit.
    //
    // ⚠️ AN EMPTY RESULT IS THE COMMON CASE AND IS NOT AN ERROR. MEASURED on the
    // 1,203-sidecar fixture: ZERO scenes have a storyTime block — the key is `null`.
    // ✅ So this returns an EMPTY ARRAY and the timeline draws its default chain with NO
    // per-scene I/O at all. ⚠️ 234-251 s was spent discovering that nothing is set.
    //
    // ⚠️ THE EMPTY-ARRAY TRAP APPLIES, AND HERE EMPTY IS THE NORM.
    // `appendToArray` OMITS THE KEY ENTIRELY for an empty list, so a bare `{}` result is
    // ambiguous between "none set" and "the call failed". ✅ THE CALLER MUST USE THE
    // FAILURE SIGNAL (`ok`/`ScriviBridge::lastCallFailed()`), NEVER emptiness — reading
    // empty as failure would make a real timeline draw as blank.
    // ✅ `count` is emitted UNCONDITIONALLY below so the key is always present.
    const std::string root = S(projectRootPath);
    if (root.empty()) {
        return EndpointPart::failure({.code = scrivi::ErrorCode::invalidArgument,
                                      .message = "projectRootPath is required"});
    }

    auto services = abiServices();
    services.sceneLocator = nullptr;   // no recursion through the locator

    std::vector<std::pair<scrivi::SceneID, scrivi::manuscript::SceneStoryTime>> found;
    bool served = withProjectIndex(root, services,
        [&](const scrivi::manuscript::ProjectIndex& idx) {
            found = idx.explicitStoryTimes();
        });

    if (!served) {
        // ⚠️ The index could not be built. ✅ FALL BACK TO A REAL TRAVERSAL — never
        // report "nothing is set", which is what an empty array would claim (AC5a).
        scrivi::manuscript::ManuscriptOrderResolver resolver{services};
        auto scenesR = resolver.resolve(root);
        if (!scenesR.ok()) return EndpointPart::failure(scenesR.error());
        for (const auto& sc : scenesR.value()) {
            if (scrivi::manuscript::storyTimeIsExplicitlySet(sc.storyTime)) {
                found.emplace_back(sc.sceneID, sc.storyTime);
            }
        }
    }

    scrivi::util::JsonDoc doc;
    for (const auto& [sceneID, st] : found) {
        scrivi::util::JsonDoc item;
        item.setString("sceneID",        sceneID.value);
        item.setInt("offsetMs",          st.offsetMs);
        item.setString("offsetSource",   st.offsetSource);
        item.setInt("gapMs",             st.gapMs);
        item.setInt("durationMs",        st.durationMs);
        item.setString("durationSource", st.durationSource);
        item.setString("inferenceHint",  st.inferenceHint);
        item.setString("bandID",         st.bandID);
        item.setString("bandAssignedAt", st.bandAssignedAt);
        doc.appendToArray("storyTimes", std::move(item));
    }
    // ⚠️ ALWAYS PRESENT, even at zero — this is the unambiguous "the call ran" signal,
    // because `storyTimes` itself vanishes when the list is empty.
    doc.setInt("count", static_cast<long long>(found.size()));
    return EndpointPart::success(std::move(doc));
}

static EndpointPart storyStructurePart(const char* projectRootPath) {
    scrivi::GetStoryStructureRequest req;
    req.projectRootPath = S(projectRootPath);
    auto r = core().getStoryStructure(req);
    if (!r.ok()) return EndpointPart::failure(r.error());
    const auto& v = r.value();
    scrivi::util::JsonDoc doc;
    doc.setBool("hasStructure",   v.hasStructure);
    doc.setString("structureID",  v.structureID);
    doc.setString("bandLayoutJSON", v.bandLayoutJSON);
    return EndpointPart::success(std::move(doc));
}

static EndpointPart historicalEventsPart(const char* projectRootPath) {
    scrivi::ListHistoricalEventsRequest req;
    req.projectRootPath = S(projectRootPath);
    auto r = core().listHistoricalEvents(req);
    if (!r.ok()) return EndpointPart::failure(r.error());
    scrivi::util::JsonDoc doc;
    doc.setInt("count",        r.value().count);
    doc.setString("eventsJSON", r.value().eventsJSON);
    return EndpointPart::success(std::move(doc));
}

static EndpointPart importedTimelinesPart(const char* projectRootPath) {
    scrivi::ListImportedTimelinesRequest req;
    req.projectRootPath = S(projectRootPath);
    auto r = core().listImportedTimelines(req);
    if (!r.ok()) return EndpointPart::failure(r.error());
    scrivi::util::JsonDoc doc;
    doc.setInt("count",           r.value().count);
    doc.setString("timelinesJSON", r.value().timelinesJSON);
    // [I-0214] Files that could not be read or parsed. ⚠️ `rejectedCount` is emitted
    // ALWAYS — including 0 — so a caller can branch on it without the empty-array trap
    // (an omitted key is indistinguishable from a failed call: project_envelope_empty_vs_failed).
    doc.setInt("rejectedCount", static_cast<int>(r.value().rejected.size()));
    for (const auto& rej : r.value().rejected) {
        scrivi::util::JsonDoc rd;
        rd.setString("path",   rej.path);
        rd.setString("reason", rej.reason);
        doc.appendToArray("rejected", std::move(rd));
    }
    return EndpointPart::success(std::move(doc));
}

const char* scrivi_get_timeline(const char* projectRootPath) {
    SCRIVI_PROJECT_READ(projectRootPath);
    return partEnvelope(timelineSettingsPart(projectRootPath));
}

const char* scrivi_set_timeline_epoch_label(const char* projectRootPath, const char* label) {
    SCRIVI_PROJECT_WRITE(projectRootPath);
    scrivi::SetTimelineEpochLabelRequest req;
    req.projectRootPath = S(projectRootPath);
    req.label           = S(label);
    auto r = core().setTimelineEpochLabel(req);
    if (!r.ok()) return heap(errorEnvelope(r.error()));
    scrivi::util::JsonDoc doc;
    doc.setBool("updated", r.value().updated);
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_set_scene_story_time(const char* projectRootPath, const char* sceneID,
                                         int64_t offsetMs, const char* source,
                                         int64_t gapMs,
                                         int64_t durationMs, const char* durationSource) {
    SCRIVI_PROJECT_WRITE(projectRootPath);
    // EP-039 AC5b (SP-131): this can move, add, remove or retime a scene, so the
    // derived index is dropped WHOLE and rebuilt on next use. ⚠️ Dropped on BOTH
    // sides — the work itself re-reads through the locator and would otherwise
    // leave a freshly-built PRE-WRITE index behind. See ProjectIndexInvalidation.
    // T-0549 (SP-150) — ✅ patch-or-drop instead of an unconditional whole-index drop.
    StoryTimePatchGuard scriviIndexGuard{S(projectRootPath)};
    scrivi::SetSceneStoryTimeRequest req;
    req.projectRootPath = S(projectRootPath);
    req.sceneID.value   = S(sceneID);
    req.offsetMs        = offsetMs;
    req.source          = S(source);
    req.gapMs           = gapMs;
    req.durationMs      = durationMs;
    req.durationSource  = S(durationSource);
    auto r = core().setSceneStoryTime(req);
    // ⚠️ A FAILED write never patches -- the guard drops as before.
    if (!r.ok()) return heap(errorEnvelope(r.error()));

    // ✅ Patch with the sceneID the CORE echoed back, not the one the caller passed.
    (void)scriviIndexGuard.patchAfterWrite(r.value().sceneID);

    scrivi::util::JsonDoc doc;
    doc.setString("sceneID", r.value().sceneID.value);
    doc.setBool("updated",   r.value().updated);
    return heap(okEnvelope(std::move(doc)));
}

// --- Scene writing-tool card content (EP-030 SP-091) -----------------------

const char* scrivi_set_scene_tags(const char* projectRootPath, const char* sceneID,
                                   const char* tagsJson) {
    SCRIVI_PROJECT_WRITE(projectRootPath);
    scrivi::SetSceneTagsRequest req;
    req.projectRootPath = S(projectRootPath);
    req.sceneID.value   = S(sceneID);

    // Parse the caller's JSON array. A malformed payload is rejected rather than
    // silently treated as "no tags", which would wipe the writer's stored set.
    const std::string raw = S(tagsJson);
    if (!raw.empty()) {
        auto parsed = scrivi::util::parseJson("{\"tags\":" + raw + "}");
        if (!parsed.ok()) {
            return heap(errorEnvelope({.code = scrivi::ErrorCode::invalidArgument,
                                       .message = "tagsJson is not a valid JSON array"}));
        }
        req.tags = parsed.value().getStringArray("tags");
    }

    auto r = core().setSceneTags(req);
    if (!r.ok()) return heap(errorEnvelope(r.error()));
    scrivi::util::JsonDoc doc;
    doc.setString("sceneID", r.value().sceneID.value);
    doc.setBool("updated",   r.value().updated);
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_set_scene_outline(const char* projectRootPath, const char* sceneID,
                                      const char* outline) {
    SCRIVI_PROJECT_WRITE(projectRootPath);
    scrivi::SetSceneOutlineRequest req;
    req.projectRootPath = S(projectRootPath);
    req.sceneID.value   = S(sceneID);
    req.outline         = S(outline);
    auto r = core().setSceneOutline(req);
    if (!r.ok()) return heap(errorEnvelope(r.error()));
    scrivi::util::JsonDoc doc;
    doc.setString("sceneID", r.value().sceneID.value);
    doc.setBool("updated",   r.value().updated);
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_set_scene_todo(const char* projectRootPath, const char* sceneID,
                                   const char* todoJson) {
    SCRIVI_PROJECT_WRITE(projectRootPath);
    scrivi::SetSceneTodoRequest req;
    req.projectRootPath = S(projectRootPath);
    req.sceneID.value   = S(sceneID);

    const std::string raw = S(todoJson);
    if (!raw.empty()) {
        auto parsed = scrivi::util::parseJson("{\"todo\":" + raw + "}");
        if (!parsed.ok()) {
            return heap(errorEnvelope({.code = scrivi::ErrorCode::invalidArgument,
                                       .message = "todoJson is not a valid JSON array"}));
        }
        const auto& doc = parsed.value();
        const std::size_t n = doc.arraySize("todo");
        req.todo.reserve(n);
        for (std::size_t i = 0; i < n; ++i) {
            auto item = doc.arrayItem("todo", i);
            req.todo.push_back({item.getString("text"), item.getBool("done", false)});
        }
    }

    auto r = core().setSceneTodo(req);
    if (!r.ok()) return heap(errorEnvelope(r.error()));
    scrivi::util::JsonDoc doc;
    doc.setString("sceneID", r.value().sceneID.value);
    doc.setBool("updated",   r.value().updated);
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_list_story_times(const char* projectRootPath) {
    SCRIVI_PROJECT_READ(projectRootPath);
    return guarded([&]() -> const char* { return partEnvelope(storyTimesPart(projectRootPath)); });
}

static EndpointPart sceneNotesPart(const char* projectRootPath, const std::string& sceneID) {
    scrivi::GetSceneNotesRequest req;
    req.projectRootPath = S(projectRootPath);
    req.sceneID.value   = sceneID;
    auto r = core().getSceneNotes(req);
    if (!r.ok()) return EndpointPart::failure(r.error());
    const auto& v = r.value();

    scrivi::util::JsonDoc doc;
    doc.setString("sceneID", v.sceneID.value);
    doc.setString("title",                 v.title);
    doc.setString("createdAt",             v.createdAt);
    doc.setString("createdByDisplayName",  v.createdByDisplayName);
    doc.setString("modifiedAt",            v.modifiedAt);
    doc.setString("modifiedByDisplayName", v.modifiedByDisplayName);
    doc.setInt("wordCount",                v.wordCount);
    doc.setInt("characterCount",           v.characterCount);
    for (const auto& tag : v.tags) {
        doc.appendStringToArray("tags", tag);
    }
    doc.setString("outline", v.outline);
    for (const auto& item : v.todo) {
        scrivi::util::JsonDoc t;
        t.setString("text", item.text);
        t.setBool("done",   item.done);
        doc.appendToArray("todo", std::move(t));
    }
    if (auto o = scrivi::util::parseJson(v.origin); !v.origin.empty() && o.ok()) doc.setSubDoc("origin", std::move(o.value()));   // [SP-302]
    return EndpointPart::success(std::move(doc));
}

const char* scrivi_get_scene_notes(const char* projectRootPath, const char* sceneID) {
    SCRIVI_PROJECT_READ(projectRootPath);
    return partEnvelope(sceneNotesPart(projectRootPath, S(sceneID)));
}

// --- Inspector layout (EP-041 / SP-141, T-0507) -----------------------------
//
// ⚠️ These two close the [I-0197] Class B bypass. Before them, the Swift app and
// the Qt app EACH read and wrote `inspector-layout.json` themselves — and they had
// already drifted ([I-0215]: Linux preserved unknown keys, Apple dropped them).
//
// ⚠️ THE DOCUMENT IS OPAQUE HERE, BY RULING (2026-09-18). We parse it only far
// enough to prove it is a JSON object, then hand it back or store it verbatim. We
// never look inside. That is what makes unknown keys survive BY CONSTRUCTION
// rather than by a preservation mechanism someone has to remember to maintain —
// which is precisely the mechanism Apple failed to have in [I-0215].

// ⚠️ `extern "C++"` is REQUIRED here, not decoration: this helper sits inside the
// file's `extern "C"` span, and an anonymous namespace does NOT restore C++
// linkage. Without it Clang warns -Wreturn-type-c-linkage (it returns a
// std::string alias). ⚠️ The file already says this twice, at lines ~1193 and
// ~3341, and asks that any future helper in this span carry the same wrapper —
// ✅ this is that case, hit exactly as predicted.
extern "C++" {
namespace {

// ✅ [SP-167] (EP-047 AC1): the opaque-document contract below serves TWO files —
// `inspector-layout.json` and `project-settings.json` — through one pair of helpers,
// so the two contracts cannot drift the way the two apps' copies once did ([I-0215]).
scrivi::AbsolutePath opaqueDocumentPath(const std::string& projectRootPath, const char* fileName) {
    return scrivi::util::join(projectRootPath, fileName);
}

} // namespace
} // extern "C++"

static const char* getOpaqueDocument(const char* projectRootPath, const char* fileName) {
  return guarded([&]() -> const char* {
    const std::string root = S(projectRootPath);
    if (root.empty()) {
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument,
                                  "projectRootPath is required"));
    }

    auto services = abiServices();
    const auto path = opaqueDocumentPath(root, fileName);

    // ⚠️ ABSENT IS NOT AN ERROR (ruled 2026-09-21). Every project created before
    // this file existed has no layout, so `absent` is the NORMAL first answer for
    // a real writer's project — reporting it as a failure would make the common
    // case look broken ([I-0222] precedent).
    auto existsR = services.fileSystem->exists(path);
    if (!existsR.ok()) return heap(errorEnvelope(existsR.error()));
    if (!existsR.value()) {
        scrivi::util::JsonDoc doc;
        doc.setString("status", "absent");
        return heap(okEnvelope(std::move(doc)));
    }

    auto textR = services.fileSystem->readTextFile(path);
    if (!textR.ok()) {
        // ⛔ UNREADABLE IS REPORTED, NOT REPAIRED, AND NOT OVERWRITTEN. The
        // writer's layout may be recoverable by hand; destroying it on open would
        // remove that chance. The app defaults AND warns — it cannot do the second
        // half if we collapse this into `absent`.
        scrivi::util::JsonDoc doc;
        doc.setString("status",  "unreadable");
        doc.setString("message", textR.error().message);
        return heap(okEnvelope(std::move(doc)));
    }

    auto parsed = scrivi::util::parseJson(textR.value());
    if (!parsed.ok()) {
        scrivi::util::JsonDoc doc;
        doc.setString("status",  "unreadable");
        doc.setString("message", parsed.error().message);
        return heap(okEnvelope(std::move(doc)));
    }

    scrivi::util::JsonDoc doc;
    doc.setString("status", "ok");
    doc.setSubDoc("document", std::move(parsed.value()));
    return heap(okEnvelope(std::move(doc)));
  });
}

static const char* putOpaqueDocument(const char* projectRootPath, const char* fileName,
                                     const char* documentJson) {
  return guarded([&]() -> const char* {
    const std::string root = S(projectRootPath);
    if (root.empty()) {
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument,
                                  "projectRootPath is required"));
    }

    const std::string text = S(documentJson);
    if (text.empty()) {
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument,
                                  "documentJson is required"));
    }

    // ⚠️ THE ONE THING WE VALIDATE, AND WHY. The document's INTERIOR is the app's
    // business, but "is it an object at all" is ours: a non-object here would make
    // the file unreadable to every future GET, so storing it would manufacture the
    // corruption the read path exists to report. This is the boundary of the
    // opaque ruling, not an exception to it.
    auto parsed = scrivi::util::parseJson(text);
    if (!parsed.ok()) {
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument,
                                  "documentJson is not valid JSON: "
                                      + parsed.error().message));
    }
    // A JSON array, number or string parses cleanly and is still unusable here.
    // ⚠️ An EMPTY OBJECT is LEGAL — a writer may legitimately clear their layout —
    // so the test is the document's SHAPE, not whether it has any keys.
    if (!parsed.value().isObject()) {
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument,
                                  "documentJson must be a JSON object"));
    }

    // ⚠️ WRITING OVER AN UNREADABLE FILE IS ALLOWED. The read path leaves damage
    // alone; a PUT is the writer's explicit act and must not be blocked by the
    // state of what it replaces.
    //
    // Atomic (temp + rename), the same discipline every other schema here uses: an
    // interrupted save must not truncate the live file. A HALF file would not parse
    // and would take the writer's whole card layout with it.
    auto wrote = scrivi::util::atomicWriteTextFile(opaqueDocumentPath(root, fileName),
                                                   parsed.value().dump(2));
    if (!wrote.ok()) return heap(errorEnvelope(wrote.error()));

    scrivi::util::JsonDoc doc;
    doc.setBool("saved", true);
    return heap(okEnvelope(std::move(doc)));
  });
}

const char* scrivi_get_inspector_layout(const char* projectRootPath) {
    SCRIVI_PROJECT_READ(projectRootPath);
    return getOpaqueDocument(projectRootPath, "inspector-layout.json");
}

const char* scrivi_put_inspector_layout(const char* projectRootPath, const char* documentJson) {
    SCRIVI_PROJECT_WRITE(projectRootPath);
    return putOpaqueDocument(projectRootPath, "inspector-layout.json", documentJson);
}

// --- Project settings (EP-047 AC1, SP-167) ----------------------------------
// ✅ Settings that TRAVEL with the project ([I-0278]): the same opaque contract as the
// inspector layout. The apps define the keys (`docs/Scrivi_Project_Package_Structure_v0_1.md`).
const char* scrivi_get_project_settings(const char* projectRootPath) {
    SCRIVI_PROJECT_READ(projectRootPath);
    return getOpaqueDocument(projectRootPath, "project-settings.json");
}

const char* scrivi_put_project_settings(const char* projectRootPath, const char* documentJson) {
    SCRIVI_PROJECT_WRITE(projectRootPath);
    return putOpaqueDocument(projectRootPath, "project-settings.json", documentJson);
}

// --- Authorship (EP-058 S1, SP-209) -----------------------------------------
// Design: docs/Scrivi_Authorship_Design_v0_2.md. Each endpoint takes a project OR a world package root; the guard locks
// that path, so a world's files are written one call at a time like a project's.

// A WRITE guard: the first call on a world seeds its authors (Q2).
const char* scrivi_get_authors(const char* projectRootOrWorldPath, const char* identityID, const char* projectRootPath) {
    SCRIVI_PROJECT_WRITE(projectRootOrWorldPath);
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(projectRootOrWorldPath, "projectRootOrWorldPath");
    const scrivi::IdentityID identity{S(identityID)};
    scrivi::identity::AuthorStore store{abiServices(), S(projectRootOrWorldPath)};
    auto has = store.hasAuthorFiles();
    if (!has.ok()) return heap(errorEnvelope(has.error()));
    // Q2: a world without author files takes the opening project's writing-as author for this identity.
    if (!has.value() && *S(projectRootPath) != '\0' && !identity.value.empty()) {
        auto from = scrivi::identity::AuthorStore{abiServices(), S(projectRootPath)}.read(identity);
        if (!from.ok()) return heap(errorEnvelope(from.error()));
        if (from.value().writingAs) {
            if (auto r = store.seed(identity, *from.value().writingAs); !r.ok()) return heap(errorEnvelope(r.error()));
        }
    }
    auto view = store.read(identity);
    if (!view.ok()) return heap(errorEnvelope(view.error()));
    scrivi::util::JsonDoc doc;
    appendAuthorsView(doc, view.value());
    return heap(okEnvelope(std::move(doc)));
  });
}

const char* scrivi_set_authors(const char* projectRootOrWorldPath, const char* authorsJson) {
    SCRIVI_PROJECT_WRITE(projectRootOrWorldPath);
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(projectRootOrWorldPath, "projectRootOrWorldPath");
    auto parsed = scrivi::util::parseJson(S(authorsJson));
    if (!parsed.ok()) return heap(errorEnvelope(parsed.error()));
    if (!parsed.value().isObject() || !parsed.value().contains("authors")) {
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "authorsJson must be {\"authors\": [...]}"));
    }
    std::vector<scrivi::identity::AuthorEdit> edits;
    for (std::size_t i = 0; i < parsed.value().arraySize("authors"); ++i) {
        const auto item = parsed.value().arrayItem("authors", i);
        edits.push_back({item.getString("personaID"), item.getString("displayName")});
    }
    if (auto r = scrivi::identity::AuthorStore{abiServices(), S(projectRootOrWorldPath)}.setAuthors(edits); !r.ok()) {
        return heap(errorEnvelope(r.error()));
    }
    scrivi::util::JsonDoc doc;
    doc.setBool("saved", true);
    return heap(okEnvelope(std::move(doc)));
  });
}

const char* scrivi_set_writing_as(const char* projectRootOrWorldPath, const char* identityID, const char* personaID) {
    SCRIVI_PROJECT_WRITE(projectRootOrWorldPath);
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(projectRootOrWorldPath, "projectRootOrWorldPath");
    if (auto r = scrivi::identity::AuthorStore{abiServices(), S(projectRootOrWorldPath)}.setWritingAs(
            scrivi::IdentityID{S(identityID)}, scrivi::PersonaID{S(personaID)});
        !r.ok()) {
        return heap(errorEnvelope(r.error()));
    }
    scrivi::util::JsonDoc doc;
    doc.setBool("saved", true);
    return heap(okEnvelope(std::move(doc)));
  });
}

// SP-277 (T-0841) Q2: where the Hall keeps its editions, pen names and arrangement — `<appSupportRoot>/hall-folder.json`
// ({schema, folder, asked}) names a folder the writer chose; none (or "") is the app-support folder itself, as before.
// R7: a chosen folder that is not there is UNAVAILABLE — nothing is read from or written to the device in its place, except the
// pen names' last copy (Q3), and nothing is created.
static std::mutex& hallFolderMutex() { static std::mutex m; return m; }

extern "C++" {
namespace {
struct HallPlace {
    std::string device;   // appSupportRoot
    std::string root;     // the chosen folder, or `device`
    bool chosen = false;
    bool asked = false;
    bool available = true;
};

scrivi::Result<HallPlace> hallPlace(const std::string& appSupportRoot) {
    using R = scrivi::Result<HallPlace>;
    std::lock_guard lock(hallFolderMutex());
    auto fs = abiServices().fileSystem;
    HallPlace out{.device = appSupportRoot, .root = appSupportRoot};
    const auto path = scrivi::util::join(appSupportRoot, "hall-folder.json");
    auto there = fs->exists(path);
    if (!there.ok()) return R::failure(there.error());
    if (!there.value()) return R::success(std::move(out));
    auto text = fs->readTextFile(path);
    if (!text.ok()) return R::failure(text.error());
    auto parsed = scrivi::util::parseJson(text.value());
    if (!parsed.ok() || !parsed.value().isObject()) return R::failure(scrivi::util::inFile(
        parsed.ok() ? scrivi::Error{scrivi::ErrorCode::parseError, "hall-folder.json is not a JSON object"} : parsed.error(), path));
    out.asked = parsed.value().getBool("asked");
    const std::string folder = parsed.value().getString("folder");
    if (folder.empty()) return R::success(std::move(out));
    out.root = folder;
    out.chosen = true;
    std::error_code ec;   // the one check of the folder; on a dead share it is the one wait
    out.available = std::filesystem::is_directory(folder, ec);
    return R::success(std::move(out));
}

scrivi::Error hallUnavailable(const HallPlace& place) {
    return {scrivi::ErrorCode::ioError, "the Hall's folder is not available", place.root, "hallFolderUnavailable"};
}

// The place, refused with R7's reason when its folder is not there.
scrivi::Result<HallPlace> availableHall(const std::string& appSupportRoot) {
    auto place = hallPlace(appSupportRoot);
    if (place.ok() && !place.value().available) return scrivi::Result<HallPlace>::failure(hallUnavailable(place.value()));
    return place;
}
}  // namespace
}  // extern "C++"

#define SCRIVI_HALL_PLACE(place, appSupportRoot)                                     \
    auto place##At = availableHall(S(appSupportRoot));                               \
    if (!place##At.ok()) return heap(errorEnvelope(place##At.error()));              \
    const HallPlace& place = place##At.value()

// Q4: `<appSupport>/pen-names.json` — the writer's own menu, outside every package. Not a secret, so not the SecureStore.
// SP-260 Q5: `entries:[{id, name}]` beside `penNames` (kept, same order) — a stable ID per pen name; a file without IDs gains
// them on its first read.
static std::mutex& penNamesMutex() { static std::mutex m; return m; }

extern "C++" {
namespace {
struct PenName { std::string id; std::string name; };
struct PenNames { std::vector<PenName> entries; std::string def; };

std::string newPenNameID() {
    const std::string raw = abiServices().uuidProvider->newObjectID().value;
    return "penname_" + raw.substr(raw.find('_') + 1);
}

std::string trimmedPenName(const std::string& raw) {
    const auto b = raw.find_first_not_of(" \t\r\n");
    return b == std::string::npos ? std::string{} : raw.substr(b, raw.find_last_not_of(" \t\r\n") - b + 1);
}

// Each name keeps the ID `prior` gives it; a name `prior` lacks gets a new one. `assigned` says whether any did.
std::vector<PenName> withIDs(const std::vector<std::string>& names, const std::vector<PenName>& prior, bool& assigned) {
    std::vector<PenName> out;
    for (const auto& n : names) {
        auto it = std::ranges::find(prior, n, &PenName::name);
        if (it == prior.end()) assigned = true;
        out.push_back({it != prior.end() ? it->id : newPenNameID(), n});
    }
    return out;
}

std::string penNamesText(const PenNames& menu) {
    scrivi::util::JsonDoc doc;
    doc.setString("schema", "scrivi.penNames.v1");
    for (const auto& e : menu.entries) {
        doc.appendStringToArray("penNames", e.name);
        scrivi::util::JsonDoc item;
        item.setString("id", e.id);
        item.setString("name", e.name);
        doc.appendToArray("entries", std::move(item));
    }
    doc.setString("default", menu.def);
    return doc.dump(2);
}

// Caller holds penNamesMutex. A missing file is an empty menu; a file without (or with stale) IDs is upgraded and written.
scrivi::Result<PenNames> loadPenNamesAt(const std::string& dir, bool upgrade) {
    auto fs = abiServices().fileSystem;
    const auto path = scrivi::util::join(dir, "pen-names.json");
    PenNames out;
    auto there = fs->exists(path);
    if (!there.ok()) return scrivi::Result<PenNames>::failure(there.error());
    if (!there.value()) return scrivi::Result<PenNames>::success(std::move(out));
    auto text = fs->readTextFile(path);
    if (!text.ok()) return scrivi::Result<PenNames>::failure(text.error());
    auto parsed = scrivi::util::parseJson(text.value());
    if (!parsed.ok()) return scrivi::Result<PenNames>::failure(scrivi::util::inFile(parsed.error(), path));
    std::vector<PenName> prior;
    for (std::size_t i = 0; i < parsed.value().arraySize("entries"); ++i) {
        const auto e = parsed.value().arrayItem("entries", i);
        if (!e.getString("id").empty()) prior.push_back({e.getString("id"), e.getString("name")});
    }
    bool assigned = false;
    out.entries = withIDs(parsed.value().getStringArray("penNames"), prior, assigned);
    out.def = parsed.value().getString("default");
    if (assigned && upgrade) {
        if (auto r = fs->atomicWriteTextFile(path, penNamesText(out)); !r.ok()) return scrivi::Result<PenNames>::failure(r.error());
    }
    return scrivi::Result<PenNames>::success(std::move(out));
}

// Q3: the device keeps the last list it read from a chosen folder, so New Project and the author prompt have names while the
// folder is away. A failed refresh costs only that copy.
void keepDeviceCopy(const HallPlace& place, const PenNames& menu) {
    if (!place.chosen) return;
    auto fs = abiServices().fileSystem;
    const auto path = scrivi::util::join(place.device, "pen-names.json");
    const std::string text = penNamesText(menu);
    if (auto now = fs->readTextFile(path); now.ok() && now.value() == text) return;
    if (fs->createDirectories(place.device).ok()) (void)fs->atomicWriteTextFile(path, text);
}

// Caller holds penNamesMutex. The folder's list; while it is away, the device's last copy (Q3).
scrivi::Result<PenNames> loadPenNames(const HallPlace& place) {
    if (!place.available) return loadPenNamesAt(place.device, false);
    auto menu = loadPenNamesAt(place.root, true);
    if (menu.ok()) keepDeviceCopy(place, menu.value());
    return menu;
}

// Q3: changing pen names is refused while the folder is away.
scrivi::Result<void> savePenNames(const HallPlace& place, const PenNames& menu) {
    if (!place.available) return scrivi::Result<void>::failure(hallUnavailable(place));
    auto fs = abiServices().fileSystem;
    if (!place.chosen) {
        if (auto r = fs->createDirectories(place.root); !r.ok()) return r;
    }
    if (auto r = fs->atomicWriteTextFile(scrivi::util::join(place.root, "pen-names.json"), penNamesText(menu)); !r.ok()) return r;
    keepDeviceCopy(place, menu);
    return scrivi::Result<void>::success();
}
}  // namespace
}  // extern "C++"

const char* scrivi_get_pen_names(const char* appSupportRoot) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    auto place = hallPlace(S(appSupportRoot));
    if (!place.ok()) return heap(errorEnvelope(place.error()));
    std::lock_guard lock(penNamesMutex());
    auto menu = loadPenNames(place.value());
    if (!menu.ok()) return heap(errorEnvelope(menu.error()));
    scrivi::util::JsonDoc out;
    for (const auto& e : menu.value().entries) {
        out.appendStringToArray("penNames", e.name);
        scrivi::util::JsonDoc item;
        item.setString("id", e.id);
        item.setString("name", e.name);
        out.appendToArray("entries", std::move(item));
    }
    out.setString("default", menu.value().def);
    return heap(okEnvelope(std::move(out)));
  });
}

const char* scrivi_put_pen_names(const char* appSupportRoot, const char* penNamesJson) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    auto parsed = scrivi::util::parseJson(S(penNamesJson));
    if (!parsed.ok()) return heap(errorEnvelope(parsed.error()));
    if (!parsed.value().isObject()) {
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "penNamesJson must be a JSON object"));
    }
    std::vector<std::string> names;
    for (const auto& raw : parsed.value().getStringArray("penNames")) {
        const std::string name = trimmedPenName(raw);
        if (name.empty()) return heap(errorEnvelope(scrivi::ErrorCode::validationError, "a pen name is empty"));
        if (std::ranges::find(names, name) != names.end()) {
            return heap(errorEnvelope(scrivi::ErrorCode::validationError, "a pen name is listed twice: " + name));
        }
        names.push_back(name);
    }
    const std::string def = parsed.value().getString("default");
    if (!def.empty() && std::ranges::find(names, def) == names.end()) {
        return heap(errorEnvelope(scrivi::ErrorCode::validationError, "the default is not one of the pen names"));
    }
    SCRIVI_HALL_PLACE(place, appSupportRoot);
    std::lock_guard lock(penNamesMutex());
    auto prior = loadPenNames(place);
    if (!prior.ok()) return heap(errorEnvelope(prior.error()));
    bool assigned = false;
    if (auto r = savePenNames(place, {withIDs(names, prior.value().entries, assigned), def}); !r.ok()) {
        return heap(errorEnvelope(r.error()));
    }
    scrivi::util::JsonDoc out;
    out.setBool("saved", true);
    return heap(okEnvelope(std::move(out)));
  });
}

const char* scrivi_rename_pen_name(const char* appSupportRoot, const char* penNameID, const char* newName) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    const std::string name = trimmedPenName(S(newName));
    if (name.empty()) return heap(errorEnvelope(scrivi::ErrorCode::validationError, "a pen name is empty"));
    SCRIVI_HALL_PLACE(place, appSupportRoot);
    std::lock_guard lock(penNamesMutex());
    auto menu = loadPenNames(place);
    if (!menu.ok()) return heap(errorEnvelope(menu.error()));
    auto& entries = menu.value().entries;
    auto it = std::ranges::find(entries, std::string(S(penNameID)), &PenName::id);
    if (it == entries.end()) return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "no such pen name"));
    if (auto other = std::ranges::find(entries, name, &PenName::name); other != entries.end() && other != it) {
        return heap(errorEnvelope(scrivi::ErrorCode::validationError, "a pen name is listed twice: " + name));
    }
    if (menu.value().def == it->name) menu.value().def = name;
    it->name = name;
    if (auto r = savePenNames(place, menu.value()); !r.ok()) return heap(errorEnvelope(r.error()));
    scrivi::util::JsonDoc out;
    out.setBool("saved", true);
    return heap(okEnvelope(std::move(out)));
  });
}

// ===== EP-063 S1 (SP-260): the Bibliography World and its editions =================================================
// Q1: one `.inkwynworld` in the app-support folder, reached by these endpoints alone (no project, no binding).
// Q3: an edition is `editions/<editionID>.json` (the generic object fields, so the World views read it, plus its own) and
// `editions/<editionID>/` (text.md, artwork.png). The folder lands first, by rename; the object last — no object, no edition.

static std::mutex& bibliographyMutex() { static std::mutex m; return m; }

extern "C++" {
namespace {
// The result of a C endpoint, taken and freed: its `result` object, or its error.
scrivi::Result<scrivi::util::JsonDoc> takeResult(const char* raw) {
    using R = scrivi::Result<scrivi::util::JsonDoc>;
    const std::string text = raw != nullptr ? raw : "";
    scrivi_free(raw);
    auto parsed = scrivi::util::parseJson(text);
    if (!parsed.ok()) return R::failure(parsed.error());
    if (!parsed.value().getBool("ok")) {
        const auto e = parsed.value().getSubDoc("error");
        return R::failure({.code = scrivi::ErrorCode::internalError, .message = e.getString("message"),
                           .detail = e.getString("detail")});
    }
    return R::success(parsed.value().getSubDoc("result"));
}

std::string bibliographyPkg(const HallPlace& place) { return scrivi::util::join(place.root, "Bibliography.inkwynworld"); }

// Caller holds bibliographyMutex. Finds or creates the place's `Bibliography.inkwynworld`; the folder holding it is created only
// when it is the app-support folder (a chosen one is never made — R7).
scrivi::Result<scrivi::worlds::WorldRecord> bibliographyWorld(const HallPlace& place) {
    using R = scrivi::Result<scrivi::worlds::WorldRecord>;
    auto svc = abiServices();
    const auto pkg = bibliographyPkg(place);
    const auto worldJson = scrivi::worlds::WorldStore::worldJsonPath(pkg);
    auto there = svc.fileSystem->exists(worldJson);
    if (!there.ok()) return R::failure(there.error());
    if (!there.value()) {
        if (!place.chosen) {
            if (auto r = svc.fileSystem->createDirectories(place.root); !r.ok()) return R::failure(r.error());
        }
        return scrivi::worlds::WorldStore{svc}.createWorld("", pkg, "Bibliography", "");
    }
    auto text = svc.fileSystem->readTextFile(worldJson);
    if (!text.ok()) return R::failure(text.error());
    auto w = scrivi::schemas::parseWorld(text.value());
    if (!w.ok()) return R::failure(scrivi::util::inFile(w.error(), worldJson));
    return w;
}

bool safeEditionID(const std::string& id) {
    return id.rfind("edition_", 0) == 0 && id.find_first_of("/\\") == std::string::npos && id.find("..") == std::string::npos;
}

// An edition object as the endpoints return it: the stored fields, `editionID` for `objectID`, paths made absolute.
scrivi::util::JsonDoc editionView(const scrivi::util::JsonDoc& stored, const std::string& pkg) {
    auto copy = scrivi::util::parseJson(stored.dump());
    scrivi::util::JsonDoc e = std::move(copy.value());
    const std::string id = stored.getString("objectID");
    e.setString("editionID", id);
    const auto folder = scrivi::util::join(scrivi::util::join(pkg, "editions"), id);
    e.setString("textPath", scrivi::util::join(folder, "text.md"));
    if (stored.contains("artwork")) e.setString("artworkPath", scrivi::util::join(folder, stored.getString("artwork")));
    if (const auto o = stored.getSubDoc("source").getString("original"); !o.empty()) e.setString("originalPath", scrivi::util::join(folder, o));
    return e;
}

// Caller holds bibliographyMutex. Every stored edition, oldest first (toldAt, then ID); an unreadable one is skipped.
scrivi::Result<std::vector<scrivi::util::JsonDoc>> readEditions(const std::string& pkg) {
    using R = scrivi::Result<std::vector<scrivi::util::JsonDoc>>;
    auto svc = abiServices();
    const auto dir = scrivi::util::join(pkg, "editions");
    std::vector<std::pair<std::string, scrivi::util::JsonDoc>> found;
    if (auto there = svc.fileSystem->exists(dir); there.ok() && there.value()) {
        auto files = svc.fileSystem->listDirectory(dir);
        if (!files.ok()) return R::failure(files.error());
        for (const auto& f : files.value()) {
            if (scrivi::util::extension(f) != ".json") continue;
            auto text = svc.fileSystem->readTextFile(f);
            if (!text.ok()) continue;
            auto doc = scrivi::util::parseJson(text.value());
            if (!doc.ok() || doc.value().getString("schema") != scrivi::schemas::objectSchemaTag(scrivi::ObjectKind::edition)) continue;
            found.emplace_back(doc.value().getString("toldAt") + doc.value().getString("objectID"), std::move(doc.value()));
        }
    }
    std::ranges::sort(found, {}, &std::pair<std::string, scrivi::util::JsonDoc>::first);
    std::vector<scrivi::util::JsonDoc> out;
    for (auto& [key, doc] : found) out.push_back(std::move(doc));
    return R::success(std::move(out));
}

std::optional<std::string> fileBytes(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return std::nullopt;
    return std::string(std::istreambuf_iterator<char>(in), {});
}

// SP-261 (T-0777): what makes two editions the same telling — the text, the artwork, and what the cover and reader show
// (title, subtitle, the authors' names, the typography). Not the IDs, the time, or a credit's penNameID.
struct Telling {
    std::string meta;
    std::optional<std::string> text;   // nullopt = unreadable: never the same as anything
    std::optional<std::string> art;    // nullopt = none
};

std::string tellingMeta(const scrivi::util::JsonDoc& e) {
    scrivi::util::JsonDoc m;
    m.setString("displayName", e.getString("displayName"));
    m.setString("subtitle", e.getString("subtitle"));
    for (std::size_t i = 0; i < e.arraySize("authors"); ++i) {
        m.appendStringToArray("authors", e.arrayItem("authors", i).getString("displayName"));
    }
    if (e.contains("typography")) m.setSubDoc("typography", e.getSubDoc("typography"));
    return m.dump(0);
}

Telling storedTelling(const scrivi::util::JsonDoc& e, const std::string& pkg) {
    const auto folder = scrivi::util::join(scrivi::util::join(pkg, "editions"), e.getString("objectID"));
    return {tellingMeta(e), fileBytes(scrivi::util::join(folder, "text.md")),
            e.contains("artwork") ? fileBytes(scrivi::util::join(folder, e.getString("artwork"))) : std::nullopt};
}

bool sameTelling(const Telling& a, const Telling& b) {
    return a.text && b.text && *a.text == *b.text && a.meta == b.meta && a.art == b.art;
}

// The same, of two stored editions. On a shared folder each read costs, so the files are read only while the two can still be
// the same: what the record says, then the sizes, then the text, then the artwork.
bool sameStoredTelling(const scrivi::util::JsonDoc& a, const scrivi::util::JsonDoc& b, const std::string& pkg) {
    if (tellingMeta(a) != tellingMeta(b)) return false;
    const auto file = [&](const scrivi::util::JsonDoc& e, const std::string& name) {
        return scrivi::util::join(scrivi::util::join(scrivi::util::join(pkg, "editions"), e.getString("objectID")), name);
    };
    const auto size = [](const std::string& path) -> std::optional<std::uintmax_t> {
        std::error_code ec;
        const auto n = std::filesystem::file_size(path, ec);
        return ec ? std::nullopt : std::optional(n);
    };
    const auto textA = file(a, "text.md"), textB = file(b, "text.md");
    if (size(textA) != size(textB)) return false;
    const bool artA = a.contains("artwork"), artB = b.contains("artwork");
    if (artA && artB && size(file(a, a.getString("artwork"))) != size(file(b, b.getString("artwork")))) return false;
    if (const auto text = fileBytes(textA); !text || text != fileBytes(textB)) return false;
    const auto art = [&](const scrivi::util::JsonDoc& e, bool has) { return has ? fileBytes(file(e, e.getString("artwork"))) : std::nullopt; };
    return art(a, artA) == art(b, artB);
}

// The editions identical to the one told before them, of the same work: (editionID, the earliest it repeats).
std::vector<std::pair<std::string, std::string>> duplicateEditions(const std::vector<scrivi::util::JsonDoc>& all,
                                                                   const std::string& pkg) {
    std::map<std::string, const scrivi::util::JsonDoc*> kept;   // workID → its last distinct telling
    std::vector<std::pair<std::string, std::string>> out;
    for (const auto& e : all) {
        auto it = kept.find(e.getString("workID"));
        if (it != kept.end() && sameStoredTelling(*it->second, e, pkg)) {
            out.emplace_back(e.getString("objectID"), it->second->getString("objectID"));
        } else {
            kept.insert_or_assign(e.getString("workID"), &e);
        }
    }
    return out;
}

// ===== SP-263 (EP-063 S3b, T-0780 / T-0782): admitted works, working copies, the exports =====

// JsonDoc does not copy: a copy is its text read back. And an array is reached item by item.
scrivi::util::JsonDoc copyOf(const scrivi::util::JsonDoc& d) { return std::move(scrivi::util::parseJson(d.dump(0)).value()); }

void copyArray(const scrivi::util::JsonDoc& from, std::string_view key, scrivi::util::JsonDoc& to, std::string_view toKey) {
    for (std::size_t i = 0; i < from.arraySize(key); ++i) to.appendToArray(toKey, from.arrayItem(key, i));
}

// SP-262 Q11: works.json {schema, links:{workID: projectID}} — the working project a work is linked to. Caller holds
// bibliographyMutex. A missing or unreadable file is no links.
std::map<std::string, std::string> readWorkLinks(const std::string& pkg) {
    std::map<std::string, std::string> out;
    auto text = abiServices().fileSystem->readTextFile(scrivi::util::join(pkg, "works.json"));
    if (!text.ok()) return out;
    auto doc = scrivi::util::parseJson(text.value());
    if (!doc.ok()) return out;
    const auto links = doc.value().getSubDoc("links");
    for (const auto& k : links.objectKeys()) out[k] = links.getString(k);
    return out;
}

scrivi::Result<void> writeWorkLinks(const std::string& pkg, const std::map<std::string, std::string>& links) {
    scrivi::util::JsonDoc d, l;
    d.setString("schema", "scrivi.works.v1");
    for (const auto& [w, p] : links) l.setString(w, p);
    d.setSubDoc("links", std::move(l));
    return abiServices().fileSystem->atomicWriteTextFile(scrivi::util::join(pkg, "works.json"), d.dump(2));
}

// SP-261 (I-0392): a named author the pen-name menu lacks joins it, so it has a tab and an ID. A failed save only costs the
// IDs: the credits keep their names. Caller holds penNamesMutex.
void growPenNames(const HallPlace& place, PenNames& menu, const std::vector<std::string>& names) {
    PenNames grown = menu;
    for (const auto& raw : names) {
        const std::string name = trimmedPenName(raw);
        if (name.empty() || std::ranges::find(grown.entries, name, &PenName::name) != grown.entries.end()) continue;
        grown.entries.push_back({newPenNameID(), name});
        if (grown.def.empty()) grown.def = name;
    }
    if (grown.entries.size() != menu.entries.size() && savePenNames(place, grown).ok()) menu = std::move(grown);
}

// Q6 (SP-260): a credit carries the pen name's ID when its name is one (exact, trimmed).
scrivi::util::JsonDoc creditFor(const std::string& raw, const PenNames& menu) {
    scrivi::util::JsonDoc credit;
    const std::string name = trimmedPenName(raw);
    credit.setString("displayName", name);
    if (auto it = std::ranges::find(menu.entries, name, &PenName::name); it != menu.entries.end()) credit.setString("penNameID", it->id);
    return credit;
}

// What an admitted original is: by its folder-ness and extension. PDF and EPUB are kept, never read (SP-262 Q10).
std::string originalFormat(const std::filesystem::path& p) {
    std::error_code ec;
    if (std::filesystem::is_directory(p, ec)) return "scrivener";
    std::string ext = p.extension().string();
    std::ranges::transform(ext, ext.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (ext == ".pdf") return "pdf";
    if (ext == ".epub") return "epub";
    if (ext == ".zip") return "scrivener";
    if (ext == ".docx") return "docx";
    if (ext == ".txt" || ext == ".text") return "text";
    if (ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".gif") return "image";   // I-0395: never read as Markdown
    return "markdown";
}

// Whether an original is read into text: not a PDF (kept as it is) or an image (I-0395: a page, not text).
// T-0784: an EPUB is read too — unless it is copy-protected, damaged or holds no text (fixed-layout pictures): then it is kept.
bool readsAsText(const std::string& format, const std::filesystem::path& source) {
    if (format == "epub") {
        std::error_code ec;
        if (std::filesystem::file_size(source, ec) > (512u << 20) || ec) return false;
        const auto bytes = fileBytes(source.string());
        return bytes && scrivi::manuscript::importEpub(*bytes).ok();
    }
    return format != "pdf" && format != "image";
}

// Q5 (SP-263): an original's identity — its bytes' SHA-256; a folder's, over every file's relative path and digest.
std::optional<std::string> originalDigest(const std::filesystem::path& p) {
    std::error_code ec;
    if (!std::filesystem::is_directory(p, ec)) {
        auto bytes = fileBytes(p.string());
        return bytes ? std::optional{scrivi::util::sha256Hex(*bytes)} : std::nullopt;
    }
    std::vector<std::string> rels;
    for (auto it = std::filesystem::recursive_directory_iterator(p, ec); !ec && it != std::filesystem::recursive_directory_iterator();
         it.increment(ec)) {
        if (it->is_regular_file(ec)) rels.push_back(std::filesystem::relative(it->path(), p, ec).generic_string());
    }
    if (ec) return std::nullopt;
    std::ranges::sort(rels);
    std::string all;
    for (const auto& r : rels) {
        auto bytes = fileBytes((p / r).string());
        if (!bytes) return std::nullopt;
        all += r + '\0' + scrivi::util::sha256Hex(*bytes) + '\n';
    }
    return scrivi::util::sha256Hex(all);
}

// A copy of an original — a file, or a `.scriv` folder whole. Nothing is left at `to` when it fails.
scrivi::Result<void> copyOriginal(const std::filesystem::path& from, const std::filesystem::path& to) {
    std::error_code ec;
    if (std::filesystem::is_directory(from, ec)) {
        std::filesystem::copy(from, to, std::filesystem::copy_options::recursive, ec);
        if (!ec) return scrivi::Result<void>::success();
        std::filesystem::remove_all(to, ec);
        return scrivi::Result<void>::failure({.code = scrivi::ErrorCode::ioError, .message = "the original could not be copied",
                                              .path = from.string()});
    }
    return abiServices().fileSystem->copyFileInBlocks(from.string(), to.string(), 1 << 20,
                                                       [] { return scrivi::Result<void>::success(); });
}

// SP-263 finding 3: a throwaway project — the admission's reading, and both exports' — removed with this, in every outcome.
struct Scratch {
    std::filesystem::path base;
    std::string root, support;
    Scratch() {
        const std::string raw = abiServices().uuidProvider->newObjectID().value;
        base = std::filesystem::temp_directory_path() / ("inkwyn-scratch-" + raw.substr(raw.find('_') + 1));
        root = (base / "work.inkwyn").string();
        support = (base / "support").string();
    }
    Scratch(const Scratch&) = delete;
    Scratch& operator=(const Scratch&) = delete;
    ~Scratch() { std::error_code ec; std::filesystem::remove_all(base, ec); }

    // The newProject a scratch import makes: its own app-support folder (so its workspace state goes with it), and the
    // unnamed "Scrivi" author until `shape` names others.
    [[nodiscard]] scrivi::util::JsonDoc newProject() const {
        scrivi::util::JsonDoc np;
        np.setString("projectRootPath", root);
        np.setString("appSupportRoot", support);
        np.setString("identityID", "bibliography");
        np.setString("personaID", "bibliography");
        np.setString("displayName", "Scrivi");
        return np;
    }
};

// Imports `source` as the project `newProject` names, then gives it `shape`: {title?, subtitle?, authors?:[{personaID?,
// displayName}], settings?:{…project-settings keys}}. A subtitle not given keeps the import's. → the import's result.
scrivi::Result<scrivi::util::JsonDoc> importShaped(const std::string& source, const scrivi::util::JsonDoc& newProject,
                                                   const scrivi::util::JsonDoc& shape) {
    using R = scrivi::Result<scrivi::util::JsonDoc>;
    scrivi::util::JsonDoc options;
    options.setSubDoc("newProject", copyOf(newProject));
    if (shape.getBool("links")) options.setBool("links", true);   // SP-273 Q10: an Arcade work's readable text keeps its links
    auto imported = takeResult(scrivi_import_manuscript(source.c_str(), options.dump().c_str()));
    if (!imported.ok()) return imported;
    const std::string root = newProject.getString("projectRootPath");
    if (const std::string title = shape.getString("title"); !title.empty()) {
        if (auto r = takeResult(scrivi_set_project_title(root.c_str(), title.c_str())); !r.ok()) return R::failure(r.error());
    }
    scrivi::util::JsonDoc settings = shape.getSubDoc("settings");   // empty when absent
    const std::string subtitle = shape.contains("subtitle") ? shape.getString("subtitle") : imported.value().getString("subtitle");
    if (!subtitle.empty()) settings.setString("subtitle", subtitle);
    if (!settings.objectKeys().empty()) {
        if (auto r = takeResult(scrivi_put_project_settings(root.c_str(), settings.dump().c_str())); !r.ok()) return R::failure(r.error());
    }
    if (shape.arraySize("authors") > 0) {
        scrivi::util::JsonDoc a;
        copyArray(shape, "authors", a, "authors");
        if (auto r = takeResult(scrivi_set_authors(root.c_str(), a.dump().c_str())); !r.ok()) return R::failure(r.error());
    }
    return imported;
}

// An edition's title, subtitle, credited names (the first with `personaID`, when given) and — `withType` — its typography, as a
// shape for importShaped.
scrivi::util::JsonDoc editionShape(const scrivi::util::JsonDoc& e, bool withType = true, const std::string& personaID = "") {
    scrivi::util::JsonDoc shape;
    shape.setString("title", e.getString("displayName"));
    shape.setString("subtitle", e.getString("subtitle"));
    for (std::size_t i = 0; i < e.arraySize("authors"); ++i) {
        scrivi::util::JsonDoc a;
        a.setString("displayName", e.arrayItem("authors", i).getString("displayName"));
        if (i == 0 && !personaID.empty()) a.setString("personaID", personaID);
        shape.appendToArray("authors", std::move(a));
    }
    if (withType && e.contains("typography")) shape.setSubDoc("settings", e.getSubDoc("typography"));
    return shape;
}

// Reads `editions/<id>.json`. Caller holds bibliographyMutex.
scrivi::Result<scrivi::util::JsonDoc> readEdition(const std::string& pkg, const std::string& id) {
    using R = scrivi::Result<scrivi::util::JsonDoc>;
    if (!safeEditionID(id)) return R::failure({.code = scrivi::ErrorCode::invalidArgument, .message = "not an edition ID"});
    auto text = abiServices().fileSystem->readTextFile(scrivi::util::join(scrivi::util::join(pkg, "editions"), id + ".json"));
    if (!text.ok()) return R::failure(text.error());
    return scrivi::util::parseJson(text.value());
}

// "1st", "2nd", "3rd", "4th", "11th"…
std::string ordinal(int n) {
    const int t = n % 100, u = n % 10;
    const char* s = (t >= 11 && t <= 13) ? "th" : u == 1 ? "st" : u == 2 ? "nd" : u == 3 ? "rd" : "th";
    return std::to_string(n) + s;
}

// "2026-12-03T…" → "3 December 2026"; anything else as it is.
std::string longDate(const std::string& iso) {
    static constexpr const char* months[] = {"January", "February", "March", "April", "May", "June", "July", "August",
                                             "September", "October", "November", "December"};
    if (iso.size() < 10 || iso[4] != '-' || iso[7] != '-') return iso;
    const int m = std::atoi(iso.substr(5, 2).c_str()), d = std::atoi(iso.substr(8, 2).c_str());
    if (m < 1 || m > 12 || d < 1) return iso;
    return std::to_string(d) + " " + months[m - 1] + " " + iso.substr(0, 4);
}

std::string groupedNumber(int64_t n) {
    std::string s = std::to_string(n);
    for (int i = static_cast<int>(s.size()) - 3; i > 0; i -= 3) s.insert(static_cast<std::size_t>(i), ",");
    return s;
}

// "A", "A and B", "A, B and C".
std::string joinedNames(const std::vector<std::string>& n) {
    std::string out;
    for (std::size_t i = 0; i < n.size(); ++i) out += (i == 0 ? "" : i + 1 == n.size() ? " and " : ", ") + n[i];
    return out;
}

// Whether `e` credits `pen`: by ID, or by name — an author the Tell could not match (SP-261 Q2), or a credit whose pen name is no
// longer in the menu (I-0409: a rename before the fix replaced the ID; the user ruled 2026-12-10 that such a credit is mended by name).
bool credits(const scrivi::util::JsonDoc& e, const PenName& pen, const PenNames& menu) {
    for (std::size_t i = 0; i < e.arraySize("authors"); ++i) {
        const auto a = e.arrayItem("authors", i);
        const std::string id = a.getString("penNameID");
        const bool known = !id.empty() && std::ranges::find(menu.entries, id, &PenName::id) != menu.entries.end();
        if (known ? id == pen.id : trimmedPenName(a.getString("displayName")) == pen.name) return true;
    }
    return false;
}

// SP-263 Q9: a bibliography as Markdown — a chapter per work (oldest first, by its first edition), or with `all`, a chapter per
// pen name over `##` works. A work shows its latest edition's title, subtitle, form, words and names, then every edition.
// shortcut: titles are written as they are — a `*` or `_` in one reads as emphasis; escape them if a writer's title does.
std::string bibliographyMarkdown(const std::vector<scrivi::util::JsonDoc>& all, const PenNames& menu, const std::string& penNameID) {
    std::map<std::string, int> numbers;
    std::vector<std::pair<const scrivi::util::JsonDoc*, int>> numbered;   // every edition, oldest first, with its number
    for (const auto& e : all) numbered.emplace_back(&e, ++numbers[e.getString("workID")]);

    auto works = [&](const std::function<bool(const scrivi::util::JsonDoc&)>& in, const std::string& pen, const std::string& hashes) {
        std::vector<std::string> order;   // workIDs by first edition
        for (const auto& [e, n] : numbered) {
            if (in(*e) && std::ranges::find(order, e->getString("workID")) == order.end()) order.push_back(e->getString("workID"));
        }
        std::string md;
        for (const auto& w : order) {
            const scrivi::util::JsonDoc* latest = nullptr;
            for (const auto& [e, n] : numbered) if (e->getString("workID") == w) latest = e;
            const auto& l = *latest;
            md += hashes + " " + (l.getString("displayName").empty() ? "Untitled" : l.getString("displayName")) + "\n\n";
            if (!l.getString("subtitle").empty()) md += "*" + l.getString("subtitle") + "*\n\n";
            std::vector<std::string> facts;
            if (const auto f = l.getSubDoc("literary").getString("form"); !f.empty()) {
                facts.push_back(f == "shortStory" ? "Short Story" : f == "novella" ? "Novella" : "Novel");
            }
            if (l.getString("textFormat") == "markdown") facts.push_back(groupedNumber(l.getInt64("wordCount")) + " words");
            if (!facts.empty()) md += facts[0] + (facts.size() > 1 ? " · " + facts[1] : "") + "\n\n";
            std::vector<std::string> names;
            for (std::size_t i = 0; i < l.arraySize("authors"); ++i) {
                const std::string a = l.arrayItem("authors", i).getString("displayName");
                if (a != pen) names.push_back(a);
            }
            if (!names.empty()) md += (pen.empty() ? "By " : "With ") + joinedNames(names) + "\n\n";
            for (const auto& [e, n] : numbered) {
                if (e->getString("workID") == w) md += ordinal(n) + " Edition — told " + longDate(e->getString("toldAt")) + "\n\n";
            }
        }
        return md;
    };
    if (!penNameID.empty()) {
        auto it = std::ranges::find(menu.entries, penNameID, &PenName::id);
        const PenName pen = it != menu.entries.end() ? *it : PenName{penNameID, ""};
        std::string md = works([&](const auto& e) { return credits(e, pen, menu); }, pen.name, "#");
        return md.empty() ? "No works have been told.\n" : md;
    }
    std::vector<PenName> ordered;   // the Hall's tab order: the default first
    for (const auto& p : menu.entries) if (p.name == menu.def) ordered.push_back(p);
    for (const auto& p : menu.entries) if (p.name != menu.def) ordered.push_back(p);
    std::string md;
    for (const auto& p : ordered) {
        const std::string part = works([&](const auto& e) { return credits(e, p, menu); }, "", "##");
        if (!part.empty()) md += "# " + p.name + "\n\n" + part;
    }
    const std::string unc = works([&](const auto& e) { return std::ranges::none_of(menu.entries, [&](const PenName& p) { return credits(e, p, menu); }); },
                                  "", "##");
    if (!unc.empty()) md += "# Uncredited\n\n" + unc;
    return md.empty() ? "No works have been told.\n" : md;
}
}  // namespace
}  // extern "C++"

const char* scrivi_bibliography_tell(const char* appSupportRoot, const char* projectRootPath) {
    SCRIVI_PROJECT_UNLOCKED(projectRootPath);
    // UNLOCKED: it composes the summary and export endpoints, each of which takes the project's lock itself.
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    SCRIVI_REQUIRE_PATH(projectRootPath, "projectRootPath");
    const std::string root = S(projectRootPath);
    // Q7: the project's queued writes land first, so the edition holds what the writer sees (as a READ guard would).
    if (!scrivi::abi::projectLockEntry(projectRootPath).queue.waitFor(0, std::chrono::milliseconds(-1))) {
        return heldQueueEnvelope(projectRootPath);
    }
    // shortcut: two locked reads, not one lock — a write landing between them could mix states; one lock when the export
    // logic is callable without its endpoint.
    auto summary = takeResult(scrivi_get_project_summary(projectRootPath));
    if (!summary.ok()) return heap(errorEnvelope(summary.error()));
    auto exported = takeResult(scrivi_export_manuscript(projectRootPath, R"({"format":"markdown"})"));
    if (!exported.ok()) return heap(errorEnvelope(exported.error()));
    auto svc = abiServices();
    std::string subtitle;
    scrivi::util::JsonDoc typography;   // SP-261 Q6 (a): the writer's CHOSEN type, as project-settings.json keeps it
    if (auto t = svc.fileSystem->readTextFile(scrivi::util::join(root, "project-settings.json")); t.ok()) {
        if (auto v = scrivi::util::parseJson(t.value()); v.ok() && v.value().isObject()) {
            subtitle = v.value().getString("subtitle");
            for (const char* k : {"typeface", "paragraphIndent"}) {
                if (v.value().contains(k)) typography.setString(k, v.value().getString(k));
            }
            for (const char* k : {"textSize", "indentEm"}) {
                if (v.value().contains(k)) typography.setDouble(k, v.value().getDouble(k));
            }
        }
    }

    SCRIVI_HALL_PLACE(place, appSupportRoot);
    std::lock_guard pens(penNamesMutex());
    auto menu = loadPenNames(place);
    if (!menu.ok()) return heap(errorEnvelope(menu.error()));
    std::lock_guard lock(bibliographyMutex());
    auto world = bibliographyWorld(place);
    if (!world.ok()) return heap(errorEnvelope(world.error()));
    const auto pkg = bibliographyPkg(place);
    const auto editionsDir = scrivi::util::join(pkg, "editions");

    const std::string raw = svc.uuidProvider->newObjectID().value;
    const std::string id = "edition_" + raw.substr(raw.find('_') + 1);
    const std::string toldAt = svc.clock->nowUTC();
    const auto& sum = summary.value();
    const std::string title = sum.getString("title");

    scrivi::util::JsonDoc ed;
    ed.setString("schema", scrivi::schemas::objectSchemaTag(scrivi::ObjectKind::edition));
    ed.setString("objectID", id);
    ed.setString("slug", scrivi::util::makeSlug(title));
    ed.setString("displayName", title);
    ed.setString("subtitle", subtitle);
    ed.setString("status", "active");
    ed.setString("createdAt", toldAt);
    ed.setString("modifiedAt", toldAt);
    ed.setString("notes", "");
    ed.setString("worldID", world.value().worldID);
    ed.setString("workID", sum.getString("projectID"));
    ed.setString("toldAt", toldAt);
    // SP-261 live pass: a named author not yet on the pen-name menu joins it (SP-210's rule — a name given as an author is a
    // pen name), so a co-author gets a tab and an ID. Q6: a named author whose name is a pen name carries its ID; unnamed, never.
    {
        std::vector<std::string> names;
        for (std::size_t i = 0; i < sum.arraySize("authors"); ++i) {
            const auto a = sum.arrayItem("authors", i);
            if (!a.getBool("unnamed")) names.push_back(a.getString("displayName"));
        }
        growPenNames(place, menu.value(), names);
        for (const auto& n : names) ed.appendToArray("authors", creditFor(n, menu.value()));
    }
    // SP-262 Q11: a project linked to a work (an admitted one's working copy) tells as that work.
    for (const auto& [w, p] : readWorkLinks(pkg)) {
        if (p == sum.getString("projectID")) ed.setString("workID", w);
    }
    scrivi::util::JsonDoc source;
    source.setString("projectID", sum.getString("projectID"));
    source.setString("projectTitleAtTell", title);
    ed.setSubDoc("source", std::move(source));
    ed.setBool("visible", true);   // I-Q8; withdrawing comes with the Trunk
    ed.setString("textFormat", "markdown");
    ed.setInt64("wordCount", sum.getInt64("wordCount"));
    if (!typography.objectKeys().empty()) ed.setSubDoc("typography", std::move(typography));   // absent = the defaults
    {   // SP-262 Q7 (T-0779): the work's form and bar at the Tell. Not part of a telling's sameness (T-0777): older editions lack it.
        scrivi::util::JsonDoc literary;
        literary.setString("form", sum.getString("form"));
        literary.setInt64("bar", sum.getInt64("bar"));
        ed.setSubDoc("literary", std::move(literary));
    }

    // T-0777: a Tell that changes nothing makes no edition — it answers with the work's latest, `unchanged`.
    auto told = readEditions(pkg);
    if (!told.ok()) return heap(errorEnvelope(told.error()));
    int number = 1;
    const scrivi::util::JsonDoc* latest = nullptr;
    for (const auto& e : told.value()) {
        if (e.getString("workID") == ed.getString("workID")) { ++number; latest = &e; }
    }
    if (latest != nullptr) {
        std::optional<std::string> art;
        if (sum.contains("artwork") && !sum.getSubDoc("artwork").getString("image").empty()) {
            art = fileBytes(scrivi::util::join(root, sum.getSubDoc("artwork").getString("image")));
        }
        if (sameTelling(storedTelling(*latest, pkg), {tellingMeta(ed), exported.value().getString("text"), art})) {
            auto view = editionView(*latest, pkg);
            view.setInt("editionNumber", number - 1);
            scrivi::util::JsonDoc out;
            out.setBool("unchanged", true);
            out.setSubDoc("edition", std::move(view));
            return heap(okEnvelope(std::move(out)));
        }
    }

    // The folder, whole, in a temporary place; then renamed into place; then the object. Any failure removes what landed.
    const auto tmp = scrivi::util::join(pkg, ".tell-" + id);
    const auto folder = scrivi::util::join(editionsDir, id);
    auto fail = [&](const scrivi::Error& e) {
        std::error_code ec;
        std::filesystem::remove_all(tmp, ec);
        std::filesystem::remove_all(folder, ec);
        return heap(errorEnvelope(e));
    };
    if (auto r = svc.fileSystem->createDirectories(tmp); !r.ok()) return fail(r.error());
    if (auto r = svc.fileSystem->atomicWriteTextFile(scrivi::util::join(tmp, "text.md"), exported.value().getString("text"));
        !r.ok()) return fail(r.error());
    if (sum.contains("artwork")) {
        const std::string image = sum.getSubDoc("artwork").getString("image");
        if (!image.empty()) {
            if (auto r = svc.fileSystem->copyFileInBlocks(scrivi::util::join(root, image), scrivi::util::join(tmp, "artwork.png"),
                                                          1 << 20, [] { return scrivi::Result<void>::success(); });
                !r.ok()) return fail(r.error());
            ed.setString("artwork", "artwork.png");
        }
    }
    if (auto r = svc.fileSystem->createDirectories(editionsDir); !r.ok()) return fail(r.error());
    if (auto r = svc.fileSystem->renamePath(tmp, folder); !r.ok()) return fail(r.error());
    if (auto r = svc.fileSystem->atomicWriteTextFile(scrivi::util::join(editionsDir, id + ".json"), ed.dump(2)); !r.ok()) {
        return fail(r.error());
    }
    scrivi::objects::ObjectIndexEntry entry;   // best-effort, as ObjectStore: a missing entry self-heals on rebuild
    entry.objectID = scrivi::ObjectID{id};
    entry.kind = scrivi::ObjectKind::edition;
    entry.slug = ed.getString("slug");
    entry.displayName = title;
    entry.worldID = world.value().worldID;
    (void)scrivi::objects::ObjectIndex{svc}.upsertWorld(pkg, entry);

    auto view = editionView(ed, pkg);
    view.setInt("editionNumber", number);
    scrivi::util::JsonDoc out;
    out.setSubDoc("edition", std::move(view));
    return heap(okEnvelope(std::move(out)));
  });
}

const char* scrivi_bibliography_list_editions(const char* appSupportRoot) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    SCRIVI_HALL_PLACE(place, appSupportRoot);
    std::lock_guard lock(bibliographyMutex());
    auto world = bibliographyWorld(place);
    if (!world.ok()) return heap(errorEnvelope(world.error()));
    const auto pkg = bibliographyPkg(place);
    auto all = readEditions(pkg);
    if (!all.ok()) return heap(errorEnvelope(all.error()));
    scrivi::util::JsonDoc out;
    out.setString("worldPath", pkg);
    out.setString("worldID", world.value().worldID);
    std::map<std::string, int> numbers;   // T-0776: an edition's place among its work's, counted here, never stored
    const auto links = readWorkLinks(pkg);
    for (const auto& e : all.value()) {
        auto view = editionView(e, pkg);
        view.setInt("editionNumber", ++numbers[e.getString("workID")]);
        // SP-263 AC2: the work's working project — its link, else the project it was told from.
        const auto link = links.find(e.getString("workID"));
        const std::string project = link != links.end() ? link->second : e.getSubDoc("source").getString("projectID");
        if (!project.empty()) view.setString("workProjectID", project);
        out.appendToArray("editions", std::move(view));
    }
    return heap(okEnvelope(std::move(out)));
  });
}

// T-0777: the editions identical to the one told before them (the earliest they repeat kept), and their removal.
const char* scrivi_bibliography_find_duplicate_editions(const char* appSupportRoot) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    SCRIVI_HALL_PLACE(place, appSupportRoot);
    std::lock_guard lock(bibliographyMutex());
    auto world = bibliographyWorld(place);
    if (!world.ok()) return heap(errorEnvelope(world.error()));
    const auto pkg = bibliographyPkg(place);
    auto all = readEditions(pkg);
    if (!all.ok()) return heap(errorEnvelope(all.error()));
    scrivi::util::JsonDoc out;
    for (const auto& [id, sameAs] : duplicateEditions(all.value(), pkg)) {
        scrivi::util::JsonDoc d;
        d.setString("editionID", id);
        d.setString("sameAs", sameAs);
        out.appendToArray("duplicates", std::move(d));
    }
    return heap(okEnvelope(std::move(out)));
  });
}

const char* scrivi_bibliography_collapse_duplicate_editions(const char* appSupportRoot, const char* editionIDsJson) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    auto parsed = scrivi::util::parseJson(S(editionIDsJson));
    if (!parsed.ok()) return heap(errorEnvelope(parsed.error()));
    const auto asked = parsed.value().getStringArray("editionIDs");
    SCRIVI_HALL_PLACE(place, appSupportRoot);
    std::lock_guard lock(bibliographyMutex());
    auto world = bibliographyWorld(place);
    if (!world.ok()) return heap(errorEnvelope(world.error()));
    auto svc = abiServices();
    const auto pkg = bibliographyPkg(place);
    const auto dir = scrivi::util::join(pkg, "editions");
    auto all = readEditions(pkg);
    if (!all.ok()) return heap(errorEnvelope(all.error()));
    scrivi::util::JsonDoc out;
    out.setBool("collapsed", true);
    // Only an edition that IS a duplicate now goes, whatever is asked: the earliest of each telling always stays.
    for (const auto& [id, sameAs] : duplicateEditions(all.value(), pkg)) {
        if (std::ranges::find(asked, id) == asked.end()) continue;
        // The object first (no object, no edition), then its folder and index entry.
        if (auto r = svc.fileSystem->removeFile(scrivi::util::join(dir, id + ".json")); !r.ok()) return heap(errorEnvelope(r.error()));
        std::error_code ec;
        std::filesystem::remove_all(scrivi::util::join(dir, id), ec);
        (void)scrivi::objects::ObjectIndex{svc}.eraseWorld(pkg, scrivi::ObjectID{id});
        out.appendStringToArray("removed", id);
    }
    return heap(okEnvelope(std::move(out)));
  });
}

const char* scrivi_bibliography_get_edition(const char* appSupportRoot, const char* editionID) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    const std::string id = S(editionID);
    if (!safeEditionID(id)) return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "not an edition ID"));
    SCRIVI_HALL_PLACE(place, appSupportRoot);
    std::lock_guard lock(bibliographyMutex());
    auto svc = abiServices();
    const auto pkg = bibliographyPkg(place);
    const auto dir = scrivi::util::join(pkg, "editions");
    auto text = svc.fileSystem->readTextFile(scrivi::util::join(dir, id + ".json"));
    if (!text.ok()) return heap(errorEnvelope(text.error()));
    auto doc = scrivi::util::parseJson(text.value());
    if (!doc.ok()) return heap(errorEnvelope(doc.error()));
    std::string body;   // SP-263: an admitted PDF or EPUB was kept, not read — it has no text
    if (doc.value().getString("textFormat") == "markdown") {
        auto read = svc.fileSystem->readTextFile(scrivi::util::join(scrivi::util::join(dir, id), "text.md"));
        if (!read.ok()) return heap(errorEnvelope(read.error()));
        body = std::move(read.value());
    }
    scrivi::util::JsonDoc out;
    out.setSubDoc("edition", editionView(doc.value(), pkg));
    out.setString("text", body);
    return heap(okEnvelope(std::move(out)));
  });
}

// ===== SP-263 (EP-063 S3b): Add a Completed Work…, Make a Working Copy, Export Work…, Export Bibliography… =============

const char* scrivi_bibliography_admit(const char* appSupportRoot, const char* sourcePath, const char* optionsJSON) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    SCRIVI_REQUIRE_PATH(sourcePath, "sourcePath");
    auto parsed = scrivi::util::parseJson(*S(optionsJSON) != '\0' ? S(optionsJSON) : "{}");
    if (!parsed.ok() || !parsed.value().isObject())
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "optionsJSON is not a JSON object"));
    const auto& o = parsed.value();
    std::filesystem::path source{S(sourcePath)};
    if (source.filename().empty()) source = source.parent_path();   // a folder named with a trailing `/`
    std::error_code ec;
    if (!std::filesystem::exists(source, ec))
        return heap(errorEnvelope(scrivi::ErrorCode::ioError, "the file cannot be read: " + source.string()));
    const std::string format = originalFormat(source);
    const bool readable = readsAsText(format, source);
    if (!readable && std::filesystem::file_size(source, ec) > (512u << 20))   // Q6
        return heap(errorEnvelope(scrivi::Error{scrivi::ErrorCode::invalidArgument, "the file is too large to keep",
                                                source.string(), "tooLarge"}));
    const auto digest = originalDigest(source);
    if (!digest) return heap(errorEnvelope(scrivi::ErrorCode::ioError, "the file cannot be read: " + source.string()));
    std::vector<std::string> names;
    for (const auto& n : o.getStringArray("authors")) if (!trimmedPenName(n).empty()) names.push_back(trimmedPenName(n));

    // SP-262 Q10: a readable original is read through the import into a scratch project; its Markdown export is the text.
    std::string title = o.getString("title"), subtitle = o.getString("subtitle"), text;
    int64_t words = 0;
    scrivi::util::JsonDoc report;
    if (readable) {
        Scratch scratch;
        scrivi::util::JsonDoc shape;
        if (!title.empty()) shape.setString("title", title);
        if (o.contains("subtitle")) shape.setString("subtitle", subtitle);
        for (const auto& n : names) {
            scrivi::util::JsonDoc a;
            a.setString("displayName", n);
            shape.appendToArray("authors", std::move(a));
        }
        auto imported = importShaped(source.string(), scratch.newProject(), shape);
        if (!imported.ok()) return heap(errorEnvelope(imported.error()));
        auto sum = takeResult(scrivi_get_project_summary(scratch.root.c_str()));
        if (!sum.ok()) return heap(errorEnvelope(sum.error()));
        auto md = takeResult(scrivi_export_manuscript(scratch.root.c_str(), R"({"format":"markdown"})"));
        if (!md.ok()) return heap(errorEnvelope(md.error()));
        title = sum.value().getString("title");
        if (!o.contains("subtitle")) subtitle = imported.value().getString("subtitle");
        words = sum.value().getInt64("wordCount");
        text = md.value().getString("text");
        copyArray(imported.value(), "report", report, "report");
    } else if (title.empty()) {
        title = source.stem().string();
    }
    // Q3: the form given, else guessed from the words with the Keep's thresholds; a PDF or EPUB, a novel.
    std::string form = o.getString("form");
    if (form.empty()) {
        form = !readable ? "novel"
             : words < static_cast<int64_t>(scrivi::keep::kSuggestNovellaAt) ? "shortStory"
             : words < static_cast<int64_t>(scrivi::keep::kSuggestNovelAt) ? "novella" : "novel";
    }
    if (form != "shortStory" && form != "novella" && form != "novel")
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "unknown literary form: " + form));

    SCRIVI_HALL_PLACE(place, appSupportRoot);
    std::lock_guard pens(penNamesMutex());
    auto menu = loadPenNames(place);
    if (!menu.ok()) return heap(errorEnvelope(menu.error()));
    std::lock_guard lock(bibliographyMutex());
    auto world = bibliographyWorld(place);
    if (!world.ok()) return heap(errorEnvelope(world.error()));
    const auto pkg = bibliographyPkg(place);
    const auto editionsDir = scrivi::util::join(pkg, "editions");
    auto told = readEditions(pkg);
    if (!told.ok()) return heap(errorEnvelope(told.error()));
    std::string already;   // Q5
    for (const auto& e : told.value()) {
        if (e.getSubDoc("source").getString("originalSHA256") == *digest) { already = e.getString("objectID"); break; }
    }
    if (o.getBool("preview") || (!already.empty() && !o.getBool("force"))) {
        scrivi::util::JsonDoc out;
        out.setString("title", title);
        out.setString("subtitle", subtitle);
        out.setString("format", format);
        out.setString("form", form);
        if (readable) out.setInt64("wordCount", words);
        copyArray(report, "report", out, "report");
        if (!already.empty()) out.setString("alreadyAdmitted", already);
        return heap(okEnvelope(std::move(out)));
    }

    auto svc = abiServices();
    const std::string raw = svc.uuidProvider->newObjectID().value;
    const std::string suffix = raw.substr(raw.find('_') + 1);
    const std::string id = "edition_" + suffix;
    const std::string toldAt = svc.clock->nowUTC();
    std::string ext = source.extension().string();
    const std::string original = "original" + ext;

    scrivi::util::JsonDoc ed;
    ed.setString("schema", scrivi::schemas::objectSchemaTag(scrivi::ObjectKind::edition));
    ed.setString("objectID", id);
    ed.setString("slug", scrivi::util::makeSlug(title));
    ed.setString("displayName", title);
    ed.setString("subtitle", subtitle);
    ed.setString("status", "active");
    ed.setString("createdAt", toldAt);
    ed.setString("modifiedAt", toldAt);
    ed.setString("notes", "");
    ed.setString("worldID", world.value().worldID);
    ed.setString("workID", "admission_" + suffix);
    ed.setString("toldAt", toldAt);
    growPenNames(place, menu.value(), names);
    for (const auto& n : names) ed.appendToArray("authors", creditFor(n, menu.value()));
    scrivi::util::JsonDoc src;
    src.setString("admittedFrom", source.filename().string());
    src.setString("format", format);
    src.setString("original", original);
    src.setString("originalSHA256", *digest);
    copyArray(report, "report", src, "report");
    ed.setSubDoc("source", std::move(src));
    ed.setBool("visible", true);
    ed.setString("textFormat", readable ? "markdown" : "none");
    if (readable) ed.setInt64("wordCount", words);
    scrivi::keep::Literary lit;
    lit.form = form;
    scrivi::util::JsonDoc literary;
    literary.setString("form", form);
    literary.setInt64("bar", static_cast<int64_t>(lit.effectiveBar()));
    ed.setSubDoc("literary", std::move(literary));

    // As a Tell: the folder whole in a temporary place, renamed into place, then the object. A failure removes what landed.
    const auto tmp = scrivi::util::join(pkg, ".admit-" + id);
    const auto folder = scrivi::util::join(editionsDir, id);
    auto fail = [&](const scrivi::Error& e) {
        std::filesystem::remove_all(tmp, ec);
        std::filesystem::remove_all(folder, ec);
        return heap(errorEnvelope(e));
    };
    if (auto r = svc.fileSystem->createDirectories(tmp); !r.ok()) return fail(r.error());
    if (readable) {
        if (auto r = svc.fileSystem->atomicWriteTextFile(scrivi::util::join(tmp, "text.md"), text); !r.ok()) return fail(r.error());
    }
    if (auto r = copyOriginal(source, std::filesystem::path(tmp) / original); !r.ok()) return fail(r.error());
    if (format == "epub") {   // SP-267 Q11 (T-0783): an EPUB's own cover is the edition's artwork
        if (auto bytes = fileBytes(source.string())) {
            if (auto facts = scrivi::arcade::readEpub(*bytes); facts.ok() && facts.value().cover) {
                const std::string art = "artwork" + facts.value().cover->extension;
                if (auto r = svc.fileSystem->atomicWriteTextFile(scrivi::util::join(tmp, art), facts.value().cover->bytes); !r.ok())
                    return fail(r.error());
                ed.setString("artwork", art);
            }
        }
    }
    if (auto r = svc.fileSystem->createDirectories(editionsDir); !r.ok()) return fail(r.error());
    if (auto r = svc.fileSystem->renamePath(tmp, folder); !r.ok()) return fail(r.error());
    if (auto r = svc.fileSystem->atomicWriteTextFile(scrivi::util::join(editionsDir, id + ".json"), ed.dump(2)); !r.ok()) {
        return fail(r.error());
    }
    scrivi::objects::ObjectIndexEntry entry;
    entry.objectID = scrivi::ObjectID{id};
    entry.kind = scrivi::ObjectKind::edition;
    entry.slug = ed.getString("slug");
    entry.displayName = title;
    entry.worldID = world.value().worldID;
    (void)scrivi::objects::ObjectIndex{svc}.upsertWorld(pkg, entry);

    auto view = editionView(ed, pkg);
    view.setInt("editionNumber", 1);
    scrivi::util::JsonDoc out;
    out.setSubDoc("edition", std::move(view));
    return heap(okEnvelope(std::move(out)));
  });
}

const char* scrivi_bibliography_make_working_copy(const char* appSupportRoot, const char* editionID, const char* optionsJSON) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    auto parsed = scrivi::util::parseJson(S(optionsJSON));
    if (!parsed.ok() || !parsed.value().isObject())
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "optionsJSON is not a JSON object"));
    const auto& o = parsed.value();
    SCRIVI_HALL_PLACE(place, appSupportRoot);
    const auto pkg = bibliographyPkg(place);
    scrivi::util::JsonDoc e;
    {
        std::lock_guard lock(bibliographyMutex());
        auto read = readEdition(pkg, S(editionID));
        if (!read.ok()) return heap(errorEnvelope(read.error()));
        e = std::move(read.value());
    }
    const std::string original = e.getSubDoc("source").getString("original");
    if (original.empty() || e.getString("textFormat") != "markdown")
        return heap(errorEnvelope(scrivi::Error{scrivi::ErrorCode::invalidArgument, "only a readable admitted work has a working copy",
                                                S(editionID), "notReadable"}));
    // Q7: from the ORIGINAL, as Import ▸ Manuscript… makes a project; then the edition's title, subtitle and authors — the
    // first author is the writer's own persona, renamed.
    scrivi::util::JsonDoc np;
    np.setString("projectRootPath", o.getString("projectRootPath"));
    np.setString("appSupportRoot", S(appSupportRoot));
    np.setString("identityID", o.getString("identityID"));
    np.setString("personaID", o.getString("personaID"));
    np.setString("displayName", e.arraySize("authors") > 0 ? e.arrayItem("authors", 0).getString("displayName") : "Scrivi");
    // The working copy keeps the import's own type, as Import ▸ Manuscript… does.
    const scrivi::util::JsonDoc shape = editionShape(e, false, o.getString("personaID"));
    const auto path = scrivi::util::join(scrivi::util::join(scrivi::util::join(pkg, "editions"), S(editionID)), original);
    auto imported = importShaped(path, np, shape);
    if (!imported.ok()) return heap(errorEnvelope(imported.error()));
    {
        std::lock_guard lock(bibliographyMutex());
        auto links = readWorkLinks(pkg);
        links[e.getString("workID")] = imported.value().getString("projectID");
        if (auto r = writeWorkLinks(pkg, links); !r.ok()) return heap(errorEnvelope(r.error()));
    }
    scrivi::util::JsonDoc out;
    out.setString("projectRoot", imported.value().getString("projectRoot"));
    out.setString("projectID", imported.value().getString("projectID"));
    copyArray(imported.value(), "report", out, "report");
    return heap(okEnvelope(std::move(out)));
  });
}

const char* scrivi_bibliography_export_edition(const char* appSupportRoot, const char* editionID, const char* optionsJSON) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    auto parsed = scrivi::util::parseJson(S(optionsJSON));
    if (!parsed.ok() || !parsed.value().isObject())
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "optionsJSON is not a JSON object"));
    const auto& o = parsed.value();
    SCRIVI_HALL_PLACE(place, appSupportRoot);
    const auto pkg = bibliographyPkg(place);
    scrivi::util::JsonDoc e;
    {
        std::lock_guard lock(bibliographyMutex());
        auto read = readEdition(pkg, S(editionID));
        if (!read.ok()) return heap(errorEnvelope(read.error()));
        e = std::move(read.value());
    }
    const auto folder = scrivi::util::join(scrivi::util::join(pkg, "editions"), S(editionID));
    if (o.getBool("original")) {   // Q8: The Original… — the admitted file as it was admitted
        const std::string original = e.getSubDoc("source").getString("original");
        if (original.empty() || o.getString("destPath").empty())
            return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "only an admitted work has an original, and destPath is required"));
        if (auto r = copyOriginal(std::filesystem::path(folder) / original, o.getString("destPath")); !r.ok()) return heap(errorEnvelope(r.error()));
        scrivi::util::JsonDoc out;
        out.setString("path", o.getString("destPath"));
        return heap(okEnvelope(std::move(out)));
    }
    if (e.getString("textFormat") != "markdown")
        return heap(errorEnvelope(scrivi::Error{scrivi::ErrorCode::invalidArgument, "this edition was kept, not read: export its original",
                                                S(editionID), "notReadable"}));
    // SP-262 Q12: the frozen text into a scratch project with the edition's title, byline and type, then the export as it is.
    Scratch scratch;
    auto made = importShaped(scrivi::util::join(folder, "text.md"), scratch.newProject(), editionShape(e));
    if (!made.ok()) return heap(errorEnvelope(made.error()));
    if (!e.getString("artwork").empty()) {   // the edition's cover, as the scratch work's artwork, so the ePub carries it
        const auto art = scrivi::util::join(folder, e.getString("artwork"));
        if (auto r = takeResult(scrivi_artwork_commit(scratch.root.c_str(), R"({"mode":"cover","design":{}})", art.c_str())); !r.ok())
            return heap(errorEnvelope(r.error()));
    }
    return scrivi_export_manuscript(scratch.root.c_str(), o.dump().c_str());
  });
}

const char* scrivi_bibliography_export(const char* appSupportRoot, const char* optionsJSON) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    auto parsed = scrivi::util::parseJson(S(optionsJSON));
    if (!parsed.ok() || !parsed.value().isObject())
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "optionsJSON is not a JSON object"));
    const auto& o = parsed.value();
    const std::string penNameID = o.getString("penNameID");
    std::string markdown, byline;
    {
        auto placeAt = availableHall(S(appSupportRoot));
        if (!placeAt.ok()) return heap(errorEnvelope(placeAt.error()));
        const HallPlace& place = placeAt.value();
        std::lock_guard pens(penNamesMutex());
        auto menu = loadPenNames(place);
        if (!menu.ok()) return heap(errorEnvelope(menu.error()));
        if (!penNameID.empty()) {
            auto it = std::ranges::find(menu.value().entries, penNameID, &PenName::id);
            if (it == menu.value().entries.end()) return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "unknown pen name: " + penNameID));
            byline = it->name;
        }
        std::lock_guard lock(bibliographyMutex());
        auto world = bibliographyWorld(place);
        if (!world.ok()) return heap(errorEnvelope(world.error()));
        auto all = readEditions(bibliographyPkg(place));
        if (!all.ok()) return heap(errorEnvelope(all.error()));
        markdown = bibliographyMarkdown(all.value(), menu.value(), penNameID);
    }
    // Q9: through the same exporters — a scratch project titled "Bibliography", by the pen name (all: by no one).
    Scratch scratch;
    std::filesystem::create_directories(scratch.base);
    const auto source = (scratch.base / "bibliography.md").string();
    if (auto r = abiServices().fileSystem->atomicWriteTextFile(source, markdown); !r.ok()) return heap(errorEnvelope(r.error()));
    scrivi::util::JsonDoc shape;
    shape.setString("title", "Bibliography");
    shape.setString("subtitle", "");
    if (!byline.empty()) {
        scrivi::util::JsonDoc a;
        a.setString("displayName", byline);
        shape.appendToArray("authors", std::move(a));
    }
    auto made = importShaped(source, scratch.newProject(), shape);
    if (!made.ok()) return heap(errorEnvelope(made.error()));
    return scrivi_export_manuscript(scratch.root.c_str(), o.dump().c_str());
  });
}

// ===== EP-064 S1 (SP-267, T-0797–T-0799): the Arcade World — collected works, Collections, History ===================
// Q4: one `.inkwynworld` in the app-support folder, beside the Bibliography's, reached by these endpoints alone. Q2: a collected
// work is `collected/<id>.json` and `collected/<id>/` (original.<ext>, text.md when readable, cover.<ext>); a Collection is
// `collections/<id>.json`. Q3: each object's History is `history/<id>.jsonl`, one line per change. Q9: a removed work waits in
// `removed/<id>/` (object.json, files/, memberships.json) until restored.

static std::mutex& arcadeMutex() { static std::mutex m; return m; }

extern "C++" {
namespace {
using JsonDoc = scrivi::util::JsonDoc;
using scrivi::util::join;

std::string arcadePkg(const std::string& appSupportRoot) { return join(appSupportRoot, "Arcade.inkwynworld"); }

// Caller holds arcadeMutex. Finds or creates the Arcade World (AC1).
scrivi::Result<scrivi::worlds::WorldRecord> arcadeWorld(const std::string& appSupportRoot) {
    using R = scrivi::Result<scrivi::worlds::WorldRecord>;
    auto svc = abiServices();
    const auto pkg = arcadePkg(appSupportRoot);
    const auto worldJson = scrivi::worlds::WorldStore::worldJsonPath(pkg);
    auto there = svc.fileSystem->exists(worldJson);
    if (!there.ok()) return R::failure(there.error());
    if (!there.value()) {
        if (auto r = svc.fileSystem->createDirectories(appSupportRoot); !r.ok()) return R::failure(r.error());
        return scrivi::worlds::WorldStore{svc}.createWorld("", pkg, "Arcade", "");
    }
    auto text = svc.fileSystem->readTextFile(worldJson);
    if (!text.ok()) return R::failure(text.error());
    auto w = scrivi::schemas::parseWorld(text.value());
    if (!w.ok()) return R::failure(scrivi::util::inFile(w.error(), worldJson));
    return w;
}

bool safeArcadeID(const std::string& id, std::string_view prefix) {
    return id.starts_with(prefix) && id.find_first_of("/\\") == std::string::npos && id.find("..") == std::string::npos;
}

std::string newSuffix() {
    const std::string raw = abiServices().uuidProvider->newObjectID().value;
    return raw.substr(raw.find('_') + 1);
}

// Q3: one line appended to the object's History. Nothing changed → nothing written.
scrivi::Result<void> appendHistory(const std::string& pkg, const std::string& id, const std::string& op, JsonDoc changes) {
    if (changes.objectKeys().empty() && op == "update") return scrivi::Result<void>::success();
    auto svc = abiServices();
    const auto dir = join(pkg, "history");
    if (auto r = svc.fileSystem->createDirectories(dir); !r.ok()) return r;
    JsonDoc line;
    line.setString("at", svc.clock->nowUTC());
    line.setString("op", op);
    // An op that changes no field (a remove, a delete, a restore) still writes an OBJECT, never null — every reader decodes a map.
    if (!changes.isObject()) changes = std::move(scrivi::util::parseJson("{}").value());
    line.setSubDoc("changes", std::move(changes));
    return svc.fileSystem->appendTextFile(join(dir, id + ".jsonl"), line.dump(-1) + "\n");
}

// The editable metadata (Q5), and the shape each takes: a string, or an array (of {name, role}, {scheme, value}, or strings).
constexpr std::array<std::string_view, 12> kMetadataFields{"title", "subtitle", "contributors", "publisher", "published",
                                                           "editionStatement", "identifiers", "language", "subjects",
                                                           "sourceURL", "acquiredAt", "notes"};
bool isArrayField(std::string_view f) { return f == "contributors" || f == "identifiers" || f == "subjects"; }

// Every field a work's History tracks (the metadata, and its cover).
JsonDoc workChanges(const JsonDoc& before, const JsonDoc& after) {
    JsonDoc changes;
    auto note = [&](std::string_view field) {
        if (before.sameMember(field, after)) return;
        JsonDoc change;
        change.copyMember("before", before, field);
        change.copyMember("after", after, field);
        changes.setSubDoc(field, std::move(change));
    };
    for (auto f : kMetadataFields) note(f);
    note("cover");
    return changes;
}

scrivi::Result<JsonDoc> readJsonFile(const std::string& path);

// SP-271 Q4: a work's reading state, beside `collected/` and never in it — a page turn never rewrites the work, and a
// Collection package (which copies `collected/`) leaves it out by construction. No History: reading is not authoring.
std::string readingPath(const std::string& pkg, const std::string& id) { return join(join(pkg, "reading"), id + ".json"); }

// Absent (never opened, never marked) = nullopt.
std::optional<JsonDoc> readReading(const std::string& pkg, const std::string& id) {
    auto d = readJsonFile(readingPath(pkg, id));
    if (!d.ok() || !d.value().isObject()) return std::nullopt;
    return std::move(d.value());
}

scrivi::Result<void> writeReading(const std::string& pkg, const std::string& id, JsonDoc& r) {
    auto svc = abiServices();
    r.setString("schema", "scrivi.arcade-reading.v1");
    if (auto made = svc.fileSystem->createDirectories(join(pkg, "reading")); !made.ok()) return made;
    return svc.fileSystem->atomicWriteTextFile(readingPath(pkg, id), r.dump(2));
}

// The state as the endpoints return it: without its schema tag.
JsonDoc readingView(const JsonDoc& r) {
    JsonDoc v = copyOf(r);
    v.erase("schema");
    if (!v.contains("status")) v.setString("status", "unread");
    return v;
}

// A stored work as the endpoints return it: `collectedID`, its paths made absolute, and its reading state (SP-271).
JsonDoc workView(const JsonDoc& stored, const std::string& pkg) {
    JsonDoc w = copyOf(stored);
    const std::string id = stored.getString("objectID");
    if (const auto r = readReading(pkg, id)) w.setSubDoc("reading", readingView(*r));
    const auto folder = join(join(pkg, "collected"), id);
    w.setString("collectedID", id);
    if (stored.getString("document") != "missing") {   // SP-270 Q11: imported without its document
        w.setString("originalPath", join(folder, stored.getSubDoc("source").getString("original")));
        if (stored.getString("textFormat") == "markdown") w.setString("textPath", join(folder, "text.md"));
    }
    if (const auto p = stored.getSubDoc("cover").getString("path"); !p.empty()) w.setString("coverPath", join(folder, p));
    return w;
}

scrivi::Result<JsonDoc> readJsonFile(const std::string& path) {
    auto text = abiServices().fileSystem->readTextFile(path);
    if (!text.ok()) return scrivi::Result<JsonDoc>::failure(text.error());
    auto doc = scrivi::util::parseJson(text.value());
    if (!doc.ok()) return scrivi::Result<JsonDoc>::failure(scrivi::util::inFile(doc.error(), path));
    return doc;
}

// Caller holds arcadeMutex. Every stored object of `kind`, by its `order` field then ID; an unreadable one is skipped.
std::vector<JsonDoc> readArcadeObjects(const std::string& pkg, scrivi::ObjectKind kind, std::string_view order) {
    auto svc = abiServices();
    const auto dir = join(pkg, std::string(scrivi::objectKindSubdir(kind)));
    std::vector<std::pair<std::string, JsonDoc>> found;
    if (auto there = svc.fileSystem->exists(dir); there.ok() && there.value()) {
        if (auto files = svc.fileSystem->listDirectory(dir); files.ok()) {
            for (const auto& f : files.value()) {
                if (scrivi::util::extension(f) != ".json") continue;
                auto doc = readJsonFile(f);
                if (!doc.ok() || doc.value().getString("schema") != scrivi::schemas::objectSchemaTag(kind)) continue;
                found.emplace_back(doc.value().getString(order) + doc.value().getString("objectID"), std::move(doc.value()));
            }
        }
    }
    std::ranges::sort(found, {}, &std::pair<std::string, JsonDoc>::first);
    std::vector<JsonDoc> out;
    for (auto& [key, doc] : found) out.push_back(std::move(doc));
    return out;
}

scrivi::Result<JsonDoc> readWork(const std::string& pkg, const std::string& id) {
    if (!safeArcadeID(id, "collected_"))
        return scrivi::Result<JsonDoc>::failure({.code = scrivi::ErrorCode::invalidArgument, .message = "not a collected work's ID"});
    return readJsonFile(join(join(pkg, "collected"), id + ".json"));
}

// The generic object fields every World view reads.
void stampObject(JsonDoc& d, scrivi::ObjectKind kind, const std::string& id, const std::string& name, const std::string& worldID,
                 const std::string& createdAt, const std::string& now) {
    d.setString("schema", scrivi::schemas::objectSchemaTag(kind));
    d.setString("objectID", id);
    d.setString("slug", scrivi::util::makeSlug(name));
    d.setString("displayName", name);
    d.setString("status", "active");
    d.setString("createdAt", createdAt);
    d.setString("modifiedAt", now);
    d.setString("worldID", worldID);
}

scrivi::Result<void> indexObject(const std::string& pkg, scrivi::ObjectKind kind, const JsonDoc& d) {
    scrivi::objects::ObjectIndexEntry entry;
    entry.objectID = scrivi::ObjectID{d.getString("objectID")};
    entry.kind = kind;
    entry.slug = d.getString("slug");
    entry.displayName = d.getString("displayName");
    entry.worldID = d.getString("worldID");
    auto svc = abiServices();
    return scrivi::objects::ObjectIndex{svc}.upsertWorld(pkg, entry);
}

scrivi::Result<void> writeWork(const std::string& pkg, JsonDoc& w) {
    w.setString("displayName", w.getString("title"));
    w.setString("slug", scrivi::util::makeSlug(w.getString("title")));
    w.setString("modifiedAt", abiServices().clock->nowUTC());
    const auto path = join(join(pkg, "collected"), w.getString("objectID") + ".json");
    if (auto r = abiServices().fileSystem->atomicWriteTextFile(path, w.dump(2)); !r.ok()) return r;
    (void)indexObject(pkg, scrivi::ObjectKind::collected, w);
    return scrivi::Result<void>::success();
}

// Q6/Q8: what the document says of itself. EPUB and .docx in the core; PDF from the platform's `pdf` options.
scrivi::arcade::DocumentFacts documentFacts(const std::string& format, const std::filesystem::path& source, const JsonDoc& o) {
    scrivi::arcade::DocumentFacts facts;
    if (format == "image") {   // I-0395: the image is its own cover
        if (auto bytes = fileBytes(source.string())) facts.cover = scrivi::arcade::coverImage(std::move(*bytes));
        return facts;
    }
    if (format == "epub" || format == "docx") {
        if (auto bytes = fileBytes(source.string())) {
            if (format == "docx") return scrivi::arcade::readDocxProperties(*bytes);
            if (auto r = scrivi::arcade::readEpub(*bytes); r.ok()) return std::move(r.value());
        }
        return facts;
    }
    if (format != "pdf" || !o.contains("pdf")) return facts;
    const JsonDoc pdf = o.getSubDoc("pdf");
    if (const auto t = pdf.getString("title"); !t.empty()) facts.metadata.setString("title", t);
    if (const auto a = pdf.getString("author"); !a.empty()) {
        JsonDoc c;
        c.setString("name", a);
        c.setString("role", "author");
        facts.metadata.appendToArray("contributors", std::move(c));
    }
    std::string words = pdf.getString("subject") + ";" + pdf.getString("keywords");
    for (std::size_t at = 0; at <= words.size();) {
        const auto end = std::min(words.find_first_of(",;", at), words.size());
        std::string s = words.substr(at, end - at);
        s.erase(0, s.find_first_not_of(" \t"));
        s.erase(s.find_last_not_of(" \t") + 1);
        if (!s.empty()) facts.metadata.appendStringToArray("subjects", s);
        at = end + 1;
    }
    facts.isProtected = pdf.getBool("encrypted");
    return facts;
}

std::uint64_t byteSize(const std::filesystem::path& p) {
    std::error_code ec;
    if (!std::filesystem::is_directory(p, ec)) return std::filesystem::file_size(p, ec);
    std::uint64_t total = 0;
    for (auto it = std::filesystem::recursive_directory_iterator(p, ec); !ec && it != std::filesystem::recursive_directory_iterator();
         it.increment(ec)) {
        if (it->is_regular_file(ec)) total += it->file_size(ec);
    }
    return total;
}

// Q7: an image cover, kept at `folder/<name><ext>` → {kind: image, path, width, height}.
scrivi::Result<JsonDoc> keepCover(const scrivi::arcade::Cover& c, const std::string& folder, const std::string& name) {
    const std::string file = name + c.extension;
    if (auto r = abiServices().fileSystem->atomicWriteTextFile(join(folder, file), c.bytes); !r.ok())
        return scrivi::Result<JsonDoc>::failure(r.error());
    JsonDoc cover;
    cover.setString("kind", "image");
    cover.setString("path", file);
    cover.setInt("width", c.width);
    cover.setInt("height", c.height);
    return scrivi::Result<JsonDoc>::success(std::move(cover));
}

// Q7, K24: a generated cover's seed is the app's own random value, never the work's ID.
JsonDoc generatedCover() {
    JsonDoc cover;
    cover.setString("kind", "generated");
    cover.setString("seed", newSuffix());
    return cover;
}

// Q5: a metadata patch checked against each field's shape. A field set to "", [] or null is cleared (absent, H05).
scrivi::Result<void> applyMetadataPatch(JsonDoc& w, const JsonDoc& patch) {
    using R = scrivi::Result<void>;
    auto bad = [](const std::string& why) { return R::failure(scrivi::Error{scrivi::ErrorCode::invalidArgument, why}); };
    for (const auto& key : patch.objectKeys()) {
        if (std::ranges::find(kMetadataFields, key) == kMetadataFields.end()) return bad("not an editable field: " + key);
        JsonDoc one;
        one.copyMember("v", patch, key);
        const std::string raw = one.dump(-1);
        if (raw == R"({"v":""})" || raw == R"({"v":[]})" || raw == R"({"v":null})") {
            if (key == "title") return bad("a collected work needs a title");
            w.erase(key);
            continue;
        }
        if (!isArrayField(key)) {
            if (!raw.starts_with(R"({"v":")")) return bad(key + " must be text");
            w.setString(key, patch.getString(key));
            continue;
        }
        if (!raw.starts_with(R"({"v":[)")) return bad(key + " must be a list");
        const auto n = patch.arraySize(key);
        if (key == "subjects") {
            if (patch.getStringArray(key).size() != n) return bad("subjects must be text");
        } else {
            const bool contributors = key == "contributors";
            const std::set<std::string> allowed = contributors ? std::set<std::string>{"author", "editor", "translator", "illustrator", "other"}
                                                               : std::set<std::string>{"isbn", "doi", "uri", "other"};
            for (std::size_t i = 0; i < n; ++i) {
                const auto item = patch.arrayItem(key, i);
                const auto value = item.getString(contributors ? "name" : "value");
                const auto kind = item.getString(contributors ? "role" : "scheme");
                if (value.empty() || !allowed.contains(kind))
                    return bad(contributors ? "a contributor needs a name and a known role" : "an identifier needs a value and a known scheme");
            }
        }
        w.copyMember(key, patch, key);
    }
    return R::success();
}

// Caller holds arcadeMutex.
scrivi::arcade::Collections loadCollections(const std::string& pkg) {
    scrivi::arcade::Collections state;
    for (const auto& d : readArcadeObjects(pkg, scrivi::ObjectKind::collection, "createdAt")) {
        auto c = scrivi::arcade::collectionFrom(d);
        state.emplace(c.id, std::move(c));
    }
    return state;
}

std::set<std::string> workIDs(const std::string& pkg) {
    std::set<std::string> ids;
    for (const auto& w : readArcadeObjects(pkg, scrivi::ObjectKind::collected, "addedAt")) ids.insert(w.getString("objectID"));
    return ids;
}

// Writes every Collection that differs between `before` and `after` (removing the deleted), each with its History line.
scrivi::Result<void> saveCollections(const std::string& pkg, const std::string& worldID, const scrivi::arcade::Collections& before,
                                     const scrivi::arcade::Collections& after, const std::string& op) {
    auto svc = abiServices();
    const auto dir = join(pkg, "collections");
    if (auto r = svc.fileSystem->createDirectories(dir); !r.ok()) return r;
    std::set<std::string> ids;
    for (const auto& [id, c] : before) ids.insert(id);
    for (const auto& [id, c] : after) ids.insert(id);
    const std::string now = svc.clock->nowUTC();
    for (const auto& id : ids) {
        const auto b = before.find(id);
        const auto a = after.find(id);
        const auto* pb = b == before.end() ? nullptr : &b->second;
        const auto* pa = a == after.end() ? nullptr : &a->second;
        auto changes = scrivi::arcade::collectionChanges(pb, pa);
        if (changes.objectKeys().empty() && (pb == nullptr) == (pa == nullptr)) continue;
        if (pa == nullptr) {
            if (auto r = svc.fileSystem->removeFile(join(dir, id + ".json")); !r.ok()) return r;
            (void)scrivi::objects::ObjectIndex{svc}.eraseWorld(pkg, scrivi::ObjectID{id});
        } else {
            JsonDoc d = scrivi::arcade::collectionView(*pa);
            stampObject(d, scrivi::ObjectKind::collection, id, pa->name, worldID, pa->createdAt, now);
            if (auto r = svc.fileSystem->atomicWriteTextFile(join(dir, id + ".json"), d.dump(2)); !r.ok()) return r;
            (void)indexObject(pkg, scrivi::ObjectKind::collection, d);
        }
        const std::string line = pb == nullptr ? (op == "import" ? "import" : "create") : pa == nullptr ? "delete" : op;
        if (auto r = appendHistory(pkg, id, line, std::move(changes)); !r.ok()) return r;
    }
    return scrivi::Result<void>::success();
}

JsonDoc collectionsView(const scrivi::arcade::Collections& state) {
    std::vector<const scrivi::arcade::Collection*> all;
    for (const auto& [id, c] : state) all.push_back(&c);
    std::ranges::sort(all, [](auto* a, auto* b) { return std::tie(a->createdAt, a->id) < std::tie(b->createdAt, b->id); });
    JsonDoc out;
    for (const auto* c : all) out.appendToArray("collections", scrivi::arcade::collectionView(*c));
    if (all.empty()) out.copyMember("collections", scrivi::util::parseJson(R"({"a":[]})").value(), "a");
    return out;
}

// A readable original's text, through the import into a scratch project, as the Hall's admit makes it. `title` shapes the
// import when given. (SP-270: Add a Work… and Associate a File… alike.)
struct ReadText {
    std::string text, title;
    int64_t words = 0;
    JsonDoc report;
};
scrivi::Result<ReadText> readOriginalText(const std::filesystem::path& source, const std::string& title) {
    using R = scrivi::Result<ReadText>;
    Scratch scratch;
    JsonDoc shape;
    if (!title.empty()) shape.setString("title", title);
    shape.setBool("links", true);   // SP-273 Q10
    auto imported = importShaped(source.string(), scratch.newProject(), shape);
    if (!imported.ok()) return R::failure(imported.error());
    auto sum = takeResult(scrivi_get_project_summary(scratch.root.c_str()));
    if (!sum.ok()) return R::failure(sum.error());
    auto md = takeResult(scrivi_export_manuscript(scratch.root.c_str(), R"({"format":"markdown"})"));
    if (!md.ok()) return R::failure(md.error());
    ReadText r{.text = md.value().getString("text"), .title = sum.value().getString("title"), .words = sum.value().getInt64("wordCount")};
    copyArray(imported.value(), "report", r.report, "report");
    return R::success(std::move(r));
}

// SP-272 Q3: a mark is `marks/<id>.json`, stamped and indexed as every World object is (so S6b can link it); its History is
// `history/<id>.jsonl`. Outside `collected/`, so a Collection package never carries one.
std::string markPath(const std::string& pkg, const std::string& id) {
    return join(join(pkg, std::string(scrivi::objectKindSubdir(scrivi::ObjectKind::mark))), id + ".json");
}

std::optional<JsonDoc> readMark(const std::string& pkg, const std::string& id) {
    auto d = readJsonFile(markPath(pkg, id));
    if (!d.ok() || !d.value().isObject()) return std::nullopt;
    return std::move(d.value());
}

// The stored marks of one work (or of every work when `work` is empty), by position, then when made.
std::vector<JsonDoc> marksOf(const std::string& pkg, const std::string& work) {
    std::vector<JsonDoc> out;
    for (auto& m : readArcadeObjects(pkg, scrivi::ObjectKind::mark, "createdAt"))
        if (work.empty() || m.getString("collectedID") == work) out.push_back(std::move(m));
    std::ranges::stable_sort(out, [](const JsonDoc& a, const JsonDoc& b) { return a.getDouble("fraction") < b.getDouble("fraction"); });
    return out;
}

// A mark as the endpoints return it: its own fields, no object stamp.
JsonDoc markView(const JsonDoc& stored) {
    JsonDoc m = copyOf(stored);
    for (auto f : {"schema", "objectID", "slug", "displayName", "status", "worldID"}) m.erase(f);
    return m;
}

// The name the World's index shows, and so a project's link to the mark (SP-273 Q6): “excerpt…” — Work title, label
// (the kind when there is no excerpt; the label only when there is one).
// shortcut: stamped when the mark is written, so renaming the work leaves it stale until the mark is next edited.
std::string markName(const std::string& pkg, const JsonDoc& m) {
    std::string e = m.getString("excerpt");
    if (e.size() > 60) {
        std::size_t n = 60;
        while (n > 0 && (static_cast<unsigned char>(e[n]) & 0xC0) == 0x80) --n;
        e = e.substr(0, n) + "\xE2\x80\xA6";
    }
    std::string name;
    if (!e.empty()) name = "\xE2\x80\x9C" + e + "\xE2\x80\x9D";
    else {
        name = m.getString("kind");
        if (!name.empty()) name[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(name[0])));
    }
    if (auto w = readWork(pkg, m.getString("collectedID")); w.ok() && !w.value().getString("title").empty())
        name += " \xE2\x80\x94 " + w.value().getString("title");
    if (auto l = m.getString("label"); !l.empty()) name += ", " + l;
    return name;
}

// Opens the call: the Arcade World found or made. → its package path, or an error envelope in `fail`.
#define SCRIVI_ARCADE_WORLD(world, appSupportRoot)                                   \
    auto world = arcadeWorld(S(appSupportRoot));                                     \
    if (!world.ok()) return heap(errorEnvelope(world.error()));                      \
    const std::string pkg = arcadePkg(S(appSupportRoot))

const char* parsedObjectError(const char* name) {
    return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, std::string(name) + " is not a JSON object"));
}
}  // namespace
}  // extern "C++"

const char* scrivi_arcade_admit(const char* appSupportRoot, const char* sourcePath, const char* optionsJSON) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    SCRIVI_REQUIRE_PATH(sourcePath, "sourcePath");
    auto parsed = scrivi::util::parseJson(*S(optionsJSON) != '\0' ? S(optionsJSON) : "{}");
    if (!parsed.ok() || !parsed.value().isObject()) return parsedObjectError("optionsJSON");
    const auto& o = parsed.value();
    std::filesystem::path source{S(sourcePath)};
    if (source.filename().empty()) source = source.parent_path();
    std::error_code ec;
    if (!std::filesystem::exists(source, ec))
        return heap(errorEnvelope(scrivi::ErrorCode::ioError, "the file cannot be read: " + source.string()));
    const std::string format = originalFormat(source);
    const bool readable = readsAsText(format, source);
    const std::uint64_t bytes = byteSize(source);
    if (!readable && bytes > (512u << 20))
        return heap(errorEnvelope(scrivi::Error{scrivi::ErrorCode::invalidArgument, "the file is too large to keep",
                                                source.string(), "tooLarge"}));
    const auto digest = originalDigest(source);
    if (!digest) return heap(errorEnvelope(scrivi::ErrorCode::ioError, "the file cannot be read: " + source.string()));

    auto facts = documentFacts(format, source, o);
    if (format == "image" && !facts.cover)
        return heap(errorEnvelope(scrivi::Error{scrivi::ErrorCode::invalidArgument, "the image is not a readable PNG, JPEG or GIF",
                                                source.string(), "notImage"}));
    JsonDoc metadata = copyOf(facts.metadata);
    if (const auto t = o.getString("title"); !t.empty()) metadata.setString("title", t);
    for (const char* key : {"sourceURL", "acquiredAt"}) if (!o.getString(key).empty()) metadata.setString(key, o.getString(key));
    // Readable formats: the text, through the import into a scratch project, as the Hall's admit makes it.
    std::string text;
    int64_t words = 0;
    JsonDoc report;
    if (readable) {
        auto read = readOriginalText(source, metadata.getString("title"));
        if (!read.ok()) return heap(errorEnvelope(read.error()));
        if (!metadata.contains("title")) metadata.setString("title", read.value().title);
        words = read.value().words;
        text = std::move(read.value().text);
        copyArray(read.value().report, "report", report, "report");
    }
    if (metadata.getString("title").empty()) metadata.setString("title", source.stem().string());

    std::lock_guard lock(arcadeMutex());
    SCRIVI_ARCADE_WORLD(world, appSupportRoot);
    std::string already;
    for (const auto& w : readArcadeObjects(pkg, scrivi::ObjectKind::collected, "addedAt")) {
        if (w.getSubDoc("source").getString("originalSHA256") == *digest) { already = w.getString("objectID"); break; }
    }
    if (o.getBool("preview") || (!already.empty() && !o.getBool("force"))) {
        JsonDoc out = copyOf(metadata);
        out.setString("format", format);
        out.setInt64("bytes", static_cast<int64_t>(bytes));
        if (readable) out.setInt64("wordCount", words);
        out.setBool("protected", facts.isProtected);
        out.setBool("hasCover", facts.cover.has_value() || !o.getString("coverPath").empty());
        if (format == "image") { out.setInt("pixelWidth", facts.cover->width); out.setInt("pixelHeight", facts.cover->height); }
        copyArray(report, "report", out, "report");
        if (!already.empty()) out.setString("alreadyCollected", already);
        return heap(okEnvelope(std::move(out)));
    }

    auto svc = abiServices();
    const std::string id = "collected_" + newSuffix();
    const std::string now = svc.clock->nowUTC();
    const std::string original = "original" + source.extension().string();
    JsonDoc w = copyOf(metadata);
    stampObject(w, scrivi::ObjectKind::collected, id, metadata.getString("title"), world.value().worldID, now, now);
    w.setString("addedAt", now);
    w.setString("format", format);
    w.setInt64("bytes", static_cast<int64_t>(bytes));
    if (readable) w.setInt64("wordCount", words);
    w.setBool("protected", facts.isProtected);
    w.setString("textFormat", readable ? "markdown" : "none");
    if (format == "image") { w.setInt("pixelWidth", facts.cover->width); w.setInt("pixelHeight", facts.cover->height); }
    JsonDoc src;
    src.setString("admittedFrom", source.filename().string());
    src.setString("original", original);
    src.setString("originalSHA256", *digest);
    copyArray(report, "report", src, "report");
    w.setSubDoc("source", std::move(src));

    // As the Hall's admit: the folder whole in a temporary place, renamed into place, then the object.
    const auto dir = join(pkg, "collected");
    const auto tmp = join(pkg, ".admit-" + id);
    const auto folder = join(dir, id);
    auto fail = [&](const scrivi::Error& e) {
        std::filesystem::remove_all(tmp, ec);
        std::filesystem::remove_all(folder, ec);
        return heap(errorEnvelope(e));
    };
    if (auto r = svc.fileSystem->createDirectories(tmp); !r.ok()) return fail(r.error());
    if (readable) {
        if (auto r = svc.fileSystem->atomicWriteTextFile(join(tmp, "text.md"), text); !r.ok()) return fail(r.error());
    }
    if (auto r = copyOriginal(source, std::filesystem::path(tmp) / original); !r.ok()) return fail(r.error());
    std::optional<scrivi::arcade::Cover> cover = facts.cover;
    if (!cover && !o.getString("coverPath").empty()) {   // Q7: the platform's first page of a PDF
        auto img = fileBytes(o.getString("coverPath"));
        if (img) cover = scrivi::arcade::coverImage(std::move(*img));
        if (!cover) return fail(scrivi::Error{scrivi::ErrorCode::invalidArgument, "coverPath is not a PNG, JPEG or GIF image"});
    }
    if (cover) {
        auto kept = keepCover(*cover, tmp, "cover");
        if (!kept.ok()) return fail(kept.error());
        w.setSubDoc("cover", std::move(kept.value()));
    } else {
        w.setSubDoc("cover", generatedCover());
    }
    if (auto r = svc.fileSystem->createDirectories(dir); !r.ok()) return fail(r.error());
    if (auto r = svc.fileSystem->renamePath(tmp, folder); !r.ok()) return fail(r.error());
    if (auto r = svc.fileSystem->atomicWriteTextFile(join(dir, id + ".json"), w.dump(2)); !r.ok()) return fail(r.error());
    (void)indexObject(pkg, scrivi::ObjectKind::collected, w);
    (void)appendHistory(pkg, id, "admit", workChanges(JsonDoc{}, w));
    JsonDoc out;
    out.setSubDoc("work", workView(w, pkg));
    return heap(okEnvelope(std::move(out)));
  });
}

const char* scrivi_arcade_list(const char* appSupportRoot) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    std::lock_guard lock(arcadeMutex());
    SCRIVI_ARCADE_WORLD(world, appSupportRoot);
    JsonDoc out;
    out.copyMember("works", scrivi::util::parseJson(R"({"a":[]})").value(), "a");
    for (const auto& w : readArcadeObjects(pkg, scrivi::ObjectKind::collected, "addedAt")) out.appendToArray("works", workView(w, pkg));
    return heap(okEnvelope(std::move(out)));
  });
}

const char* scrivi_arcade_get(const char* appSupportRoot, const char* collectedID) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    std::lock_guard lock(arcadeMutex());
    SCRIVI_ARCADE_WORLD(world, appSupportRoot);
    auto w = readWork(pkg, S(collectedID));
    if (!w.ok()) return heap(errorEnvelope(w.error()));
    JsonDoc out;
    out.setSubDoc("work", workView(w.value(), pkg));
    return heap(okEnvelope(std::move(out)));
  });
}

const char* scrivi_arcade_update(const char* appSupportRoot, const char* collectedID, const char* patchJSON) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    auto patch = scrivi::util::parseJson(S(patchJSON));
    if (!patch.ok() || !patch.value().isObject()) return parsedObjectError("patchJSON");
    std::lock_guard lock(arcadeMutex());
    SCRIVI_ARCADE_WORLD(world, appSupportRoot);
    auto read = readWork(pkg, S(collectedID));
    if (!read.ok()) return heap(errorEnvelope(read.error()));
    const JsonDoc before = std::move(read.value());
    JsonDoc w = copyOf(before);
    if (auto r = applyMetadataPatch(w, patch.value()); !r.ok()) return heap(errorEnvelope(r.error()));
    if (auto r = writeWork(pkg, w); !r.ok()) return heap(errorEnvelope(r.error()));
    if (auto r = appendHistory(pkg, S(collectedID), "update", workChanges(before, w)); !r.ok()) return heap(errorEnvelope(r.error()));
    JsonDoc out;
    out.setSubDoc("work", workView(w, pkg));
    return heap(okEnvelope(std::move(out)));
  });
}

const char* scrivi_arcade_set_cover(const char* appSupportRoot, const char* collectedID, const char* coverJSON) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    auto in = scrivi::util::parseJson(S(coverJSON));
    if (!in.ok() || !in.value().isObject()) return parsedObjectError("coverJSON");
    const auto& o = in.value();
    std::lock_guard lock(arcadeMutex());
    SCRIVI_ARCADE_WORLD(world, appSupportRoot);
    auto read = readWork(pkg, S(collectedID));
    if (!read.ok()) return heap(errorEnvelope(read.error()));
    const JsonDoc before = std::move(read.value());
    JsonDoc w = copyOf(before);
    if (o.getBool("generated")) {
        w.setSubDoc("cover", generatedCover());
    } else if (o.contains("seed")) {   // a past generated cover, restored from History
        JsonDoc cover;
        cover.setString("kind", "generated");
        cover.setString("seed", o.getString("seed"));
        w.setSubDoc("cover", std::move(cover));
    } else {
        auto img = fileBytes(o.getString("imagePath"));
        auto cover = img ? scrivi::arcade::coverImage(std::move(*img)) : std::nullopt;
        if (!cover) return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "imagePath is not a PNG, JPEG or GIF image"));
        // A new name each time: the cover it replaces stays, so History's `before` still names a file.
        auto kept = keepCover(*cover, join(join(pkg, "collected"), S(collectedID)), "cover-" + newSuffix());
        if (!kept.ok()) return heap(errorEnvelope(kept.error()));
        w.setSubDoc("cover", std::move(kept.value()));
    }
    if (auto r = writeWork(pkg, w); !r.ok()) return heap(errorEnvelope(r.error()));
    if (auto r = appendHistory(pkg, S(collectedID), "setCover", workChanges(before, w)); !r.ok()) return heap(errorEnvelope(r.error()));
    JsonDoc out;
    out.setSubDoc("work", workView(w, pkg));
    return heap(okEnvelope(std::move(out)));
  });
}

const char* scrivi_arcade_remove(const char* appSupportRoot, const char* collectedID) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    std::lock_guard lock(arcadeMutex());
    SCRIVI_ARCADE_WORLD(world, appSupportRoot);
    const std::string id = S(collectedID);
    auto read = readWork(pkg, id);
    if (!read.ok()) return heap(errorEnvelope(read.error()));
    auto svc = abiServices();
    // Q9: its memberships first (kept to restore), then its files and object into `removed/<id>/`.
    const auto before = loadCollections(pkg);
    auto after = before;
    JsonDoc memberships;
    memberships.copyMember("memberships", scrivi::util::parseJson(R"({"a":[]})").value(), "a");
    for (auto& [cid, c] : after) {
        if (auto it = std::ranges::find(c.members, id); it != c.members.end()) {
            JsonDoc m;
            m.setString("collection", cid);
            m.setInt("index", static_cast<int>(it - c.members.begin()));
            memberships.appendToArray("memberships", std::move(m));
            c.members.erase(it);
        }
    }
    const auto removed = join(join(pkg, "removed"), id);
    if (auto r = svc.fileSystem->createDirectories(removed); !r.ok()) return heap(errorEnvelope(r.error()));
    if (auto r = svc.fileSystem->atomicWriteTextFile(join(removed, "memberships.json"), memberships.dump(2)); !r.ok())
        return heap(errorEnvelope(r.error()));
    const auto dir = join(pkg, "collected");
    if (auto r = svc.fileSystem->renamePath(join(dir, id), join(removed, "files")); !r.ok()) return heap(errorEnvelope(r.error()));
    if (auto r = svc.fileSystem->renamePath(join(dir, id + ".json"), join(removed, "object.json")); !r.ok()) {
        (void)svc.fileSystem->renamePath(join(removed, "files"), join(dir, id));
        return heap(errorEnvelope(r.error()));
    }
    (void)scrivi::objects::ObjectIndex{svc}.eraseWorld(pkg, scrivi::ObjectID{id});
    if (readReading(pkg, id)) (void)svc.fileSystem->renamePath(readingPath(pkg, id), join(removed, "reading.json"));   // SP-271 Q4
    for (const auto& m : marksOf(pkg, id)) {   // SP-272 Q3: its marks wait with it
        const auto mid = m.getString("markID");
        (void)svc.fileSystem->createDirectories(join(removed, "marks"));
        if (svc.fileSystem->renamePath(markPath(pkg, mid), join(join(removed, "marks"), mid + ".json")).ok())
            (void)scrivi::objects::ObjectIndex{svc}.eraseWorld(pkg, scrivi::ObjectID{mid});
    }
    if (auto r = saveCollections(pkg, world.value().worldID, before, after, "removeMember"); !r.ok()) return heap(errorEnvelope(r.error()));
    (void)appendHistory(pkg, id, "remove", JsonDoc{});
    JsonDoc inverse;
    inverse.setString("op", "restore");
    inverse.setString("collectedID", id);
    JsonDoc out;
    out.setSubDoc("inverse", std::move(inverse));
    return heap(okEnvelope(std::move(out)));
  });
}

const char* scrivi_arcade_restore(const char* appSupportRoot, const char* collectedID) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    std::lock_guard lock(arcadeMutex());
    SCRIVI_ARCADE_WORLD(world, appSupportRoot);
    const std::string id = S(collectedID);
    if (!safeArcadeID(id, "collected_")) return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "not a collected work's ID"));
    auto svc = abiServices();
    const auto removed = join(join(pkg, "removed"), id);
    auto memberships = readJsonFile(join(removed, "memberships.json"));
    if (!memberships.ok()) return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "no removed work with that ID: " + id));
    const auto dir = join(pkg, "collected");
    if (auto r = svc.fileSystem->createDirectories(dir); !r.ok()) return heap(errorEnvelope(r.error()));
    if (auto r = svc.fileSystem->renamePath(join(removed, "files"), join(dir, id)); !r.ok()) return heap(errorEnvelope(r.error()));
    if (auto r = svc.fileSystem->renamePath(join(removed, "object.json"), join(dir, id + ".json")); !r.ok()) {
        (void)svc.fileSystem->renamePath(join(dir, id), join(removed, "files"));
        return heap(errorEnvelope(r.error()));
    }
    auto w = readWork(pkg, id);
    if (!w.ok()) return heap(errorEnvelope(w.error()));
    (void)indexObject(pkg, scrivi::ObjectKind::collected, w.value());
    std::error_code ec0;
    if (std::error_code rec; std::filesystem::exists(join(removed, "reading.json"), rec)) {   // SP-271 Q4: its reading state comes back with it
        (void)svc.fileSystem->createDirectories(join(pkg, "reading"));
        (void)svc.fileSystem->renamePath(join(removed, "reading.json"), readingPath(pkg, id));
    }
    if (auto parked = join(removed, "marks"); std::filesystem::exists(parked, ec0)) {   // SP-272 Q3: its marks come back with it
        (void)svc.fileSystem->createDirectories(join(pkg, std::string(scrivi::objectKindSubdir(scrivi::ObjectKind::mark))));
        if (auto files = svc.fileSystem->listDirectory(parked); files.ok()) {
            for (const auto& f : files.value()) {
                const auto mid = std::filesystem::path(f).stem().string();
                if (!safeArcadeID(mid, "mark_") || !svc.fileSystem->renamePath(f, markPath(pkg, mid)).ok()) continue;
                if (auto m = readMark(pkg, mid)) (void)indexObject(pkg, scrivi::ObjectKind::mark, *m);
            }
        }
    }
    // Each membership back in its place; a Collection deleted meanwhile is skipped.
    const auto before = loadCollections(pkg);
    auto after = before;
    for (std::size_t i = 0; i < memberships.value().arraySize("memberships"); ++i) {
        const auto m = memberships.value().arrayItem("memberships", i);
        auto it = after.find(m.getString("collection"));
        if (it == after.end() || std::ranges::find(it->second.members, id) != it->second.members.end()) continue;
        auto& members = it->second.members;
        members.insert(members.begin() + std::min<std::ptrdiff_t>(m.getInt("index"), static_cast<std::ptrdiff_t>(members.size())), id);
    }
    if (auto r = saveCollections(pkg, world.value().worldID, before, after, "add"); !r.ok()) return heap(errorEnvelope(r.error()));
    std::error_code ec;
    std::filesystem::remove_all(removed, ec);
    (void)appendHistory(pkg, id, "restore", JsonDoc{});
    JsonDoc out;
    out.setSubDoc("work", workView(w.value(), pkg));
    return heap(okEnvelope(std::move(out)));
  });
}

const char* scrivi_arcade_collections(const char* appSupportRoot) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    std::lock_guard lock(arcadeMutex());
    SCRIVI_ARCADE_WORLD(world, appSupportRoot);
    return heap(okEnvelope(collectionsView(loadCollections(pkg))));
  });
}

const char* scrivi_arcade_collection_apply(const char* appSupportRoot, const char* opJSON) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    auto op = scrivi::util::parseJson(S(opJSON));
    if (!op.ok() || !op.value().isObject()) return parsedObjectError("opJSON");
    std::lock_guard lock(arcadeMutex());
    SCRIVI_ARCADE_WORLD(world, appSupportRoot);
    const auto before = loadCollections(pkg);
    auto after = before;
    auto inverse = scrivi::arcade::applyCollectionOp(after, op.value(), workIDs(pkg), abiServices().clock->nowUTC(),
                                                     [] { return "collection_" + newSuffix(); });
    if (!inverse.ok()) return heap(errorEnvelope(inverse.error()));
    if (auto r = saveCollections(pkg, world.value().worldID, before, after, op.value().getString("op")); !r.ok())
        return heap(errorEnvelope(r.error()));
    JsonDoc out = collectionsView(after);
    if (const auto created = inverse.value().getString("collectionID"); !created.empty()) out.setString("collectionID", created);
    inverse.value().erase("collectionID");
    out.setSubDoc("inverse", std::move(inverse.value()));
    return heap(okEnvelope(std::move(out)));
  });
}

const char* scrivi_arcade_history(const char* appSupportRoot, const char* objectID) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    const std::string id = S(objectID);
    if (!safeArcadeID(id, "collected_") && !safeArcadeID(id, "collection_") && !safeArcadeID(id, "mark_"))
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "not an Arcade object's ID"));
    std::lock_guard lock(arcadeMutex());
    SCRIVI_ARCADE_WORLD(world, appSupportRoot);
    JsonDoc out;
    out.copyMember("entries", scrivi::util::parseJson(R"({"a":[]})").value(), "a");
    if (auto text = abiServices().fileSystem->readTextFile(join(join(pkg, "history"), id + ".jsonl")); text.ok()) {
        std::istringstream lines(text.value());
        for (std::string line; std::getline(lines, line);) {
            if (auto entry = scrivi::util::parseJson(line); entry.ok()) out.appendToArray("entries", std::move(entry.value()));   // a torn last line is skipped
        }
    }
    return heap(okEnvelope(std::move(out)));
  });
}

// ===== EP-064 S6 (SP-272, T-0820): marks, and the shared clustering rule ===========================================================

const char* scrivi_arcade_marks(const char* appSupportRoot, const char* collectedID) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    std::lock_guard lock(arcadeMutex());
    SCRIVI_ARCADE_WORLD(world, appSupportRoot);
    const std::string id = S(collectedID);
    if (auto w = readWork(pkg, id); !w.ok()) {
        auto e = w.error();
        if (e.code != scrivi::ErrorCode::invalidArgument) e.detail = "notFound";
        return heap(errorEnvelope(e));
    }
    JsonDoc out;
    out.copyMember("marks", scrivi::util::parseJson(R"({"a":[]})").value(), "a");
    for (const auto& m : marksOf(pkg, id)) out.appendToArray("marks", markView(m));
    return heap(okEnvelope(std::move(out)));
  });
}

const char* scrivi_arcade_mark_apply(const char* appSupportRoot, const char* opJSON) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    auto op = scrivi::util::parseJson(S(opJSON));
    if (!op.ok() || !op.value().isObject()) return parsedObjectError("opJSON");
    std::lock_guard lock(arcadeMutex());
    SCRIVI_ARCADE_WORLD(world, appSupportRoot);
    const std::string id = scrivi::arcade::markIDOf(op.value());
    if (!id.empty() && !safeArcadeID(id, "mark_")) return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "not a mark's ID"));
    auto svc = abiServices();
    const auto current = id.empty() ? std::nullopt : readMark(pkg, id);
    auto change = scrivi::arcade::applyMarkOp(current, op.value(), workIDs(pkg), svc.clock->nowUTC(), [] { return "mark_" + newSuffix(); });
    if (!change.ok()) return heap(errorEnvelope(change.error()));
    auto& c = change.value();
    JsonDoc out;
    if (c.after) {
        JsonDoc& m = *c.after;
        const auto mid = m.getString("markID");
        stampObject(m, scrivi::ObjectKind::mark, mid, markName(pkg, m), world.value().worldID, m.getString("createdAt"), m.getString("modifiedAt"));
        if (auto r = svc.fileSystem->createDirectories(join(pkg, std::string(scrivi::objectKindSubdir(scrivi::ObjectKind::mark)))); !r.ok())
            return heap(errorEnvelope(r.error()));
        if (auto r = svc.fileSystem->atomicWriteTextFile(markPath(pkg, mid), m.dump(2)); !r.ok()) return heap(errorEnvelope(r.error()));
        (void)indexObject(pkg, scrivi::ObjectKind::mark, m);
        if (auto r = appendHistory(pkg, mid, c.historyOp, std::move(c.changes)); !r.ok()) return heap(errorEnvelope(r.error()));
        out.setSubDoc("mark", markView(m));
    } else {
        if (auto r = svc.fileSystem->removeFile(markPath(pkg, id)); !r.ok()) return heap(errorEnvelope(r.error()));
        (void)scrivi::objects::ObjectIndex{svc}.eraseWorld(pkg, scrivi::ObjectID{id});
        (void)appendHistory(pkg, id, c.historyOp, JsonDoc{});
    }
    out.setSubDoc("inverse", std::move(c.inverse));
    return heap(okEnvelope(std::move(out)));
  });
}

const char* scrivi_cluster_positions(const char* itemsJSON) {
  return guarded([&]() -> const char* {
    auto in = scrivi::util::parseJson(S(itemsJSON));
    if (!in.ok() || !in.value().isObject()) return parsedObjectError("itemsJSON");
    const auto& d = in.value();
    std::vector<scrivi::util::PositionItem> items;
    for (std::size_t i = 0; i < d.arraySize("items"); ++i) {
        const auto it = d.arrayItem("items", i);
        items.push_back({it.getString("id"), it.getInt64("at")});
    }
    JsonDoc out;
    out.copyMember("clusters", scrivi::util::parseJson(R"({"a":[]})").value(), "a");
    for (const auto& c : scrivi::util::clusterPositions(items, d.getInt64("min"), d.getInt64("max"), d.getInt64("slices", 1))) {
        JsonDoc cd;
        cd.setInt64("slice", c.slice);
        cd.setInt64("anchor", c.anchor);
        for (const auto& m : c.members) cd.appendStringToArray("members", m);
        out.appendToArray("clusters", std::move(cd));
    }
    return heap(okEnvelope(std::move(out)));
  });
}

// ===== EP-064 S6b (SP-273, T-0824, T-0459): a mark linked into a project; a citation's locator on its edge =====================

const char* scrivi_update_edge(const char* projectRootPath, const char* edgeID, const char* note) {
  SCRIVI_PROJECT_WRITE(projectRootPath);
  return guarded([&]() -> const char* {
    auto svc = abiServices();
    auto r = scrivi::objects::RelationshipStore{svc}.updateNote(S(projectRootPath), S(edgeID), S(note));
    if (!r.ok()) return heap(errorEnvelope(r.error()));
    JsonDoc doc;
    doc.setString("edgeID", r.value().edgeID);
    doc.setString("from", r.value().fromID);
    doc.setString("to", r.value().toID);
    doc.setString("relationType", r.value().relationType);
    doc.setString("note", r.value().note);
    doc.setDouble("sortIndex", r.value().sortIndex);
    return heap(okEnvelope(std::move(doc)));
  });
}

extern "C++" {
namespace {
// A project's {projectID, title}, read from project.json; empty when it cannot be read.
std::pair<std::string, std::string> projectNameAt(const std::string& root) {
    auto text = abiServices().fileSystem->readTextFile(join(root, "project.json"));
    if (!text.ok()) return {};
    auto p = scrivi::schemas::parseProject(text.value());
    return p.ok() ? std::pair{p.value().projectID.value, p.value().title} : std::pair<std::string, std::string>{};
}
std::string projectTitleAt(const std::string& root) { return projectNameAt(root).second; }

// A link's History entry, in History's {field: {before|after}} shape: the project, the relation, the scene or object.
JsonDoc linkChanges(const char* side, const std::string& project, const std::string& type, const std::string& other) {
    JsonDoc changes;
    for (const auto& [field, value] : {std::pair{"project", project}, std::pair{"relationType", type}, std::pair{"other", other}}) {
        JsonDoc c;
        c.setString(side, value);
        changes.setSubDoc(field, std::move(c));
    }
    return changes;
}

bool arcadeBoundTo(const std::string& projectRoot, const std::string& worldID) {
    auto there = abiServices().fileSystem->exists(scrivi::worlds::WorldStore::bindingPath(projectRoot, worldID));
    return there.ok() && there.value();
}
}  // namespace
}  // extern "C++"

const char* scrivi_arcade_link(const char* projectRootPath, const char* appSupportRoot, const char* opJSON) {
  SCRIVI_PROJECT_WRITE(projectRootPath);
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    auto parsed = scrivi::util::parseJson(S(opJSON));
    if (!parsed.ok() || !parsed.value().isObject()) return parsedObjectError("opJSON");
    const auto& op = parsed.value();
    std::lock_guard lock(arcadeMutex());
    SCRIVI_ARCADE_WORLD(world, appSupportRoot);
    auto svc = abiServices();
    const std::string root = S(projectRootPath);
    scrivi::objects::RelationshipStore graph{svc};
    const auto kind = op.getString("op");
    if (kind == "delete") {
        const auto edgeID = op.getString("edgeID");
        auto edges = graph.load(root);
        if (!edges.ok()) return heap(errorEnvelope(edges.error()));
        const auto it = std::ranges::find(edges.value(), edgeID, &scrivi::objects::Edge::edgeID);
        if (it == edges.value().end())
            return heap(errorEnvelope(scrivi::Error{scrivi::ErrorCode::invalidArgument, "unknown edge: " + edgeID, {}, "notFound"}));
        const auto markID = safeArcadeID(it->toID, "mark_") ? it->toID : it->fromID;
        const JsonDoc changes = linkChanges("before", projectTitleAt(root), it->relationType,
                                            markID == it->toID ? it->fromID : it->toID);
        if (auto r = graph.remove(root, edgeID); !r.ok()) return heap(errorEnvelope(r.error()));
        if (safeArcadeID(markID, "mark_")) (void)appendHistory(pkg, markID, "unlink", copyOf(changes));
        JsonDoc out;
        out.setString("edgeID", edgeID);
        out.setBool("deleted", true);
        return heap(okEnvelope(std::move(out)));
    }
    if (kind != "create") return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "op must be create or delete"));
    const auto markID = op.getString("markID");
    const auto fromID = op.getString("fromID");
    const auto type = op.getString("relationTypeCode");
    if (!safeArcadeID(markID, "mark_") || !readMark(pkg, markID))
        return heap(errorEnvelope(scrivi::Error{scrivi::ErrorCode::invalidArgument, "no such mark", {}, "notFound"}));
    // §3.4, Q2: a citation documents an object, never a scene — refused before anything is bound.
    if (type == "cites") {
        if (const auto ep = scrivi::objects::EndpointResolver{svc}.resolve(root, fromID); ep.found && ep.isScene)
            return heap(errorEnvelope(scrivi::Error{scrivi::ErrorCode::invalidArgument, "a citation documents an object, not a scene", {}, "citesScene"}));
    }
    // Q3: the Arcade World bound on the first link — never re-bound (that would reset its epoch offset).
    const bool bind = !arcadeBoundTo(root, world.value().worldID);
    if (bind) {
        if (auto r = scrivi::worlds::WorldStore{svc}.addWorld(root, pkg); !r.ok()) return heap(errorEnvelope(r.error()));
    }
    // A citation is stored as a source's is — the evidence cites the object (`ObjectSourcesSection`), so the object reads
    // "documented by" the passage and the mark "cites" the object. Every other type runs from the project to the mark (Q2).
    const bool evidence = type == "cites";
    auto edge = graph.create(root, evidence ? markID : fromID, evidence ? fromID : markID, type, op.getString("note"));
    if (!edge.ok()) return heap(errorEnvelope(edge.error()));
    (void)appendHistory(pkg, markID, "link", linkChanges("after", projectTitleAt(root), type, fromID));
    JsonDoc e;
    e.setString("edgeID", edge.value().edgeID);
    e.setString("from", edge.value().fromID);
    e.setString("to", edge.value().toID);
    e.setString("relationType", edge.value().relationType);
    e.setString("note", edge.value().note);
    JsonDoc out;
    out.setSubDoc("edge", std::move(e));
    out.setBool("bound", bind);
    return heap(okEnvelope(std::move(out)));
  });
}

const char* scrivi_arcade_mark_links(const char* appSupportRoot, const char* markID, const char* projectPathsJSON) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    auto parsed = scrivi::util::parseJson(S(projectPathsJSON));
    if (!parsed.ok() || !parsed.value().isObject()) return parsedObjectError("projectPathsJSON");
    const std::string mark = S(markID);
    if (!safeArcadeID(mark, "mark_")) return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "not a mark's ID"));
    std::string worldID;
    {
        std::lock_guard lock(arcadeMutex());
        SCRIVI_ARCADE_WORLD(world, appSupportRoot);
        worldID = world.value().worldID;
    }
    JsonDoc out;
    out.copyMember("links", scrivi::util::parseJson(R"({"a":[]})").value(), "a");
    const auto& d = parsed.value();
    for (const auto& root : d.getStringArray("projects")) {
        if (root.empty() || !arcadeBoundTo(root, worldID)) continue;   // never bound: it holds no link
        scrivi::abi::ProjectCallGuard guard(root.c_str(), scrivi::abi::ProjectCallGuard::Kind::read, __func__);
        if (guard.refusedBehindHeldQueue()) { out.appendStringToArray("unreadable", root); continue; }
        auto part = edgesForPart(root.c_str(), mark);
        if (!part.ok) { out.appendStringToArray("unreadable", root); continue; }
        const auto [projectID, title] = projectNameAt(root);
        for (std::size_t k = 0; k < part.doc.arraySize("edges"); ++k) {
            auto item = part.doc.arrayItem("edges", k);
            item.setString("projectPath", root);
            item.setString("projectID", projectID);
            item.setString("projectTitle", title);
            out.appendToArray("links", std::move(item));
        }
    }
    return heap(okEnvelope(std::move(out)));
  });
}

const char* scrivi_arcade_mark(const char* appSupportRoot, const char* markID) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    std::lock_guard lock(arcadeMutex());
    SCRIVI_ARCADE_WORLD(world, appSupportRoot);
    const std::string id = S(markID);
    const auto m = safeArcadeID(id, "mark_") ? readMark(pkg, id) : std::nullopt;
    if (!m) return heap(errorEnvelope(scrivi::Error{scrivi::ErrorCode::invalidArgument, "no such mark", {}, "notFound"}));
    JsonDoc w;
    w.setString("collectedID", m->getString("collectedID"));
    if (auto work = readWork(pkg, m->getString("collectedID")); work.ok()) w.setString("title", work.value().getString("title"));
    JsonDoc out;
    out.setSubDoc("mark", markView(*m));
    out.setSubDoc("work", std::move(w));
    return heap(okEnvelope(std::move(out)));
  });
}

const char* scrivi_arcade_quotation(const char* appSupportRoot, const char* markID) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    std::lock_guard lock(arcadeMutex());
    SCRIVI_ARCADE_WORLD(world, appSupportRoot);
    const std::string id = S(markID);
    const auto m = safeArcadeID(id, "mark_") ? readMark(pkg, id) : std::nullopt;
    if (!m) return heap(errorEnvelope(scrivi::Error{scrivi::ErrorCode::invalidArgument, "no such mark", {}, "notFound"}));
    const auto excerpt = m->getString("excerpt");
    if (excerpt.empty()) return heap(errorEnvelope(scrivi::Error{scrivi::ErrorCode::invalidArgument, "the mark has no passage", {}, "noExcerpt"}));
    auto w = readWork(pkg, m->getString("collectedID"));
    if (!w.ok()) return heap(errorEnvelope(w.error()));
    const auto quotation = scrivi::arcade::quotationText(excerpt, w.value(), m->getString("label"));
    JsonDoc out;
    out.setString("text", quotation.text);
    out.setString("markdown", quotation.markdown);
    return heap(okEnvelope(std::move(out)));
  });
}

// ===== EP-064 S2 (SP-268, T-0801): the Arcade's arrangement — `<appSupportRoot>/arcade.json`, device-local (Q3) ==========

extern "C++" {
namespace {
// Caller holds arcadeMutex. What Organize… and Find… read of each work.
std::vector<scrivi::arcade::ArcadeWork> arcadeWorks(const std::string& pkg) {
    std::vector<scrivi::arcade::ArcadeWork> out;
    for (const auto& d : readArcadeObjects(pkg, scrivi::ObjectKind::collected, "addedAt")) {
        scrivi::arcade::ArcadeWork w{.id = d.getString("objectID"), .title = d.getString("title"), .subtitle = d.getString("subtitle"),
                                     .addedAt = d.getString("addedAt"), .bytes = d.getInt64("bytes", -1)};
        if (const auto r = readReading(pkg, w.id)) w.lastOpenedAt = r->getString("lastOpenedAt");   // SP-271 Q14
        for (std::size_t i = 0; i < d.arraySize("contributors"); ++i) w.contributors.push_back(d.arrayItem("contributors", i).getString("name"));
        out.push_back(std::move(w));
    }
    return out;
}

// arcade.json as it is, or empty when there is none; a damaged or later-schema file is an error, never overwritten.
scrivi::Result<scrivi::arcade::ArcadeState> readArcade(const std::string& appSupportRoot) {
    using R = scrivi::Result<scrivi::arcade::ArcadeState>;
    auto& fs = *abiServices().fileSystem;
    const auto path = join(appSupportRoot, "arcade.json");
    auto there = fs.exists(path);
    if (!there.ok()) return R::failure(there.error());
    if (!there.value()) return R::success({});
    auto text = fs.readTextFile(path);
    if (!text.ok()) return R::failure(text.error());
    auto parsed = scrivi::arcade::parseArcade(text.value());
    if (!parsed.ok()) return R::failure(scrivi::util::inFile(parsed.error(), path));
    return parsed;
}

// The name a Collection's History gives the change: the first Collection op inside `op`.
std::string collectionOpName(const JsonDoc& op) {
    if (op.getString("op") == "collection") return op.getSubDoc("collectionOp").getString("op");
    for (std::size_t i = 0; i < op.arraySize("ops"); ++i) {
        if (auto n = collectionOpName(op.arrayItem("ops", i)); !n.empty()) return n;
    }
    return "";
}
}  // namespace
}  // extern "C++"

const char* scrivi_arcade_arrangement(const char* appSupportRoot) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    std::lock_guard lock(arcadeMutex());
    SCRIVI_ARCADE_WORLD(world, appSupportRoot);
    auto state = readArcade(S(appSupportRoot));
    if (!state.ok()) return heap(errorEnvelope(state.error()));
    const auto collections = loadCollections(pkg);
    scrivi::arcade::normalizeArcade(state.value(), collections, arcadeWorks(pkg));
    return heap(okEnvelope(scrivi::arcade::arrangementView(state.value(), collections)));
  });
}

const char* scrivi_arcade_arrange(const char* appSupportRoot, const char* opJSON) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    auto op = scrivi::util::parseJson(S(opJSON));
    if (!op.ok() || !op.value().isObject()) return parsedObjectError("opJSON");
    std::lock_guard lock(arcadeMutex());
    SCRIVI_ARCADE_WORLD(world, appSupportRoot);
    auto read = readArcade(S(appSupportRoot));
    if (!read.ok()) return heap(errorEnvelope(read.error()));
    auto state = std::move(read.value());
    const auto works = arcadeWorks(pkg);
    const auto before = loadCollections(pkg);
    auto after = before;
    scrivi::arcade::normalizeArcade(state, before, works);
    std::string created;
    auto inverse = scrivi::arcade::applyArrangementOp(state, after, op.value(), works, abiServices().clock->nowUTC(),
                                                      [] { return "collection_" + newSuffix(); }, &created);
    if (!inverse.ok()) return heap(errorEnvelope(inverse.error()));
    // The World first (its History is the record), then this device's arches.
    // shortcut: two files, not one transaction — a failed arcade.json write leaves the Collections changed and the arches as they
    // were (normalized on the next read, so nothing is hidden); make it one write if that is ever seen.
    if (auto r = saveCollections(pkg, world.value().worldID, before, after, collectionOpName(op.value())); !r.ok())
        return heap(errorEnvelope(r.error()));
    if (auto r = abiServices().fileSystem->atomicWriteTextFile(join(S(appSupportRoot), "arcade.json"), scrivi::arcade::serializeArcade(state));
        !r.ok())
        return heap(errorEnvelope(r.error()));
    auto out = scrivi::arcade::arrangementView(state, after);
    if (!created.empty()) out.setString("collectionID", created);
    out.setSubDoc("inverse", std::move(inverse.value()));
    return heap(okEnvelope(std::move(out)));
  });
}

const char* scrivi_arcade_find(const char* appSupportRoot, const char* query) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    std::lock_guard lock(arcadeMutex());
    SCRIVI_ARCADE_WORLD(world, appSupportRoot);
    auto state = readArcade(S(appSupportRoot));
    if (!state.ok()) return heap(errorEnvelope(state.error()));
    const auto collections = loadCollections(pkg);
    const auto works = arcadeWorks(pkg);
    scrivi::arcade::normalizeArcade(state.value(), collections, works);
    JsonDoc out;
    out.copyMember("matches", scrivi::util::parseJson(R"({"a":[]})").value(), "a");
    for (const auto& m : scrivi::arcade::arcadeFind(state.value(), collections, works, S(query))) {
        JsonDoc d;
        d.setString("arch", m.arch);
        d.setString("work", m.work);
        out.appendToArray("matches", std::move(d));
    }
    return heap(okEnvelope(std::move(out)));
  });
}

// ===== EP-064 S4 (SP-270, T-0813/T-0814): Export Collection…, Import Collection…, Associate a File… ==========================

extern "C++" {
namespace {
JsonDoc emptyArrayIn(std::string_view key) {
    JsonDoc d;
    d.copyMember(key, scrivi::util::parseJson(R"({"a":[]})").value(), "a");
    return d;
}

bool pathExists(const std::string& p) {
    std::error_code ec;
    return std::filesystem::exists(p, ec);
}

// Q8: every old ID in a History file's text becomes its new one (IDs are unique random strings, so text replacement is exact).
std::string rewriteIDs(std::string text, const std::map<std::string, std::string>& ids) {
    for (const auto& [from, to] : ids) {
        for (auto at = text.find(from); at != std::string::npos; at = text.find(from, at + to.size())) text.replace(at, from.size(), to);
    }
    return text;
}
}  // namespace
}  // extern "C++"

const char* scrivi_arcade_export_collection(const char* appSupportRoot, const char* collectionID, const char* destPath,
                                            const char* optionsJSON) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    SCRIVI_REQUIRE_PATH(destPath, "destPath");
    auto parsed = scrivi::util::parseJson(*S(optionsJSON) != '\0' ? S(optionsJSON) : "{}");
    if (!parsed.ok() || !parsed.value().isObject()) return parsedObjectError("optionsJSON");
    const bool withHistory = parsed.value().getBool("history");
    const bool withDocuments = parsed.value().getBool("documents");
    std::vector<scrivi::arcade::PackageEntry> entries(1);   // [0]: the manifest, written last
    JsonDoc manifest, out = emptyArrayIn("notIncluded");
    int64_t works = 0, documents = 0;
    {   // What goes in is gathered under the lock; the zip, which may take minutes, is written without it.
        std::lock_guard lock(arcadeMutex());
        SCRIVI_ARCADE_WORLD(world, appSupportRoot);
        const auto collections = loadCollections(pkg);
        const auto found = collections.find(S(collectionID));
        if (found == collections.end())
            return heap(errorEnvelope(scrivi::Error{scrivi::ErrorCode::invalidArgument, "no Collection with that ID", {}, "notFound"}));
        const auto& c = found->second;
        manifest.setString("schema", scrivi::arcade::kPackageSchema);
        manifest.setString("exportedAt", abiServices().clock->nowUTC());
        manifest.setBool("history", withHistory);
        manifest.setBool("documents", withDocuments);
        JsonDoc coll = scrivi::arcade::collectionView(c);   // Q6: no person leaves the device
        coll.erase("createdBy");
        coll.erase("provenance");
        manifest.setSubDoc("collection", std::move(coll));
        manifest.copyMember("works", emptyArrayIn("works"), "works");
        const auto history = [&](const std::string& id) {
            const auto file = join(join(pkg, "history"), id + ".jsonl");
            if (withHistory && pathExists(file)) entries.push_back({.name = "history/" + id + ".jsonl", .file = file});
        };
        for (const auto& id : c.members) {
            auto read = readWork(pkg, id);
            if (!read.ok()) return heap(errorEnvelope(read.error()));
            JsonDoc w = std::move(read.value());
            const auto folder = join(join(pkg, "collected"), id);
            const auto inPkg = "collected/" + id;
            w.erase("provenance");   // the importer's own is written on import
            JsonDoc item;
            item.setString("collectedID", id);
            if (const auto cover = w.getSubDoc("cover"); cover.getString("kind") == "image" && pathExists(join(folder, cover.getString("path"))))
                entries.push_back({.name = inPkg + "/" + cover.getString("path"), .file = join(folder, cover.getString("path")), .store = true});
            bool has = false;
            if (withDocuments) {   // Q5: never a protected document; one missing here cannot go
                const auto original = w.getSubDoc("source").getString("original");
                const std::string why = w.getBool("protected") ? "protected"
                                      : (w.getString("document") == "missing" || original.empty() || !pathExists(join(folder, original))) ? "missing"
                                                                                                                                          : "";
                if (why.empty()) {
                    entries.push_back({.name = inPkg + "/" + original, .file = join(folder, original), .store = true});
                    if (w.getString("textFormat") == "markdown" && pathExists(join(folder, "text.md")))
                        entries.push_back({.name = inPkg + "/text.md", .file = join(folder, "text.md")});
                    has = true;
                    ++documents;
                } else {
                    item.setString("notIncluded", why);
                    JsonDoc left;
                    left.setString("collectedID", id);
                    left.setString("title", w.getString("title"));
                    left.setString("reason", why);
                    out.appendToArray("notIncluded", std::move(left));
                }
            }
            item.setBool("hasDocument", has);
            entries.push_back({.name = inPkg + ".json", .bytes = w.dump(2)});
            manifest.appendToArray("works", std::move(item));
            history(id);
            ++works;
        }
        history(c.id);
    }
    entries[0] = {.name = std::string(scrivi::arcade::kPackageManifest), .bytes = manifest.dump(2)};
    if (auto r = scrivi::arcade::writePackage(S(destPath), entries); !r.ok()) return heap(errorEnvelope(r.error()));
    std::error_code ec;
    out.setString("path", S(destPath));
    out.setInt64("works", works);
    out.setInt64("documents", documents);
    out.setInt64("bytes", static_cast<int64_t>(std::filesystem::file_size(S(destPath), ec)));
    return heap(okEnvelope(std::move(out)));
  });
}

const char* scrivi_arcade_import_collection(const char* appSupportRoot, const char* packagePath, const char* optionsJSON) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    SCRIVI_REQUIRE_PATH(packagePath, "packagePath");
    auto parsed = scrivi::util::parseJson(*S(optionsJSON) != '\0' ? S(optionsJSON) : "{}");
    if (!parsed.ok() || !parsed.value().isObject()) return parsedObjectError("optionsJSON");
    const auto& o = parsed.value();
    auto opened = scrivi::arcade::Package::open(S(packagePath));
    if (!opened.ok()) return heap(errorEnvelope(opened.error()));
    const auto& package = opened.value();
    const auto& m = package.manifest();
    auto damaged = [&](const std::string& why) {
        return heap(errorEnvelope(scrivi::Error{scrivi::ErrorCode::invalidArgument, "the Collection file is damaged: " + why,
                                                S(packagePath), "notACollection"}));
    };

    // Every work the package holds, read and checked before anything is written.
    struct Item {
        std::string oldID, sha, notIncluded;
        JsonDoc work;
        bool hasDocument = false;
    };
    std::vector<Item> items;
    for (std::size_t i = 0; i < m.arraySize("works"); ++i) {
        const auto entry = m.arrayItem("works", i);
        Item it{.oldID = entry.getString("collectedID"), .notIncluded = entry.getString("notIncluded")};
        if (!safeArcadeID(it.oldID, "collected_")) return damaged("a work's ID");
        auto text = package.read("collected/" + it.oldID + ".json");
        if (!text.ok()) return heap(errorEnvelope(text.error()));
        auto w = scrivi::util::parseJson(text.value());
        if (!w.ok() || w.value().getString("objectID") != it.oldID || w.value().getString("title").empty()) return damaged(it.oldID);
        it.work = std::move(w.value());
        const auto original = it.work.getSubDoc("source").getString("original");
        if (original.empty() || original.find('/') != std::string::npos) return damaged(it.oldID);
        it.sha = it.work.getSubDoc("source").getString("originalSHA256");
        it.hasDocument = entry.getBool("hasDocument") && package.has("collected/" + it.oldID + "/" + original);
        items.push_back(std::move(it));
    }
    const auto coll = m.getSubDoc("collection");
    if (trimmedPenName(coll.getString("name")).empty()) return damaged("the Collection's name");

    std::lock_guard lock(arcadeMutex());
    SCRIVI_ARCADE_WORLD(world, appSupportRoot);
    std::map<std::string, JsonDoc> bySHA;   // Q9: the works already here, by their original's bytes
    for (auto& w : readArcadeObjects(pkg, scrivi::ObjectKind::collected, "addedAt")) {
        auto sha = w.getSubDoc("source").getString("originalSHA256");
        if (!sha.empty() && !bySHA.contains(sha)) bySHA.emplace(std::move(sha), std::move(w));
    }
    const bool copies = o.getBool("copies");

    if (o.getBool("preview")) {   // Q10: nothing written
        JsonDoc out = emptyArrayIn("works");
        out.setString("name", coll.getString("name"));
        out.setString("description", coll.getString("description"));
        out.setString("exportedAt", m.getString("exportedAt"));
        out.setBool("history", m.getBool("history"));
        out.setBool("documents", m.getBool("documents"));
        for (const auto& it : items) {
            JsonDoc d;
            d.setString("title", it.work.getString("title"));
            d.setString("format", it.work.getString("format"));
            d.setBool("hasDocument", it.hasDocument);
            if (!it.notIncluded.empty()) d.setString("notIncluded", it.notIncluded);
            if (auto f = bySHA.find(it.sha); f != bySHA.end()) d.setString("alreadyCollected", f->second.getString("objectID"));
            out.appendToArray("works", std::move(d));
        }
        return heap(okEnvelope(std::move(out)));
    }

    auto svc = abiServices();
    const std::string now = svc.clock->nowUTC();
    const std::string packageName = std::filesystem::path(S(packagePath)).filename().string();
    const auto collectedDir = join(pkg, "collected");
    const auto historyDir = join(pkg, "history");
    const std::string newCollection = "collection_" + newSuffix();
    auto provenance = [&](const std::string& originalID) {
        JsonDoc p;
        p.setString("package", packageName);
        p.setString("exportedAt", m.getString("exportedAt"));
        p.setString("importedAt", now);
        p.setString("originalID", originalID);
        return p;
    };

    // New IDs first, so History can be rewritten (Q8); a joined work keeps the one it has here (Q9).
    std::map<std::string, std::string> ids{{coll.getString("collectionID"), newCollection}};
    std::set<std::string> joinedIDs;
    for (const auto& it : items) {
        if (ids.contains(it.oldID)) return damaged("a work listed twice");
        auto f = copies ? bySHA.end() : bySHA.find(it.sha);
        if (f != bySHA.end()) joinedIDs.insert(f->second.getString("objectID"));
        ids[it.oldID] = f != bySHA.end() ? f->second.getString("objectID") : "collected_" + newSuffix();
    }
    ids.erase("");
    auto packageHistory = [&](const std::string& oldID, const std::string& newID) -> scrivi::Result<void> {
        const auto name = "history/" + oldID + ".jsonl";
        if (!package.has(name)) return scrivi::Result<void>::success();
        auto text = package.read(name);
        if (!text.ok()) return scrivi::Result<void>::failure(text.error());
        if (auto r = svc.fileSystem->createDirectories(historyDir); !r.ok()) return r;
        return svc.fileSystem->atomicWriteTextFile(join(historyDir, newID + ".jsonl"), rewriteIDs(text.value(), ids));
    };

    std::vector<std::string> made;   // removed again if a later step fails
    auto fail = [&](const scrivi::Error& e) {
        std::error_code ec;
        for (const auto& id : made) {
            std::filesystem::remove_all(join(collectedDir, id), ec);
            std::filesystem::remove(join(collectedDir, id + ".json"), ec);
            std::filesystem::remove(join(historyDir, id + ".jsonl"), ec);
            (void)scrivi::objects::ObjectIndex{svc}.eraseWorld(pkg, scrivi::ObjectID{id});
        }
        std::filesystem::remove(join(historyDir, newCollection + ".jsonl"), ec);
        return heap(errorEnvelope(e));
    };
    JsonDoc out = emptyArrayIn("added");
    out.copyMember("joined", emptyArrayIn("joined"), "joined");
    out.copyMember("missing", emptyArrayIn("missing"), "missing");
    std::vector<std::string> members;
    for (auto& it : items) {
        const std::string id = ids.at(it.oldID);
        const auto from = "collected/" + it.oldID + "/";
        const auto original = it.work.getSubDoc("source").getString("original");
        if (std::ranges::find(members, id) == members.end()) members.push_back(id);
        if (joinedIDs.contains(id)) {
            out.appendStringToArray("joined", id);
            auto here = readWork(pkg, id);
            if (!here.ok() || here.value().getString("document") != "missing" || !it.hasDocument) continue;
            // Q9: the package carries the document this work is missing — it fills it in.
            JsonDoc w = std::move(here.value());
            const auto folder = join(collectedDir, id);
            if (auto r = package.extract(from + original, std::filesystem::path(folder) / original); !r.ok()) return fail(r.error());
            const bool text = it.work.getString("textFormat") == "markdown" && package.has(from + "text.md") &&
                              package.extract(from + "text.md", std::filesystem::path(folder) / "text.md").ok();
            JsonDoc src = w.getSubDoc("source");
            src.setString("original", original);
            w.setSubDoc("source", std::move(src));
            w.setString("textFormat", text ? "markdown" : "none");
            w.erase("document");
            if (auto r = writeWork(pkg, w); !r.ok()) return fail(r.error());
            JsonDoc changes, change;
            change.setString("before", "missing");
            changes.setSubDoc("document", std::move(change));
            (void)appendHistory(pkg, id, "associate", std::move(changes));
            continue;
        }
        JsonDoc w = copyOf(it.work);
        stampObject(w, scrivi::ObjectKind::collected, id, w.getString("title"), world.value().worldID, now, now);
        w.setString("addedAt", now);
        w.setSubDoc("provenance", provenance(it.oldID));
        const auto tmp = join(pkg, ".import-" + id);
        auto undoTmp = [&] { std::error_code ec; std::filesystem::remove_all(tmp, ec); };
        if (auto r = svc.fileSystem->createDirectories(tmp); !r.ok()) return fail(r.error());
        if (const auto cover = w.getSubDoc("cover"); cover.getString("kind") == "image") {
            const auto path = cover.getString("path");
            const bool kept = !path.empty() && path.find('/') == std::string::npos && package.has(from + path) &&
                              package.extract(from + path, std::filesystem::path(tmp) / path).ok();
            if (!kept) w.setSubDoc("cover", generatedCover());
        }
        if (it.hasDocument) {
            if (auto r = package.extract(from + original, std::filesystem::path(tmp) / original); !r.ok()) { undoTmp(); return fail(r.error()); }
            const bool text = w.getString("textFormat") == "markdown" && package.has(from + "text.md") &&
                              package.extract(from + "text.md", std::filesystem::path(tmp) / "text.md").ok();
            if (!text) w.setString("textFormat", "none");
            out.appendStringToArray("added", id);
        } else {   // Q11
            w.setString("document", "missing");
            w.setString("textFormat", "none");
            out.appendStringToArray("missing", id);
        }
        if (auto r = svc.fileSystem->createDirectories(collectedDir); !r.ok()) { undoTmp(); return fail(r.error()); }
        if (auto r = svc.fileSystem->renamePath(tmp, join(collectedDir, id)); !r.ok()) { undoTmp(); return fail(r.error()); }
        made.push_back(id);
        if (auto r = svc.fileSystem->atomicWriteTextFile(join(collectedDir, id + ".json"), w.dump(2)); !r.ok()) return fail(r.error());
        (void)indexObject(pkg, scrivi::ObjectKind::collected, w);
        if (auto r = packageHistory(it.oldID, id); !r.ok()) return fail(r.error());
        JsonDoc changes, change;
        change.setSubDoc("after", provenance(it.oldID));
        changes.setSubDoc("provenance", std::move(change));
        if (auto r = appendHistory(pkg, id, "import", std::move(changes)); !r.ok()) return fail(r.error());
    }

    // The Collection: a new one, its History the package's then `import` (Q8); its arch goes to the front by itself.
    if (auto r = packageHistory(coll.getString("collectionID"), newCollection); !r.ok()) return fail(r.error());
    const auto before = loadCollections(pkg);
    auto after = before;
    after[newCollection] = scrivi::arcade::Collection{.id = newCollection, .name = trimmedPenName(coll.getString("name")),
                                                      .description = coll.getString("description"), .members = members,
                                                      .createdBy = o.getString("createdBy"), .createdAt = now,
                                                      .provenance = provenance(coll.getString("collectionID")).dump(-1)};
    if (auto r = saveCollections(pkg, world.value().worldID, before, after, "import"); !r.ok()) return fail(r.error());

    auto state = readArcade(S(appSupportRoot));
    if (!state.ok()) return heap(errorEnvelope(state.error()));
    scrivi::arcade::normalizeArcade(state.value(), after, arcadeWorks(pkg));
    JsonDoc view = scrivi::arcade::arrangementView(state.value(), after);
    for (const char* key : {"added", "joined", "missing"}) view.copyMember(key, out, key);
    view.setString("collectionID", newCollection);
    JsonDoc inverse, del;   // Q13: one Undo takes the Collection away; its works stay
    del.setString("op", "delete");
    del.setString("collection", newCollection);
    inverse.setString("op", "collection");
    inverse.setSubDoc("collectionOp", std::move(del));
    view.setSubDoc("inverse", std::move(inverse));
    return heap(okEnvelope(std::move(view)));
  });
}

const char* scrivi_arcade_associate(const char* appSupportRoot, const char* collectedID, const char* sourcePath, const char* optionsJSON) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    SCRIVI_REQUIRE_PATH(sourcePath, "sourcePath");
    auto parsed = scrivi::util::parseJson(*S(optionsJSON) != '\0' ? S(optionsJSON) : "{}");
    if (!parsed.ok() || !parsed.value().isObject()) return parsedObjectError("optionsJSON");
    const auto& o = parsed.value();
    std::filesystem::path source{S(sourcePath)};
    if (source.filename().empty()) source = source.parent_path();
    if (!pathExists(source.string()))
        return heap(errorEnvelope(scrivi::ErrorCode::ioError, "the file cannot be read: " + source.string()));
    const std::string format = originalFormat(source);
    const bool readable = readsAsText(format, source);
    const std::uint64_t bytes = byteSize(source);
    if (!readable && bytes > (512u << 20))
        return heap(errorEnvelope(scrivi::Error{scrivi::ErrorCode::invalidArgument, "the file is too large to keep", source.string(), "tooLarge"}));
    const auto digest = originalDigest(source);
    if (!digest) return heap(errorEnvelope(scrivi::ErrorCode::ioError, "the file cannot be read: " + source.string()));
    std::string expected;
    {
        std::lock_guard lock(arcadeMutex());
        SCRIVI_ARCADE_WORLD(world, appSupportRoot);
        auto w = readWork(pkg, S(collectedID));
        if (!w.ok()) return heap(errorEnvelope(w.error()));
        if (w.value().getString("document") != "missing")
            return heap(errorEnvelope(scrivi::Error{scrivi::ErrorCode::invalidArgument, "this work already has its document", {}, "notMissing"}));
        expected = w.value().getSubDoc("source").getString("originalSHA256");
    }
    if (*digest != expected && !o.getBool("force")) {   // Q12: a different file is asked about first
        JsonDoc out;
        out.setBool("mismatch", true);
        return heap(okEnvelope(std::move(out)));
    }
    ReadText read;   // the slow part, outside the lock, as Add a Work… does it
    if (readable) {
        auto r = readOriginalText(source, "");
        if (!r.ok()) return heap(errorEnvelope(r.error()));
        read = std::move(r.value());
    }
    const auto facts = documentFacts(format, source, o);

    std::lock_guard lock(arcadeMutex());
    SCRIVI_ARCADE_WORLD(world, appSupportRoot);
    auto stored = readWork(pkg, S(collectedID));
    if (!stored.ok()) return heap(errorEnvelope(stored.error()));
    if (stored.value().getString("document") != "missing")
        return heap(errorEnvelope(scrivi::Error{scrivi::ErrorCode::invalidArgument, "this work already has its document", {}, "notMissing"}));
    JsonDoc w = std::move(stored.value());
    const auto folder = join(join(pkg, "collected"), S(collectedID));
    const std::string original = "original" + source.extension().string();
    auto svc = abiServices();
    if (auto r = svc.fileSystem->createDirectories(folder); !r.ok()) return heap(errorEnvelope(r.error()));
    if (auto r = copyOriginal(source, std::filesystem::path(folder) / original); !r.ok()) return heap(errorEnvelope(r.error()));
    if (readable) {
        if (auto r = svc.fileSystem->atomicWriteTextFile(join(folder, "text.md"), read.text); !r.ok()) return heap(errorEnvelope(r.error()));
        w.setInt64("wordCount", read.words);
    }
    JsonDoc changes, change;
    change.setString("before", "missing");
    changes.setSubDoc("document", std::move(change));
    JsonDoc src = w.getSubDoc("source");
    if (src.getString("originalSHA256") != *digest) {
        JsonDoc c;
        c.setString("before", src.getString("originalSHA256"));
        c.setString("after", *digest);
        changes.setSubDoc("originalSHA256", std::move(c));
    }
    src.setString("original", original);
    src.setString("originalSHA256", *digest);
    w.setSubDoc("source", std::move(src));
    w.setString("format", format);
    w.setInt64("bytes", static_cast<int64_t>(bytes));
    w.setString("textFormat", readable ? "markdown" : "none");
    w.setBool("protected", facts.isProtected);
    w.erase("document");
    if (auto r = writeWork(pkg, w); !r.ok()) return heap(errorEnvelope(r.error()));
    if (auto r = appendHistory(pkg, S(collectedID), "associate", std::move(changes)); !r.ok()) return heap(errorEnvelope(r.error()));
    JsonDoc out;
    out.setSubDoc("work", workView(w, pkg));
    return heap(okEnvelope(std::move(out)));
  });
}

// ===== EP-061 S1 (SP-245): the Keep's core ============================================================================

// EP-063 S4 (SP-264, T-0785): the Hall's arrangement — `hall.json`, device-local (Q2). Locks: pen names, then the Bibliography,
// then this, as Export Bibliography takes the first two.
// MARK: — EP-064 S5 (SP-271, T-0816): the Reader's open and reading state

extern "C++" {
namespace {
// The cache key: the work and its bytes, so a document associated afresh (SP-270 Q12) is unpacked afresh.
std::string epubCacheName(const std::string& id, const JsonDoc& work) {
    return id + "-" + work.getSubDoc("source").getString("originalSHA256").substr(0, 12);
}

// Q6: the book unpacked once into the World's cache, reused while its bytes are the same; any older copy of it removed.
scrivi::Result<std::string> unpackedEpub(const std::string& pkg, const std::string& id, const JsonDoc& work, const std::string& bytes) {
    using R = scrivi::Result<std::string>;
    const auto cache = std::filesystem::path(join(join(pkg, ".scrivi-cache"), "epub"));
    const auto name = epubCacheName(id, work);
    const auto root = cache / name;
    std::error_code ec;
    if (std::filesystem::is_directory(root, ec)) return R::success(root.string());
    if (std::filesystem::is_directory(cache, ec)) {
        for (const auto& e : std::filesystem::directory_iterator(cache, ec)) {
            if (e.path().filename().string().starts_with(id + "-")) std::filesystem::remove_all(e.path(), ec);
        }
    }
    const auto partial = cache / (name + ".partial");
    std::filesystem::remove_all(partial, ec);
    if (auto r = scrivi::arcade::unpackEpub(bytes, partial); !r.ok()) return R::failure(r.error());
    std::filesystem::rename(partial, root, ec);
    if (ec) {
        std::filesystem::remove_all(partial, ec);
        return R::failure({.code = scrivi::ErrorCode::ioError, .message = "the reading cache cannot be written", .path = root.string()});
    }
    return R::success(root.string());
}
}  // namespace
}  // extern "C++"

const char* scrivi_arcade_open(const char* appSupportRoot, const char* collectedID) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    std::lock_guard lock(arcadeMutex());
    SCRIVI_ARCADE_WORLD(world, appSupportRoot);
    const std::string id = S(collectedID);
    auto read = readWork(pkg, id);
    if (!read.ok()) {
        auto e = read.error();
        if (e.code != scrivi::ErrorCode::invalidArgument) e.detail = "notFound";
        return heap(errorEnvelope(e));
    }
    const JsonDoc& stored = read.value();
    const auto refuse = [](const std::string& why, const char* reason) {
        return heap(errorEnvelope(scrivi::Error{scrivi::ErrorCode::invalidArgument, why, {}, reason}));
    };
    // Q13: a missing document cannot be opened (SP-270 Q11); a protected one opens nowhere in Inkwyn (I-Q8).
    if (stored.getString("document") == "missing") return refuse("the work's document is not on this device", "missing");
    if (stored.getBool("protected")) return refuse("the work is protected by its publisher", "protected");
    const JsonDoc view = workView(stored, pkg);
    const std::string format = stored.getString("format");
    const std::string kind = format == "pdf" ? "pdf"
                           : format == "epub" ? "epub"
                           : stored.getString("textFormat") == "markdown" ? "readable" : "external";
    JsonDoc out;
    out.setString("kind", kind);
    out.setString("path", view.getString(kind == "readable" ? "textPath" : "originalPath"));
    if (kind == "epub") {
        const auto bytes = fileBytes(view.getString("originalPath"));
        if (!bytes) return heap(errorEnvelope(scrivi::Error{scrivi::ErrorCode::ioError, "the book cannot be read", view.getString("originalPath"), "unreadable"}));
        auto book = scrivi::arcade::readEpubSpine(*bytes);
        if (!book.ok()) return refuse("the book cannot be read as an EPUB", "unreadable");
        auto root = unpackedEpub(pkg, id, stored, *bytes);
        if (!root.ok()) {
            auto e = root.error();
            if (e.detail != "unsafeEntry") e.detail = "unreadable";
            return heap(errorEnvelope(e));
        }
        JsonDoc epub;
        epub.setString("root", root.value());
        epub.setString("layout", book.value().fixedLayout ? "fixed" : "reflowable");
        epub.copyMember("spine", scrivi::util::parseJson(R"({"a":[]})").value(), "a");
        for (const auto& item : book.value().spine) {
            JsonDoc i;
            i.setString("href", item.href);
            i.setInt64("bytes", static_cast<int64_t>(item.bytes));
            epub.appendToArray("spine", std::move(i));
        }
        out.setSubDoc("epub", std::move(epub));
    }
    // Q14: any opening is an access, Reading or Reference.
    JsonDoc r = readReading(pkg, id).value_or(JsonDoc{});
    r.setString("lastOpenedAt", abiServices().clock->nowUTC());
    if (!r.contains("status")) r.setString("status", "unread");
    if (auto w = writeReading(pkg, id, r); !w.ok()) return heap(errorEnvelope(w.error()));
    out.setSubDoc("reading", readingView(r));
    return heap(okEnvelope(std::move(out)));
  });
}

const char* scrivi_arcade_epub_note(const char* epubRoot, const char* href, const char* id) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(epubRoot, "epubRoot");
    const std::filesystem::path root = std::filesystem::path(S(epubRoot)).lexically_normal();
    const std::filesystem::path file = (root / S(href)).lexically_normal();
    const auto rel = file.lexically_relative(root);
    if (std::string_view(S(href)).empty() || rel.empty() || *rel.begin() == "..")
        return heap(errorEnvelope(scrivi::Error{scrivi::ErrorCode::invalidArgument, "the document is not inside the book", S(href), "unsafePath"}));
    const auto bytes = fileBytes(file.string());
    if (!bytes) return heap(errorEnvelope(scrivi::Error{scrivi::ErrorCode::invalidArgument, "no such document", S(href), "notFound"}));
    auto text = scrivi::arcade::epubNoteText(*bytes, S(id));
    if (!text.ok()) return heap(errorEnvelope(text.error()));
    JsonDoc out;
    out.setString("text", text.value());
    return heap(okEnvelope(std::move(out)));
  });
}

const char* scrivi_arcade_set_reading(const char* appSupportRoot, const char* collectedID, const char* optionsJSON) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    auto parsed = scrivi::util::parseJson(S(optionsJSON));
    if (!parsed.ok() || !parsed.value().isObject()) return parsedObjectError("optionsJSON");
    const auto& o = parsed.value();
    const std::string status = o.getString("status");
    if (!status.empty() && status != "unread" && status != "reading" && status != "read")
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "status is unread, reading or read"));
    if (o.contains("position") && !o.getSubDoc("position").isObject())
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "position is a JSON object"));
    std::lock_guard lock(arcadeMutex());
    SCRIVI_ARCADE_WORLD(world, appSupportRoot);
    const std::string id = S(collectedID);
    if (auto w = readWork(pkg, id); !w.ok()) {
        auto e = w.error();
        if (e.code != scrivi::ErrorCode::invalidArgument) e.detail = "notFound";
        return heap(errorEnvelope(e));
    }
    JsonDoc r = readReading(pkg, id).value_or(JsonDoc{});
    if (o.contains("position")) r.copyMember("position", o, "position");
    if (o.contains("fraction")) r.setDouble("fraction", std::clamp(o.getDouble("fraction"), 0.0, 1.0));
    // Q2: a place without a status starts the reading; unread clears the place.
    if (!status.empty()) r.setString("status", status);
    else if (o.contains("position") && r.getString("status", "unread") == "unread") r.setString("status", "reading");
    if (r.getString("status") == "unread") { r.erase("position"); r.erase("fraction"); }
    if (!r.contains("status")) r.setString("status", "unread");
    if (auto w = writeReading(pkg, id, r); !w.ok()) return heap(errorEnvelope(w.error()));
    JsonDoc out;
    out.setSubDoc("reading", readingView(r));
    return heap(okEnvelope(std::move(out)));
  });
}

static std::mutex& hallMutex() { static std::mutex m; return m; }

extern "C++" {
namespace {

// Q3: the Hall's tabs as S2 ruled them — the default pen name first, then the menu's order, "Uncredited" last and only while it
// holds an edition; an author with no pen-name ID joins the pen name of the same name. Each tab's editions newest Tell first.
// Caller holds penNamesMutex and bibliographyMutex.
scrivi::Result<std::vector<scrivi::hall::HallTabInput>> hallTabs(const HallPlace& place) {
    using R = scrivi::Result<std::vector<scrivi::hall::HallTabInput>>;
    auto menu = loadPenNames(place);
    if (!menu.ok()) return R::failure(menu.error());
    auto world = bibliographyWorld(place);
    if (!world.ok()) return R::failure(world.error());
    auto all = readEditions(bibliographyPkg(place));
    if (!all.ok()) return R::failure(all.error());
    std::vector<const scrivi::util::JsonDoc*> newest;
    for (const auto& e : all.value()) newest.push_back(&e);
    std::ranges::sort(newest, [](const auto* a, const auto* b) {
        return std::pair(a->getString("toldAt"), a->getString("objectID")) > std::pair(b->getString("toldAt"), b->getString("objectID"));
    });
    const auto edition = [](const scrivi::util::JsonDoc& e) {
        scrivi::hall::HallEdition h{.id = e.getString("objectID"), .toldAt = e.getString("toldAt"), .title = e.getString("displayName"),
                                    .subtitle = e.getString("subtitle"), .form = e.getSubDoc("literary").getString("form"),
                                    .words = e.contains("wordCount") ? e.getInt64("wordCount") : -1, .workID = e.getString("workID")};
        for (std::size_t i = 0; i < e.arraySize("authors"); ++i) h.authors.push_back(e.arrayItem("authors", i).getString("displayName"));
        return h;
    };
    std::vector<PenName> ordered;
    for (const auto& p : menu.value().entries) if (p.name == menu.value().def) ordered.push_back(p);
    for (const auto& p : menu.value().entries) if (p.name != menu.value().def) ordered.push_back(p);
    std::vector<scrivi::hall::HallTabInput> tabs;
    for (const auto& p : ordered) {
        scrivi::hall::HallTabInput t{.id = p.id, .name = p.name};
        for (const auto* e : newest) if (credits(*e, p, menu.value())) t.editions.push_back(edition(*e));
        tabs.push_back(std::move(t));
    }
    scrivi::hall::HallTabInput uncredited{.id = "uncredited", .name = "Uncredited"};
    for (const auto* e : newest) {
        if (std::ranges::none_of(ordered, [&](const PenName& p) { return credits(*e, p, menu.value()); })) uncredited.editions.push_back(edition(*e));
    }
    if (!uncredited.editions.empty()) tabs.push_back(std::move(uncredited));
    return R::success(std::move(tabs));
}

// A hall.json as it is, or empty when there is none; a damaged or later-schema file is an error, never overwritten.
scrivi::Result<scrivi::hall::HallState> readHallAt(const std::string& dir) {
    using R = scrivi::Result<scrivi::hall::HallState>;
    auto& fs = *abiServices().fileSystem;
    const auto path = scrivi::util::join(dir, "hall.json");
    auto there = fs.exists(path);
    if (!there.ok()) return R::failure(there.error());
    if (!there.value()) return R::success({});
    auto text = fs.readTextFile(path);
    if (!text.ok()) return R::failure(text.error());
    auto parsed = scrivi::hall::parseHall(text.value());
    if (!parsed.ok()) return R::failure(scrivi::util::inFile(parsed.error(), path));
    return parsed;
}

// SP-277 Q5: the arrangement is the place's `hall.json`; the tab last shown is this device's — `<appSupportRoot>/hall-device.json`
// ({shownTab}), else (before its first write) the device's own hall.json. Caller holds hallMutex.
scrivi::Result<scrivi::hall::HallState> readHall(const HallPlace& place) {
    auto state = readHallAt(place.root);
    if (!state.ok()) return state;
    auto& fs = *abiServices().fileSystem;
    if (auto text = fs.readTextFile(scrivi::util::join(place.device, "hall-device.json")); text.ok()) {
        if (auto d = scrivi::util::parseJson(text.value()); d.ok() && d.value().isObject()) state.value().shownTab = d.value().getString("shownTab");
    } else if (place.chosen) {
        auto own = readHallAt(place.device);
        state.value().shownTab = own.ok() ? own.value().shownTab : std::string{};
    }
    return state;
}

scrivi::Result<void> writeHall(const HallPlace& place, const scrivi::hall::HallState& state) {
    auto& fs = *abiServices().fileSystem;
    if (auto r = fs.createDirectories(place.device); !r.ok()) return r;
    scrivi::util::JsonDoc device;
    device.setString("shownTab", state.shownTab);
    if (auto r = fs.atomicWriteTextFile(scrivi::util::join(place.device, "hall-device.json"), device.dump(2)); !r.ok()) return r;
    auto shared = state;
    if (place.chosen) shared.shownTab.clear();   // another device's choice is its own
    return fs.atomicWriteTextFile(scrivi::util::join(place.root, "hall.json"), scrivi::hall::serializeHall(shared));
}

}  // namespace
}  // extern "C++"

const char* scrivi_hall_get(const char* appSupportRoot) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    SCRIVI_HALL_PLACE(place, appSupportRoot);
    std::lock_guard pens(penNamesMutex());
    std::lock_guard bib(bibliographyMutex());
    std::lock_guard lock(hallMutex());
    auto tabs = hallTabs(place);
    if (!tabs.ok()) return heap(errorEnvelope(tabs.error()));
    auto state = readHall(place);
    if (!state.ok()) return heap(errorEnvelope(state.error()));
    scrivi::hall::normalizeHall(state.value(), tabs.value());
    return heap(okEnvelope(scrivi::hall::hallView(state.value(), tabs.value())));
  });
}

const char* scrivi_hall_apply(const char* appSupportRoot, const char* opJson) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    auto op = scrivi::util::parseJson(S(opJson));
    if (!op.ok()) return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "opJson is not valid JSON"));
    SCRIVI_HALL_PLACE(place, appSupportRoot);
    std::lock_guard pens(penNamesMutex());
    std::lock_guard bib(bibliographyMutex());
    std::lock_guard lock(hallMutex());
    auto tabs = hallTabs(place);
    if (!tabs.ok()) return heap(errorEnvelope(tabs.error()));
    auto read = readHall(place);
    if (!read.ok()) return heap(errorEnvelope(read.error()));
    auto state = std::move(read.value());
    scrivi::hall::normalizeHall(state, tabs.value());
    const auto newGroupID = [] {
        const std::string raw = abiServices().uuidProvider->newObjectID().value;
        return "hallgroup_" + raw.substr(raw.find('_') + 1);
    };
    auto inverse = scrivi::hall::applyHallOp(state, op.value(), tabs.value(), newGroupID);
    if (!inverse.ok()) return heap(errorEnvelope(inverse.error()));
    if (auto r = writeHall(place, state); !r.ok()) return heap(errorEnvelope(r.error()));
    auto out = scrivi::hall::hallView(state, tabs.value());
    out.setSubDoc("inverse", std::move(inverse.value()));
    return heap(okEnvelope(std::move(out)));
  });
}

const char* scrivi_hall_find(const char* appSupportRoot, const char* tabID, const char* query) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    SCRIVI_HALL_PLACE(place, appSupportRoot);
    std::lock_guard pens(penNamesMutex());
    std::lock_guard bib(bibliographyMutex());
    std::lock_guard lock(hallMutex());
    auto tabs = hallTabs(place);
    if (!tabs.ok()) return heap(errorEnvelope(tabs.error()));
    auto state = readHall(place);
    if (!state.ok()) return heap(errorEnvelope(state.error()));
    scrivi::hall::normalizeHall(state.value(), tabs.value());
    const auto tab = std::ranges::find(tabs.value(), std::string(S(tabID)), &scrivi::hall::HallTabInput::id);
    if (tab == tabs.value().end()) return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "no such tab: " + std::string(S(tabID))));
    scrivi::util::JsonDoc out;
    for (const auto& id : scrivi::hall::hallFind(*tab, state.value().tabs[tab->id], S(query))) out.appendStringToArray("editionIDs", id);
    return heap(okEnvelope(std::move(out)));
  });
}

// ===== SP-277 (T-0841): the Hall's folder ==========================================================================

extern "C++" {
namespace {
scrivi::util::JsonDoc hallFolderView(const HallPlace& place) {
    scrivi::util::JsonDoc out;
    out.setString("folder", place.chosen ? place.root : std::string{});
    out.setBool("asked", place.asked);
    out.setBool("available", place.available);
    return out;
}

scrivi::Result<void> writeHallFolder(const std::string& appSupportRoot, const std::string& folder) {
    scrivi::util::JsonDoc d;
    d.setString("schema", "scrivi.hallFolder.v1");
    d.setString("folder", folder);
    d.setBool("asked", true);
    auto fs = abiServices().fileSystem;
    if (auto r = fs->createDirectories(appSupportRoot); !r.ok()) return r;
    std::lock_guard lock(hallFolderMutex());
    return fs->atomicWriteTextFile(scrivi::util::join(appSupportRoot, "hall-folder.json"), d.dump(2));
}

// Q6: this device's editions the folder does not hold. Caller holds bibliographyMutex.
scrivi::Result<std::vector<scrivi::util::JsonDoc>> editionsToCopy(const HallPlace& folder) {
    using R = scrivi::Result<std::vector<scrivi::util::JsonDoc>>;
    const HallPlace device{.device = folder.device, .root = folder.device};
    auto mine = readEditions(bibliographyPkg(device));
    if (!mine.ok()) return mine;
    auto theirs = readEditions(bibliographyPkg(folder));
    if (!theirs.ok()) return theirs;
    std::set<std::string> held;
    for (const auto& e : theirs.value()) held.insert(e.getString("objectID"));
    std::vector<scrivi::util::JsonDoc> out;
    for (auto& e : mine.value()) if (!held.contains(e.getString("objectID"))) out.push_back(std::move(e));
    return R::success(std::move(out));
}
}  // namespace
}  // extern "C++"

const char* scrivi_hall_folder_get(const char* appSupportRoot) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    auto place = hallPlace(S(appSupportRoot));
    if (!place.ok()) return heap(errorEnvelope(place.error()));
    return heap(okEnvelope(hallFolderView(place.value())));
  });
}

const char* scrivi_hall_folder_set(const char* appSupportRoot, const char* optionsJSON) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    auto parsed = scrivi::util::parseJson(S(optionsJSON));
    if (!parsed.ok() || !parsed.value().isObject()) return parsedObjectError("optionsJSON");
    const std::string device = S(appSupportRoot);
    const std::string folder = parsed.value().getString("folder");
    const HallPlace chosen{.device = device, .root = folder.empty() ? device : folder, .chosen = !folder.empty(), .asked = true};
    if (chosen.chosen) {
        std::error_code ec;
        if (!std::filesystem::is_directory(folder, ec)) return heap(errorEnvelope(hallUnavailable(chosen)));
        std::lock_guard pens(penNamesMutex());
        std::lock_guard lock(hallMutex());
        // Q4: the device's names join the folder's by name; a name already there keeps the folder's ID; its default stays.
        auto mine = loadPenNamesAt(device, false);
        if (!mine.ok()) return heap(errorEnvelope(mine.error()));
        auto theirs = loadPenNamesAt(folder, true);
        if (!theirs.ok()) return heap(errorEnvelope(theirs.error()));
        PenNames merged = theirs.value();
        for (const auto& e : mine.value().entries) {
            if (std::ranges::find(merged.entries, e.name, &PenName::name) == merged.entries.end()) merged.entries.push_back(e);
        }
        if (merged.def.empty()) merged.def = mine.value().def;
        if (auto r = savePenNames(chosen, merged); !r.ok()) return heap(errorEnvelope(r.error()));
        // Q5: a folder with no arrangement takes this device's; one that has one keeps it.
        auto& fs = *abiServices().fileSystem;
        if (auto there = fs.exists(scrivi::util::join(folder, "hall.json")); there.ok() && !there.value()) {
            auto own = readHallAt(device);
            if (!own.ok()) return heap(errorEnvelope(own.error()));
            if (auto r = writeHall(chosen, own.value()); !r.ok()) return heap(errorEnvelope(r.error()));
        }
    }
    if (auto r = writeHallFolder(device, folder); !r.ok()) return heap(errorEnvelope(r.error()));
    auto out = hallFolderView(chosen);
    int toCopy = 0;
    if (chosen.chosen) {
        std::lock_guard bib(bibliographyMutex());
        auto copy = editionsToCopy(chosen);
        if (!copy.ok()) return heap(errorEnvelope(copy.error()));
        toCopy = static_cast<int>(copy.value().size());
    }
    out.setInt("editionsToCopy", toCopy);
    return heap(okEnvelope(std::move(out)));
  });
}

const char* scrivi_hall_folder_copy_in(const char* appSupportRoot) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    SCRIVI_HALL_PLACE(place, appSupportRoot);
    scrivi::util::JsonDoc out;
    int copied = 0;
    if (place.chosen) {
        std::lock_guard bib(bibliographyMutex());
        auto world = bibliographyWorld(place);
        if (!world.ok()) return heap(errorEnvelope(world.error()));
        auto copy = editionsToCopy(place);
        if (!copy.ok()) return heap(errorEnvelope(copy.error()));
        auto svc = abiServices();
        const auto from = scrivi::util::join(bibliographyPkg({.device = place.device, .root = place.device}), "editions");
        const auto pkg = bibliographyPkg(place);
        const auto dir = scrivi::util::join(pkg, "editions");
        if (auto r = svc.fileSystem->createDirectories(dir); !r.ok()) return heap(errorEnvelope(r.error()));
        for (auto& e : copy.value()) {
            // As Tell lands one: the folder whole under a temporary name, renamed into place, then the object, in the folder's World.
            const std::string id = e.getString("objectID");
            const auto tmp = scrivi::util::join(pkg, ".copy-" + id);
            const auto folder = scrivi::util::join(dir, id);
            std::error_code ec;
            std::filesystem::remove_all(tmp, ec);
            if (std::filesystem::is_directory(scrivi::util::join(from, id), ec)) {
                std::filesystem::copy(scrivi::util::join(from, id), tmp, std::filesystem::copy_options::recursive, ec);
                if (!ec) std::filesystem::rename(tmp, folder, ec);
            } else {
                std::filesystem::create_directories(folder, ec);
            }
            if (ec) {
                std::filesystem::remove_all(tmp, ec);
                return heap(errorEnvelope(scrivi::Error{scrivi::ErrorCode::ioError, "an edition cannot be copied into the Hall's folder", folder}));
            }
            e.setString("worldID", world.value().worldID);
            if (auto r = svc.fileSystem->atomicWriteTextFile(scrivi::util::join(dir, id + ".json"), e.dump(2)); !r.ok()) {
                std::filesystem::remove_all(folder, ec);
                return heap(errorEnvelope(r.error()));
            }
            scrivi::objects::ObjectIndexEntry entry;
            entry.objectID = scrivi::ObjectID{id};
            entry.kind = scrivi::ObjectKind::edition;
            entry.slug = e.getString("slug");
            entry.displayName = e.getString("displayName");
            entry.worldID = world.value().worldID;
            (void)scrivi::objects::ObjectIndex{svc}.upsertWorld(pkg, entry);
            ++copied;
        }
        // A working copy's link travels with its work, unless the folder already links that work.
        auto links = readWorkLinks(pkg);
        bool grew = false;
        for (const auto& [w, p] : readWorkLinks(bibliographyPkg({.device = place.device, .root = place.device}))) grew |= links.emplace(w, p).second;
        if (grew) {
            if (auto r = writeWorkLinks(pkg, links); !r.ok()) return heap(errorEnvelope(r.error()));
        }
    }
    out.setInt("copied", copied);
    return heap(okEnvelope(std::move(out)));
  });
}

static std::mutex& keepMutex() { static std::mutex m; return m; }

static scrivi::Result<scrivi::keep::KeepState> readKeep(scrivi::FileSystem& fs, const std::string& path) {
    auto there = fs.exists(path);
    if (!there.ok()) return scrivi::Result<scrivi::keep::KeepState>::failure(there.error());
    if (!there.value()) return scrivi::Result<scrivi::keep::KeepState>::success({});
    auto text = fs.readTextFile(path);
    if (!text.ok()) return scrivi::Result<scrivi::keep::KeepState>::failure(text.error());
    auto parsed = scrivi::keep::parseKeep(text.value());
    if (!parsed.ok()) return scrivi::Result<scrivi::keep::KeepState>::failure(scrivi::util::inFile(parsed.error(), path));
    return parsed;
}

const char* scrivi_keep_get(const char* appSupportRoot) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    std::lock_guard lock(keepMutex());
    auto keep = readKeep(*abiServices().fileSystem, scrivi::util::join(S(appSupportRoot), "keep.json"));
    if (!keep.ok()) return heap(errorEnvelope(keep.error()));
    scrivi::util::JsonDoc out;
    out.setSubDoc("keep", scrivi::keep::keepJson(keep.value()));
    return heap(okEnvelope(std::move(out)));
  });
}

const char* scrivi_keep_apply(const char* appSupportRoot, const char* opJson) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    auto op = scrivi::util::parseJson(S(opJson));
    if (!op.ok()) return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "opJson is not valid JSON"));
    std::lock_guard lock(keepMutex());
    auto& fs = *abiServices().fileSystem;
    const auto path = scrivi::util::join(S(appSupportRoot), "keep.json");
    auto keep = readKeep(fs, path);
    if (!keep.ok()) return heap(errorEnvelope(keep.error()));
    auto state = std::move(keep.value());
    auto inverse = scrivi::keep::applyKeepOp(state, op.value(), nowTimestamp());
    if (!inverse.ok()) return heap(errorEnvelope(inverse.error()));
    if (auto r = fs.createDirectories(S(appSupportRoot)); !r.ok()) return heap(errorEnvelope(r.error()));
    if (auto r = fs.atomicWriteTextFile(path, scrivi::keep::serializeKeep(state)); !r.ok()) return heap(errorEnvelope(r.error()));
    scrivi::util::JsonDoc out;
    out.setSubDoc("keep", scrivi::keep::keepJson(state));
    out.setSubDoc("inverse", std::move(inverse.value()));
    return heap(okEnvelope(std::move(out)));
  });
}

const char* scrivi_get_project_summary(const char* projectRootPath) {
    SCRIVI_PROJECT_READ(projectRootPath);
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(projectRootPath, "projectRootPath");
    auto services = abiServices();
    services.sceneLocator = nullptr;   // never builds an index: a summary must not open the project
    auto r = scrivi::keep::summarizeProject(services, S(projectRootPath));
    if (!r.ok()) return heap(errorEnvelope(r.error()));
    return heap(okEnvelope(std::move(r.value())));
  });
}

const char* scrivi_list_scenes(const char* projectRootPath) {
    SCRIVI_PROJECT_READ(projectRootPath);
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(projectRootPath, "projectRootPath");
    auto services = abiServices();
    services.sceneLocator = nullptr;   // as the summary: reading the order must not open the project
    auto scenes = scrivi::manuscript::ManuscriptOrderResolver{services}.resolve(S(projectRootPath));
    if (!scenes.ok()) return heap(errorEnvelope(scenes.error()));
    JsonDoc out;   // `scenes` omitted when there are none
    for (const auto& s : scenes.value()) {
        JsonDoc e;
        e.setString("sceneID", s.sceneID.value);
        e.setString("title", s.title);
        e.setString("chapterTitle", s.chapterTitle);
        out.appendToArray("scenes", std::move(e));
    }
    return heap(okEnvelope(std::move(out)));
  });
}

const char* scrivi_set_project_literary(const char* projectRootPath, const char* literaryJson) {
    SCRIVI_PROJECT_WRITE(projectRootPath);
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(projectRootPath, "projectRootPath");
    auto patch = scrivi::util::parseJson(S(literaryJson));
    if (!patch.ok()) return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "literaryJson is not valid JSON"));
    auto r = scrivi::keep::setLiterary(*abiServices().fileSystem, S(projectRootPath), patch.value());
    if (!r.ok()) return heap(errorEnvelope(r.error()));
    return heap(okEnvelope(std::move(r.value())));
  });
}

const char* scrivi_folio_construction(const char* inputJson) {
  return guarded([&]() -> const char* {
    auto in = scrivi::util::parseJson(S(inputJson));
    if (!in.ok() || !in.value().isObject()) {
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "inputJson must be a JSON object"));
    }
    const auto& d = in.value();
    const std::string projectID = d.getString("projectID");
    const std::string form = d.getString("form", "novel");
    const int64_t words = d.getInt64("words", -1);
    const int64_t bar = d.getInt64("bar", -1);
    if (projectID.empty()) return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "projectID is required"));
    if (form != "shortStory" && form != "novella" && form != "novel") {
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "unknown literary form: " + form));
    }
    if (words < 0) return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "words must be a whole number, 0 or more"));
    if (bar < 1 || bar > 10'000'000) {
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "bar must be a whole number from 1 to 10,000,000"));
    }
    return heap(okEnvelope(scrivi::keep::folioConstruction(projectID, form, static_cast<std::uint64_t>(words),
                                                           static_cast<std::uint64_t>(bar))));
  });
}

const char* scrivi_artwork_generate(const char* inputJson) {
  return guarded([&]() -> const char* {
    auto in = scrivi::util::parseJson(S(inputJson));
    if (!in.ok() || !in.value().isObject()) {
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "inputJson must be a JSON object"));
    }
    const std::string seed = in.value().getString("seed");
    if (seed.empty() || seed.size() > 64) {
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "seed must be a string of 1 to 64 characters"));
    }
    return heap(okEnvelope(scrivi::keep::generateGlyph(seed, in.value().getStringArray("avoid"), in.value().getString("style"))));
  });
}

const char* scrivi_artwork_history(const char* projectRootPath) {
    SCRIVI_PROJECT_READ(projectRootPath);
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(projectRootPath, "projectRootPath");
    auto r = scrivi::keep::artworkHistory(*abiServices().fileSystem, S(projectRootPath));
    if (!r.ok()) return heap(errorEnvelope(r.error()));
    return heap(okEnvelope(std::move(r.value())));
  });
}

const char* scrivi_artwork_commit(const char* projectRootPath, const char* commitJson, const char* imagePath) {
    SCRIVI_PROJECT_WRITE(projectRootPath);
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(projectRootPath, "projectRootPath");
    SCRIVI_REQUIRE_PATH(imagePath, "imagePath");
    auto in = scrivi::util::parseJson(S(commitJson));
    if (!in.ok() || !in.value().isObject()) {
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "commitJson must be a JSON object"));
    }
    auto services = abiServices();
    auto r = scrivi::keep::commitArtwork(services, S(projectRootPath), in.value().getString("mode"),
                                         in.value().getSubDoc("design"), S(imagePath));
    if (!r.ok()) return heap(errorEnvelope(r.error()));
    return heap(okEnvelope(std::move(r.value())));
  });
}

const char* scrivi_artwork_restore(const char* projectRootPath, const char* entryID) {
    SCRIVI_PROJECT_WRITE(projectRootPath);
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(projectRootPath, "projectRootPath");
    auto services = abiServices();
    auto r = scrivi::keep::restoreArtwork(services, S(projectRootPath), S(entryID));
    if (!r.ok()) return heap(errorEnvelope(r.error()));
    return heap(okEnvelope(std::move(r.value())));
  });
}

const char* scrivi_hall_tree(const char* inputJson) {
  return guarded([&]() -> const char* {
    auto in = scrivi::util::parseJson(S(inputJson));
    if (!in.ok() || !in.value().isObject()) {
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "inputJson must be a JSON object"));
    }
    auto r = scrivi::hall::tree(in.value());
    if (!r.ok()) return heap(errorEnvelope(r.error()));
    return heap(okEnvelope(std::move(r.value())));
  });
}

const char* scrivi_hall_season(const char* inputJson) {
  return guarded([&]() -> const char* {
    auto in = scrivi::util::parseJson(S(inputJson));
    if (!in.ok() || !in.value().isObject()) {
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "inputJson must be a JSON object"));
    }
    auto r = scrivi::hall::season(in.value());
    if (!r.ok()) return heap(errorEnvelope(r.error()));
    return heap(okEnvelope(std::move(r.value())));
  });
}

// EP-064 S7 (SP-274, T-0828): the Arcade's sky and its reference places. Pure, no I/O (arcade/ArcadeSky.hpp).
const char* scrivi_arcade_sky(const char* inputJson) {
  return guarded([&]() -> const char* {
    auto in = scrivi::util::parseJson(S(inputJson));
    if (!in.ok() || !in.value().isObject()) {
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "inputJson must be a JSON object"));
    }
    auto r = scrivi::arcade::sky(in.value());
    if (!r.ok()) return heap(errorEnvelope(r.error()));
    return heap(okEnvelope(std::move(r.value())));
  });
}

// EP-069 S3 (SP-286, T-0868): the Group presenter's geometry. Pure, no I/O (arcade/GroupGeometry.hpp).
const char* scrivi_group_geometry(const char* inputJson) {
  return guarded([&]() -> const char* {
    auto in = scrivi::util::parseJson(S(inputJson));
    if (!in.ok() || !in.value().isObject()) {
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "inputJson must be a JSON object"));
    }
    auto r = scrivi::arcade::groupGeometry(in.value());
    if (!r.ok()) return heap(errorEnvelope(r.error()));
    return heap(okEnvelope(std::move(r.value())));
  });
}

const char* scrivi_arcade_sky_places(const char* inputJson) {
  return guarded([&]() -> const char* {
    auto in = scrivi::util::parseJson(S(inputJson));
    if (!in.ok() || !in.value().isObject()) {
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "inputJson must be a JSON object"));
    }
    auto r = scrivi::arcade::skyPlaces(in.value());
    if (!r.ok()) return heap(errorEnvelope(r.error()));
    return heap(okEnvelope(std::move(r.value())));
  });
}

const char* scrivi_keep_ground(const char* inputJson) {
  return guarded([&]() -> const char* {
    auto in = scrivi::util::parseJson(S(inputJson));
    if (!in.ok() || !in.value().isObject()) {
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "inputJson must be a JSON object"));
    }
    auto r = scrivi::keep::ground(in.value());
    if (!r.ok()) return heap(errorEnvelope(r.error()));
    return heap(okEnvelope(std::move(r.value())));
  });
}

const char* scrivi_trunk_ground(const char* inputJson) {
  return guarded([&]() -> const char* {
    auto in = scrivi::util::parseJson(S(inputJson));
    if (!in.ok() || !in.value().isObject()) {
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "inputJson must be a JSON object"));
    }
    auto r = scrivi::trunk::ground(in.value());
    if (!r.ok()) return heap(errorEnvelope(r.error()));
    return heap(okEnvelope(std::move(r.value())));
  });
}

const char* scrivi_keep_weave(const char* inputJson) {
  return guarded([&]() -> const char* {
    auto in = scrivi::util::parseJson(S(inputJson));
    if (!in.ok() || !in.value().isObject()) {
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "inputJson must be a JSON object"));
    }
    auto r = scrivi::keep::weave(in.value());
    if (!r.ok()) return heap(errorEnvelope(r.error()));
    return heap(okEnvelope(std::move(r.value())));
  });
}

const char* scrivi_keep_weave_crossings(const char* inputJson) {
  return guarded([&]() -> const char* {
    auto in = scrivi::util::parseJson(S(inputJson));
    if (!in.ok() || !in.value().isObject()) {
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "inputJson must be a JSON object"));
    }
    auto r = scrivi::keep::weaveCrossings(in.value());
    if (!r.ok()) return heap(errorEnvelope(r.error()));
    return heap(okEnvelope(std::move(r.value())));
  });
}

const char* scrivi_keep_organize(const char* inputJson) {
  return guarded([&]() -> const char* {
    auto in = scrivi::util::parseJson(S(inputJson));
    if (!in.ok() || !in.value().isObject()) {
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "inputJson must be a JSON object"));
    }
    auto r = scrivi::keep::organize(in.value());
    if (!r.ok()) return heap(errorEnvelope(r.error()));
    return heap(okEnvelope(std::move(r.value())));
  });
}

const char* scrivi_keep_make_room(const char* inputJson) {
  return guarded([&]() -> const char* {
    auto in = scrivi::util::parseJson(S(inputJson));
    if (!in.ok() || !in.value().isObject()) {
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "inputJson must be a JSON object"));
    }
    auto r = scrivi::keep::makeRoom(in.value());
    if (!r.ok()) return heap(errorEnvelope(r.error()));
    return heap(okEnvelope(std::move(r.value())));
  });
}

const char* scrivi_keep_rummage(const char* inputJson) {
  return guarded([&]() -> const char* {
    auto in = scrivi::util::parseJson(S(inputJson));
    if (!in.ok() || !in.value().isObject()) {
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "inputJson must be a JSON object"));
    }
    auto r = scrivi::keep::rummage(in.value());
    if (!r.ok()) return heap(errorEnvelope(r.error()));
    return heap(okEnvelope(std::move(r.value())));
  });
}


// --- Project title (EP-047 AC2, SP-167) -------------------------------------
// ⚠️ Edits `project.json`'s `title` IN PLACE: `parseProject` → `serializeProject` writes only
// the fields it knows and would drop any other. ⛔ An empty title is refused (the app shows
// "Untitled" for none; a blank written here would read as a deliberate name).
const char* scrivi_set_project_title(const char* projectRootPath, const char* title) {
    SCRIVI_PROJECT_WRITE(projectRootPath);
  return guarded([&]() -> const char* {
    const std::string root = S(projectRootPath);
    if (root.empty()) {
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument,
                                  "projectRootPath is required"));
    }
    const std::string t = S(title);
    if (t.find_first_not_of(" \t\r\n") == std::string::npos) {
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "title is required"));
    }
    auto services = abiServices();
    const auto path = scrivi::util::join(root, "project.json");
    auto textR = services.fileSystem->readTextFile(path);
    if (!textR.ok()) return heap(errorEnvelope(textR.error()));
    auto parsed = scrivi::util::parseJson(textR.value());
    if (!parsed.ok()) return heap(errorEnvelope(scrivi::util::inFile(parsed.error(), path)));
    if (!parsed.value().isObject()) {
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument,
                                  "project.json is not a JSON object"));
    }
    auto doc = std::move(parsed.value());
    doc.setString("title", t);
    auto wrote = scrivi::util::atomicWriteTextFile(path, doc.dump(2));
    if (!wrote.ok()) return heap(errorEnvelope(wrote.error()));
    scrivi::util::JsonDoc out;
    out.setString("title", t);
    return heap(okEnvelope(std::move(out)));
  });
}

const char* scrivi_get_scene_story_time(const char* projectRootPath, const char* sceneID) {
    SCRIVI_PROJECT_READ(projectRootPath);
    scrivi::GetSceneStoryTimeRequest req;
    req.projectRootPath = S(projectRootPath);
    req.sceneID.value   = S(sceneID);
    auto r = core().getSceneStoryTime(req);
    if (!r.ok()) return heap(errorEnvelope(r.error()));
    const auto& v = r.value();
    scrivi::util::JsonDoc doc;
    doc.setString("sceneID",             v.sceneID.value);
    doc.setInt64("offsetMs",             v.offsetMs);
    doc.setString("offsetSource",        v.offsetSource);
    doc.setInt64("gapMs",                v.gapMs);
    doc.setInt64("durationMs",           v.durationMs);
    doc.setString("durationSource",      v.durationSource);
    doc.setString("inferenceHint",       v.inferenceHint);
    doc.setDouble("inferenceConfidence", v.inferenceConfidence);
    doc.setString("bandID",              v.bandID);
    doc.setString("bandAssignedAt",      v.bandAssignedAt);
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_clear_scene_story_time(const char* projectRootPath, const char* sceneID) {
    SCRIVI_PROJECT_WRITE(projectRootPath);
    // EP-039 AC5b (SP-131): this can move, add, remove or retime a scene, so the
    // derived index is dropped WHOLE and rebuilt on next use. ⚠️ Dropped on BOTH
    // sides — the work itself re-reads through the locator and would otherwise
    // leave a freshly-built PRE-WRITE index behind. See ProjectIndexInvalidation.
    // T-0549 (SP-150) — ✅ patch-or-drop instead of an unconditional whole-index drop.
    StoryTimePatchGuard scriviIndexGuard{S(projectRootPath)};
    scrivi::ClearSceneStoryTimeRequest req;
    req.projectRootPath = S(projectRootPath);
    req.sceneID.value   = S(sceneID);
    auto r = core().clearSceneStoryTime(req);
    // ⚠️ A FAILED write never patches -- the guard drops as before.
    if (!r.ok()) return heap(errorEnvelope(r.error()));

    // ✅ Re-reads the cleared sidecar, so the index holds the DEFAULTS that were
    // actually written rather than an assumption about what "cleared" means.
    (void)scriviIndexGuard.patchAfterWrite(r.value().sceneID);

    scrivi::util::JsonDoc doc;
    doc.setString("sceneID", r.value().sceneID.value);
    doc.setBool("cleared",   r.value().cleared);
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_assign_scene_to_band(const char* projectRootPath, const char* sceneID,
                                         const char* bandID) {
    SCRIVI_PROJECT_WRITE(projectRootPath);
    scrivi::AssignSceneToBandRequest req;
    req.projectRootPath = S(projectRootPath);
    req.sceneID.value   = S(sceneID);
    req.bandID          = S(bandID);
    auto r = core().assignSceneToBand(req);
    if (!r.ok()) return heap(errorEnvelope(r.error()));
    scrivi::util::JsonDoc doc;
    doc.setString("sceneID",  r.value().sceneID.value);
    doc.setBool("assigned",   r.value().assigned);
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_unassign_scene_from_band(const char* projectRootPath, const char* sceneID) {
    SCRIVI_PROJECT_WRITE(projectRootPath);
    scrivi::UnassignSceneFromBandRequest req;
    req.projectRootPath = S(projectRootPath);
    req.sceneID.value   = S(sceneID);
    auto r = core().unassignSceneFromBand(req);
    if (!r.ok()) return heap(errorEnvelope(r.error()));
    scrivi::util::JsonDoc doc;
    doc.setString("sceneID",   r.value().sceneID.value);
    doc.setBool("unassigned",  r.value().unassigned);
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_get_story_structure(const char* projectRootPath) {
    SCRIVI_PROJECT_READ(projectRootPath);
    return partEnvelope(storyStructurePart(projectRootPath));
}

const char* scrivi_set_story_structure(const char* projectRootPath, const char* structureID,
                                        const char* bandLayoutJSON) {
    SCRIVI_PROJECT_WRITE(projectRootPath);
    scrivi::SetStoryStructureRequest req;
    req.projectRootPath = S(projectRootPath);
    req.structureID     = S(structureID);
    req.bandLayoutJSON  = S(bandLayoutJSON);
    auto r = core().setStoryStructure(req);
    if (!r.ok()) return heap(errorEnvelope(r.error()));
    scrivi::util::JsonDoc doc;
    doc.setBool("set", r.value().set);
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_update_band_layout(const char* projectRootPath, const char* bandLayoutJSON) {
    SCRIVI_PROJECT_WRITE(projectRootPath);
    scrivi::UpdateBandLayoutRequest req;
    req.projectRootPath = S(projectRootPath);
    req.bandLayoutJSON  = S(bandLayoutJSON);
    auto r = core().updateBandLayout(req);
    if (!r.ok()) return heap(errorEnvelope(r.error()));
    scrivi::util::JsonDoc doc;
    doc.setBool("updated", r.value().updated);
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_remove_story_structure(const char* projectRootPath) {
    SCRIVI_PROJECT_WRITE(projectRootPath);
    scrivi::RemoveStoryStructureRequest req;
    req.projectRootPath = S(projectRootPath);
    auto r = core().removeStoryStructure(req);
    if (!r.ok()) return heap(errorEnvelope(r.error()));
    scrivi::util::JsonDoc doc;
    doc.setBool("removed", r.value().removed);
    return heap(okEnvelope(std::move(doc)));
}

// ⚠️ T-0542 / [I-0241] — historical-event `tagsJSON`, parsed in ONE place.
//
// ⛔ THE BUG THIS REPLACES: both endpoints called `getStringArray("tags")` on the
// PARSED document. That reads an array held UNDER the key "tags" — so it worked for
// the wrapped form and returned EMPTY for the bare array the header documented.
// A dead `arraySize("tags")` block sat beside it, showing the gap was noticed and
// not closed.
//
// ⚠️ BOTH SHAPES ARE ACCEPTED DELIBERATELY, and this is not indecision:
//   • `{"tags":["a","b"]}` is what Linux ACTUALLY SENDS (`tagsToJson`,
//     EditorShell.cpp) and what Apple's `tagsJSON: String = "{}"` default implies.
//   • `["a","b"]` is what `scrivi.h` DOCUMENTS.
// ⛔ Narrowing to either one alone breaks a live caller or the published contract.
// ✅ The header is corrected to say both.
extern "C++" {
namespace {
std::vector<std::string> parseHistoricalEventTags(const std::string& tagsJSON) {
    auto parsed = scrivi::util::parseJson(tagsJSON);
    if (!parsed.ok()) { return {}; }           // absent/unparseable ⇒ no tags
    auto wrapped = parsed.value().getStringArray("tags");
    if (!wrapped.empty()) { return wrapped; }
    return parsed.value().rootStringArray();
}
} // namespace
} // extern "C++"

const char* scrivi_create_historical_event(const char* projectRootPath,
                                             const char* title, int64_t offsetMs,
                                             const char* description, const char* tagsJSON,
                                             const char* identityID, const char* personaID,
                                             const char* displayName) {
    SCRIVI_PROJECT_WRITE(projectRootPath);
    scrivi::CreateHistoricalEventRequest req;
    req.projectRootPath = S(projectRootPath);
    req.title           = S(title);
    req.offsetMs        = offsetMs;
    req.description     = S(description);
    req.author = {
        .identityID  = scrivi::IdentityID{S(identityID)},
        .personaID   = scrivi::PersonaID{S(personaID)},
        .displayName = S(displayName)
    };
    req.tags = parseHistoricalEventTags(S(tagsJSON));
    auto r = core().createHistoricalEvent(req);
    if (!r.ok()) return heap(errorEnvelope(r.error()));
    scrivi::util::JsonDoc doc;
    doc.setString("eventID", r.value().eventID);
    doc.setString("slug",    r.value().slug);
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_update_historical_event(const char* projectRootPath, const char* eventID,
                                             const char* title, int64_t offsetMs,
                                             const char* description, const char* tagsJSON) {
    SCRIVI_PROJECT_WRITE(projectRootPath);
    scrivi::UpdateHistoricalEventRequest req;
    req.projectRootPath = S(projectRootPath);
    req.eventID         = S(eventID);
    req.title           = S(title);
    req.offsetMs        = offsetMs;
    req.description     = S(description);
    req.tags = parseHistoricalEventTags(S(tagsJSON));
    auto r = core().updateHistoricalEvent(req);
    if (!r.ok()) return heap(errorEnvelope(r.error()));
    scrivi::util::JsonDoc doc;
    doc.setString("eventID", r.value().eventID);
    doc.setBool("updated",   r.value().updated);
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_delete_historical_event(const char* projectRootPath, const char* eventID) {
    SCRIVI_PROJECT_WRITE(projectRootPath);
    scrivi::DeleteHistoricalEventRequest req;
    req.projectRootPath = S(projectRootPath);
    req.eventID         = S(eventID);
    auto r = core().deleteHistoricalEvent(req);
    if (!r.ok()) return heap(errorEnvelope(r.error()));
    scrivi::util::JsonDoc doc;
    doc.setString("eventID", r.value().eventID);
    doc.setBool("deleted",   r.value().deleted);
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_list_historical_events(const char* projectRootPath) {
    SCRIVI_PROJECT_READ(projectRootPath);
    return partEnvelope(historicalEventsPart(projectRootPath));
}

const char* scrivi_import_external_timeline(const char* projectRootPath,
                                              const char* timelineJSON, int64_t epochOffsetMs,
                                              const char* assignedGreyShade) {
    SCRIVI_PROJECT_WRITE(projectRootPath);
    scrivi::ImportExternalTimelineRequest req;
    req.projectRootPath    = S(projectRootPath);
    req.timelineJSON       = S(timelineJSON);
    req.epochOffsetMs      = epochOffsetMs;
    req.assignedGreyShade  = S(assignedGreyShade);
    auto r = core().importExternalTimeline(req);
    if (!r.ok()) return heap(errorEnvelope(r.error()));
    scrivi::util::JsonDoc doc;
    doc.setString("timelineID", r.value().timelineID);
    doc.setBool("imported",     r.value().imported);
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_update_imported_timeline_offset(const char* projectRootPath,
                                                     const char* timelineID,
                                                     int64_t epochOffsetMs) {
    SCRIVI_PROJECT_WRITE(projectRootPath);
    scrivi::UpdateImportedTimelineOffsetRequest req;
    req.projectRootPath = S(projectRootPath);
    req.timelineID      = S(timelineID);
    req.epochOffsetMs   = epochOffsetMs;
    auto r = core().updateImportedTimelineOffset(req);
    if (!r.ok()) return heap(errorEnvelope(r.error()));
    scrivi::util::JsonDoc doc;
    doc.setString("timelineID", r.value().timelineID);
    doc.setBool("updated",      r.value().updated);
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_set_imported_timeline_visible(const char* projectRootPath,
                                                   const char* timelineID, int visible) {
    SCRIVI_PROJECT_WRITE(projectRootPath);
    scrivi::SetImportedTimelineVisibleRequest req;
    req.projectRootPath = S(projectRootPath);
    req.timelineID      = S(timelineID);
    req.visible         = (visible != 0);
    auto r = core().setImportedTimelineVisible(req);
    if (!r.ok()) return heap(errorEnvelope(r.error()));
    scrivi::util::JsonDoc doc;
    doc.setString("timelineID", r.value().timelineID);
    doc.setBool("updated",      r.value().updated);
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_list_imported_timelines(const char* projectRootPath) {
    SCRIVI_PROJECT_READ(projectRootPath);
    return partEnvelope(importedTimelinesPart(projectRootPath));
}

// SP-173 / I-0285, D4 — the project's current revision, and nothing else: no file is touched. A platform asks this on the
// main thread just before applying a result read in the background, and applies it only if the revisions match.
const char* scrivi_get_project_revision(const char* projectRootPath) {
    SCRIVI_PROJECT_MEMORY_READ(projectRootPath);
    return guarded([&]() -> const char* {
        SCRIVI_REQUIRE_PATH(projectRootPath, "projectRootPath");
        return heap(okEnvelope(scrivi::util::JsonDoc{}));
    });
}

// SP-173 / I-0285, D3 — the timeline's five reads under ONE project lock (L2). Each part is its endpoint's own result, or that
// part's error: a failing part does not fail the others (the platforms already draw a timeline with defaults for any part
// that fails). The envelope's `revision` is the state all five describe.
const char* scrivi_load_timeline(const char* projectRootPath) {
    SCRIVI_PROJECT_READ(projectRootPath);
    return guarded([&]() -> const char* {
        SCRIVI_REQUIRE_PATH(projectRootPath, "projectRootPath");
        scrivi::util::JsonDoc doc;
        auto add = [&doc](const char* key, EndpointPart part) { addPart(doc, key, std::move(part)); };
        add("timeline",          timelineSettingsPart(projectRootPath));
        add("storyTimes",        storyTimesPart(projectRootPath));
        add("storyStructure",    storyStructurePart(projectRootPath));
        add("historicalEvents",  historicalEventsPart(projectRootPath));
        add("importedTimelines", importedTimelinesPart(projectRootPath));
        return heap(okEnvelope(std::move(doc)));
    });
}

// SP-197 / EP-052 S3 (v0.2 R3b) — everything the Inspector shows for one scene, under ONE project lock: its notes, its edges,
// the far objects among them (the object index built ONCE, not once per card), the bound worlds and, when asked, each far
// object's own edges (the Sources card's second hop). Each part as its endpoint returns it, or that part's error.
const char* scrivi_load_scene_inspector(const char* projectRootPath, const char* sceneID, int includeCitations) {
    SCRIVI_PROJECT_READ(projectRootPath);
    return guarded([&]() -> const char* {
        SCRIVI_REQUIRE_PATH(projectRootPath, "projectRootPath");
        const std::string scene = S(sceneID);
        scrivi::util::JsonDoc doc;
        addPart(doc, "notes", sceneNotesPart(projectRootPath, scene));

        auto edges = edgesForPart(projectRootPath, scene);
        std::set<std::string> far;
        std::vector<std::string> reachable;   // in edge order, for the citations
        for (std::size_t i = 0; i < edges.doc.arraySize("edges"); ++i) {
            const auto e  = edges.doc.arrayItem("edges", i);
            const auto id = e.getString("otherID");
            if (far.insert(id).second && !e.getBool("otherPending")) { reachable.push_back(id); }
        }
        addPart(doc, "edges", std::move(edges));
        addPart(doc, "objects", objectsPart(projectRootPath, std::nullopt, &far));
        addPart(doc, "worlds", worldsPart(projectRootPath));

        if (includeCitations != 0) {
            // A pending object's world is away, so its edges are unreadable: it is left out, never listed as citing nothing.
            scrivi::util::JsonDoc citations;
            auto svc = abiServices();
            scrivi::objects::EndpointResolver resolver{svc};   // [I-0324]: one manuscript walk for every far object
            for (const auto& id : reachable) {
                auto part = edgesForPart(projectRootPath, id, &resolver);
                if (!part.ok) { addPart(doc, "citations", std::move(part)); citations = {}; break; }
                scrivi::util::JsonDoc item;
                item.setString("objectID", id);
                for (std::size_t i = 0; i < part.doc.arraySize("edges"); ++i) {
                    item.appendToArray("edges", part.doc.arrayItem("edges", i));
                }
                citations.appendToArray("objects", std::move(item));
            }
            if (!doc.contains("citationsError")) { addPart(doc, "citations", EndpointPart::success(std::move(citations))); }
        }
        return heap(okEnvelope(std::move(doc)));
    });
}

const char* scrivi_remove_imported_timeline(const char* projectRootPath, const char* timelineID) {
    SCRIVI_PROJECT_WRITE(projectRootPath);
    scrivi::RemoveImportedTimelineRequest req;
    req.projectRootPath = S(projectRootPath);
    req.timelineID      = S(timelineID);
    auto r = core().removeImportedTimeline(req);
    if (!r.ok()) return heap(errorEnvelope(r.error()));
    scrivi::util::JsonDoc doc;
    doc.setString("timelineID", r.value().timelineID);
    doc.setBool("removed",      r.value().removed);
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_export_project_timeline(const char* projectRootPath) {
    SCRIVI_PROJECT_WRITE(projectRootPath);
    scrivi::ExportProjectTimelineRequest req;
    req.projectRootPath = S(projectRootPath);
    auto r = core().exportProjectTimeline(req);
    if (!r.ok()) return heap(errorEnvelope(r.error()));
    scrivi::util::JsonDoc doc;
    doc.setString("timelineJSON", r.value().timelineJSON);
    return heap(okEnvelope(std::move(doc)));
}

extern "C++" {
namespace {
const char* searchableTextEnvelope(const scrivi::ExtractSearchableTextRequest& req) {
    auto r = core().extractSearchableText(req);
    if (!r.ok()) return heap(errorEnvelope(r.error()));

    const auto& v = r.value();
    scrivi::util::JsonDoc doc;
    doc.setString("schema",           v.schema);
    doc.setString("domainIdentifier", v.domainIdentifier);
    doc.setString("projectRootPath",  v.projectRootPath);

    // ⚠️ I-0118: the world domains present in `items`. The donor indexes these
    // separately from the project domain; it must NEVER delete them (Q1).
    for (const auto& d : v.worldDomainIdentifiers) {
        doc.appendStringToArray("worldDomainIdentifiers", d);
    }

    for (const auto& it : v.items) {
        scrivi::util::JsonDoc item;
        item.setString("uniqueIdentifier", it.uniqueIdentifier);
        item.setString("kind",             it.kind);
        item.setString("title",            it.title);
        item.setString("displayName",      it.displayName);
        item.setString("deepLink",         it.deepLink);
        // Optional fields: omitted (not null) when empty, per the schema.
        if (!it.containerTitle.empty())    { item.setString("containerTitle", it.containerTitle); }
        if (!it.contentDescription.empty()){ item.setString("contentDescription", it.contentDescription); }
        // ⚠️ Empty means "the result's domainIdentifier" (the project). Emitting
        // it only when set keeps every project item byte-identical to before.
        if (!it.domainIdentifier.empty())  { item.setString("domainIdentifier", it.domainIdentifier); }
        for (const auto& kw : it.keywords) { item.appendStringToArray("keywords", kw); }
        doc.appendToArray("items", std::move(item));
    }

    return heap(okEnvelope(std::move(doc)));
}
} // namespace
} // extern "C++"

const char* scrivi_extract_searchable_text(const char* projectRootPath) {
    SCRIVI_PROJECT_READ(projectRootPath);
    scrivi::ExtractSearchableTextRequest req;
    req.projectRootPath = S(projectRootPath);
    return searchableTextEnvelope(req);
}

// SP-197 / EP-052 S3 (v0.2 S3) — the same records for the named scenes only: no project record, no objects, no worlds.
const char* scrivi_extract_searchable_scenes(const char* projectRootPath, const char* sceneIDsJson) {
    SCRIVI_PROJECT_READ(projectRootPath);
    return guarded([&]() -> const char* {
        SCRIVI_REQUIRE_PATH(projectRootPath, "projectRootPath");
        scrivi::ExtractSearchableTextRequest req;
        req.projectRootPath = S(projectRootPath);
        auto ids = scrivi::util::parseJson(std::string("{\"ids\":") + S(sceneIDsJson) + "}");
        if (!ids.ok()) {
            return heap(errorEnvelope({.code = scrivi::ErrorCode::invalidArgument,
                                       .message = "sceneIDsJson must be a JSON array of scene IDs"}));
        }
        for (const auto& id : ids.value().getStringArray("ids")) { req.sceneIDs.insert(id); }
        req.scenesOnly = true;
        return searchableTextEnvelope(req);
    });
}

// ---- Undo/Redo history (EP-019 SP-052 — T-0202) -------------------------

// Helper: the history/ directory for a project root.
static scrivi::AbsolutePath historyDirFor(const std::string& projectRoot) {
    return scrivi::util::join(projectRoot, "history");
}

// [SP-292] The whole history (`HistoryStore::loadWhole`) per project, kept between a walk's pages and for text_at; read
// again when a walk starts over, or for an event it does not hold. `order` is its events, parents first.
struct WholeHistoryCache {
    std::string files;   // [SP-295]: each history file's name, size and time when read — unchanged, no need to read again
    scrivi::history::HistoryStore::WholeHistory history;
    std::vector<std::string> order;
    std::map<std::string, std::size_t> index;
};
static std::mutex& wholeHistoryMutex() { static std::mutex m; return m; }
static std::map<std::string, WholeHistoryCache>& wholeHistories() { static std::map<std::string, WholeHistoryCache> c; return c; }
struct ReadyIndex {
    std::string root;
    std::string files;      // the history files when last read: unchanged, a closed work's search reads nothing again
    bool unsaved = false;   // caught up since its file was written: written when the history closes
    std::unique_ptr<scrivi::trunk::TreeView> tree;
    scrivi::trunk::WordIndex index;
    bool rebuilt = false, caughtUp = false;
};
// The last work searched, kept in memory: the next search there skips reading the file. One work at a time (Q4: the
// index costs what the history's load costs). Under wholeHistoryMutex().
static ReadyIndex& lastIndex() { static ReadyIndex r; return r; }
// [SP-296] Q1(b): each closed work's words (its index's two tables, ~1 MB) since it was last searched, with its history files
// then: while they are unchanged, a query that cannot match them answers at once — no history read, no index read.
// Under wholeHistoryMutex().
struct WordList {
    std::string files;
    std::vector<std::string> words, exacts;
    std::unordered_map<std::string, std::uint32_t> wordAt, exactAt;
};
static std::map<std::string, WordList>& wordLists() { static std::map<std::string, WordList> m; return m; }
// Derived: a failed write costs a longer catch-up (or a rebuild) next time, nothing more.
static void saveIndex(ReadyIndex& r) {
    std::error_code ec;
    if (!std::filesystem::is_directory(r.root, ec)) return;   // I-0443: a folder made here would be in the work's way when it returns
    auto& fs = singleton().fileSystem;
    const std::string path = scrivi::util::join(scrivi::util::join(r.root, ".scrivi-cache"), "trunk-index.bin");
    (void)fs.createDirectories(scrivi::util::join(r.root, ".scrivi-cache"));
    (void)fs.atomicWriteTextFile(path, r.index.serialize(*r.tree));
    r.unsaved = false;
}
// `save`: the Trunk index caught up since its file was written goes to the file (at close); without it, it is dropped
// (a deleted branch: the next search builds it again).
static void forgetWholeHistory(const std::string& root, bool save) {
    std::lock_guard<std::mutex> lock(wholeHistoryMutex());
    wholeHistories().erase(root);
    wordLists().erase(root);
    if (lastIndex().root == root) {   // [SP-295]: kept in its file, and read from it at the next search
        if (save && lastIndex().unsaved) saveIndex(lastIndex());
        lastIndex() = {};
    }
}
// Under wholeHistoryMutex(). Waits for the project's queued history writes, so the walk reads what was recorded.
static std::string historyFiles(const std::string& root) {
    std::string out;
    std::error_code ec;
    for (auto it = std::filesystem::recursive_directory_iterator(historyDirFor(root), ec); !ec && it != std::filesystem::recursive_directory_iterator(); it.increment(ec)) {
        if (!it->is_regular_file(ec)) continue;
        out += it->path().string() + "|" + std::to_string(it->file_size(ec)) + "|" +
               std::to_string(static_cast<long long>(it->last_write_time(ec).time_since_epoch().count())) + "\n";
    }
    return out;
}
static WholeHistoryCache& wholeHistoryFor(const std::string& root, bool reread) {
    auto& caches = wholeHistories();
    if (!reread && caches.contains(root)) return caches.at(root);
    scrivi::abi::projectLockEntry(root.c_str()).queue.waitFor(0, std::chrono::milliseconds(-1));
    std::string files = historyFiles(root);
    if (auto it = caches.find(root); it != caches.end() && it->second.files == files) return it->second;
    WholeHistoryCache c;
    c.files = std::move(files);
    c.history = scrivi::history::HistoryStore::loadWhole(historyDirFor(root), &singleton().fileSystem);
    const auto& svc = *c.history.service;
    std::vector<std::string> stack{svc.rootID()};
    while (!stack.empty()) {
        const std::string id = stack.back();
        stack.pop_back();
        const auto it = svc.nodes().find(id);
        if (it == svc.nodes().end()) continue;
        if (id != "evt_root") { c.index[id] = c.order.size(); c.order.push_back(id); }   // the anchor holds no edit
        stack.insert(stack.end(), it->second.childIDs.rbegin(), it->second.childIDs.rend());
    }
    return caches[root] = std::move(c);
}

// ⚠️ Inside the file's `extern "C"` span: these C++ helpers are wrapped in `extern "C++"` (the file's rule).
extern "C++" {
namespace {

// [SP-308]: the manuscript's order, kept between the Trunk's reads. Reading it opens every sidecar twice: 16 s for 1,180 scenes over a
// share, for every revision looked at. Every save of ours puts a new file in its chapter's folder, so the folders' names and times tell.
// shortcut: a sidecar edited in place by another program is not seen until its folder changes; stamp the sidecars too if that matters.
scrivi::Result<std::vector<scrivi::manuscript::ResolvedScene>> keptOrder(const std::string& root) {
    struct Folder { long long at = 0; std::map<std::string, std::string> sidecars; };   // each sidecar's text, by its path
    struct Kept { std::map<std::string, Folder> folders; std::vector<scrivi::manuscript::ResolvedScene> scenes; };
    static std::mutex mutex;
    static std::map<std::string, Kept> kept;
    std::error_code ec;
    std::map<std::string, Folder> folders;   // timed before the read: a change during it is read again next time
    for (auto it = std::filesystem::directory_iterator(scrivi::util::join(root, "manuscript"), ec); !ec && it != std::filesystem::directory_iterator(); it.increment(ec)) {
        std::error_code timeError;
        folders[it->path().string()].at = static_cast<long long>(std::filesystem::last_write_time(it->path(), timeError).time_since_epoch().count());
        if (timeError) { ec = timeError; break; }
    }
    const bool timed = !ec && !folders.empty();
    // [SP-310] Only a folder that changed is read again, its sidecars side by side: all of Dumas's 1,206, one after another, took 19 s
    // on a share after every edit.
    scrivi::util::ReadThroughCache cache{singleton().fileSystem};
    std::vector<scrivi::AbsolutePath> changed;
    if (timed) {
        std::lock_guard<std::mutex> lock(mutex);
        const auto k = kept.find(root);
        for (auto& [path, folder] : folders) {
            if (k == kept.end() || !k->second.folders.contains(path) || k->second.folders[path].at != folder.at) { changed.push_back(path); continue; }
            folder.sidecars = k->second.folders[path].sidecars;
            for (const auto& [file, text] : folder.sidecars) cache.remember(file, text);
        }
        if (k != kept.end() && changed.empty() && folders.size() == k->second.folders.size())
            return scrivi::Result<std::vector<scrivi::manuscript::ResolvedScene>>::success(k->second.scenes);
    }
    std::vector<scrivi::AbsolutePath> toRead;
    for (const auto& folder : changed) {
        const auto files = cache.listDirectory(folder);
        if (!files.ok()) continue;   // a file beside the chapters
        for (const auto& file : files.value()) {
            if (file.ends_with(".meta.json")) { toRead.push_back(file); folders[folder].sidecars[file]; }
        }
    }
    cache.prefetch(toRead, singleton().fileSystem, kParallelReaders);
    auto services = abiServices();
    services.fileSystem = &cache;
    services.sceneLocator = nullptr;
    auto scenes = scrivi::manuscript::ManuscriptOrderResolver{services}.resolve(root);
    for (const auto& folder : changed) {
        std::erase_if(folders[folder].sidecars, [&](auto& f) {
            auto text = cache.readTextFile(f.first);
            if (text.ok()) f.second = std::move(text.value());
            return !text.ok();
        });
    }
    std::lock_guard<std::mutex> lock(mutex);
    if (scenes.ok() && timed) kept[root] = {std::move(folders), scenes.value()};
    else kept.erase(root);
    return scenes;
}

// Seeds a scene's floor (scrivi_history_seed_scene; SP-177's capture sink). Persisted once, when the scene enters history.
void seedSceneOn(scrivi::history::HistoryStore& store, const std::string& sid, const std::string& text) {
    auto& svc = store.service();
    const bool wasNew = svc.headTextForScene(sid).empty()
                        && svc.floorTexts().find(sid) == svc.floorTexts().end();
    svc.seedSceneBaseline(sid, text);
    if (wasNew) { store.persistFloor(sid, text, "seed"); }
}

// Records one text event and persists it (scrivi_history_record_event; SP-177's capture sink).
scrivi::history::RecordResult recordEventOn(scrivi::history::HistoryStore& store,
                                                   const scrivi::history::RecordParams& p) {
    auto& svc = store.service();
    const auto r = svc.record(p, mintHistoryID("evt"));
    // Persist the new event node (if one was actually created).
    if (!r.noOp && !r.eventID.empty()) {
        auto nit = svc.nodes().find(r.eventID);
        if (nit != svc.nodes().end()) { store.persistEvent(nit->second); }
    }
    // Persist any branch-aware eviction the record triggered (§4.1) — ctl:purge /
    // ctl:evict records so evicted branches don't resurrect from the log on reload.
    if (r.evictedCount > 0) { store.persistEviction(r.eviction); }
    return r;
}

// SP-177: a direct history call that moved the pointer keeps the capture session's can-undo/redo current.
void syncCapture(HistoryRegistry& reg, const std::string& root, bool canUndo, bool canRedo) {
    if (auto c = reg.capture.find(root); c != reg.capture.end()) { c->second.noteEngineState(canUndo, canRedo); }
}

// Barrier params from the endpoint's JSON (scrivi_history_record_barrier; SP-177's scrivi_capture_record_barrier).
scrivi::history::BarrierParams barrierParamsFrom(const std::string& paramsJSON) {
    scrivi::history::BarrierParams p;
    p.timestamp = nowTimestamp();
    auto paramsR = scrivi::util::parseJson(paramsJSON);
    if (paramsR.ok()) {
        const auto& pj = paramsR.value();
        p.barrierKind = pj.getString("barrierKind", "");
        p.barrierNote = pj.getString("note", "");
        // Optional — attributes the barrier to a scene so the history card can filter
        // by scene (I-0102). Absent for barriers with no single owning scene.
        p.sceneID     = pj.getString("sceneID", "");
        // Optional (T-0356 / AC6): when present, records a REVERSIBLE structural node the
        // app replays on undo/redo, rather than a hard barrier. The payload is opaque JSON
        // (serialized here as a string so the engine never parses it).
        if (pj.contains("structuralPayload")) {
            const auto& sp = pj.getSubDoc("structuralPayload");
            p.structuralPayload = sp.dump(0);
        }
        // Optional ([I-0287]): {sceneID: text} — what the structural op left in each scene it rewrote.
        const auto texts = pj.getSubDoc("sceneTexts");
        for (const std::string& sid : texts.objectKeys()) p.sceneTexts[sid] = texts.getString(sid);
        // Optional ([I-0293], structural nodes): {sceneID: text} — what each existing scene held before the op.
        const auto prior = pj.getSubDoc("sceneTextsBefore");
        for (const std::string& sid : prior.objectKeys()) p.sceneTextsBefore[sid] = prior.getString(sid);
    }
    return p;
}

scrivi::util::JsonDoc recordBarrierOn(scrivi::history::HistoryStore& store,
                                             const scrivi::history::BarrierParams& p) {
    auto& svc = store.service();
    std::vector<std::string> newScenes;   // [I-0287]: scenes the barrier brings into history get a floor record
    for (const auto& [sid, text] : p.sceneTexts) {
        if (!svc.floorTexts().contains(sid)) { newScenes.push_back(sid); }
    }
    const auto r = svc.recordBarrier(p, mintHistoryID("evt"));
    if (!r.eventID.empty()) {
        auto nit = svc.nodes().find(r.eventID);
        if (nit != svc.nodes().end()) { store.persistEvent(nit->second); }
    }
    // The floor recordBarrier gave it: the BEFORE text of a scene that existed before a structural op ([I-0293]).
    for (const std::string& sid : newScenes) { store.persistFloor(sid, svc.floorTexts().at(sid), "seed"); }
    scrivi::util::JsonDoc doc;
    doc.setString("eventID", r.eventID);
    doc.setBool("canUndo",   svc.canUndo());
    doc.setBool("canRedo",   svc.canRedo());
    return doc;
}

scrivi::util::JsonDoc undoOn(scrivi::history::HistoryStore& store) {
    const std::string from = store.service().currentNodeID();
    const auto step = store.service().undo();
    if (step.moved) { store.persistCtl("undo", step.nodeID); }
    scrivi::util::JsonDoc doc;
    doc.setBool("moved",  step.moved);
    doc.setString("nodeID", step.nodeID);
    doc.setString("fromNodeID", from);
    doc.setBool("canUndo", step.canUndo);
    doc.setBool("canRedo", step.canRedo);
    doc.setBool("crossedSessionBoundary", step.crossedSessionBoundary);
    if (step.crossedSessionBoundary)
        doc.setString("boundaryTimestamp", step.boundaryTimestamp);
    if (step.stoppedAtBarrier) {
        scrivi::util::JsonDoc b;
        b.setString("kind", step.barrierKind);
        b.setString("note", step.barrierNote);
        doc.setSubDoc("stoppedAtBarrier", std::move(b));
    }
    appendStructuralInverse(doc, step);
    appendStepChanges(doc, step);
    appendForkAhead(doc, step);
    return doc;
}

scrivi::util::JsonDoc redoOn(scrivi::history::HistoryStore& store) {
    const std::string from = store.service().currentNodeID();
    const auto step = store.service().redo();
    if (step.moved) { store.persistCtl("redo", step.nodeID); }
    scrivi::util::JsonDoc doc;
    doc.setBool("moved",  step.moved);
    doc.setString("nodeID", step.nodeID);
    doc.setString("fromNodeID", from);
    doc.setBool("canUndo", step.canUndo);
    doc.setBool("canRedo", step.canRedo);
    appendStructuralInverse(doc, step);
    appendStepChanges(doc, step);
    appendForkAhead(doc, step);
    return doc;
}

// SP-177: the capture session's view of one project's history.
class StoreSink final : public scrivi::history::CaptureSink {
public:
    explicit StoreSink(scrivi::history::HistoryStore& store) : store_(store) {}
    void seed(const std::string& sceneID, const std::string& text) override { seedSceneOn(store_, sceneID, text); }
    Recorded record(const std::string& sceneID, const std::string& text, const std::string& kind,
                    std::int64_t cursorBefore, std::int64_t cursorAfter, const std::string& bufferID,
                    const std::string& groupID) override {
        scrivi::history::RecordParams p;
        p.sceneID      = sceneID;
        p.newSceneText = text;
        p.timestamp    = nowTimestamp();
        p.kind         = eventKindFromStr(kind);
        p.cursorBefore = cursorBefore;
        p.cursorAfter  = cursorAfter;
        p.bufferID     = bufferID;
        p.groupID      = groupID;
        const auto r = recordEventOn(store_, p);
        auto& svc = store_.service();
        return {r.noOp, svc.canUndo(), svc.canRedo()};
    }
private:
    scrivi::history::HistoryStore& store_;
};

// SP-177: every scrivi_capture_* envelope — what the platform needs after any capture call.
scrivi::util::JsonDoc captureStateDoc(const scrivi::history::CaptureSession& c, bool committed) {
    scrivi::util::JsonDoc doc;
    doc.setBool("committed", committed);
    doc.setBool("canUndo", c.canUndo());
    doc.setBool("canRedo", c.canRedo());
    doc.setBool("hasPending", c.hasPending());
    doc.setInt64("idleDeadlineMs", c.idleDeadline());
    return doc;
}

// SP-177: runs `fn(session, sink)` on the project's open history; an error envelope when it is not open.
template <typename Fn>
const char* withCapture(const char* projectRootPath, Fn&& fn) {
    const std::string root = S(projectRootPath);
    auto& reg = historyRegistry();
    std::lock_guard<std::mutex> lock(reg.mutex);
    auto it = reg.byRoot.find(root);
    auto c = reg.capture.find(root);
    if (it == reg.byRoot.end() || c == reg.capture.end())
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "history not open for this project"));
    StoreSink sink(*it->second);
    scrivi::util::JsonDoc doc = fn(c->second, sink, *it->second);
    // [I-0302]: every capture result says whether the newest step is a hard barrier — the platform keeps Undo available
    // there, so an undo shows the barrier's notice instead of doing nothing at all.
    doc.setBool("atBarrier", it->second->service().atBarrier());
    // [I-0319]: the next undo would undo an earlier session's change — the platform asks first. A pending edit is this
    // session's and is what the undo takes, so never then.
    if (!c->second.hasPending())
        if (const auto at = it->second->service().undoEntersEarlierSession()) doc.setString("undoCrossesSessionAt", *at);
    // [I-0320]: the redo from here is a choice of branches — the platform shows them on REDO, never after an undo.
    // A pending edit is a new change: the redo it leaves is not the writer's to take.
    if (!c->second.hasPending()) appendFork(doc, "redoFork", it->second->service().redoFork());
    return heap(okEnvelope(std::move(doc)));
}

}  // namespace
}  // extern "C++"

const char* scrivi_history_open(const char* projectRootPath) {
    SCRIVI_PROJECT_WRITE(projectRootPath);
  return guarded([&]() -> const char* {
    const std::string root = S(projectRootPath);
    if (root.empty())
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument,
                                  "projectRootPath is required"));

    auto& reg = historyRegistry();
    std::lock_guard<std::mutex> lock(reg.mutex);

    auto& s = singleton();
    auto store = std::make_unique<scrivi::history::HistoryStore>(
        historyDirFor(root), &s.fileSystem, &s.clock);

    bool loaded = false;
    // EP-052 (T-0624): the log's appends and checkpoints are written by the project's write queue, in order, so a capture
    // call never waits on the disk. T-0400: connected BEFORE the open, so a compaction at open is queued too.
    {
        auto* queue = &scrivi::abi::projectLockEntry(projectRootPath).queue;
        scrivi::FileSystem* fs = &s.fileSystem;
        store->setWriter([queue, fs](const scrivi::AbsolutePath& path, const std::string& text, bool append) {
            if (append) { queue->enqueueHistoryAppend(fs, path, text); }
            else { queue->enqueueHistoryState(fs, path, text); }
        });
    }
    // openOrCreate replays the on-disk log (finalizeLoad / applyLoadedEviction →
    // applyForward). A mismatched/stale diff used to throw here and crash the app;
    // applyForward/applyReverse are now clamp-safe, and `guarded` is the belt-and-
    // suspenders firewall so any residual throw becomes an error envelope instead of
    // terminating the process (I-0065). History is best-effort on the Swift side.
    {   // [SP-293] Q4 — no archive yet is 0 (byteSize of a missing path is -1)
        const std::filesystem::path archive = std::filesystem::path(historyDirFor(root)) / "archive";
        std::error_code ec;
        store->setArchiveBytes(std::filesystem::is_directory(archive, ec) ? static_cast<std::int64_t>(byteSize(archive)) : 0);
    }
    store->openOrCreate(mintHistoryID("ses"), nowTimestamp(), loaded);
    {   // T-0628: the logs' sizes, before any queued write (the queue waits for this call's disk lock)
        std::error_code ec;
        for (const auto& f : std::filesystem::directory_iterator(historyDirFor(root), ec)) {
            if (f.path().extension() == ".jsonl")
                scrivi::abi::projectLockEntry(projectRootPath).queue.noteFileSize(f.path().string(), static_cast<int64_t>(f.file_size(ec)));
        }
    }

    auto& svc = store->service();
    svc.setCapacity(store->settings().capacityEvents);
    scrivi::util::JsonDoc doc;
    doc.setString("sessionID",     svc.sessionID());
    doc.setString("currentNodeID", svc.currentNodeID());
    doc.setBool("canUndo",         svc.canUndo());
    doc.setBool("canRedo",         svc.canRedo());
    doc.setBool("loaded",          loaded);
    scrivi::util::JsonDoc st;
    st.setInt("capacityEvents",    store->settings().capacityEvents);
    st.setInt("staleBranchDays",   store->settings().staleBranchDays);
    st.setInt("idleRolloverHours", store->settings().idleRolloverHours);
    doc.setSubDoc("settings", std::move(st));

    reg.byRoot[root] = std::move(store);
    reg.capture[root] = scrivi::history::CaptureSession{};   // SP-177: a fresh capture session with each open
    reg.capture[root].noteEngineState(svc.canUndo(), svc.canRedo());
    return heap(okEnvelope(std::move(doc)));
  });
}

const char* scrivi_history_seed_scene(const char* projectRootPath,
                                      const char* sceneID,
                                      const char* sceneTextUtf8) {
    SCRIVI_PROJECT_MEMORY_WRITE(projectRootPath);
    const std::string root = S(projectRootPath);
    auto& reg = historyRegistry();
    std::lock_guard<std::mutex> lock(reg.mutex);

    auto it = reg.byRoot.find(root);
    if (it == reg.byRoot.end())
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument,
                                  "history not open for this project"));

    seedSceneOn(*it->second, S(sceneID), S(sceneTextUtf8));

    scrivi::util::JsonDoc doc;
    doc.setBool("seeded", true);
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_history_record_event(const char* projectRootPath,
                                         const char* sceneID,
                                         const char* newSceneTextUtf8,
                                         const char* paramsJSON) {
    SCRIVI_PROJECT_MEMORY_WRITE(projectRootPath);
    const std::string root = S(projectRootPath);
    auto& reg = historyRegistry();
    std::lock_guard<std::mutex> lock(reg.mutex);

    auto it = reg.byRoot.find(root);
    if (it == reg.byRoot.end())
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument,
                                  "history not open for this project"));

    scrivi::history::RecordParams p;
    p.sceneID      = S(sceneID);
    p.newSceneText = S(newSceneTextUtf8);
    p.timestamp    = nowTimestamp();

    auto paramsR = scrivi::util::parseJson(S(paramsJSON));
    if (paramsR.ok()) {
        const auto& pj = paramsR.value();
        p.kind         = eventKindFromStr(pj.getString("kind", "typing"));
        p.cursorBefore = pj.getInt64("cursorBefore", 0);
        p.cursorAfter  = pj.getInt64("cursorAfter", 0);
        // Cut-into-buffer provenance (EP-019 SP-056, Trade T3): the slot a cut
        // took its text from. Optional; empty for ordinary events.
        p.bufferID     = pj.getString("bufferID", "");
        // Edit group (I-0270): events sharing a groupID undo/redo as one step.
        p.groupID      = pj.getString("groupID", "");
    }

    auto& svc = it->second->service();
    const auto r = recordEventOn(*it->second, p);
    syncCapture(reg, root, svc.canUndo(), svc.canRedo());

    scrivi::util::JsonDoc doc;
    doc.setString("eventID",      r.eventID);
    doc.setBool("createdBranch",  r.createdBranch);
    doc.setInt("evictedCount",    r.evictedCount);
    doc.setBool("noOp",           r.noOp);
    doc.setBool("canUndo",        svc.canUndo());
    doc.setBool("canRedo",        svc.canRedo());
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_history_record_barrier(const char* projectRootPath,
                                           const char* paramsJSON) {
    SCRIVI_PROJECT_MEMORY_WRITE(projectRootPath);
    const std::string root = S(projectRootPath);
    auto& reg = historyRegistry();
    std::lock_guard<std::mutex> lock(reg.mutex);

    auto it = reg.byRoot.find(root);
    if (it == reg.byRoot.end())
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument,
                                  "history not open for this project"));

    scrivi::history::BarrierParams p = barrierParamsFrom(S(paramsJSON));
    scrivi::util::JsonDoc doc = recordBarrierOn(*it->second, p);
    syncCapture(reg, root, doc.getBool("canUndo"), doc.getBool("canRedo"));
    if (auto c = reg.capture.find(root); c != reg.capture.end()) { c->second.afterBarrier(p.sceneTexts); }
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_history_undo(const char* projectRootPath) {
    SCRIVI_PROJECT_MEMORY_WRITE(projectRootPath);
  return guarded([&]() -> const char* {
    const std::string root = S(projectRootPath);
    auto& reg = historyRegistry();
    std::lock_guard<std::mutex> lock(reg.mutex);

    auto it = reg.byRoot.find(root);
    if (it == reg.byRoot.end())
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument,
                                  "history not open for this project"));

    scrivi::util::JsonDoc doc = undoOn(*it->second);
    syncCapture(reg, root, doc.getBool("canUndo"), doc.getBool("canRedo"));
    return heap(okEnvelope(std::move(doc)));
  });
}

const char* scrivi_history_redo(const char* projectRootPath) {
    SCRIVI_PROJECT_MEMORY_WRITE(projectRootPath);
  return guarded([&]() -> const char* {
    const std::string root = S(projectRootPath);
    auto& reg = historyRegistry();
    std::lock_guard<std::mutex> lock(reg.mutex);

    auto it = reg.byRoot.find(root);
    if (it == reg.byRoot.end())
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument,
                                  "history not open for this project"));

    scrivi::util::JsonDoc doc = redoOn(*it->second);
    syncCapture(reg, root, doc.getBool("canUndo"), doc.getBool("canRedo"));
    return heap(okEnvelope(std::move(doc)));
  });
}

const char* scrivi_history_select_branch(const char* projectRootPath,
                                         const char* forkNodeID,
                                         const char* childEventID) {
    SCRIVI_PROJECT_MEMORY_WRITE(projectRootPath);
    const std::string root = S(projectRootPath);
    auto& reg = historyRegistry();
    std::lock_guard<std::mutex> lock(reg.mutex);

    auto it = reg.byRoot.find(root);
    if (it == reg.byRoot.end())
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument,
                                  "history not open for this project"));

    auto& svc = it->second->service();
    const auto r = svc.selectBranch(S(forkNodeID), S(childEventID));
    if (r.ok) { it->second->persistSetPrimary(r.forkNodeID, r.childEventID); }

    scrivi::util::JsonDoc doc;
    doc.setBool("ok",            r.ok);
    doc.setString("forkNodeID",  r.forkNodeID);
    doc.setString("childEventID", r.childEventID);
    doc.setBool("canRedo",       r.canRedo);
    syncCapture(reg, root, svc.canUndo(), r.canRedo);
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_history_get_tree(const char* projectRootPath, const char* paramsJSON) {
    SCRIVI_PROJECT_MEMORY_READ(projectRootPath);
    const std::string root = S(projectRootPath);
    auto& reg = historyRegistry();
    std::lock_guard<std::mutex> lock(reg.mutex);

    auto it = reg.byRoot.find(root);
    if (it == reg.byRoot.end())
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument,
                                  "history not open for this project"));

    // {aroundNodeID?, maxNodes?} — both optional; absent params window the default
    // number of nodes around the current pointer.
    std::string aroundNodeID;
    int maxNodes = 0;
    const std::string params = S(paramsJSON);
    if (!params.empty()) {
        auto parsed = scrivi::util::parseJson(params);
        if (!parsed.ok())
            return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument,
                                      "paramsJSON is not valid JSON"));
        aroundNodeID = parsed.value().getString("aroundNodeID");
        maxNodes     = static_cast<int>(parsed.value().getInt("maxNodes", 0));
    }

    const auto tree = it->second->service().getTree(aroundNodeID, maxNodes);

    scrivi::util::JsonDoc doc;
    doc.setString("rootID",        tree.rootID);
    doc.setString("currentNodeID", tree.currentNodeID);
    doc.setInt("totalNodeCount",   tree.totalNodeCount);
    doc.setBool("truncated",       tree.truncated);
    for (const auto& n : tree.nodes) {
        scrivi::util::JsonDoc d;
        d.setString("eventID",        n.eventID);
        d.setString("parentID",       n.parentID);
        d.setString("primaryChildID", n.primaryChildID);
        for (const auto& c : n.childIDs) { d.appendStringToArray("childIDs", c); }
        d.setString("kind",           n.kind);
        d.setString("sceneID",        n.sceneID);
        d.setString("preview",        n.preview);
        d.setString("timestamp",      n.timestamp);
        d.setString("sessionID",      n.sessionID);
        d.setString("bufferID",       n.bufferID);
        d.setString("barrierKind",    n.barrierKind);
        d.setString("barrierNote",    n.barrierNote);
        d.setBool("onPrimarySpine",   n.onPrimarySpine);
        d.setBool("isCurrent",        n.isCurrent);
        d.setInt64("changeOffsetUtf8", static_cast<int64_t>(n.changeOffsetUtf8));
        d.setInt64("changeLength",     static_cast<int64_t>(n.changeLength));
        d.setInt64("removedLength",    static_cast<int64_t>(n.removedLength));
        d.setString("whitespaceKind",  n.whitespaceKind);   // T-0397; omitted when empty
        doc.appendToArray("nodes", std::move(d));
    }
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_history_list_stale_branches(const char* projectRootPath) {
    SCRIVI_PROJECT_MEMORY_READ(projectRootPath);
    const std::string root = S(projectRootPath);
    auto& reg = historyRegistry();
    std::lock_guard<std::mutex> lock(reg.mutex);

    auto it = reg.byRoot.find(root);
    if (it == reg.byRoot.end())
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument,
                                  "history not open for this project"));

    auto& svc = it->second->service();
    const auto stale = svc.listStaleBranches(nowTimestamp(),
                                             it->second->settings().staleBranchDays);

    scrivi::util::JsonDoc doc;
    doc.setInt("staleBranchDays", it->second->settings().staleBranchDays);
    for (const auto& sb : stale) {
        scrivi::util::JsonDoc b;
        b.setString("branchRootEventID", sb.branchRootEventID);
        b.setString("forkNodeID",        sb.forkNodeID);
        b.setString("preview",           sb.preview);
        b.setString("tipTimestamp",      sb.tipTimestamp);
        b.setInt("nodeCount",            sb.nodeCount);
        doc.appendToArray("branches", std::move(b));
    }
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_history_purge_branch(const char* projectRootPath,
                                        const char* branchRootEventID) {
    SCRIVI_PROJECT_MEMORY_WRITE(projectRootPath);
    const std::string root = S(projectRootPath);
    auto& reg = historyRegistry();
    std::lock_guard<std::mutex> lock(reg.mutex);

    auto it = reg.byRoot.find(root);
    if (it == reg.byRoot.end())
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument,
                                  "history not open for this project"));

    auto& svc = it->second->service();
    const auto r = svc.purgeBranch(S(branchRootEventID));
    if (r.ok) { it->second->persistPurge(r.branchRootEventID); }

    scrivi::util::JsonDoc doc;
    doc.setBool("ok",                r.ok);
    doc.setString("branchRootEventID", r.branchRootEventID);
    doc.setInt("purgedCount",        r.purgedCount);
    doc.setBool("canUndo",           r.canUndo);
    doc.setBool("canRedo",           r.canRedo);
    syncCapture(reg, root, r.canUndo, r.canRedo);
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_history_delete_branch(const char* projectRootPath,
                                         const char* branchRootEventID) {
    SCRIVI_PROJECT_MEMORY_WRITE(projectRootPath);
    const std::string root = S(projectRootPath);
    auto& reg = historyRegistry();
    std::lock_guard<std::mutex> lock(reg.mutex);

    auto it = reg.byRoot.find(root);
    if (it == reg.byRoot.end())
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument,
                                  "history not open for this project"));

    auto& svc = it->second->service();
    const auto r = svc.purgeBranch(S(branchRootEventID), /*permanent=*/true);
    if (r.ok) { it->second->persistPurge(r.branchRootEventID, ""); }
    forgetWholeHistory(root, false);   // a walk must not show it again
    if (r.ok) {   // [SP-295]: nor the Trunk's index — its file goes too, through the queue (this call writes no file itself)
        scrivi::abi::projectLockEntry(projectRootPath).queue.enqueueStructural(R"({"op":"forgetTrunkIndex"})", [root] {
            std::error_code ec;
            std::filesystem::remove(std::filesystem::path(root) / ".scrivi-cache" / "trunk-index.bin", ec);
            scrivi::util::JsonDoc done;
            done.setBool("ok", true);
            return done;
        });
    }

    scrivi::util::JsonDoc doc;
    doc.setBool("ok",                r.ok);
    doc.setString("branchRootEventID", r.branchRootEventID);
    doc.setInt("purgedCount",        r.purgedCount);
    doc.setBool("canUndo",           r.canUndo);
    doc.setBool("canRedo",           r.canRedo);
    syncCapture(reg, root, r.canUndo, r.canRedo);
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_history_walk(const char* projectRootPath, const char* optionsJSON) {
    SCRIVI_PROJECT_UNLOCKED(projectRootPath);
  return guarded([&]() -> const char* {
    const std::string root = S(projectRootPath);
    if (root.empty())
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "projectRootPath is required"));
    const auto opts = scrivi::util::parseJson(S(optionsJSON));
    const std::string after = opts.ok() ? opts.value().getString("afterEventID") : std::string{};
    const int asked = opts.ok() ? opts.value().getInt("limit", 500) : 500;
    const std::size_t limit = static_cast<std::size_t>(std::clamp(asked, 1, 5000));

    std::lock_guard<std::mutex> lock(wholeHistoryMutex());
    WholeHistoryCache& whole = wholeHistoryFor(root, /*reread=*/after.empty());
    std::size_t start = 0;
    if (!after.empty()) {
        const auto at = whole.index.find(after);
        if (at == whole.index.end())
            return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "afterEventID is not in the history"));
        start = at->second + 1;
    }
    scrivi::util::JsonDoc doc;
    doc.setDoubleArray("events", {});   // [] when there is nothing to walk
    const auto& nodes = whole.history.service->nodes();
    const std::size_t end = std::min(whole.order.size(), start + limit);
    for (std::size_t i = start; i < end; ++i) {
        const auto& n = nodes.at(whole.order[i]);
        scrivi::util::JsonDoc e;
        e.setString("eventID", n.eventID);
        // The first event's parent is the root, or the anchor the walk leaves out: none.
        const bool first = n.eventID == whole.history.service->rootID() || n.parentID.value_or("") == "evt_root";
        e.setString("parentID", first ? "" : n.parentID.value_or(""));
        e.setString("timestamp", n.timestamp);
        e.setString("sessionID", n.sessionID);
        e.setString("sceneID", n.sceneID);
        e.setString("kind", scrivi::history::eventKindName(n.kind));
        const auto a = whole.history.archived.find(n.eventID);
        e.setBool("archived", a != whole.history.archived.end());
        if (a != whole.history.archived.end()) e.setString("reason", a->second);
        doc.appendToArray("events", std::move(e));
    }
    if (end < whole.order.size()) doc.setString("next", whole.order[end - 1]);
    return heap(okEnvelope(std::move(doc)));
  });
}

const char* scrivi_history_text_at(const char* projectRootPath, const char* eventID, const char* sceneID) {
    SCRIVI_PROJECT_UNLOCKED(projectRootPath);
  return guarded([&]() -> const char* {
    const std::string root = S(projectRootPath), id = S(eventID), scene = S(sceneID);
    if (root.empty() || id.empty())
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "projectRootPath and eventID are required"));
    std::lock_guard<std::mutex> lock(wholeHistoryMutex());
    WholeHistoryCache* whole = &wholeHistoryFor(root, false);
    if (!whole->index.contains(id)) whole = &wholeHistoryFor(root, true);   // an event recorded since the last read
    if (!whole->index.contains(id))
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "eventID is not in the history"));
    scrivi::util::JsonDoc texts;
    for (const auto& [sid, text] : whole->history.service->textsAt(id)) {
        if (scene.empty() || sid == scene) texts.setString(sid, text);
    }
    scrivi::util::JsonDoc doc;
    doc.setSubDoc("texts", std::move(texts));
    return heap(okEnvelope(std::move(doc)));
  });
}

const char* scrivi_history_validate_scene(const char* projectRootPath,
                                          const char* sceneID,
                                          const char* currentDiskTextUtf8) {
    SCRIVI_PROJECT_MEMORY_WRITE(projectRootPath);
    const std::string root = S(projectRootPath);
    auto& reg = historyRegistry();
    std::lock_guard<std::mutex> lock(reg.mutex);
    auto it = reg.byRoot.find(root);
    if (it == reg.byRoot.end())
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument,
                                  "history not open for this project"));

    const bool mismatch = it->second->validateSceneHead(
        S(sceneID), S(currentDiskTextUtf8), nowTimestamp(), mintHistoryID("evt"));

    scrivi::util::JsonDoc doc;
    doc.setBool("externalChange", mismatch);
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_history_note_scene_persisted(const char* projectRootPath,
                                                const char* sceneID,
                                                const char* diskTextUtf8) {
    SCRIVI_PROJECT_MEMORY_WRITE(projectRootPath);
    const std::string root = S(projectRootPath);
    auto& reg = historyRegistry();
    std::lock_guard<std::mutex> lock(reg.mutex);
    auto it = reg.byRoot.find(root);
    if (it == reg.byRoot.end())
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument,
                                  "history not open for this project"));

    it->second->noteScenePersisted(S(sceneID), S(diskTextUtf8));

    scrivi::util::JsonDoc doc;
    doc.setBool("recorded", true);
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_history_get_settings(const char* projectRootPath) {
    SCRIVI_PROJECT_MEMORY_READ(projectRootPath);
    const std::string root = S(projectRootPath);
    auto& reg = historyRegistry();
    std::lock_guard<std::mutex> lock(reg.mutex);
    auto it = reg.byRoot.find(root);
    if (it == reg.byRoot.end())
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument,
                                  "history not open for this project"));
    const auto& s = it->second->settings();
    scrivi::util::JsonDoc doc;
    doc.setInt("capacityEvents",    s.capacityEvents);
    doc.setInt("staleBranchDays",   s.staleBranchDays);
    doc.setInt("idleRolloverHours", s.idleRolloverHours);
    doc.setInt64("archiveBytes",    it->second->archiveBytes());   // [SP-293] Q4
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_history_set_settings(const char* projectRootPath,
                                        const char* settingsJSON) {
    SCRIVI_PROJECT_MEMORY_WRITE(projectRootPath);
    const std::string root = S(projectRootPath);
    auto& reg = historyRegistry();
    std::lock_guard<std::mutex> lock(reg.mutex);
    auto it = reg.byRoot.find(root);
    if (it == reg.byRoot.end())
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument,
                                  "history not open for this project"));
    scrivi::history::HistorySettings s = it->second->settings();
    auto pr = scrivi::util::parseJson(S(settingsJSON));
    if (pr.ok()) {
        const auto& pj = pr.value();
        s.capacityEvents    = pj.getInt("capacityEvents", s.capacityEvents);
        s.staleBranchDays   = pj.getInt("staleBranchDays", s.staleBranchDays);
        s.idleRolloverHours = pj.getInt("idleRolloverHours", s.idleRolloverHours);
    }
    it->second->setSettings(s);
    it->second->service().setCapacity(s.capacityEvents);
    it->second->checkpoint();
    scrivi::util::JsonDoc doc;
    doc.setBool("updated", true);
    return heap(okEnvelope(std::move(doc)));
}

const char* scrivi_history_close(const char* projectRootPath) {
    SCRIVI_PROJECT_UNLOCKED(projectRootPath);
    const std::string root = S(projectRootPath);
    if (root.empty()) {   // nothing was open under no root: a no-op, as before
        scrivi::util::JsonDoc doc;
        doc.setBool("closed", false);
        return heap(okEnvelope(std::move(doc)));
    }
    // EP-052 (T-0624): the final records and checkpoint go through the write queue; close returns once they have landed.
    struct WaitForWrites {
        const char* root;
        ~WaitForWrites() { scrivi::abi::projectLockEntry(root).queue.waitFor(0, std::chrono::milliseconds(-1)); }
    } waitForWrites{projectRootPath};
    auto& reg = historyRegistry();
    std::lock_guard<std::mutex> lock(reg.mutex);

    auto it = reg.byRoot.find(root);
    const bool wasOpen = it != reg.byRoot.end();
    forgetWholeHistory(root, true);   // [SP-295]: the walk's and the Trunk's in-memory copies end with the history
    if (wasOpen) {
        // SP-177: commit the pending typing first, so the final sentence is not lost (Apple's `HistoryCapture.close`).
        if (auto c = reg.capture.find(root); c != reg.capture.end()) {
            StoreSink sink(*it->second);
            c->second.flush(sink, "flush");
        }
        it->second->recordClose();  // [I-0299]: an open can then tell a clean end from a crash
        // T-0400: compacted at close when worth it, so the next open reads the live tree only (queued, in order).
        it->second->compactIfWorthIt(it->second->service().sessionID());
        it->second->checkpoint();   // final checkpoint before discarding
        reg.byRoot.erase(it);
    }
    reg.capture.erase(root);

    scrivi::util::JsonDoc doc;
    doc.setBool("closed", wasOpen);
    return heap(okEnvelope(std::move(doc)));
}

// --- Undo capture rules (SP-177 / T-0604, EP-026 S1) ---------------------------
// WHEN an undo step ends, decided here for every platform (`history/CaptureSession`). Each endpoint returns
// {committed, canUndo, canRedo, hasPending, idleDeadlineMs}; undo/redo return the step envelope plus those.

const char* scrivi_capture_note_edit(const char* projectRootPath, const char* sceneID, const char* sceneTextUtf8,
                                     int caretUtf16, const char* textBeforeUtf8, long long nowMs) {
    SCRIVI_PROJECT_MEMORY_WRITE(projectRootPath);
  return guarded([&]() -> const char* {
    return withCapture(projectRootPath, [&](auto& c, auto& sink, auto&) {
        const bool committed = c.noteEdit(sink, S(sceneID), S(sceneTextUtf8), caretUtf16, S(textBeforeUtf8), nowMs);
        return captureStateDoc(c, committed);
    });
  });
}

const char* scrivi_capture_caret_moved(const char* projectRootPath, const char* sceneID, int editInFlight, int applying) {
    SCRIVI_PROJECT_MEMORY_WRITE(projectRootPath);
  return guarded([&]() -> const char* {
    return withCapture(projectRootPath, [&](auto& c, auto& sink, auto&) {
        return captureStateDoc(c, c.caretMoved(sink, S(sceneID), editInFlight != 0, applying != 0));
    });
  });
}

const char* scrivi_capture_begin(const char* projectRootPath, const char* kind, const char* bufferID) {
    SCRIVI_PROJECT_MEMORY_WRITE(projectRootPath);
  return guarded([&]() -> const char* {
    return withCapture(projectRootPath, [&](auto& c, auto& sink, auto&) {
        c.begin(sink, S(kind), S(bufferID));
        return captureStateDoc(c, false);
    });
  });
}

const char* scrivi_capture_flush(const char* projectRootPath, const char* trigger, const char* kind) {
    SCRIVI_PROJECT_MEMORY_WRITE(projectRootPath);
  return guarded([&]() -> const char* {
    return withCapture(projectRootPath, [&](auto& c, auto& sink, auto&) {
        const std::string k = S(kind);
        return captureStateDoc(c, c.flush(sink, S(trigger), k.empty() ? "typing" : k));
    });
  });
}

const char* scrivi_capture_before_save(const char* projectRootPath, long long nowMs) {
    SCRIVI_PROJECT_MEMORY_WRITE(projectRootPath);
  return guarded([&]() -> const char* {
    return withCapture(projectRootPath, [&](auto& c, auto& sink, auto&) {
        return captureStateDoc(c, c.beforeSave(sink, nowMs));
    });
  });
}

const char* scrivi_capture_idle(const char* projectRootPath, long long nowMs) {
    SCRIVI_PROJECT_MEMORY_WRITE(projectRootPath);
  return guarded([&]() -> const char* {
    return withCapture(projectRootPath, [&](auto& c, auto& sink, auto&) {
        return captureStateDoc(c, c.idle(sink, nowMs));
    });
  });
}

const char* scrivi_capture_grouped_edit(const char* projectRootPath, const char* editsJSON, const char* kind) {
    SCRIVI_PROJECT_MEMORY_WRITE(projectRootPath);
  return guarded([&]() -> const char* {
    auto parsed = scrivi::util::parseJson(std::string("{\"edits\":") + S(editsJSON) + "}");
    if (!parsed.ok())
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "editsJSON must be a JSON array"));
    std::vector<scrivi::history::CaptureSession::GroupEdit> edits;
    const auto& doc = parsed.value();
    for (std::size_t i = 0; i < doc.arraySize("edits"); ++i) {
        const auto e = doc.arrayItem("edits", i);
        edits.push_back({e.getString("sceneID", ""), e.getString("textBefore", ""), e.getString("textAfter", ""),
                         static_cast<int>(e.getInt("caret", 0))});
    }
    return withCapture(projectRootPath, [&](auto& c, auto& sink, auto&) {
        c.groupedEdit(sink, edits, S(kind), mintHistoryID("grp"));
        return captureStateDoc(c, !edits.empty());
    });
  });
}

const char* scrivi_capture_record_barrier(const char* projectRootPath, const char* paramsJSON) {
    SCRIVI_PROJECT_MEMORY_WRITE(projectRootPath);
  return guarded([&]() -> const char* {
    return withCapture(projectRootPath, [&](auto& c, auto& sink, auto& store) {
        scrivi::history::BarrierParams p = barrierParamsFrom(S(paramsJSON));
        p.sceneID = c.beforeBarrier(sink, p.sceneID);
        scrivi::util::JsonDoc r = recordBarrierOn(store, p);
        c.afterBarrier(p.sceneTexts);
        c.noteEngineState(r.getBool("canUndo"), r.getBool("canRedo"));
        scrivi::util::JsonDoc doc = captureStateDoc(c, true);
        doc.setString("eventID", r.getString("eventID", ""));
        return doc;
    });
  });
}

const char* scrivi_capture_undo(const char* projectRootPath) {
    SCRIVI_PROJECT_MEMORY_WRITE(projectRootPath);
  return guarded([&]() -> const char* {
    return withCapture(projectRootPath, [&](auto& c, auto& sink, auto& store) {
        c.flush(sink, "flush");   // the newest keystrokes become an event before we walk back
        scrivi::util::JsonDoc doc = undoOn(store);
        c.noteEngineState(doc.getBool("canUndo"), doc.getBool("canRedo"));
        doc.setBool("hasPending", c.hasPending());
        return doc;
    });
  });
}

const char* scrivi_capture_redo(const char* projectRootPath) {
    SCRIVI_PROJECT_MEMORY_WRITE(projectRootPath);
  return guarded([&]() -> const char* {
    return withCapture(projectRootPath, [&](auto& c, auto&, auto& store) {
        scrivi::util::JsonDoc doc = redoOn(store);   // Apple's redo never flushed — kept
        c.noteEngineState(doc.getBool("canUndo"), doc.getBool("canRedo"));
        doc.setBool("hasPending", c.hasPending());
        return doc;
    });
  });
}

const char* scrivi_capture_note_applied(const char* projectRootPath, const char* sceneID, const char* sceneTextUtf8) {
    SCRIVI_PROJECT_MEMORY_WRITE(projectRootPath);
  return guarded([&]() -> const char* {
    return withCapture(projectRootPath, [&](auto& c, auto&, auto&) {
        c.noteApplied(S(sceneID), S(sceneTextUtf8));
        return captureStateDoc(c, false);
    });
  });
}

const char* scrivi_capture_state(const char* projectRootPath) {
    SCRIVI_PROJECT_MEMORY_READ(projectRootPath);
  return guarded([&]() -> const char* {
    return withCapture(projectRootPath, [&](auto& c, auto&, auto&) { return captureStateDoc(c, false); });
  });
}

// --- Structured Cut/Copy/Paste: extract-fragment (EP-029 SP-086, T-0351) --
// Read-only extract of a manuscript range (an ordered list of scene-local byte
// spans) into a scrivi.fragment.v1 structured fragment. Builds a FragmentExtractor
// on a CoreServices view of the singleton and services the one operation. `guarded`
// converts any escape into an error envelope. ⌘C is non-destructive — this never
// mutates the project. Cut (delete+merge) and paste-splice are separate endpoints
// (SP-088 / SP-087). Design §4.1.

// These are C++ helpers, not part of the C ABI. They sit inside the file's
// `extern "C"` block, and an anonymous namespace does NOT restore C++ linkage — so
// without this `extern "C++"` they inherit C linkage and Clang warns that they return
// types incompatible with C (-Wreturn-type-c-linkage). Harmless in practice (nothing
// calls them across a C boundary), but it is a real linkage mismatch and it made the
// iOS/visionOS builds noisy. Fixed 2026-08-06.
extern "C++" {
namespace {

// Serialize an OpensWith to the wire string used in scrivi.fragment.v1.
const char* opensWithString(scrivi::manuscript::OpensWith o) {
    switch (o) {
        case scrivi::manuscript::OpensWith::Scene:   return "scene";
        case scrivi::manuscript::OpensWith::Chapter: return "chapter";
        case scrivi::manuscript::OpensWith::None:    break;
    }
    return "none";
}

// Parse { "spans":[{sceneID,startByte,endByte},…] } into FragmentSpans (reading order).
std::vector<scrivi::manuscript::FragmentSpan> parseSpans(const scrivi::util::JsonDoc& in) {
    std::vector<scrivi::manuscript::FragmentSpan> spans;
    const std::size_t n = in.arraySize("spans");
    spans.reserve(n);
    for (std::size_t i = 0; i < n; ++i) {
        scrivi::util::JsonDoc item = in.arrayItem("spans", i);
        scrivi::manuscript::FragmentSpan span;
        span.sceneID   = scrivi::SceneID{item.getString("sceneID")};
        span.startByte = static_cast<std::size_t>(item.getInt64("startByte", 0));
        span.endByte   = static_cast<std::size_t>(item.getInt64("endByte", 0));
        spans.push_back(std::move(span));
    }
    return spans;
}

// Serialize a Fragment into a scrivi.fragment.v1 JsonDoc (pieces + plainText + schema).
scrivi::util::JsonDoc serializeFragment(const scrivi::manuscript::Fragment& frag) {
    scrivi::util::JsonDoc doc;
    doc.setString("schema", "scrivi.fragment.v1");
    for (const auto& piece : frag.pieces) {
        scrivi::util::JsonDoc item;
        item.setString("opensWith", opensWithString(piece.opensWith));
        if (piece.opensWith == scrivi::manuscript::OpensWith::Chapter)
            item.setString("chapterTitle", piece.chapterTitle);
        if (!piece.sceneTitle.empty())
            item.setString("sceneTitle", piece.sceneTitle);   // captured for paste-restore (T-0357)
        item.setString("text", piece.text);
        switch (piece.partial) {
            case scrivi::manuscript::Partial::Head: item.setString("partial", "head"); break;
            case scrivi::manuscript::Partial::Tail: item.setString("partial", "tail"); break;
            case scrivi::manuscript::Partial::None: break;  // omitted ⇒ null (whole scene)
        }
        doc.appendToArray("pieces", std::move(item));
    }
    doc.setString("plainText", frag.plainText);
    return doc;
}

} // namespace
} // extern "C++"

// [I-0296]: the fragment endpoints WRITE scene files themselves. While the project's history is open, each is reported as
// the platforms' save path reports a save (`noteScenePersisted`, [I-0104]) — ⛔ or the next open compares the file with the
// bytes Scrivi wrote BEFORE, takes it for an outside edit, and undo stops there.
// ✅ [I-0297]: paste and uncut hand over the texts they wrote — nothing is looked up. (Looking each scene up walked the
// manuscript, ~920 sidecar reads a scene on 1,186 scenes; over a network share that froze the app.)
static void noteScenesWritten(const std::string& root, const std::map<std::string, std::string>& written) {
    for (const auto& [id, text] : written) scrivi::abi::projectLockEntry(root.c_str()).queue.noteSceneOnDisk(id, text);
    auto& reg = historyRegistry();
    std::lock_guard<std::mutex> lock(reg.mutex);
    const auto it = reg.byRoot.find(root);
    if (it == reg.byRoot.end()) return;   // no history open: nothing to keep in step
    for (const auto& [id, text] : written) it->second->noteScenePersisted(id, text);
}

// The collapsing cut (`scrivi_fragment_cut`) reports its survivor by ID: it is called by neither platform any more.
static void noteScenesWrittenByID(const std::string& root, const std::vector<std::string>& sceneIDs) {
    auto& reg = historyRegistry();
    std::lock_guard<std::mutex> lock(reg.mutex);
    const auto it = reg.byRoot.find(root);
    if (it == reg.byRoot.end()) return;   // no history open: nothing to keep in step
    auto services = abiServices();
    services.sceneLocator = nullptr;
    scrivi::manuscript::ManuscriptOrderResolver resolver{services};
    for (const std::string& id : sceneIDs) {
        const auto found = resolver.findScene(root, scrivi::SceneID{id});
        if (!found.ok()) continue;
        const auto text = singleton().fileSystem.readTextFile(scrivi::util::join(root, found.value().contentPath));
        if (text.ok()) it->second->noteScenePersisted(id, text.value());
    }
}

// An index entry as the manuscript resolver would report it.
static scrivi::manuscript::ResolvedScene resolvedFrom(const scrivi::manuscript::SceneLocation& loc) {
    scrivi::manuscript::ResolvedScene scene;
    scene.sceneID             = loc.sceneID;
    scene.chapterID           = loc.chapterID;
    scene.title               = loc.title;
    scene.chapterTitle        = loc.chapterTitle;
    scene.slug                = loc.slug;
    scene.status              = loc.status;
    scene.metadataPath        = loc.metadataPath;
    scene.contentPath         = loc.contentPath;
    scene.chapterMetadataPath = loc.chapterMetadataPath;
    return scene;
}

// ✅ [I-0297] (SP-185): a paste's scene lookup — from the index the write took, and when it has no answer, from ONE
// resolve of the manuscript on disk (built on the first miss, kept for the rest). ⛔ Absence in the index is never an
// answer (AC5a).
static scrivi::manuscript::FragmentPaster::SceneLookup pasteLookup(const scrivi::manuscript::ProjectIndex* index,
                                                                    const std::string& root) {
    auto fromDisk = std::make_shared<std::optional<std::unordered_map<std::string, scrivi::manuscript::ResolvedScene>>>();
    return [index, root, fromDisk](const scrivi::SceneID& id) -> std::optional<scrivi::manuscript::ResolvedScene> {
        if (index != nullptr) {
            if (auto loc = index->findScene(id)) { return resolvedFrom(*loc); }
        }
        if (!fromDisk->has_value()) {
            auto services = abiServices();
            services.sceneLocator = nullptr;
            scrivi::manuscript::ManuscriptOrderResolver resolver{services};
            fromDisk->emplace();
            if (auto all = resolver.resolve(scrivi::AbsolutePath{root}); all.ok()) {
                for (const auto& s : all.value()) { (*fromDisk)->emplace(s.sceneID.value, s); }
            }
        }
        const auto it = (*fromDisk)->find(id.value);
        return it == (*fromDisk)->end() ? std::nullopt : std::optional<scrivi::manuscript::ResolvedScene>{it->second};
    };
}

const char* scrivi_fragment_extract(const char* projectRootPath, const char* spansJson) {
    SCRIVI_PROJECT_WRITE(projectRootPath);
  return guarded([&]() -> const char* {
    const std::string root = S(projectRootPath);
    if (root.empty())
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument,
                                  "projectRootPath is required"));

    // Input: { "spans": [ { "sceneID", "startByte", "endByte" }, … ] }, in manuscript reading
    // order. Offsets are scene-local UTF-8 byte offsets.
    auto parsed = scrivi::util::parseJson(S(spansJson));
    if (!parsed.ok())
        return heap(errorEnvelope(parsed.error()));

    scrivi::CoreServices svc = abiServices();
    scrivi::manuscript::FragmentExtractor extractor{svc};
    // ✅ [I-0307] (SP-185): the reading order from the project INDEX, not a fresh `resolve()` (every scene sidecar read
    // and parsed — 2,492 reads for one cross-scene copy of 1,186 scenes, on the GUI thread; over a network share, the
    // writer's frozen window). Extract is a READ, so the index stands. ⚠️ No index (it could not be built) ⇒ the
    // resolving overload: absence is never an answer (AC5a).
    std::vector<scrivi::manuscript::ResolvedScene> ordered;
    auto indexServices = abiServices();
    indexServices.sceneLocator = nullptr;   // no recursion through the locator during a build
    const bool fromIndex = withProjectIndex(root, indexServices, [&](const scrivi::manuscript::ProjectIndex& idx) {
        ordered.reserve(idx.scenesInOrder().size());
        for (const auto& loc : idx.scenesInOrder()) { ordered.push_back(resolvedFrom(loc)); }
    });
    const auto spans = parseSpans(parsed.value());
    auto r = fromIndex ? extractor.extract(root, spans, ordered) : extractor.extract(root, spans);
    if (!r.ok()) return heap(errorEnvelope(r.error()));

    return heap(okEnvelope(serializeFragment(r.value())));
  });
}

// cut-with-merge — extract the fragment, delete the spanned text, and collapse the spanned
// scenes/chapters into one continuous scene (design §4.3, delete-and-fold). Result carries the
// extracted fragment (for the buffer / undo) + the survivingSceneID + the removed scene/chapter
// IDs (for undo, §5).
const char* scrivi_fragment_cut(const char* projectRootPath, const char* spansJson) {
    SCRIVI_PROJECT_WRITE(projectRootPath);
    // EP-039 AC5b (SP-131): this can move, add, remove or retime a scene, so the
    // derived index is dropped WHOLE and rebuilt on next use. ⚠️ Dropped on BOTH
    // sides — the work itself re-reads through the locator and would otherwise
    // leave a freshly-built PRE-WRITE index behind. See ProjectIndexInvalidation.
    const ProjectIndexInvalidation scriviIndexGuard{S(projectRootPath)};
  return guarded([&]() -> const char* {
    const std::string root = S(projectRootPath);
    if (root.empty())
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument,
                                  "projectRootPath is required"));

    auto parsed = scrivi::util::parseJson(S(spansJson));
    if (!parsed.ok())
        return heap(errorEnvelope(parsed.error()));

    scrivi::CoreServices svc = abiServices();
    scrivi::manuscript::FragmentCutter cutter{svc};
    auto r = cutter.cut(root, parseSpans(parsed.value()));
    if (!r.ok()) return heap(errorEnvelope(r.error()));

    const auto& v = r.value();
    noteScenesWrittenByID(root, {v.survivingSceneID.value});   // [I-0296]
    scrivi::util::JsonDoc doc;
    doc.setSubDoc("fragment", serializeFragment(v.fragment));
    doc.setString("survivingSceneID", v.survivingSceneID.value);
    for (const auto& id : v.removedSceneIDs)
        doc.appendStringToArray("removedSceneIDs", id.value);
    for (const auto& id : v.removedChapterIDs)
        doc.appendStringToArray("removedChapterIDs", id.value);
    return heap(okEnvelope(std::move(doc)));
  });
}

// C++ helper, not part of the C ABI — see the note on the previous helper block.
extern "C++" {
namespace {

// Parse a scrivi.fragment.v1 JSON object (as produced by scrivi_fragment_extract, or carried
// in a copy buffer) back into a Fragment. Unknown opensWith/partial strings degrade safely to
// None. plainText is not needed by the paster (it works from pieces), so it is ignored here.
scrivi::manuscript::Fragment parseFragment(const scrivi::util::JsonDoc& in) {
    using namespace scrivi::manuscript;
    Fragment frag;
    const std::size_t n = in.arraySize("pieces");
    frag.pieces.reserve(n);
    for (std::size_t i = 0; i < n; ++i) {
        scrivi::util::JsonDoc item = in.arrayItem("pieces", i);
        FragmentPiece piece;
        const std::string opens = item.getString("opensWith", "none");
        if      (opens == "scene")   piece.opensWith = OpensWith::Scene;
        else if (opens == "chapter") piece.opensWith = OpensWith::Chapter;
        else                          piece.opensWith = OpensWith::None;
        piece.chapterTitle = item.getString("chapterTitle");
        piece.sceneTitle   = item.getString("sceneTitle");   // restored on paste (T-0357)
        piece.text         = item.getString("text");
        const std::string partial = item.getString("partial");
        if      (partial == "head") piece.partial = Partial::Head;
        else if (partial == "tail") piece.partial = Partial::Tail;
        else                         piece.partial = Partial::None;
        frag.pieces.push_back(std::move(piece));
    }
    return frag;
}

} // namespace
} // extern "C++"

// paste-splice — insert a scrivi.fragment.v1 at a caret, reconstructing carried scene/chapter
// boundaries (design §4.2). Composes EP-027 create primitives; mints fresh IDs. Result reports
// the created scene/chapter IDs (for history/undo, §5) + the target scene. Design §4.2.
const char* scrivi_fragment_paste(const char* projectRootPath,
                                  const char* appSupportRoot,
                                  const char* projectID,
                                  const char* fragmentJson,
                                  const char* caretSceneID,
                                  long long   caretByteOffset,
                                  const char* identityID,
                                  const char* personaID,
                                  const char* displayName) {
    SCRIVI_PROJECT_WRITE(projectRootPath);
    // ✅ [I-0297] (SP-185): a per-CHAPTER rebuild instead of a whole-index drop (T-0550's mechanism). AC5b's contract is
    // unchanged: dropped on both sides by default, rebuilt only after the write SUCCEEDED, and only for the chapters the
    // write itself reports (`affectedChapterIDs`). ⛔ The whole drop cost the next read a full manuscript walk — over the
    // writer's share, most of a 40 s structural undo. See ChapterRebuildGuard.
    ChapterRebuildGuard scriviIndexGuard{S(projectRootPath)};
  return guarded([&]() -> const char* {
    const std::string root = S(projectRootPath);
    if (root.empty())
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument,
                                  "projectRootPath is required"));
    if (caretByteOffset < 0)
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument,
                                  "caretByteOffset must be >= 0"));

    auto parsed = scrivi::util::parseJson(S(fragmentJson));
    if (!parsed.ok())
        return heap(errorEnvelope(parsed.error()));

    scrivi::manuscript::PasteFragmentRequest req;
    req.projectRootPath = root;
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    req.appSupportRoot  = S(appSupportRoot);
    req.projectID       = scrivi::ProjectID{S(projectID)};
    req.author          = { scrivi::IdentityID{S(identityID)},
                            scrivi::PersonaID {S(personaID)},
                            S(displayName) };
    req.fragment        = parseFragment(parsed.value());
    req.caretSceneID    = scrivi::SceneID{S(caretSceneID)};
    req.caretByteOffset = static_cast<std::size_t>(caretByteOffset);

    scrivi::CoreServices svc = abiServices();
    scrivi::manuscript::FragmentPaster paster{svc};
    auto r = paster.paste(req, pasteLookup(scriviIndexGuard.taken(), root));   // [I-0297]: no whole-manuscript resolve
    if (!r.ok()) return heap(errorEnvelope(r.error()));

    const auto& v = r.value();
    (void)scriviIndexGuard.rebuildAfterWrite(v.affectedChapterIDs);   // [I-0297]: false ⇒ dropped, as before
    noteScenesWritten(root, v.writtenTexts);   // [I-0296]
    scrivi::util::JsonDoc doc;
    doc.setString("targetSceneID", v.targetSceneID.value);
    // [I-0297]: what the paste wrote — the platform records it on its structural node ([I-0293]) without re-reading.
    scrivi::util::JsonDoc texts;
    for (const auto& [id, text] : v.writtenTexts) texts.setString(id, text);
    doc.setSubDoc("sceneTexts", std::move(texts));
    for (const auto& id : v.createdSceneIDs)
        doc.appendStringToArray("createdSceneIDs", id.value);
    for (const auto& id : v.createdChapterIDs)
        doc.appendStringToArray("createdChapterIDs", id.value);
    return heap(okEnvelope(std::move(doc)));
  });
}

// uncut-paste — the exact inverse of a paste (EP-029 AC6 / T-0356): undo of a structured paste,
// and redo of a structured cut. Folds the created scenes back into the target and strips the
// pasted fragment's piece texts (restoring the target's original body), then deletes the created
// scenes/chapters. Keyed by IDs + the fragment, never byte spans. `createdIDsJson` is an object
// { "sceneIDs":[…], "chapterIDs":[…] } (absent keys ⇒ empty). result: {survivingSceneID}.
const char* scrivi_fragment_uncut_paste(const char* projectRootPath,
                                        const char* fragmentJson,
                                        const char* targetSceneID,
                                        const char* createdIDsJson) {
    SCRIVI_PROJECT_WRITE(projectRootPath);
    // ✅ [I-0297] (SP-185): a per-CHAPTER rebuild instead of a whole-index drop (T-0550's mechanism). AC5b's contract is
    // unchanged: dropped on both sides by default, rebuilt only after the write SUCCEEDED, and only for the chapters the
    // write itself reports (`affectedChapterIDs`). ⛔ The whole drop cost the next read a full manuscript walk — over the
    // writer's share, most of a 40 s structural undo. See ChapterRebuildGuard.
    ChapterRebuildGuard scriviIndexGuard{S(projectRootPath)};
  return guarded([&]() -> const char* {
    const std::string root = S(projectRootPath);
    if (root.empty())
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument,
                                  "projectRootPath is required"));

    auto fragR = scrivi::util::parseJson(S(fragmentJson));
    if (!fragR.ok())
        return heap(errorEnvelope(fragR.error()));

    scrivi::manuscript::UncutPasteRequest req;
    req.projectRootPath = root;
    req.fragment        = parseFragment(fragR.value());
    req.targetSceneID   = scrivi::SceneID{S(targetSceneID)};

    // createdIDsJson: { "sceneIDs":[…], "chapterIDs":[…] } — absent keys parse to empty arrays.
    auto idsR = scrivi::util::parseJson(S(createdIDsJson));
    if (idsR.ok()) {
        for (const auto& s : idsR.value().getStringArray("sceneIDs"))
            req.createdSceneIDs.push_back(scrivi::SceneID{s});
        for (const auto& s : idsR.value().getStringArray("chapterIDs"))
            req.createdChapterIDs.push_back(scrivi::ChapterID{s});
    }

    scrivi::CoreServices svc = abiServices();
    scrivi::manuscript::FragmentPaster paster{svc};
    auto r = paster.uncutPaste(req, pasteLookup(scriviIndexGuard.taken(), root));   // [I-0297]: no whole-manuscript resolve
    if (!r.ok()) return heap(errorEnvelope(r.error()));
    (void)scriviIndexGuard.rebuildAfterWrite(r.value().affectedChapterIDs);   // [I-0297]: false ⇒ dropped, as before
    const std::map<std::string, std::string> written{{r.value().survivingSceneID.value, r.value().survivingText}};
    noteScenesWritten(root, written);   // [I-0296]

    scrivi::util::JsonDoc doc;
    doc.setString("survivingSceneID", r.value().survivingSceneID.value);
    scrivi::util::JsonDoc texts;   // [I-0297]
    texts.setString(r.value().survivingSceneID.value, r.value().survivingText);
    doc.setSubDoc("sceneTexts", std::move(texts));
    return heap(okEnvelope(std::move(doc)));
  });
}

// --- Range operations (EP-053 S1, SP-186 — T-0614) ---------------------------
// ✅ The Range (`scrivi.range.v1`, design v0.2 §4.2) and the three operations on it. Each makes one pass over exactly the
// files in its range and returns the DELTA — the whole change, in reading order — so a platform applies it to its own scene
// list instead of re-opening the project (P3). The index is PATCHED in place from what the operation wrote (R7).
// ⛔ Neither app calls these yet: EP-053 S2 ([SP-187]) switches both platforms together.

extern "C++" {
namespace {

// The index a range write patches: TAKEN from the registry (built when absent) and put back only when the write
// succeeded AND patched it. ⛔ Any other ending leaves the project with no index, so the next read rebuilds (AC5b).
struct RangeIndexGuard {
    std::string root;
    std::unique_ptr<scrivi::manuscript::ProjectIndex> index;

    explicit RangeIndexGuard(std::string r) : root(std::move(r)) {
        {
            auto& reg = projectIndexRegistry();
            std::lock_guard<std::mutex> lock(reg.mutex);
            if (auto it = reg.byRoot.find(root); it != reg.byRoot.end()) {
                index = std::move(it->second);
                reg.byRoot.erase(it);
            }
        }
        if (!index || !index->valid()) {
            auto services = abiServices();
            services.sceneLocator = nullptr;   // no recursion through the locator during a build
            auto built = scrivi::manuscript::ProjectIndex::build(root, services);
            index = built.ok() ? std::make_unique<scrivi::manuscript::ProjectIndex>(std::move(built.value())) : nullptr;
        }
    }
    ~RangeIndexGuard() { if (!kept_) { invalidateProjectIndex(root); } }
    RangeIndexGuard(const RangeIndexGuard&)            = delete;
    RangeIndexGuard& operator=(const RangeIndexGuard&) = delete;

    void keep() {
        auto& reg = projectIndexRegistry();
        std::lock_guard<std::mutex> lock(reg.mutex);
        if (index) { syncSummaryFromIndex(root, *index); }   // [SP-245]
        reg.byRoot.insert_or_assign(root, std::move(index));
        kept_ = true;
    }

private:
    bool kept_ = false;
};

scrivi::util::JsonDoc sceneLocationJson(const scrivi::manuscript::SceneLocation& loc) {
    scrivi::util::JsonDoc d;
    d.setString("sceneID", loc.sceneID.value);
    d.setString("chapterID", loc.chapterID.value);
    d.setString("title", loc.title);
    d.setString("chapterTitle", loc.chapterTitle);
    d.setString("metadataPath", loc.metadataPath);
    d.setString("contentPath", loc.contentPath);
    d.setString("chapterMetadataPath", loc.chapterMetadataPath);
    return d;
}

// The delta (design P3). ⚠️ An empty list is an ABSENT key (`appendToArray`), so a reader treats a missing key as empty.
scrivi::util::JsonDoc deltaJson(const scrivi::manuscript::RangeDelta& delta) {
    using Kind = scrivi::manuscript::RangeSceneChange::Kind;
    scrivi::util::JsonDoc d;
    for (const auto& c : delta.scenes) {
        scrivi::util::JsonDoc item = sceneLocationJson(c.location);
        item.setString("change", c.kind == Kind::Created ? "created" : c.kind == Kind::Moved ? "moved" : "rewritten");
        item.setString("afterSceneID", c.afterSceneID.value);
        if (c.kind != Kind::Moved) { item.setString("text", c.text); }
        d.appendToArray("scenes", std::move(item));
    }
    for (const auto& id : delta.removedSceneIDs) { d.appendStringToArray("removedSceneIDs", id.value); }
    for (const auto& ch : delta.createdChapters) {
        scrivi::util::JsonDoc item;
        item.setString("chapterID", ch.chapterID.value);
        item.setString("title", ch.title);
        item.setString("metadataPath", ch.metadataPath);
        item.setString("afterChapterID", ch.afterChapterID.value);
        d.appendToArray("createdChapters", std::move(item));
    }
    for (const auto& id : delta.removedChapterIDs) { d.appendStringToArray("removedChapterIDs", id.value); }
    return d;
}

const char* rangeResultEnvelope(const std::string& root, RangeIndexGuard& guard,
                                const scrivi::manuscript::RangeOperationResult& r) {
    if (r.indexCurrent) { guard.keep(); }   // ⛔ else the guard drops it: the disk is right, the index is not
    noteScenesWritten(root, r.writtenTexts);   // [I-0296]
    scrivi::util::JsonDoc doc;
    doc.setSubDoc("delta", deltaJson(r.delta));
    doc.setSubDoc("range", r.range.toJson());
    if (!r.fromChapterID.value.empty()) { doc.setString("fromChapterID", r.fromChapterID.value); }
    if (!r.undoCaretSceneID.value.empty()) {
        doc.setString("undoCaretSceneID", r.undoCaretSceneID.value);
        doc.setInt64("undoCaretByte", static_cast<int64_t>(r.undoCaretByte));
    }
    return heap(okEnvelope(std::move(doc)));
}

} // namespace
} // extern "C++"

const char* scrivi_range_read(const char* projectRootPath,
                              const char* startSceneID, long long startByte,
                              const char* endSceneID, long long endByte) {
    SCRIVI_PROJECT_READ(projectRootPath);
  return guarded([&]() -> const char* {
    const std::string root = S(projectRootPath);
    if (root.empty())
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "projectRootPath is required"));
    if (startByte < 0 || endByte < 0)
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "byte offsets must be >= 0"));

    auto services = abiServices();
    services.sceneLocator = nullptr;
    std::optional<scrivi::Result<scrivi::manuscript::Range>> r;
    const bool served = withProjectIndex(root, services, [&](const scrivi::manuscript::ProjectIndex& idx) {
        r = scrivi::manuscript::RangeOperations::read(services, root, idx,
                                                      scrivi::SceneID{S(startSceneID)}, static_cast<std::size_t>(startByte),
                                                      scrivi::SceneID{S(endSceneID)}, static_cast<std::size_t>(endByte));
    });
    if (!served)
        return heap(errorEnvelope(scrivi::ErrorCode::ioError, "the manuscript could not be read to find the range"));
    if (!r->ok()) return heap(errorEnvelope(r->error()));
    scrivi::util::JsonDoc doc;
    doc.setSubDoc("range", r->value().toJson());
    return heap(okEnvelope(std::move(doc)));
  });
}

const char* scrivi_range_verify_read(const char* projectRootPath, const char* requestJson) {
    SCRIVI_PROJECT_READ(projectRootPath);
  return guarded([&]() -> const char* {
    const std::string root = S(projectRootPath);
    if (root.empty())
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "projectRootPath is required"));
    auto parsed = scrivi::util::parseJson(S(requestJson));
    if (!parsed.ok() || !parsed.value().isObject())
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "requestJson is not a JSON object"));
    const auto& req = parsed.value();
    scrivi::manuscript::RangeVerifyRequest request;
    request.chapters = req.getStringArray("chapters");
    for (std::size_t i = 0; i < req.arraySize("scenes"); ++i) {
        const auto sc = req.arrayItem("scenes", i);
        request.scenes.emplace_back(scrivi::SceneID{sc.getString("sceneID")}, sc.getString("contentPath"));
    }
    request.chapterOrder = req.getBool("chapterOrder");

    auto services = abiServices();
    auto r = scrivi::manuscript::RangeOperations::verifyRead(services, root, request);
    if (!r.ok()) return heap(errorEnvelope(r.error()));
    scrivi::util::JsonDoc doc;
    for (const auto& c : r.value().chapters) {
        scrivi::util::JsonDoc d;
        d.setString("chapterMetadataPath", c.chapterMetadataPath);
        d.setBool("present", c.present);
        for (const auto& p : c.scenes) d.appendStringToArray("scenes", p);
        doc.appendToArray("chapters", std::move(d));
    }
    for (const auto& s : r.value().scenes) {
        scrivi::util::JsonDoc d;
        d.setString("sceneID", s.sceneID.value);
        d.setBool("present", s.present);
        d.setString("text", s.text);
        doc.appendToArray("scenes", std::move(d));
    }
    for (const auto& p : r.value().chapterOrder) doc.appendStringToArray("chapterOrder", p);
    return heap(okEnvelope(std::move(doc)));
  });
}

const char* scrivi_range_paste(const char* projectRootPath,
                               const char* rangeJson,
                               const char* caretSceneID,
                               long long   caretByteOffset,
                               const char* caretSceneText,
                               const char* identityID,
                               const char* personaID,
                               const char* displayName) {
    SCRIVI_PROJECT_WRITE(projectRootPath);
    RangeIndexGuard indexGuard{S(projectRootPath)};
  return guarded([&]() -> const char* {
    const std::string root = S(projectRootPath);
    if (root.empty())
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "projectRootPath is required"));
    if (caretByteOffset < 0)
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "caretByteOffset must be >= 0"));
    auto range = scrivi::manuscript::Range::fromJsonString(S(rangeJson));
    if (!range.ok()) return heap(errorEnvelope(range.error()));
    if (!indexGuard.index)
        return heap(errorEnvelope(scrivi::ErrorCode::ioError, "the manuscript could not be read to place the paste"));

    auto services = abiServices();
    services.sceneLocator = nullptr;
    scrivi::manuscript::RangeOperations ops{services, root, *indexGuard.index};
    auto r = ops.paste(range.value(), scrivi::SceneID{S(caretSceneID)}, static_cast<std::size_t>(caretByteOffset),
                       S(caretSceneText),
                       {scrivi::IdentityID{S(identityID)}, scrivi::PersonaID{S(personaID)}, S(displayName)});
    if (!r.ok()) return heap(errorEnvelope(r.error()));
    return rangeResultEnvelope(root, indexGuard, r.value());
  });
}

const char* scrivi_range_cut(const char* projectRootPath,
                             const char* rangeJson,
                             const char* identityID,
                             const char* personaID,
                             const char* displayName) {
    SCRIVI_PROJECT_WRITE(projectRootPath);
    RangeIndexGuard indexGuard{S(projectRootPath)};
  return guarded([&]() -> const char* {
    const std::string root = S(projectRootPath);
    if (root.empty())
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "projectRootPath is required"));
    auto range = scrivi::manuscript::Range::fromJsonString(S(rangeJson));
    if (!range.ok()) return heap(errorEnvelope(range.error()));
    if (!indexGuard.index)
        return heap(errorEnvelope(scrivi::ErrorCode::ioError, "the manuscript could not be read to find the range"));

    auto services = abiServices();
    services.sceneLocator = nullptr;
    scrivi::manuscript::RangeOperations ops{services, root, *indexGuard.index};
    auto r = ops.cut(range.value(),
                     {scrivi::IdentityID{S(identityID)}, scrivi::PersonaID{S(personaID)}, S(displayName)});
    if (!r.ok()) return heap(errorEnvelope(r.error()));
    return rangeResultEnvelope(root, indexGuard, r.value());
  });
}

const char* scrivi_range_relabel(const char* projectRootPath,
                                 const char* rangeJson,
                                 const char* targetChapterID,
                                 const char* identityID,
                                 const char* personaID,
                                 const char* displayName) {
    SCRIVI_PROJECT_WRITE(projectRootPath);
    RangeIndexGuard indexGuard{S(projectRootPath)};
  return guarded([&]() -> const char* {
    const std::string root = S(projectRootPath);
    if (root.empty())
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "projectRootPath is required"));
    auto range = scrivi::manuscript::Range::fromJsonString(S(rangeJson));
    if (!range.ok()) return heap(errorEnvelope(range.error()));
    if (!indexGuard.index)
        return heap(errorEnvelope(scrivi::ErrorCode::ioError, "the manuscript could not be read to find the range"));

    auto services = abiServices();
    services.sceneLocator = nullptr;
    scrivi::manuscript::RangeOperations ops{services, root, *indexGuard.index};
    auto r = ops.relabel(range.value(), scrivi::ChapterID{S(targetChapterID)},
                         {scrivi::IdentityID{S(identityID)}, scrivi::PersonaID{S(personaID)}, S(displayName)});
    if (!r.ok()) return heap(errorEnvelope(r.error()));
    return rangeResultEnvelope(root, indexGuard, r.value());
  });
}

// --- Copy buffers (EP-019 SP-056, T-0213) --------------------------------
// Stateless read-modify-write of history/buffers.json — no registry, no
// open/close pairing (unlike the history engine). Each call builds a BufferStore
// on the singleton's filesystem/clock and services the one operation. `guarded`
// converts any escape into an error envelope so a corrupt buffers file never
// terminates the process.

const char* scrivi_buffers_load(const char* projectRootPath, const char* bufferID,
                                const char* textUtf8, const char* rangeJson) {
    SCRIVI_PROJECT_WRITE(projectRootPath);
  return guarded([&]() -> const char* {
    const std::string root = S(projectRootPath);
    if (root.empty())
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument,
                                  "projectRootPath is required"));
    auto& s = singleton();
    scrivi::history::BufferStore store(historyDirFor(root), &s.fileSystem, &s.clock);
    // rangeJson is optional ("" / NULL = plain-text slot, the SP-056 behaviour). ✅ [SP-191] Q4a: when present it must
    // be a scrivi.range.v1 — a slot never stores the old fragment shape.
    if (!std::string(S(rangeJson)).empty()) {
        auto range = scrivi::manuscript::Range::fromJsonString(S(rangeJson));
        if (!range.ok()) return heap(errorEnvelope(range.error()));
    }
    auto r = store.load(S(bufferID), S(textUtf8), S(rangeJson), nowTimestamp());
    if (!r.ok()) return heap(errorEnvelope(r.error()));
    scrivi::util::JsonDoc doc;
    doc.setString("bufferID",  S(bufferID));
    doc.setString("updatedAt", r.value());
    return heap(okEnvelope(std::move(doc)));
  });
}

const char* scrivi_buffers_get(const char* projectRootPath, const char* bufferID) {
    SCRIVI_PROJECT_WRITE(projectRootPath);
  return guarded([&]() -> const char* {
    const std::string root = S(projectRootPath);
    if (root.empty())
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument,
                                  "projectRootPath is required"));
    auto& s = singleton();
    scrivi::history::BufferStore store(historyDirFor(root), &s.fileSystem, &s.clock);
    auto r = store.get(S(bufferID));
    if (!r.ok()) return heap(errorEnvelope(r.error()));
    scrivi::util::JsonDoc doc;
    if (r.value().has_value()) {
        const auto& slot = *r.value();
        doc.setString("bufferID",  slot.bufferID);
        doc.setString("text",      slot.text);
        doc.setString("updatedAt", slot.updatedAt);
        doc.setBool("present",     true);
        // The structured content as a nested scrivi.range.v1 object when the slot carries one.
        if (!slot.range.empty()) {
            auto rangeR = scrivi::util::parseJson(slot.range);
            if (rangeR.ok()) doc.setSubDoc("range", std::move(rangeR.value()));
        }
    } else {
        doc.setString("bufferID",  S(bufferID));
        doc.setString("text",      "");
        doc.setString("updatedAt", "");
        doc.setBool("present",     false);
    }
    return heap(okEnvelope(std::move(doc)));
  });
}

const char* scrivi_buffers_list(const char* projectRootPath) {
    SCRIVI_PROJECT_WRITE(projectRootPath);
  return guarded([&]() -> const char* {
    const std::string root = S(projectRootPath);
    if (root.empty())
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument,
                                  "projectRootPath is required"));
    auto& s = singleton();
    scrivi::history::BufferStore store(historyDirFor(root), &s.fileSystem, &s.clock);
    auto r = store.list();
    if (!r.ok()) return heap(errorEnvelope(r.error()));
    scrivi::util::JsonDoc doc;
    doc.setInt("count", static_cast<int>(r.value().size()));
    for (const auto& slot : r.value()) {
        scrivi::util::JsonDoc item;
        item.setString("bufferID",  slot.bufferID);
        item.setString("text",      slot.text);
        item.setString("updatedAt", slot.updatedAt);
        if (!slot.range.empty()) {
            auto rangeR = scrivi::util::parseJson(slot.range);
            if (rangeR.ok()) item.setSubDoc("range", std::move(rangeR.value()));
        }
        doc.appendToArray("buffers", std::move(item));
    }
    return heap(okEnvelope(std::move(doc)));
  });
}

const char* scrivi_buffers_clear(const char* projectRootPath, const char* bufferID) {
    SCRIVI_PROJECT_WRITE(projectRootPath);
  return guarded([&]() -> const char* {
    const std::string root = S(projectRootPath);
    if (root.empty())
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument,
                                  "projectRootPath is required"));
    auto& s = singleton();
    scrivi::history::BufferStore store(historyDirFor(root), &s.fileSystem, &s.clock);
    auto r = store.clear(S(bufferID));
    if (!r.ok()) return heap(errorEnvelope(r.error()));
    scrivi::util::JsonDoc doc;
    doc.setString("bufferID", S(bufferID));
    doc.setBool("cleared",    r.value());
    return heap(okEnvelope(std::move(doc)));
  });
}

static scrivi::util::JsonDoc byteRangeDoc(const scrivi::markdown::ByteRange& r) {
    scrivi::util::JsonDoc d;
    d.setInt64("start", static_cast<int64_t>(r.start));
    d.setInt64("end",   static_cast<int64_t>(r.end));
    return d;
}

// ---------------------------------------------------------------------------
// SP-174 / T-0601 (EP-048 S3a) — the Format commands and balanced edits, for BOTH platforms (`markdown/Editing`, a port of
// Apple's Swift). Stateless: each takes ONE scene's text (UTF-8) and returns ONE edit; offsets are UTF-16 units of that text.
// ---------------------------------------------------------------------------
// ⚠️ Inside the file's `extern "C"` span: the helpers are wrapped in `extern "C++"` (the file's rule — an anonymous namespace
// does not restore C++ linkage).
namespace mdedit = scrivi::markdown::editing;
extern "C++" {
namespace {

scrivi::util::JsonDoc urangeDoc(const scrivi::markdown::URange& r) {
    scrivi::util::JsonDoc d;
    d.setInt("location", r.location);
    d.setInt("length", r.length);
    return d;
}

const char* editEnvelope(const std::optional<mdedit::Edit>& e) {
    scrivi::util::JsonDoc doc;
    doc.setBool("refused", !e.has_value());
    if (e) {
        doc.setSubDoc("range", urangeDoc(e->range));
        doc.setString("replacement", scrivi::markdown::toUtf8(e->replacement));
        doc.setSubDoc("selection", urangeDoc(e->selection));
    }
    return heap(okEnvelope(std::move(doc)));
}

// A UTF-16 range must lie inside the text; a platform bug must not read past it.
bool validRange(const scrivi::markdown::Units& u, int location, int length) {
    return location >= 0 && length >= 0 && location + length <= static_cast<int>(u.size());
}

std::string badRange() { return errorEnvelope(scrivi::ErrorCode::invalidArgument, "range outside the scene text"); }

} // namespace
} // extern "C++"

const char* scrivi_markdown_word_range(const char* sceneUtf8, int caret) {
  return guarded([&]() -> const char* {
    const mdedit::Scene s(scrivi::markdown::toUnits(S(sceneUtf8)));
    if (!validRange(s.text(), caret, 0)) { return heap(badRange()); }
    const auto w = mdedit::wordRange(s, caret);
    scrivi::util::JsonDoc doc;
    doc.setBool("found", w.has_value());
    if (w) { doc.setSubDoc("range", urangeDoc(*w)); }
    return heap(okEnvelope(std::move(doc)));
  });
}

const char* scrivi_markdown_emphasis_edit(const char* sceneUtf8, int location, int length, int bit, int caret) {
  return guarded([&]() -> const char* {
    const mdedit::Scene s(scrivi::markdown::toUnits(S(sceneUtf8)));
    if (!validRange(s.text(), location, length) || (caret >= 0 && !validRange(s.text(), caret, 0))) { return heap(badRange()); }
    if (bit != scrivi::markdown::kBoldBit && bit != scrivi::markdown::kItalicBit) {
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "bit must be 1 (italic) or 2 (bold)"));
    }
    return editEnvelope(mdedit::emphasisEdit(s, {location, length}, static_cast<std::uint8_t>(bit),
                                             caret >= 0 ? std::optional<int>(caret) : std::nullopt));
  });
}

const char* scrivi_markdown_paragraph_edit(const char* sceneUtf8, int location, int length, const char* format) {
  return guarded([&]() -> const char* {
    const mdedit::Scene s(scrivi::markdown::toUnits(S(sceneUtf8)));
    if (!validRange(s.text(), location, length)) { return heap(badRange()); }
    const std::string f = S(format);
    mdedit::ParagraphFormat pf;
    if (f == "body") { pf = mdedit::ParagraphFormat::body; }
    else if (f == "heading1") { pf = mdedit::ParagraphFormat::heading1; }
    else if (f == "heading2") { pf = mdedit::ParagraphFormat::heading2; }
    else if (f == "heading3") { pf = mdedit::ParagraphFormat::heading3; }
    else if (f == "bulletList") { pf = mdedit::ParagraphFormat::bulletList; }
    else if (f == "numberedList") { pf = mdedit::ParagraphFormat::numberedList; }
    else { return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "unknown paragraph format: " + f)); }
    return editEnvelope(mdedit::paragraphEdit(s, {location, length}, pf));
  });
}

const char* scrivi_markdown_list_return_edit(const char* sceneUtf8, int caret) {
  return guarded([&]() -> const char* {
    const mdedit::Scene s(scrivi::markdown::toUnits(S(sceneUtf8)));
    if (!validRange(s.text(), caret, 0)) { return heap(badRange()); }
    return editEnvelope(mdedit::listReturnEdit(s, {caret, 0}));
  });
}

const char* scrivi_markdown_balanced_edit(const char* sceneUtf8, int location, int length, const char* replacementUtf8,
                                          int keepsOwnFormatting) {
  return guarded([&]() -> const char* {
    const mdedit::Scene s(scrivi::markdown::toUnits(S(sceneUtf8)));
    if (!validRange(s.text(), location, length)) { return heap(badRange()); }
    const auto e = mdedit::balancedEdit(s, {location, length}, scrivi::markdown::toUnits(S(replacementUtf8)),
                                        keepsOwnFormatting != 0);
    scrivi::util::JsonDoc doc;
    doc.setBool("plain", !e.has_value());   // true: apply the edit as typed — it is already balanced
    if (e) {
        doc.setSubDoc("range", urangeDoc(e->range));
        doc.setString("replacement", scrivi::markdown::toUtf8(e->replacement));
        doc.setInt("caret", e->caret);
    }
    return heap(okEnvelope(std::move(doc)));
  });
}

const char* scrivi_markdown_balanced_copy(const char* sceneUtf8, int location, int length) {
  return guarded([&]() -> const char* {
    const mdedit::Scene s(scrivi::markdown::toUnits(S(sceneUtf8)));
    if (!validRange(s.text(), location, length)) { return heap(badRange()); }
    const auto c = mdedit::balancedCopy(s, {location, length});
    scrivi::util::JsonDoc doc;
    doc.setString("source", scrivi::markdown::toUtf8(c.source));
    doc.setString("presented", scrivi::markdown::toUtf8(c.presented));
    return heap(okEnvelope(std::move(doc)));
  });
}

const char* scrivi_markdown_with_block_mark(const char* sceneUtf8, int location, int length) {
  return guarded([&]() -> const char* {
    const mdedit::Scene s(scrivi::markdown::toUnits(S(sceneUtf8)));
    if (!validRange(s.text(), location, length)) { return heap(badRange()); }
    scrivi::util::JsonDoc doc;
    doc.setSubDoc("range", urangeDoc(mdedit::withBlockMark(s, {location, length})));
    return heap(okEnvelope(std::move(doc)));
  });
}

const char* scrivi_markdown_style_at_caret(const char* sceneUtf8, int caret) {
  return guarded([&]() -> const char* {
    const mdedit::Scene s(scrivi::markdown::toUnits(S(sceneUtf8)));
    if (!validRange(s.text(), caret, 0)) { return heap(badRange()); }
    scrivi::util::JsonDoc doc;
    doc.setInt("style", mdedit::styleAtCaret(s, caret));
    return heap(okEnvelope(std::move(doc)));
  });
}

const char* scrivi_markdown_balance_paste_pieces(const char* piecesJson, int caretStyle) {
  return guarded([&]() -> const char* {
    auto parsed = scrivi::util::parseJson(S(piecesJson));
    if (!parsed.ok()) {
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "piecesJson must be a JSON array of strings"));
    }
    std::vector<scrivi::markdown::Units> pieces;
    for (const auto& p : parsed.value().rootStringArray()) { pieces.push_back(scrivi::markdown::toUnits(p)); }
    scrivi::util::JsonDoc doc;
    for (const auto& p : mdedit::balancePastePieces(pieces, static_cast<std::uint8_t>(caretStyle & 3), (caretStyle & 4) != 0)) {
        doc.appendStringToArray("pieces", scrivi::markdown::toUtf8(p));
    }
    doc.setInt("count", static_cast<int>(pieces.size()));
    return heap(okEnvelope(std::move(doc)));
  });
}

const char* scrivi_reader_text(const char* markdownUtf8) {
  return guarded([&]() -> const char* {
    const auto r = scrivi::markdown::readerText(scrivi::markdown::toUnits(S(markdownUtf8)));
    scrivi::util::JsonDoc doc;
    doc.setString("text", scrivi::markdown::toUtf8(r.text));
    for (const auto& g : r.segments) {
        scrivi::util::JsonDoc d;
        d.setInt("drawn", g.drawn);
        d.setInt("source", g.source);
        d.setInt("length", g.length);
        doc.appendToArray("segments", std::move(d));
    }
    for (const auto& l : r.links) {   // SP-290 Q3
        scrivi::util::JsonDoc d;
        d.setInt("drawn", l.drawn);
        d.setInt("length", l.length);
        d.setString("target", l.target);
        doc.appendToArray("links", std::move(d));
    }
    for (const auto& t : r.targets) {
        scrivi::util::JsonDoc d;
        d.setInt("drawn", t.drawn);
        for (const auto& n : t.names) { d.appendStringToArray("names", n); }
        doc.appendToArray("targets", std::move(d));
    }
    for (const auto& l : r.lines) {
        scrivi::util::JsonDoc d;
        d.setInt("drawn", l.drawn);
        d.setInt("length", l.length);
        if (l.level != 0) { d.setInt("level", l.level); }
        if (l.first) { d.setBool("first", true); }
        if (l.afterBody) { d.setBool("afterBody", true); }
        doc.appendToArray("lines", std::move(d));
    }
    for (const auto& g : r.styles) {
        scrivi::util::JsonDoc d;
        d.setInt("drawn", g.drawn);
        d.setInt("length", g.length);
        d.setInt("style", g.style);
        doc.appendToArray("styles", std::move(d));
    }
    return heap(okEnvelope(std::move(doc)));
  });
}

const char* scrivi_analyze_markdown(const char* blockUtf8) {
  return guarded([&]() -> const char* {
    const std::string_view block = S(blockUtf8);
    const auto a = scrivi::markdown::analyze(block);
    scrivi::util::JsonDoc doc;
    doc.setInt64("length", static_cast<int64_t>(block.size()));
    for (const auto& h : a.headings) {
        scrivi::util::JsonDoc d;
        d.setSubDoc("line",   byteRangeDoc(h.line));
        d.setSubDoc("prefix", byteRangeDoc(h.prefix));
        d.setInt("level", h.level);
        doc.appendToArray("headings", std::move(d));
    }
    for (const auto& li : a.listItems) {
        scrivi::util::JsonDoc d;
        d.setSubDoc("line",   byteRangeDoc(li.line));
        d.setSubDoc("prefix", byteRangeDoc(li.prefix));
        d.setBool("ordered", li.ordered);
        d.setInt("number", li.number);
        doc.appendToArray("listItems", std::move(d));
    }
    for (const auto& m : a.markers) {
        scrivi::util::JsonDoc d;
        d.setSubDoc("range", byteRangeDoc(m.range));
        d.setBool("opens", m.opens);
        doc.appendToArray("markers", std::move(d));
    }
    // Per-byte styles cross as RUNS — a per-byte array would cost a JSON number per byte.
    for (std::size_t i = 0; i < a.styles.size();) {
        auto j = i;
        while (j < a.styles.size() && a.styles[j] == a.styles[i]) ++j;
        if (a.styles[i] != 0) {
            scrivi::util::JsonDoc d;
            d.setSubDoc("range", byteRangeDoc({i, j}));
            d.setInt("bits", a.styles[i]);
            doc.appendToArray("styleRuns", std::move(d));
        }
        i = j;
    }
    for (const auto& sp : a.spans) doc.appendToArray("spans", byteRangeDoc(sp));
    return heap(okEnvelope(std::move(doc)));
  });
}

// ---------------------------------------------------------------------------
// The write queue (EP-052 SP-194, T-0624) — docs/Scrivi_Background_Writes_Design_v0_1.md W1–W7, v0.2 §3
// ---------------------------------------------------------------------------
// ⚠️ Inside the file's `extern "C"` span: the helper is wrapped in `extern "C++"` (the file's rule).
extern "C++" {
namespace {

// A queued job's outcome: the synchronous endpoint's own envelope, parsed.
scrivi::util::JsonDoc envelopeOutcome(const char* raw) {
    scrivi::util::JsonDoc out;
    auto parsed = scrivi::util::parseJson(raw != nullptr ? raw : "");
    scrivi_free(raw);
    if (!parsed.ok()) {
        out.setBool("ok", false);
        out.setString("message", "the endpoint's envelope did not parse");
        return out;
    }
    const auto& env = parsed.value();
    out.setBool("ok", env.getBool("ok"));
    if (env.contains("result")) { out.setSubDoc("result", env.getSubDoc("result")); }
    if (env.contains("error")) { out.setSubDoc("error", env.getSubDoc("error")); }
    return out;
}

// A queued job as data, run: a scene's save, or a structural edit. The queue runs it, and so does the replay of kept
// writes (T-0628), with the app's own folder as it is then.
scrivi::util::JsonDoc runWriteRequest(const std::string& root, const std::string& appSupport, const scrivi::util::JsonDoc& r) {
    const std::string identityID = r.getString("identityID"), personaID = r.getString("personaID"),
                      displayName = r.getString("displayName"), op = r.getString("op");
    if (op == "save") {
        const std::string sceneID = r.getString("sceneID"), markdown = r.getString("markdown");
        auto out = envelopeOutcome(scrivi_save_scene(r.getString("projectID").c_str(), root.c_str(), appSupport.c_str(), sceneID.c_str(),
            r.getString("metadataPath").c_str(), r.getString("contentPath").c_str(), markdown.c_str(), r.getInt64("selectionAnchor"),
            r.getInt64("selectionFocus"), r.getDouble("scroll"), identityID.c_str(), personaID.c_str(), displayName.c_str()));
        // W2: the core wrote the bytes, so it tells history itself ([I-0104]); a failed write tells it nothing.
        if (out.getBool("ok")) scrivi_free(scrivi_history_note_scene_persisted(root.c_str(), sceneID.c_str(), markdown.c_str()));
        return out;
    }
    const std::string range = r.getSubDoc("range").dump(-1);
    if (op == "paste")
        return envelopeOutcome(scrivi_range_paste(root.c_str(), range.c_str(), r.getString("caretSceneID").c_str(),
            r.getInt64("caretByteOffset"), r.getString("caretSceneText").c_str(), identityID.c_str(), personaID.c_str(), displayName.c_str()));
    if (op == "cut")
        return envelopeOutcome(scrivi_range_cut(root.c_str(), range.c_str(), identityID.c_str(), personaID.c_str(), displayName.c_str()));
    return envelopeOutcome(scrivi_range_relabel(root.c_str(), range.c_str(), r.getString("targetChapterID").c_str(),
        identityID.c_str(), personaID.c_str(), displayName.c_str()));
}

}  // namespace
}  // extern "C++"

const char* scrivi_enqueue_save_scenes(const char* projectRootPath, const char* scenesJson) {
    SCRIVI_PROJECT_MEMORY_WRITE(projectRootPath);
  return guarded([&]() -> const char* {
    const std::string root = S(projectRootPath);
    if (root.empty())
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "projectRootPath is required"));
    auto parsed = scrivi::util::parseJson(S(scenesJson));
    if (!parsed.ok() || !parsed.value().isObject())
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "scenesJson is not a JSON object"));
    const auto& req = parsed.value();
    const std::string appSupport  = req.getString("appSupportRoot");
    auto& queue = scrivi::abi::projectLockEntry(projectRootPath).queue;
    scrivi::util::JsonDoc doc;
    for (std::size_t i = 0; i < req.arraySize("scenes"); ++i) {
        const auto sc = req.arrayItem("scenes", i);
        const std::string sceneID = sc.getString("sceneID");
        if (sceneID.empty())
            return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "every scene needs a sceneID"));
        auto request = std::make_shared<scrivi::util::JsonDoc>(copyOf(sc));
        for (const char* k : {"projectID", "identityID", "personaID", "displayName"}) request->setString(k, req.getString(k));
        request->setString("op", "save");
        const int64_t ticket = queue.enqueueSave(sceneID, request->dump(-1),
                                                 [root, appSupport, request] { return runWriteRequest(root, appSupport, *request); });
        doc.appendToArray("tickets", [&] { scrivi::util::JsonDoc t; t.setString("sceneID", sceneID);
                                           t.setInt64("ticket", ticket); return t; }());
        doc.setInt64("ticket", ticket);
    }
    return heap(okEnvelope(std::move(doc)));
  });
}

const char* scrivi_enqueue_range_op(const char* projectRootPath, const char* opJson) {
    SCRIVI_PROJECT_MEMORY_WRITE(projectRootPath);
  return guarded([&]() -> const char* {
    const std::string root = S(projectRootPath);
    if (root.empty())
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "projectRootPath is required"));
    auto parsed = scrivi::util::parseJson(S(opJson));
    if (!parsed.ok() || !parsed.value().isObject())
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "opJson is not a JSON object"));
    const auto& req = parsed.value();
    if (const std::string op = req.getString("op"); op != "paste" && op != "cut" && op != "relabel")
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "op must be paste, cut or relabel"));
    auto request = std::make_shared<scrivi::util::JsonDoc>(copyOf(req));
    scrivi::util::JsonDoc doc;
    doc.setInt64("ticket", scrivi::abi::projectLockEntry(projectRootPath).queue.enqueueStructural(
                               request->dump(-1), [root, request] { return runWriteRequest(root, {}, *request); }));
    return heap(okEnvelope(std::move(doc)));
  });
}

const char* scrivi_wait_for_writes(const char* projectRootPath, long long ticket, long long timeoutMs) {
    SCRIVI_PROJECT_UNLOCKED(projectRootPath);
  return guarded([&]() -> const char* {
    if (*S(projectRootPath) == '\0')
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "projectRootPath is required"));
    auto& queue = scrivi::abi::projectLockEntry(projectRootPath).queue;
    scrivi::util::JsonDoc doc;
    doc.setBool("landed", queue.waitFor(ticket, std::chrono::milliseconds(timeoutMs)));
    const auto state = queue.state();
    doc.setBool("held", state.held);
    if (state.held) { doc.setString("heldReason", state.reason); }
    doc.setInt64("pending", state.pending);
    for (auto& o : queue.takeOutcomes()) { doc.appendToArray("outcomes", std::move(o)); }
    return heap(okEnvelope(std::move(doc)));
  });
}

// ---------------------------------------------------------------------------
// T-0628 (SP-315 Q8, Q9): writes that could not reach the project, kept on this computer and replayed when it is back
// ---------------------------------------------------------------------------
extern "C++" {
namespace {

using scrivi::abi::WriteQueue;

// Q8: per FOLDER, never per work, so two versions never mix.
std::string keptWritesFile(const std::string& appSupport, const std::string& root) {
    std::string folder = std::filesystem::path(root).lexically_normal().generic_string();
    while (folder.size() > 1 && folder.back() == '/') folder.pop_back();
    return join(join(appSupport, "KeptWrites"), scrivi::util::sha256Hex(folder).substr(0, 32) + ".json");
}

// The manuscript's order as a fingerprint: a structural edit that has landed changes it.
std::string orderMark(const std::string& root) {
    RangeIndexGuard guard{root};
    if (!guard.index) return {};
    std::string all;
    for (const auto& s : guard.index->scenesInOrder()) all += s.sceneID.value + "/" + s.chapterID.value + "\n";
    guard.keep();
    return WriteQueue::markOf(all);
}

struct KeptReplay {
    std::optional<scrivi::Error> error;                  // the project went away again: what is left stays kept
    std::vector<WriteQueue::KeptText> conflicts;
    int landed = 0;
};

KeptReplay replayKeptWrites(const std::string& root, const std::string& appSupport) {
    KeptReplay out;
    const std::string file = keptWritesFile(appSupport, root);
    std::error_code ec;
    if (!std::filesystem::exists(file, ec)) return out;
    static std::mutex one;   // two windows opening one project
    std::lock_guard<std::mutex> lock(one);
    auto& entry = scrivi::abi::projectLockEntry(root.c_str());
    if (entry.queue.keeping()) {   // closed, not quit: this process still holds the writes, and lands them itself
        entry.queue.retryNow();
        (void)entry.queue.waitFor(0, std::chrono::seconds(30));
        if (entry.queue.keeping()) return out;   // still gone: the open says so
    }
    const auto text = fileBytes(file);
    if (!text) return out;
    auto parsed = scrivi::util::parseJson(*text);
    if (!parsed.ok() || !parsed.value().isObject()) {   // never written over, never opened again
        std::filesystem::rename(file, file + ".damaged", ec);
        return out;
    }
    const auto& kept = parsed.value();
    for (std::size_t i = 0; i < kept.arraySize("conflicts"); ++i) {
        const auto c = kept.arrayItem("conflicts", i);
        out.conflicts.push_back({c.getString("sceneID"), c.getString("title"), c.getString("text")});
    }
    const std::string projectJson = join(root, "project.json");
    if (kept.arraySize("jobs") == 0 || !std::filesystem::exists(projectJson, ec)) return out;

    std::map<std::string, std::string> scenes;
    std::map<std::string, int64_t> files;
    std::vector<JsonDoc> jobs;
    for (std::size_t i = 0; i < kept.arraySize("scenes"); ++i) {
        const auto s = kept.arrayItem("scenes", i);
        scenes[s.getString("sceneID")] = s.getString("mark");
    }
    for (std::size_t i = 0; i < kept.arraySize("files"); ++i) {
        const auto f = kept.arrayItem("files", i);
        files[f.getString("path")] = f.getInt64("bytes");
    }
    for (std::size_t i = 0; i < kept.arraySize("jobs"); ++i) jobs.push_back(kept.arrayItem("jobs", i));

    // What is still to do from `next` on. Written only around a structural edit: a save or a history record that has landed is
    // recognised by its bytes, so replaying it again after a crash changes nothing.
    const auto store = [&](std::size_t next) {
        JsonDoc doc;
        for (std::size_t i = next; i < jobs.size(); ++i) doc.appendToArray("jobs", copyOf(jobs[i]));
        for (const auto& [id, mark] : scenes) {
            JsonDoc d;
            d.setString("sceneID", id);
            d.setString("mark", mark);
            doc.appendToArray("scenes", std::move(d));
        }
        for (const auto& [path, bytes] : files) {
            JsonDoc d;
            d.setString("path", path);
            d.setInt64("bytes", bytes);
            doc.appendToArray("files", std::move(d));
        }
        return WriteQueue::writeKept(file, std::move(doc), out.conflicts);
    };
    // Q9: stop here, overwrite nothing; the writing of this job and of every one behind it is the writer's to copy.
    const auto conflict = [&](std::size_t at) {
        for (std::size_t i = at; i < jobs.size(); ++i) {
            if (jobs[i].getString("kind") != "save" && jobs[i].getString("kind") != "structural") continue;
            const auto r = jobs[i].getSubDoc("request");
            const auto meta = [&](const std::string& path) {
                const auto t = path.empty() ? std::nullopt : fileBytes(join(root, path));
                auto d = scrivi::util::parseJson(t.value_or("{}"));
                return d.ok() ? d.value().getString("title") : std::string{};
            };
            if (r.getString("op") == "save") {
                std::erase_if(out.conflicts, [&](const auto& c) { return c.sceneID == r.getString("sceneID") && c.text == r.getString("markdown"); });
                out.conflicts.push_back({r.getString("sceneID"), meta(r.getString("metadataPath")), r.getString("markdown")});
            } else if (r.getString("op") == "paste") {
                const auto range = r.getSubDoc("range");
                for (std::size_t k = 0; k < range.arraySize("scenes"); ++k) {
                    const auto s = range.arrayItem("scenes", k);
                    if (!s.getString("text").empty()) out.conflicts.push_back({s.getString("sceneID"), s.getString("title"), s.getString("text")});
                }
            }
        }
    };
    const auto gone = [](const JsonDoc& outcome) {
        const int code = outcome.getSubDoc("error").getInt("code");
        return code == static_cast<int>(scrivi::ErrorCode::ioError) || code == static_cast<int>(scrivi::ErrorCode::permissionDenied);
    };
    const auto stopFor = [&](const JsonDoc& outcome) {
        out.error = scrivi::Error{scrivi::ErrorCode::ioError, "Your kept changes could not be saved yet: "
                                  + outcome.getSubDoc("error").getString("message"), {}, "keptWrites"};
    };

    bool history = true;   // false: the log was written elsewhere since, so the kept undo steps no longer follow from it
    for (std::size_t i = 0; i < jobs.size(); ++i) {
        const std::string kind = jobs[i].getString("kind");
        if (kind == "historyAppend" || kind == "historyState") {
            const std::string path = jobs[i].getString("path"), full = join(root, path), lines = jobs[i].getString("text");
            // The kept file is ours, but a path in it is still only ever one inside the project's history.
            if (!history || !path.starts_with("history/") || path.find("..") != std::string::npos) continue;
            std::lock_guard<std::mutex> disk(entry.disk);
            auto& fs = *abiServices().fileSystem;
            if (kind == "historyState") {
                if (!fs.atomicWriteTextFile(full, lines).ok()) { history = false; continue; }
                files[path] = static_cast<int64_t>(lines.size());
                continue;
            }
            const auto before = static_cast<std::size_t>(files[path]);
            const auto now = std::filesystem::exists(full, ec) ? fileBytes(full).value_or("") : std::string{};
            const std::string_view tail = now.size() >= before ? std::string_view(now).substr(before) : std::string_view{};
            if (now.size() < before || (!tail.starts_with(lines) && !std::string_view(lines).starts_with(tail))) { history = false; continue; }
            if (tail.size() < lines.size() && !fs.appendTextFile(full, lines.substr(tail.size())).ok()) { history = false; continue; }
            files[path] = static_cast<int64_t>(before + lines.size());
            continue;
        }
        const auto request = jobs[i].getSubDoc("request");
        if (request.getString("op") == "forgetTrunkIndex") {
            std::filesystem::remove(std::filesystem::path(root) / ".scrivi-cache" / "trunk-index.bin", ec);
            continue;
        }
        if (kind == "save") {
            const std::string id = request.getString("sceneID"), content = join(root, request.getString("contentPath"));
            const auto now = fileBytes(content);
            if (!now && !std::filesystem::exists(projectJson, ec)) {
                JsonDoc lost;
                stopFor(lost);
                (void)store(i);
                return out;
            }
            const std::string mark = now ? WriteQueue::markOf(*now) : std::string{}, wanted = WriteQueue::markOf(request.getString("markdown"));
            if (!now || (mark != wanted && mark != scenes[id])) { conflict(i); break; }
            if (mark != wanted) {
                const auto outcome = runWriteRequest(root, appSupport, request);
                if (!outcome.getBool("ok")) {
                    if (gone(outcome)) { stopFor(outcome); return out; }   // the file still holds this job and all behind it
                    conflict(i);
                    break;
                }
            }
            scenes[id] = wanted;
            ++out.landed;
            continue;
        }
        // A structural edit: what it touches is as it was, and it has not landed already (a quit halfway through).
        const std::string order = orderMark(root);
        if (jobs[i].contains("order") && jobs[i].getString("order") != order) continue;   // it had landed
        bool same = true;
        const auto check = [&](const std::string& id) {
            if (id.empty()) return;
            const auto r = scrivi_read_scene_texts(root.c_str(), ("[\"" + id + "\"]").c_str());   // notes its mark
            scrivi_free(r);
            same = same && !scenes[id].empty() && entry.queue.sceneMark(id) == scenes[id];
        };
        if (request.getString("op") == "paste") {
            check(request.getString("caretSceneID"));
        } else {
            const auto range = request.getSubDoc("range");
            for (std::size_t k = 0; k < range.arraySize("scenes"); ++k) check(range.arrayItem("scenes", k).getString("sceneID"));
            check(range.getSubDoc("join").getString("sceneID"));
        }
        if (!same) { conflict(i); break; }
        jobs[i].setString("order", order);
        if (auto r = store(i); !r.ok()) { out.error = r.error(); return out; }
        entry.queue.clearSceneMarks();
        const auto outcome = runWriteRequest(root, appSupport, request);
        if (!outcome.getBool("ok")) {
            if (gone(outcome)) { stopFor(outcome); return out; }
            conflict(i);
            break;
        }
        ++out.landed;
        const auto removed = outcome.getSubDoc("result").getSubDoc("delta").getStringArray("removedSceneIDs");
        for (std::size_t k = jobs.size(); k-- > i + 1;) {
            const std::string id = jobs[k].getSubDoc("request").getString("sceneID");
            if (jobs[k].getString("kind") != "save") continue;
            if (std::ranges::find(removed, id) != removed.end()) { jobs.erase(jobs.begin() + static_cast<std::ptrdiff_t>(k)); continue; }
            if (const auto mark = entry.queue.sceneMark(id); !mark.empty()) scenes[id] = mark;
        }
        if (auto r = store(i + 1); !r.ok()) { out.error = r.error(); return out; }
    }
    jobs.clear();
    if (auto r = store(0); !r.ok()) out.error = r.error();   // only the conflicts are left, or nothing: the file goes
    return out;
}

}  // namespace
}  // extern "C++"

const char* scrivi_keep_held_writes(const char* projectRootPath, const char* appSupportRoot) {
    SCRIVI_PROJECT_UNLOCKED(projectRootPath);
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(projectRootPath, "projectRootPath");
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    const std::string root = S(projectRootPath);
    auto r = scrivi::abi::projectLockEntry(projectRootPath).queue.keepIn(keptWritesFile(S(appSupportRoot), root), root);
    if (!r.ok()) return heap(errorEnvelope(r.error()));
    scrivi::util::JsonDoc doc;
    doc.setInt64("kept", r.value());
    return heap(okEnvelope(std::move(doc)));
  });
}

const char* scrivi_restore_kept_writes(const char* projectRootPath, const char* appSupportRoot) {
    SCRIVI_PROJECT_UNLOCKED(projectRootPath);
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(projectRootPath, "projectRootPath");
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    const auto r = replayKeptWrites(S(projectRootPath), S(appSupportRoot));
    if (r.error) return heap(errorEnvelope(*r.error));
    scrivi::util::JsonDoc doc;
    doc.setInt("landed", r.landed);
    for (const auto& c : r.conflicts) {
        scrivi::util::JsonDoc d;
        d.setString("sceneID", c.sceneID);
        d.setString("title", c.title);
        d.setString("text", c.text);
        doc.appendToArray("conflicts", std::move(d));
    }
    return heap(okEnvelope(std::move(doc)));
  });
}

const char* scrivi_forget_kept_conflicts(const char* projectRootPath, const char* appSupportRoot) {
    SCRIVI_PROJECT_UNLOCKED(projectRootPath);
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(projectRootPath, "projectRootPath");
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    auto& queue = scrivi::abi::projectLockEntry(projectRootPath).queue;
    queue.forgetKeptConflicts();
    if (!queue.keeping()) {   // after a replay the file holds conflicts alone
        std::error_code ec;
        std::filesystem::remove(keptWritesFile(S(appSupportRoot), S(projectRootPath)), ec);
    }
    scrivi::util::JsonDoc doc;
    doc.setBool("forgotten", true);
    return heap(okEnvelope(std::move(doc)));
  });
}

// ===== EP-065 S1 (SP-294, T-0900): the Trunk World — passages set aside, copies, retained discoveries ==========================
// Q3: one `.inkwynworld` in the app-support folder, beside the Arcade's, reached by these endpoints alone. An entry is
// `trunk-entries/<id>.json`; its History `history/<id>.jsonl` (the Arcade's appendHistory). Q4: `text` for setAside and copy,
// none for retained — that one is read from the work's history when shown. A removed entry waits in `removed/<id>.json`.

static std::mutex& trunkMutex() { static std::mutex m; return m; }

extern "C++" {
namespace {

std::string trunkPkg(const std::string& appSupportRoot) { return join(appSupportRoot, "Trunk.inkwynworld"); }

// Caller holds trunkMutex. Finds or creates the Trunk World (AC2).
scrivi::Result<scrivi::worlds::WorldRecord> trunkWorld(const std::string& appSupportRoot) {
    using R = scrivi::Result<scrivi::worlds::WorldRecord>;
    auto svc = abiServices();
    const auto pkg = trunkPkg(appSupportRoot);
    const auto worldJson = scrivi::worlds::WorldStore::worldJsonPath(pkg);
    auto there = svc.fileSystem->exists(worldJson);
    if (!there.ok()) return R::failure(there.error());
    if (!there.value()) {
        if (auto r = svc.fileSystem->createDirectories(appSupportRoot); !r.ok()) return R::failure(r.error());
        return scrivi::worlds::WorldStore{svc}.createWorld("", pkg, "Trunk", "");
    }
    auto text = svc.fileSystem->readTextFile(worldJson);
    if (!text.ok()) return R::failure(text.error());
    auto w = scrivi::schemas::parseWorld(text.value());
    if (!w.ok()) return R::failure(scrivi::util::inFile(w.error(), worldJson));
    return w;
}

std::string trunkEntryPath(const std::string& pkg, const std::string& id) {
    return join(join(pkg, std::string(scrivi::objectKindSubdir(scrivi::ObjectKind::trunkEntry))), id + ".json");
}

// An entry as the endpoints return it: `entryID`, never the schema tag; its cut is `trunk_cuts`' to tell.
JsonDoc trunkEntryView(const JsonDoc& stored) {
    JsonDoc e = copyOf(stored);
    e.erase("schema");
    e.erase("cut");
    e.setString("entryID", stored.getString("objectID"));
    return e;
}

// Where a work's package is, as a cut remembers it (SP-306 Q5). Never canonicalised, as in ProjectLock: that would ask a share.
std::string packagePlace(const std::string& packagePath) {
    auto s = std::filesystem::path(packagePath).lexically_normal().generic_string();
    while (s.size() > 1 && s.back() == '/') s.pop_back();
    return s;
}

// Q4: the admitted entry, validated, or why not.
scrivi::Result<JsonDoc> trunkEntryFrom(const JsonDoc& in) {
    using R = scrivi::Result<JsonDoc>;
    const auto bad = [](std::string m) { return R::failure({.code = scrivi::ErrorCode::invalidArgument, .message = std::move(m)}); };
    const std::string mode = in.getString("mode");
    if (mode != "setAside" && mode != "copy" && mode != "retained") return bad("mode is setAside, copy or retained");
    for (const char* f : {"projectID", "eventID", "sceneID"}) {
        if (in.getString(f).empty()) return bad(std::string("an entry needs its ") + f);
    }
    if (in.getInt64("offsetUtf8", -1) < 0 || in.getInt64("length", -1) < 0) return bad("an entry needs offsetUtf8 and length, not negative");
    // [SP-298] Q2: a passage across scenes names every scene's span, in reading order; the first is the entry's own.
    if (in.contains("scenes")) {
        const auto n = in.arraySize("scenes");
        if (n < 2) return bad("scenes lists two or more spans");
        std::unordered_set<std::string> seen;
        for (std::size_t i = 0; i < n; ++i) {
            const auto s = in.arrayItem("scenes", i);
            if (s.getString("sceneID").empty() || s.getInt64("offsetUtf8", -1) < 0 || s.getInt64("length", -1) < 0)
                return bad("each of scenes needs sceneID, offsetUtf8 and length, not negative");
            if (!seen.insert(s.getString("sceneID")).second) return bad("scenes names a scene twice");
        }
        const auto first = in.arrayItem("scenes", 0);
        if (first.getString("sceneID") != in.getString("sceneID") || first.getInt64("offsetUtf8") != in.getInt64("offsetUtf8")
            || first.getInt64("length") != in.getInt64("length"))
            return bad("scenes begins with the entry's own sceneID, offsetUtf8 and length");
    }
    const bool hasText = in.contains("text");
    if (mode == "retained" && hasText) return bad("a retained discovery keeps its provenance, not a copy of its text");
    if (mode != "retained" && in.getString("text").empty()) return bad("a passage set aside or copied needs its text");
    JsonDoc e;
    e.setString("mode", mode);
    JsonDoc from;
    for (const char* f : {"projectID", "workTitle", "eventID", "sceneID"}) from.setString(f, in.getString(f));
    // [SP-298] finding 1: where in the work, as titled when it was admitted (kept only when given).
    for (const char* f : {"chapterTitle", "sceneTitle"}) {
        if (const auto t = in.getString(f); !t.empty()) from.setString(f, t);
    }
    from.setInt64("offsetUtf8", in.getInt64("offsetUtf8"));
    from.setInt64("length", in.getInt64("length"));
    if (in.contains("scenes")) {
        for (std::size_t i = 0, n = in.arraySize("scenes"); i < n; ++i) {
            const auto s = in.arrayItem("scenes", i);
            JsonDoc span;
            span.setString("sceneID", s.getString("sceneID"));
            span.setInt64("offsetUtf8", s.getInt64("offsetUtf8"));
            span.setInt64("length", s.getInt64("length"));
            from.appendToArray("scenes", std::move(span));
        }
    }
    e.setSubDoc("provenance", std::move(from));
    if (hasText) e.setString("text", in.getString("text"));
    if (const auto note = in.getString("note"); !note.empty()) e.setString("note", note);
    return R::success(std::move(e));
}

// The entry's name in a World view: the start of its text, else its work's title.
std::string trunkEntryName(const JsonDoc& e) {
    std::string name = e.getString("text");
    if (name.empty()) name = e.getSubDoc("provenance").getString("workTitle");
    if (name.empty()) name = "Discovery";
    if (const auto nl = name.find('\n'); nl != std::string::npos) name.resize(nl);
    if (name.size() > 60) {
        std::size_t cut = 60;
        while (cut > 0 && (static_cast<unsigned char>(name[cut]) & 0xC0) == 0x80) --cut;   // never inside a UTF-8 character
        name = name.substr(0, cut) + "…";
    }
    return name;
}

#define SCRIVI_TRUNK_WORLD(world, appSupportRoot)                                    \
    auto world = trunkWorld(S(appSupportRoot));                                      \
    if (!world.ok()) return heap(errorEnvelope(world.error()));                      \
    const std::string pkg = trunkPkg(S(appSupportRoot))

const char* notTrunkEntryID() { return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "not a Trunk entry's ID")); }

}  // namespace
}  // extern "C++"

const char* scrivi_trunk_admit(const char* appSupportRoot, const char* entryJSON) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    auto parsed = scrivi::util::parseJson(S(entryJSON));
    if (!parsed.ok() || !parsed.value().isObject()) return parsedObjectError("entryJSON");
    auto e = trunkEntryFrom(parsed.value());
    if (!e.ok()) return heap(errorEnvelope(e.error()));
    std::lock_guard lock(trunkMutex());
    SCRIVI_TRUNK_WORLD(world, appSupportRoot);
    auto svc = abiServices();
    const std::string id = "trunkEntry_" + newSuffix();
    const std::string now = svc.clock->nowUTC();
    JsonDoc& entry = e.value();
    stampObject(entry, scrivi::ObjectKind::trunkEntry, id, trunkEntryName(entry), world.value().worldID, now, now);
    const auto path = trunkEntryPath(pkg, id);
    if (auto r = svc.fileSystem->createDirectories(scrivi::util::parent(path)); !r.ok()) return heap(errorEnvelope(r.error()));
    if (auto r = svc.fileSystem->atomicWriteTextFile(path, entry.dump(2)); !r.ok()) return heap(errorEnvelope(r.error()));
    (void)indexObject(pkg, scrivi::ObjectKind::trunkEntry, entry);
    JsonDoc changes;
    changes.setString("mode", entry.getString("mode"));
    (void)appendHistory(pkg, id, "create", std::move(changes));
    JsonDoc inverse;
    inverse.setString("op", "remove");
    inverse.setString("entryID", id);
    JsonDoc out;
    out.setSubDoc("entry", trunkEntryView(entry));
    out.setSubDoc("inverse", std::move(inverse));
    return heap(okEnvelope(std::move(out)));
  });
}

const char* scrivi_trunk_list(const char* appSupportRoot) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    std::lock_guard lock(trunkMutex());
    SCRIVI_TRUNK_WORLD(world, appSupportRoot);
    JsonDoc out;
    out.copyMember("entries", scrivi::util::parseJson(R"({"a":[]})").value(), "a");
    for (const auto& e : readArcadeObjects(pkg, scrivi::ObjectKind::trunkEntry, "createdAt")) out.appendToArray("entries", trunkEntryView(e));
    return heap(okEnvelope(std::move(out)));
  });
}

const char* scrivi_trunk_get(const char* appSupportRoot, const char* entryID) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    const std::string id = S(entryID);
    if (!safeArcadeID(id, "trunkEntry_")) return notTrunkEntryID();
    std::lock_guard lock(trunkMutex());
    SCRIVI_TRUNK_WORLD(world, appSupportRoot);
    auto e = readJsonFile(trunkEntryPath(pkg, id));
    if (!e.ok()) return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "no Trunk entry with that ID: " + id));
    JsonDoc out;
    out.setSubDoc("entry", trunkEntryView(e.value()));
    return heap(okEnvelope(std::move(out)));
  });
}

const char* scrivi_trunk_remove(const char* appSupportRoot, const char* entryID) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    const std::string id = S(entryID);
    if (!safeArcadeID(id, "trunkEntry_")) return notTrunkEntryID();
    std::lock_guard lock(trunkMutex());
    SCRIVI_TRUNK_WORLD(world, appSupportRoot);
    auto svc = abiServices();
    const auto from = trunkEntryPath(pkg, id);
    if (auto there = svc.fileSystem->exists(from); !there.ok() || !there.value())
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "no Trunk entry with that ID: " + id));
    const auto removed = join(pkg, "removed");
    if (auto r = svc.fileSystem->createDirectories(removed); !r.ok()) return heap(errorEnvelope(r.error()));
    if (auto r = svc.fileSystem->renamePath(from, join(removed, id + ".json")); !r.ok()) return heap(errorEnvelope(r.error()));
    (void)scrivi::objects::ObjectIndex{svc}.eraseWorld(pkg, scrivi::ObjectID{id});
    (void)appendHistory(pkg, id, "remove", JsonDoc{});
    JsonDoc inverse;
    inverse.setString("op", "restore");
    inverse.setString("entryID", id);
    JsonDoc out;
    out.setSubDoc("inverse", std::move(inverse));
    return heap(okEnvelope(std::move(out)));
  });
}

const char* scrivi_trunk_restore(const char* appSupportRoot, const char* entryID) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    const std::string id = S(entryID);
    if (!safeArcadeID(id, "trunkEntry_")) return notTrunkEntryID();
    std::lock_guard lock(trunkMutex());
    SCRIVI_TRUNK_WORLD(world, appSupportRoot);
    auto svc = abiServices();
    const auto parked = join(join(pkg, "removed"), id + ".json");
    if (auto there = svc.fileSystem->exists(parked); !there.ok() || !there.value())
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "no removed Trunk entry with that ID: " + id));
    const auto to = trunkEntryPath(pkg, id);
    if (auto r = svc.fileSystem->createDirectories(scrivi::util::parent(to)); !r.ok()) return heap(errorEnvelope(r.error()));
    if (auto r = svc.fileSystem->renamePath(parked, to); !r.ok()) return heap(errorEnvelope(r.error()));
    auto e = readJsonFile(to);
    if (!e.ok()) return heap(errorEnvelope(e.error()));
    (void)indexObject(pkg, scrivi::ObjectKind::trunkEntry, e.value());
    (void)appendHistory(pkg, id, "restore", JsonDoc{});
    JsonDoc inverse;
    inverse.setString("op", "remove");
    inverse.setString("entryID", id);
    JsonDoc out;
    out.setSubDoc("entry", trunkEntryView(e.value()));
    out.setSubDoc("inverse", std::move(inverse));
    return heap(okEnvelope(std::move(out)));
  });
}

const char* scrivi_trunk_note_cut(const char* appSupportRoot, const char* entryID, const char* cutJSON) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    const std::string id = S(entryID);
    if (!safeArcadeID(id, "trunkEntry_")) return notTrunkEntryID();
    auto parsed = scrivi::util::parseJson(S(cutJSON));
    if (!parsed.ok() || !parsed.value().isObject()) return parsedObjectError("cutJSON");
    JsonDoc cut;
    for (const char* f : {"beforeEventID", "cutEventID", "projectRoot"}) {
        const auto v = parsed.value().getString(f);
        if (v.empty()) return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, std::string("a cut needs its ") + f));
        cut.setString(f, v);
    }
    if (cut.getString("beforeEventID") == cut.getString("cutEventID"))
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "a cut is an event of its own"));
    cut.setString("projectRoot", packagePlace(cut.getString("projectRoot")));
    std::lock_guard lock(trunkMutex());
    SCRIVI_TRUNK_WORLD(world, appSupportRoot);
    // In the Trunk, or already out again: an undo may come before this.
    for (const auto& path : {trunkEntryPath(pkg, id), join(join(pkg, "removed"), id + ".json")}) {
        auto e = readJsonFile(path);
        if (!e.ok()) continue;
        if (e.value().getString("mode") != "setAside")
            return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "only a passage set aside has a cut"));
        e.value().setSubDoc("cut", std::move(cut));
        if (auto r = abiServices().fileSystem->atomicWriteTextFile(path, e.value().dump(2)); !r.ok()) return heap(errorEnvelope(r.error()));
        return heap(okEnvelope(JsonDoc{}));
    }
    return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "no Trunk entry with that ID: " + id));
  });
}

const char* scrivi_trunk_cuts(const char* appSupportRoot, const char* projectID, const char* packagePath) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    SCRIVI_REQUIRE_PATH(packagePath, "packagePath");
    const std::string work = S(projectID), place = packagePlace(S(packagePath)), pkg = trunkPkg(S(appSupportRoot));
    JsonDoc out;
    out.copyMember("cuts", scrivi::util::parseJson(R"({"a":[]})").value(), "a");
    std::lock_guard lock(trunkMutex());
    auto svc = abiServices();
    const auto entries = scrivi::util::parent(trunkEntryPath(pkg, "x"));
    for (const auto& dir : {entries, join(pkg, "removed")}) {
        auto there = svc.fileSystem->exists(dir);
        if (!there.ok()) return heap(errorEnvelope(there.error()));
        if (!there.value()) continue;
        auto files = svc.fileSystem->listDirectory(dir);
        if (!files.ok()) return heap(errorEnvelope(files.error()));
        for (const auto& f : files.value()) {
            if (scrivi::util::extension(f) != ".json") continue;
            const auto e = readJsonFile(f);   // an unreadable one is skipped, as in trunk_list
            if (!e.ok() || !e.value().contains("cut") || e.value().getString("schema") != scrivi::schemas::objectSchemaTag(scrivi::ObjectKind::trunkEntry)) continue;
            const auto cut = e.value().getSubDoc("cut");
            if (e.value().getSubDoc("provenance").getString("projectID") != work || cut.getString("projectRoot") != place) continue;
            JsonDoc c;
            c.setString("entryID", e.value().getString("objectID"));
            c.setString("beforeEventID", cut.getString("beforeEventID"));
            c.setString("cutEventID", cut.getString("cutEventID"));
            c.setBool("inTrunk", dir == entries);
            out.appendToArray("cuts", std::move(c));
        }
    }
    return heap(okEnvelope(std::move(out)));
  });
}

const char* scrivi_trunk_history(const char* appSupportRoot, const char* entryID) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    const std::string id = S(entryID);
    if (!safeArcadeID(id, "trunkEntry_")) return notTrunkEntryID();
    std::lock_guard lock(trunkMutex());
    SCRIVI_TRUNK_WORLD(world, appSupportRoot);
    JsonDoc out;
    out.copyMember("entries", scrivi::util::parseJson(R"({"a":[]})").value(), "a");
    if (auto text = abiServices().fileSystem->readTextFile(join(join(pkg, "history"), id + ".jsonl")); text.ok()) {
        std::istringstream lines(text.value());
        for (std::string line; std::getline(lines, line);) {
            if (auto entry = scrivi::util::parseJson(line); entry.ok()) out.appendToArray("entries", std::move(entry.value()));
        }
    }
    return heap(okEnvelope(std::move(out)));
  });
}



// ── EP-065 S2 (SP-295): the Trunk's search — the grammar, a work's whole history, the Trunk World's entries ──────────────
extern "C++" {
namespace {

JsonDoc queryErrorDoc(const scrivi::trunk::QueryError& e) {
    JsonDoc d;
    d.setString("message", e.message);
    d.setInt64("offsetUtf8", static_cast<int64_t>(e.offsetUtf8));
    d.setInt64("column", static_cast<int64_t>(e.column));
    return d;
}

JsonDoc queryTreeDoc(const scrivi::trunk::QueryNode& n) {
    using K = scrivi::trunk::QueryNode::Kind;
    JsonDoc d;
    d.setString("kind", n.kind == K::word ? "word" : n.kind == K::phrase ? "phrase" : n.kind == K::all ? "and" : n.kind == K::any ? "or" : "not");
    if (n.kind == K::word || n.kind == K::phrase) {
        std::u32string t;
        for (char32_t c : n.text) t += c == scrivi::trunk::kAnyOne ? U'?' : c == scrivi::trunk::kAnyRun ? U'*' : c;
        d.setString("text", scrivi::trunk::encodeUtf8(t));
        if (n.kind == K::word) d.setBool("wildcard", scrivi::trunk::hasWildcard(n.text));
    }
    d.setInt64("offsetUtf8", static_cast<int64_t>(n.offsetUtf8));
    for (const auto& k : n.kids) d.appendToArray("terms", queryTreeDoc(k));
    return d;
}

// {query, matchCase?, offset?, limit? (1–500, default 50)}; nullopt and an error envelope when it is not that.
std::optional<scrivi::trunk::SearchRequest> searchRequestFrom(const char* queryJSON, const char*& refused) {
    auto in = scrivi::util::parseJson(S(queryJSON));
    if (!in.ok() || !in.value().isObject() || !in.value().contains("query")) {
        refused = heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "queryJSON must be an object with a \"query\" string"));
        return std::nullopt;
    }
    const auto& d = in.value();
    scrivi::trunk::SearchRequest r;
    r.query = d.getString("query");
    r.matchCase = d.getBool("matchCase");
    r.goneOnly = d.getBool("goneOnly");
    if (d.contains("scenes")) {   // [SP-297] Q6
        const auto ids = d.getStringArray("scenes");
        r.scenes.emplace(ids.begin(), ids.end());
    }
    const int64_t offset = d.getInt64("offset", 0), limit = d.getInt64("limit", 50);
    if (offset < 0 || limit < 1 || limit > 500) {
        refused = heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "offset must be 0 or more; limit from 1 to 500"));
        return std::nullopt;
    }
    r.offset = static_cast<std::size_t>(offset);
    r.limit = static_cast<std::size_t>(limit);
    return r;
}

std::string trunkIndexPath(const std::string& root) { return join(join(root, ".scrivi-cache"), "trunk-index.bin"); }

// The work's index brought up to its whole history (Sprint Q3) and written back when it was built. Called holding the
// history registry's lock, then wholeHistoryMutex() (the order close and delete take them); `regLock` is let go as soon
// as the open history has been read, so a search never holds up typing.
ReadyIndex& readyIndex(const std::string& root, HistoryRegistry& reg, std::unique_lock<std::mutex>& regLock) {
    ReadyIndex& r = lastIndex();
    if (r.root != root && r.unsaved) saveIndex(r);   // another work's catch-up, before it is let go
    std::vector<std::string> events;
    std::optional<scrivi::trunk::WordIndex> loaded;
    if (r.root == root && r.tree) {
        // SP-295 second pass: an edit since the last search comes from the open history in memory, never from the files.
        const auto firstNew = static_cast<std::uint32_t>(r.tree->ids.size());
        if (auto it = reg.byRoot.find(root); it != reg.byRoot.end()) {
            if (r.tree->addFrom(it->second->service())) {
                regLock.unlock();
                bool changed = false;
                r.index = scrivi::trunk::WordIndex::extend(std::move(r.index), *r.tree, firstNew, r.rebuilt, changed);
                r.caughtUp = changed && !r.rebuilt;
                r.unsaved = r.unsaved || r.caughtUp;
                if (r.rebuilt) saveIndex(r);
                return r;
            }
            r.tree->ids.resize(firstNew);   // what the index is numbered by; the files decide the rest
        }
        events = std::move(r.tree->ids);
        loaded = std::move(r.index);
    }
    regLock.unlock();
    scrivi::abi::projectLockEntry(root.c_str()).queue.waitFor(0, std::chrono::milliseconds(-1));
    std::string files = historyFiles(root);
    if (r.root == root && r.tree && files == r.files) {   // a closed work, unchanged since its last search
        r.tree->ids = std::move(events);
        r.index = std::move(*loaded);
        r.rebuilt = r.caughtUp = false;
        return r;
    }
    if (!loaded) {
        if (auto bytes = singleton().fileSystem.readTextFile(trunkIndexPath(root)); bytes.ok()) {
            loaded = scrivi::trunk::WordIndex::deserialize(bytes.value(), events);
        }
    }
    r.root.clear();   // until this works out
    {   // the full history is read, copied as the Trunk needs it, and let go
        const auto whole = scrivi::history::HistoryStore::loadWhole(historyDirFor(root), &singleton().fileSystem);
        r.tree = std::make_unique<scrivi::trunk::TreeView>(*whole.service);
    }
    bool changed = false;
    r.index = scrivi::trunk::WordIndex::catchUp(std::move(loaded), events, *r.tree, r.rebuilt, changed);
    r.caughtUp = changed && !r.rebuilt;
    r.root = root;
    wordLists()[root] = {files, r.index.words, r.index.exacts, r.index.wordAt, r.index.exactAt};
    r.files = std::move(files);
    r.unsaved = r.unsaved || r.caughtUp;
    if (r.rebuilt) saveIndex(r);   // a full build is worth keeping at once; a catch-up waits for the close
    return r;
}

}  // namespace
}  // extern "C++"

const char* scrivi_trunk_parse_query(const char* queryJSON) {
  return guarded([&]() -> const char* {
    const char* refused = nullptr;
    auto req = searchRequestFrom(queryJSON, refused);
    if (!req) return refused;
    const auto p = scrivi::trunk::parseQuery(req->query);
    JsonDoc out;
    out.setBool("valid", p.ok);
    if (p.ok) out.setSubDoc("tree", queryTreeDoc(p.root));
    else out.setSubDoc("error", queryErrorDoc(p.error));
    return heap(okEnvelope(std::move(out)));
  });
}

// I-0443: a work whose package is not there now is an error, not a work with nothing in it.
static const char* packageGone(const std::string& root) {
    std::error_code ec;
    if (std::filesystem::is_directory(root, ec)) return nullptr;
    return heap(errorEnvelope(scrivi::ErrorCode::ioError, "the project is not available: " + root));
}

const char* scrivi_trunk_search_work(const char* projectRootPath, const char* queryJSON) {
    SCRIVI_PROJECT_READ(projectRootPath);
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(projectRootPath, "projectRootPath");
    const char* refused = nullptr;
    auto req = searchRequestFrom(queryJSON, refused);
    if (!req) return refused;
    const std::string root = S(projectRootPath);
    if (const char* gone = packageGone(root)) return gone;
    std::map<std::string, scrivi::trunk::SceneInfo> manuscript;
    if (const auto scenes = keptOrder(root); scenes.ok()) {
        for (const auto& sc : scenes.value()) manuscript[sc.sceneID.value] = {sc.title, sc.chapterTitle};
    }
    auto& reg = historyRegistry();
    std::unique_lock<std::mutex> regLock(reg.mutex);
    std::lock_guard<std::mutex> lock(wholeHistoryMutex());
    // [SP-296] Q1(b): a closed work whose words cannot satisfy the query, unchanged since they were read, is skipped.
    if (auto w = wordLists().find(root); w != wordLists().end() && !reg.byRoot.contains(root)) {
        const auto parsed = scrivi::trunk::parseQuery(req->query);
        const bool mc = req->matchCase;
        if (parsed.ok && !scrivi::trunk::couldMatch(parsed.root, mc ? w->second.exacts : w->second.words,
                                                    mc ? w->second.exactAt : w->second.wordAt, mc) &&
            historyFiles(root) == w->second.files) {
            JsonDoc out;
            JsonDoc idx;
            idx.setBool("rebuilt", false);
            idx.setBool("caughtUp", false);
            out.setSubDoc("index", std::move(idx));
            out.setBool("skipped", true);
            out.setInt64("total", 0);
            out.copyMember("results", scrivi::util::parseJson(R"({"a":[]})").value(), "a");
            return heap(okEnvelope(std::move(out)));
        }
    }
    auto& ready = readyIndex(root, reg, regLock);   // a search sees every event recorded until now
    const auto found = scrivi::trunk::search(*ready.tree, ready.index, manuscript, *req);
    JsonDoc out;
    JsonDoc idx;
    idx.setBool("rebuilt", ready.rebuilt);
    idx.setBool("caughtUp", ready.caughtUp);
    out.setSubDoc("index", std::move(idx));
    if (!found.ok) {
        out.setSubDoc("error", queryErrorDoc(found.error));
        return heap(okEnvelope(std::move(out)));
    }
    out.setInt64("total", static_cast<int64_t>(found.total));
    out.copyMember("results", scrivi::util::parseJson(R"({"a":[]})").value(), "a");
    for (const auto& r : found.results) {
        JsonDoc d;
        d.setString("sceneID", r.sceneID);
        d.setBool("inManuscript", r.inManuscript);
        if (r.inManuscript) { d.setString("sceneTitle", r.sceneTitle); d.setString("chapterTitle", r.chapterTitle); }
        JsonDoc passage;
        passage.setString("eventID", r.passageEventID);
        passage.setInt64("change", r.passageHunk);
        passage.setInt64("offsetUtf8", r.passageOffset);
        passage.setString("writtenAt", r.writtenAt);
        d.setSubDoc("passage", std::move(passage));
        JsonDoc match;
        match.setString("eventID", r.shownAtEventID);
        match.setString("at", r.shownAt);
        match.setInt64("startUtf8", static_cast<int64_t>(r.startUtf8));
        match.setInt64("endUtf8", static_cast<int64_t>(r.endUtf8));
        match.setString("before", r.before);
        match.setString("text", r.text);
        match.setString("after", r.after);
        d.setSubDoc("match", std::move(match));
        JsonDoc occ;
        occ.setInt64("events", static_cast<int64_t>(r.occurrences));
        occ.setString("firstEventID", r.firstEventID);
        occ.setString("firstAt", r.firstAt);
        occ.setString("lastEventID", r.lastEventID);
        occ.setString("lastAt", r.lastAt);
        occ.setBool("inCurrentText", r.inCurrentText);
        for (const auto& b : r.branches) occ.appendStringToArray("branches", b);
        d.setSubDoc("occurrences", std::move(occ));
        out.appendToArray("results", std::move(d));
    }
    return heap(okEnvelope(std::move(out)));
  });
}

const char* scrivi_trunk_search_entries(const char* appSupportRoot, const char* queryJSON) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    const char* refused = nullptr;
    auto req = searchRequestFrom(queryJSON, refused);
    if (!req) return refused;
    std::lock_guard lock(trunkMutex());
    SCRIVI_TRUNK_WORLD(world, appSupportRoot);
    auto stored = readArcadeObjects(pkg, scrivi::ObjectKind::trunkEntry, "createdAt");
    std::vector<const JsonDoc*> entries;
    std::vector<std::string> texts;
    for (const auto& e : stored) {
        if (!e.contains("text")) continue;   // a retained discovery is found in its work's history
        if (req->scenes) {   // [SP-297] Q6; [SP-298] Q9: any of its scenes
            const auto from = e.getSubDoc("provenance");
            bool in = req->scenes->contains(from.getString("sceneID"));
            for (std::size_t i = 0, n = from.arraySize("scenes"); !in && i < n; ++i)
                in = req->scenes->contains(from.arrayItem("scenes", i).getString("sceneID"));
            if (!in) continue;
        }
        texts.push_back(e.getString("text"));
        entries.push_back(&e);
    }
    std::vector<scrivi::trunk::TextMatch> matches;
    const auto found = scrivi::trunk::searchTexts(texts, *req, matches);
    JsonDoc out;
    if (!found.ok) {
        out.setSubDoc("error", queryErrorDoc(found.error));
        return heap(okEnvelope(std::move(out)));
    }
    out.setInt64("total", static_cast<int64_t>(matches.size()));
    out.copyMember("results", scrivi::util::parseJson(R"({"a":[]})").value(), "a");
    for (std::size_t i = req->offset; i < matches.size() && i < req->offset + req->limit; ++i) {
        const auto& m = matches[i];
        JsonDoc d;
        d.setSubDoc("entry", trunkEntryView(*entries[m.index]));
        d.setInt64("startUtf8", static_cast<int64_t>(m.startUtf8));
        d.setInt64("endUtf8", static_cast<int64_t>(m.endUtf8));
        out.appendToArray("results", std::move(d));
    }
    return heap(okEnvelope(std::move(out)));
  });
}

// [SP-297] T-0911 (Sprint Q1, Q2, Q8): what Discovery weighs a work by. See scrivi.h.
const char* scrivi_trunk_work_profile(const char* projectRootPath) {
    SCRIVI_PROJECT_READ(projectRootPath);
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(projectRootPath, "projectRootPath");
    const std::string root = S(projectRootPath);
    if (const char* gone = packageGone(root)) return gone;
    auto& reg = historyRegistry();
    std::unique_lock<std::mutex> regLock(reg.mutex);
    std::lock_guard<std::mutex> lock(wholeHistoryMutex());
    // Q8: asked again whenever the Trunk is shown, so an unchanged closed work answers from memory. The stamp is its history
    // files and its edge log. shortcut: a World object renamed in its World keeps its old name here until the work changes.
    static std::map<std::string, std::pair<std::string, std::string>> cache;   // root → (stamp, result)
    std::string stamp;
    if (!reg.byRoot.contains(root)) {
        std::error_code ec;
        const std::filesystem::path log = scrivi::objects::RelationshipStore::logPath(root);
        stamp = historyFiles(root) + "|" + std::to_string(std::filesystem::exists(log, ec) ? std::filesystem::file_size(log, ec) : 0) + "|" +
                std::to_string(static_cast<long long>(std::filesystem::last_write_time(log, ec).time_since_epoch().count()));
        if (auto it = cache.find(root); it != cache.end() && it->second.first == stamp) {
            return heap(okEnvelope(std::move(scrivi::util::parseJson(it->second.second).value())));
        }
    }
    JsonDoc out;
    out.copyMember("objects", scrivi::util::parseJson(R"({"a":[]})").value(), "a");
    {   // Q1: World objects tied to the work's scenes by an edge — by ID; an object-to-object edge is not followed.
        auto svc = abiServices();
        auto edges = scrivi::objects::RelationshipStore{svc}.load(root);
        if (!edges.ok()) return heap(errorEnvelope(edges.error()));
        scrivi::objects::EndpointResolver resolver{svc};
        scrivi::worlds::WorldStore::BindingCache cache;
        std::unordered_map<std::string, scrivi::objects::ResolvedEndpoint> seen;
        auto resolve = [&](const std::string& id) -> const scrivi::objects::ResolvedEndpoint& {
            auto it = seen.find(id);
            if (it == seen.end()) it = seen.emplace(id, resolver.resolve(root, id, &cache)).first;
            return it->second;
        };
        std::map<std::string, std::set<std::string>> scenesOf;
        for (const auto& e : edges.value()) {
            const auto& a = resolve(e.fromID);
            const auto& b = resolve(e.toID);
            const auto& [object, objectID, sceneID] = a.isScene ? std::tie(b, e.toID, e.fromID) : std::tie(a, e.fromID, e.toID);
            if (!(a.isScene ^ b.isScene) || !(object.found || object.pending()) || !scrivi::objectKindIsWorldScoped(object.kind)) continue;
            scenesOf[objectID].insert(sceneID);
        }
        for (const auto& [id, scenes] : scenesOf) {
            const auto& r = seen.at(id);
            JsonDoc o;
            o.setString("objectID", id);
            o.setString("kind", scrivi::objectKindName(r.kind));
            o.setString("displayName", r.displayName);
            o.setString("worldID", r.worldID);
            if (r.pending()) o.setBool("pending", true);
            for (const auto& sc : scenes) o.appendStringToArray("scenes", sc);
            out.appendToArray("objects", std::move(o));
        }
    }
    // Q2: the work's words through its whole history, from its index — the most used 1,000 (rarity is weighed across the
    // surface by trunk_discover, which alone sees every object).
    auto& ready = readyIndex(root, reg, regLock);
    std::vector<std::uint32_t> counts(ready.index.words.size(), 0);
    for (const auto& h : ready.index.hits) ++counts[h.word];
    std::vector<std::uint32_t> top(counts.size());
    for (std::uint32_t i = 0; i < top.size(); ++i) top[i] = i;
    const std::size_t keep = std::min<std::size_t>(top.size(), 1000);
    std::partial_sort(top.begin(), top.begin() + static_cast<std::ptrdiff_t>(keep), top.end(), [&](std::uint32_t a, std::uint32_t b) {
        return counts[a] != counts[b] ? counts[a] > counts[b] : ready.index.words[a] < ready.index.words[b];
    });
    JsonDoc words;
    for (std::size_t i = 0; i < keep && counts[top[i]] > 0; ++i) words.setInt64(ready.index.words[top[i]], counts[top[i]]);
    if (!words.isObject()) words = std::move(scrivi::util::parseJson("{}").value());
    out.setSubDoc("words", std::move(words));
    JsonDoc idx;
    idx.setBool("rebuilt", ready.rebuilt);
    idx.setBool("caughtUp", ready.caughtUp);
    out.setSubDoc("index", std::move(idx));
    if (!stamp.empty()) cache[root] = {stamp, out.dump(-1)};
    return heap(okEnvelope(std::move(out)));
  });
}

// [SP-297] T-0912: pure. See scrivi.h.
const char* scrivi_trunk_discover(const char* inputJson) {
  return guarded([&]() -> const char* {
    auto in = scrivi::util::parseJson(S(inputJson));
    if (!in.ok() || !in.value().isObject()) {
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "inputJson must be a JSON object"));
    }
    auto r = scrivi::trunk::discover(in.value());
    if (!r.ok()) return heap(errorEnvelope(r.error()));
    return heap(okEnvelope(std::move(r.value())));
  });
}

// Down from an event to its branch's tip: the primary child where there is one, else the newest.
static std::string branchTip(const scrivi::history::HistoryService& h, std::string e) {
    const auto& nodes = h.nodes();
    for (;;) {
        const auto& n = nodes.at(e);
        if (n.childIDs.empty()) return e;
        std::string next = n.primaryChildID.value_or("");
        if (std::ranges::find(n.childIDs, next) == n.childIDs.end()) {
            next = *std::ranges::max_element(n.childIDs, {}, [&](const std::string& c) { return nodes.at(c).timestamp; });
        }
        e = next;
    }
}

// [SP-299] T-0917 (Sprint Q1, Q2): the whole work as it stood at an event — today's order and chapter titles, each scene's
// text then; the scenes the event had that the manuscript no longer has after them, under one heading. See scrivi.h.
const char* scrivi_trunk_work_at(const char* projectRootPath, const char* eventID) {
    SCRIVI_PROJECT_UNLOCKED(projectRootPath);
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(projectRootPath, "projectRootPath");
    const std::string root = S(projectRootPath), id = S(eventID);
    if (id.empty()) return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "eventID is required"));
    const auto scenes = keptOrder(root);
    if (!scenes.ok()) return heap(errorEnvelope(scenes.error()));   // Q2: a work that cannot be read says so
    std::lock_guard<std::mutex> lock(wholeHistoryMutex());
    WholeHistoryCache* whole = &wholeHistoryFor(root, false);
    // The root too: the work before its first recorded edit (a passage taken then names it).
    const auto known = [&] { return whole->index.contains(id) || (whole->history.service && id == whole->history.service->rootID()); };
    if (!known()) whole = &wholeHistoryFor(root, true);
    if (!known()) return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "eventID is not in the history"));
    auto texts = whole->history.service->textsAt(id);
    // A scene the history has never written on the work's branch is as it is on disk: unchanged since the history began.
    // shortcut: a scene created after `id` and never edited shows too (the history records no creation); a creation record would fix it.
    const auto ever = whole->history.service->textsAt(whole->history.service->currentNodeID());
    for (const auto& sc : scenes.value()) {
        if (texts.contains(sc.sceneID.value) || ever.contains(sc.sceneID.value)) continue;
        auto body = singleton().fileSystem.readTextFile(scrivi::util::join(root, sc.contentPath));
        if (body.ok()) texts[sc.sceneID.value] = std::move(body.value());
    }
    JsonDoc out;
    std::string md;
    const auto add = [&](const std::string& sceneID, const std::string& chapterID, const std::string& heading, bool current,
                         std::string& lastChapter) {
        const auto t = texts.find(sceneID);
        if (t == texts.end()) return;   // not written yet at the event
        if (chapterID != lastChapter) { md += "# " + heading + "\n\n"; lastChapter = chapterID; }
        else if (!md.empty()) md += "* * *\n\n";
        JsonDoc s;
        s.setString("sceneID", sceneID);
        if (current) s.setString("chapterID", chapterID);
        s.setInt64("startUtf8", static_cast<int64_t>(md.size()));
        s.setInt64("lengthUtf8", static_cast<int64_t>(t->second.size()));
        s.setBool("current", current);
        out.appendToArray("scenes", std::move(s));
        md += t->second + "\n\n";
        texts.erase(t);
    };
    std::string last;
    int chapterNo = 0;
    std::string seenChapter;
    for (const auto& sc : scenes.value()) {
        if (sc.chapterID.value != seenChapter) { seenChapter = sc.chapterID.value; ++chapterNo; }
        add(sc.sceneID.value, sc.chapterID.value, sc.chapterTitle.empty() ? "Chapter " + std::to_string(chapterNo) : sc.chapterTitle,
            true, last);
    }
    // Scenes the manuscript no longer has: in the order the history first wrote them (Q1).
    std::vector<std::string> gone;
    for (const auto& e : whole->order) {
        const auto& sid = whole->history.service->nodes().at(e).sceneID;
        if (texts.contains(sid) && std::ranges::find(gone, sid) == gone.end()) gone.push_back(sid);
    }
    for (const auto& sid : gone) add(sid, "\x01gone", "No longer in the manuscript", false, last);
    while (md.ends_with('\n')) md.pop_back();
    if (!out.contains("scenes")) out.copyMember("scenes", scrivi::util::parseJson(R"({"a":[]})").value(), "a");
    out.setString("text", md);
    out.setString("at", whole->history.service->nodes().at(id).timestamp);
    return heap(okEnvelope(std::move(out)));
  });
}

// [SP-301] T-0926 (Q2–Q5): where the work's passages stand now. See scrivi.h.
const char* scrivi_trunk_follow(const char* projectRootPath, const char* passagesJSON) {
    SCRIVI_PROJECT_UNLOCKED(projectRootPath);
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(projectRootPath, "projectRootPath");
    const std::string root = S(projectRootPath);
    const auto in = scrivi::util::parseJson(S(passagesJSON));
    if (!in.ok() || !in.value().isObject()) return parsedObjectError("passagesJSON");
    auto scenes = keptOrder(root);
    if (!scenes.ok()) return heap(errorEnvelope(scenes.error()));   // a work that cannot be read says so
    std::set<std::string> present;
    for (const auto& s : scenes.value()) present.insert(s.sceneID.value);
    std::lock_guard<std::mutex> lock(wholeHistoryMutex());
    const auto& svc = *wholeHistoryFor(root, true).history.service;
    const auto& nodes = svc.nodes();
    const std::string current = svc.currentNodeID();
    std::set<std::string> toCurrent;   // the work's own line, root to where it stands
    for (auto it = nodes.find(current); it != nodes.end(); it = nodes.find(*it->second.parentID)) {
        toCurrent.insert(it->first);
        if (!it->second.parentID) break;
    }
    const auto n = in.value().arraySize("passages");
    std::vector<scrivi::trunk::Followed> found(n);
    std::vector<bool> other(n, false);
    std::map<std::string, std::vector<std::size_t>> byTarget;   // one walk for each end
    std::vector<scrivi::trunk::FollowAsk> asks(n);
    for (std::size_t i = 0; i < n; ++i) {
        const auto p = in.value().arrayItem("passages", i);
        const auto span = [](const JsonDoc& d) {
            return scrivi::trunk::FollowSpan{d.getString("sceneID"), static_cast<std::size_t>(std::max<int64_t>(d.getInt64("offsetUtf8"), 0)),
                                             static_cast<std::size_t>(std::max<int64_t>(d.getInt64("length"), 0))};
        };
        asks[i].eventID = p.getString("eventID");
        for (std::size_t k = 0; k < p.arraySize("scenes"); ++k) asks[i].spans.push_back(span(p.arrayItem("scenes", k)));
        if (asks[i].spans.empty()) asks[i].spans.push_back(span(p));
        if (!nodes.contains(asks[i].eventID)) { found[i].state = scrivi::trunk::Followed::State::unresolved; continue; }
        other[i] = !toCurrent.contains(asks[i].eventID);
        byTarget[other[i] ? branchTip(svc, asks[i].eventID) : current].push_back(i);
    }
    for (const auto& [to, which] : byTarget) {
        std::vector<scrivi::trunk::FollowAsk> some;
        for (const auto i : which) some.push_back(asks[i]);
        auto r = scrivi::trunk::follow(svc, to, some, to == current ? present : std::set<std::string>{});
        for (std::size_t k = 0; k < which.size(); ++k) found[which[k]] = std::move(r[k]);
    }
    JsonDoc out;
    out.copyMember("passages", scrivi::util::parseJson(R"({"a":[]})").value(), "a");
    for (std::size_t i = 0; i < n; ++i) {
        using State = scrivi::trunk::Followed::State;
        const auto& f = found[i];
        JsonDoc d;
        d.setString("state", f.state == State::same ? "same" : f.state == State::newer ? "newer" : f.state == State::gone ? "gone" : "unresolved");
        if (other[i]) d.setBool("otherBranch", true);
        if (const auto e = nodes.find(asks[i].eventID); e != nodes.end() && !e->second.timestamp.empty()) d.setString("takenAt", e->second.timestamp);
        if (f.state == State::newer) {
            d.setString("text", f.text);
            d.setString("at", nodes.at(f.eventID).timestamp);
            auto p = in.value().arrayItem("passages", i);
            if (f.spans[0].sceneID != p.getString("sceneID")) { p.erase("sceneTitle"); p.erase("chapterTitle"); }   // it moved
            p.setString("eventID", f.eventID);
            p.setString("sceneID", f.spans[0].sceneID);
            p.setInt64("offsetUtf8", static_cast<int64_t>(f.spans[0].offset));
            p.setInt64("length", static_cast<int64_t>(f.spans[0].length));
            p.erase("scenes");
            if (f.spans.size() > 1) for (const auto& s : f.spans) {
                JsonDoc e;
                e.setString("sceneID", s.sceneID);
                e.setInt64("offsetUtf8", static_cast<int64_t>(s.offset));
                e.setInt64("length", static_cast<int64_t>(s.length));
                p.appendToArray("scenes", std::move(e));
            }
            d.setSubDoc("provenance", std::move(p));
        }
        out.appendToArray("passages", std::move(d));
    }
    return heap(okEnvelope(std::move(out)));
  });
}

// [SP-299] T-0917 (Sprint Q4, Q5): the revisions to move through — the writing sessions along one branch, root to tip, and
// every branch's tip. See scrivi.h.
const char* scrivi_trunk_revisions(const char* projectRootPath, const char* optionsJSON) {
    SCRIVI_PROJECT_UNLOCKED(projectRootPath);
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(projectRootPath, "projectRootPath");
    const std::string root = S(projectRootPath);
    const auto opts = scrivi::util::parseJson(S(optionsJSON));
    const std::string through = opts.ok() ? opts.value().getString("through") : std::string{};
    std::lock_guard<std::mutex> lock(wholeHistoryMutex());
    WholeHistoryCache* whole = &wholeHistoryFor(root, true);   // read again only when its files changed
    if (whole->order.empty()) return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "this work has no history"));
    const auto& svc = *whole->history.service;
    const auto& nodes = svc.nodes();
    const auto real = [&](const std::string& e) { return !e.empty() && e != "evt_root" && whole->index.contains(e); };
    std::string current = svc.currentNodeID();
    if (!real(current)) current = whole->order.back();
    std::string start = through.empty() ? current : through;
    if (!real(start) && start != svc.rootID())   // the root: before the first edit, on the work's branch
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "through is not in the history"));
    const auto tipOf = [&](const std::string& e) { return branchTip(svc, e); };
    const std::string tip = tipOf(start);
    std::vector<std::string> path;
    for (std::string e = tip; real(e); e = nodes.at(e).parentID.value_or("")) path.push_back(e);
    std::ranges::reverse(path);
    JsonDoc out;
    out.copyMember("sessions", scrivi::util::parseJson(R"({"a":[]})").value(), "a");
    for (std::size_t i = 0; i < path.size();) {
        std::size_t j = i;
        while (j + 1 < path.size() && nodes.at(path[j + 1]).sessionID == nodes.at(path[i]).sessionID) ++j;
        JsonDoc s;
        s.setString("sessionID", nodes.at(path[i]).sessionID);
        s.setString("firstEventID", path[i]);
        s.setString("lastEventID", path[j]);
        s.setString("firstAt", nodes.at(path[i]).timestamp);
        s.setString("lastAt", nodes.at(path[j]).timestamp);
        out.appendToArray("sessions", std::move(s));
        i = j + 1;
    }
    out.setString("tip", tip);
    out.setString("current", current);
    // Every branch's tip, newest first; the one the work is on marked (Q5).
    const std::string currentTip = tipOf(current);
    std::vector<std::string> tips;
    for (const auto& e : whole->order) if (nodes.at(e).childIDs.empty()) tips.push_back(e);
    std::ranges::sort(tips, [&](const std::string& a, const std::string& b) {
        return std::pair(nodes.at(a).timestamp, a) > std::pair(nodes.at(b).timestamp, b);
    });
    out.copyMember("branches", scrivi::util::parseJson(R"({"a":[]})").value(), "a");
    for (const auto& t : tips) {
        JsonDoc b;
        b.setString("tipEventID", t);
        b.setString("lastAt", nodes.at(t).timestamp);
        if (t == currentTip) b.setBool("current", true);
        out.appendToArray("branches", std::move(b));
    }
    return heap(okEnvelope(std::move(out)));
  });
}

// ===== EP-065 S6 (SP-300, T-0921): Mosaics ====================================================================================
// A Mosaic is `mosaics/<id>.json` in the Trunk World, and its History a `HistoryStore` at `history/<id>/` whose one "scene" is
// the whole state as JSON (Q3): each act is one event, so undo, forks, earlier states and the archive are the engine's. The
// object file repeats the current state: it lists Mosaics, and it is the floor if the History cannot be read.

extern "C++" {
namespace {

// The one Mosaic whose History is open: replayed when another is asked for (Q5: one is shown at a time). Under trunkMutex.
struct OpenMosaic {
    std::string pkg, id;
    std::unique_ptr<scrivi::history::HistoryStore> store;

    void close() {
        if (store) {
            store->recordClose();
            store->checkpoint();
        }
        store.reset();
    }
};
OpenMosaic& openMosaicSlot() { static OpenMosaic o; return o; }

std::string mosaicPath(const std::string& pkg, const std::string& id) {
    return join(join(pkg, std::string(scrivi::objectKindSubdir(scrivi::ObjectKind::mosaic))), id + ".json");
}

const char* notMosaicID() { return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "not a Mosaic's ID")); }

// The Mosaic's History, open, its head the current state.
scrivi::Result<scrivi::history::HistoryStore*> mosaicHistory(const std::string& pkg, const std::string& id) {
    using R = scrivi::Result<scrivi::history::HistoryStore*>;
    auto& slot = openMosaicSlot();
    auto stored = readJsonFile(mosaicPath(pkg, id));
    if (!stored.ok()) return R::failure(stored.error());
    if (slot.store && slot.pkg == pkg && slot.id == id) return R::success(slot.store.get());
    slot.close();
    auto& s = singleton();
    auto store = std::make_unique<scrivi::history::HistoryStore>(join(join(pkg, "history"), id), &s.fileSystem, &s.clock);
    bool loaded = false;
    if (!store->openOrCreate(mintHistoryID("session"), nowTimestamp(), loaded))
        return R::failure({.code = scrivi::ErrorCode::ioError, .message = "this Mosaic's History could not be opened"});
    if (store->service().headTextForScene(id).empty()) seedSceneOn(*store, id, stored.value().getSubDoc("state").dump(1));
    (void)store->compactIfWorthIt(store->service().sessionID());
    slot.pkg = pkg;
    slot.id = id;
    slot.store = std::move(store);
    return R::success(slot.store.get());
}

// A Mosaic as the endpoints return it: its state, where its History stands, and what Undo and Redo would do.
// `createdAt` dates the first state: the engine gives its root the time it was last opened.
JsonDoc mosaicView(const scrivi::history::HistoryService& svc, const std::string& id, JsonDoc state, const std::string& createdAt) {
    state.setString("mosaicID", id);
    state.setString("eventID", svc.currentNodeID());
    const auto& node = svc.nodes().at(svc.currentNodeID());
    state.setString("at", node.parentID ? node.timestamp : createdAt);
    if (svc.canUndo()) state.setString("undo", node.bufferID);
    if (svc.canRedo() && node.primaryChildID) state.setString("redo", svc.nodes().at(*node.primaryChildID).bufferID);
    return state;
}

// The object file and the index follow the History's current state. Returns the view.
scrivi::Result<JsonDoc> keepMosaic(const std::string& pkg, const std::string& id, scrivi::history::HistoryStore& store) {
    using R = scrivi::Result<JsonDoc>;
    auto state = scrivi::util::parseJson(store.service().headTextForScene(id));
    if (!state.ok()) return R::failure(state.error());
    auto stored = readJsonFile(mosaicPath(pkg, id));
    if (!stored.ok()) return R::failure(stored.error());
    auto svc = abiServices();
    JsonDoc& d = stored.value();
    const bool renamed = d.getString("displayName") != state.value().getString("name");
    stampObject(d, scrivi::ObjectKind::mosaic, id, state.value().getString("name"), d.getString("worldID"),
                d.getString("createdAt"), svc.clock->nowUTC());
    d.setSubDoc("state", copyOf(state.value()));
    if (auto r = svc.fileSystem->atomicWriteTextFile(mosaicPath(pkg, id), d.dump(2)); !r.ok()) return R::failure(r.error());
    if (renamed) (void)indexObject(pkg, scrivi::ObjectKind::mosaic, d);
    return R::success(mosaicView(store.service(), id, std::move(state.value()), d.getString("createdAt")));
}

JsonDoc mosaicHead(const JsonDoc& stored) {
    JsonDoc m;
    m.setString("mosaicID", stored.getString("objectID"));
    m.setString("name", stored.getString("displayName"));
    m.setString("createdAt", stored.getString("createdAt"));
    m.setString("modifiedAt", stored.getString("modifiedAt"));
    m.setInt64("tiles", static_cast<int64_t>(stored.getSubDoc("state").arraySize("tiles")));
    return m;
}

// Undo or Redo one act: the state it leaves; `moved` false when there is nothing to do.
const char* mosaicStep(const char* appSupportRoot, const char* mosaicID, JsonDoc (*step)(scrivi::history::HistoryStore&)) {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    const std::string id = S(mosaicID);
    if (!safeArcadeID(id, "mosaic_")) return notMosaicID();
    std::lock_guard lock(trunkMutex());
    SCRIVI_TRUNK_WORLD(world, appSupportRoot);
    auto store = mosaicHistory(pkg, id);
    if (!store.ok()) return heap(errorEnvelope(store.error()));
    const bool moved = step(*store.value()).getBool("moved");
    auto view = keepMosaic(pkg, id, *store.value());
    if (!view.ok()) return heap(errorEnvelope(view.error()));
    JsonDoc out;
    out.setBool("moved", moved);
    out.setSubDoc("mosaic", std::move(view.value()));
    return heap(okEnvelope(std::move(out)));
}

// root → node, both ends included.
std::vector<std::string> mosaicLine(const scrivi::history::HistoryService& svc, const std::string& node) {
    std::vector<std::string> line;
    for (std::string at = node;;) {
        line.push_back(at);
        const auto& parent = svc.nodes().at(at).parentID;
        if (!parent) break;
        at = *parent;
    }
    std::ranges::reverse(line);
    return line;
}

}  // namespace
}  // extern "C++"

const char* scrivi_mosaic_list(const char* appSupportRoot) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    std::lock_guard lock(trunkMutex());
    SCRIVI_TRUNK_WORLD(world, appSupportRoot);
    JsonDoc out;
    for (const auto& m : readArcadeObjects(pkg, scrivi::ObjectKind::mosaic, "createdAt")) out.appendToArray("mosaics", mosaicHead(m));
    return heap(okEnvelope(std::move(out)));
  });
}

const char* scrivi_mosaic_create(const char* appSupportRoot, const char* name) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    std::lock_guard lock(trunkMutex());
    SCRIVI_TRUNK_WORLD(world, appSupportRoot);
    auto svc = abiServices();
    const std::string id = "mosaic_" + newSuffix(), now = svc.clock->nowUTC(), called = S(name);
    JsonDoc d;
    stampObject(d, scrivi::ObjectKind::mosaic, id, called, world.value().worldID, now, now);
    d.setSubDoc("state", scrivi::trunk::emptyMosaic(called));
    const auto path = mosaicPath(pkg, id);
    if (auto r = svc.fileSystem->createDirectories(scrivi::util::parent(path)); !r.ok()) return heap(errorEnvelope(r.error()));
    if (auto r = svc.fileSystem->atomicWriteTextFile(path, d.dump(2)); !r.ok()) return heap(errorEnvelope(r.error()));
    (void)indexObject(pkg, scrivi::ObjectKind::mosaic, d);
    auto store = mosaicHistory(pkg, id);
    if (!store.ok()) return heap(errorEnvelope(store.error()));
    JsonDoc out;
    out.setSubDoc("mosaic", mosaicView(store.value()->service(), id, d.getSubDoc("state"), now));
    return heap(okEnvelope(std::move(out)));
  });
}

const char* scrivi_mosaic_get(const char* appSupportRoot, const char* mosaicID) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    const std::string id = S(mosaicID);
    if (!safeArcadeID(id, "mosaic_")) return notMosaicID();
    std::lock_guard lock(trunkMutex());
    SCRIVI_TRUNK_WORLD(world, appSupportRoot);
    auto store = mosaicHistory(pkg, id);
    if (!store.ok()) return heap(errorEnvelope(store.error()));
    auto state = scrivi::util::parseJson(store.value()->service().headTextForScene(id));
    if (!state.ok()) return heap(errorEnvelope(state.error()));
    auto stored = readJsonFile(mosaicPath(pkg, id));
    if (!stored.ok()) return heap(errorEnvelope(stored.error()));
    JsonDoc out;
    out.setSubDoc("mosaic", mosaicView(store.value()->service(), id, std::move(state.value()), stored.value().getString("createdAt")));
    return heap(okEnvelope(std::move(out)));
  });
}

const char* scrivi_mosaic_apply(const char* appSupportRoot, const char* mosaicID, const char* opsJSON) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    const std::string id = S(mosaicID);
    if (!safeArcadeID(id, "mosaic_")) return notMosaicID();
    auto ops = scrivi::util::parseJson(S(opsJSON));
    if (!ops.ok() || !ops.value().isObject()) return parsedObjectError("opsJSON");
    std::lock_guard lock(trunkMutex());
    SCRIVI_TRUNK_WORLD(world, appSupportRoot);
    auto store = mosaicHistory(pkg, id);
    if (!store.ok()) return heap(errorEnvelope(store.error()));
    auto state = scrivi::util::parseJson(store.value()->service().headTextForScene(id));
    if (!state.ok()) return heap(errorEnvelope(state.error()));
    auto edit = scrivi::trunk::applyMosaicOps(state.value(), ops.value(), [](const char* prefix) { return prefix + newSuffix(); });
    if (!edit.ok()) return heap(errorEnvelope(edit.error()));
    scrivi::history::RecordParams p;
    p.sceneID = id;
    p.newSceneText = edit.value().state.dump(1);
    p.timestamp = nowTimestamp();
    p.bufferID = edit.value().act;   // what the change was, for Undo's name and Earlier States: the engine only carries it
    (void)recordEventOn(*store.value(), p);
    auto view = keepMosaic(pkg, id, *store.value());
    if (!view.ok()) return heap(errorEnvelope(view.error()));
    JsonDoc out;
    for (const auto& m : edit.value().made) out.appendStringToArray("made", m);
    out.setSubDoc("mosaic", std::move(view.value()));
    return heap(okEnvelope(std::move(out)));
  });
}

const char* scrivi_mosaic_undo(const char* appSupportRoot, const char* mosaicID) {
  return guarded([&]() -> const char* { return mosaicStep(appSupportRoot, mosaicID, undoOn); });
}

const char* scrivi_mosaic_redo(const char* appSupportRoot, const char* mosaicID) {
  return guarded([&]() -> const char* { return mosaicStep(appSupportRoot, mosaicID, redoOn); });
}

const char* scrivi_mosaic_states(const char* appSupportRoot, const char* mosaicID) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    const std::string id = S(mosaicID);
    if (!safeArcadeID(id, "mosaic_")) return notMosaicID();
    std::lock_guard lock(trunkMutex());
    SCRIVI_TRUNK_WORLD(world, appSupportRoot);
    auto store = mosaicHistory(pkg, id);
    if (!store.ok()) return heap(errorEnvelope(store.error()));
    auto stored = readJsonFile(mosaicPath(pkg, id));
    if (!stored.ok()) return heap(errorEnvelope(stored.error()));
    const auto& svc = store.value()->service();
    // The line the Mosaic is on: the root to the current state, then what Redo would follow.
    const auto back = mosaicLine(svc, svc.currentNodeID());
    std::set<std::string> line(back.begin(), back.end());
    for (auto next = svc.nodes().at(svc.currentNodeID()).primaryChildID; next; next = svc.nodes().at(*next).primaryChildID) line.insert(*next);
    std::vector<const scrivi::history::EventNode*> nodes;
    for (const auto& [eventID, node] : svc.nodes()) nodes.push_back(&node);
    // Event IDs are made in order (UUIDv7), so they settle two changes in one second; the first state is the oldest.
    std::ranges::sort(nodes, [&](const auto* a, const auto* b) {
        if (a->parentID.has_value() != b->parentID.has_value()) return a->parentID.has_value();
        return std::pair(a->timestamp, a->eventID) > std::pair(b->timestamp, b->eventID);
    });
    JsonDoc out;
    for (const auto* n : nodes) {
        JsonDoc s;
        s.setString("eventID", n->eventID);
        s.setString("at", n->parentID ? n->timestamp : stored.value().getString("createdAt"));
        s.setString("act", n->parentID ? n->bufferID : "create");
        if (n->eventID == svc.currentNodeID()) s.setBool("current", true);
        if (!line.contains(n->eventID)) s.setBool("otherBranch", true);
        out.appendToArray("states", std::move(s));
    }
    return heap(okEnvelope(std::move(out)));
  });
}

const char* scrivi_mosaic_go_to(const char* appSupportRoot, const char* mosaicID, const char* eventID) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    const std::string id = S(mosaicID), to = S(eventID);
    if (!safeArcadeID(id, "mosaic_")) return notMosaicID();
    std::lock_guard lock(trunkMutex());
    SCRIVI_TRUNK_WORLD(world, appSupportRoot);
    auto store = mosaicHistory(pkg, id);
    if (!store.ok()) return heap(errorEnvelope(store.error()));
    auto& svc = store.value()->service();
    if (!svc.nodes().contains(to)) return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "no such state of this Mosaic: " + to));
    // Back to where the two lines part, then forward along the one that leads there. Only the pointer moves: nothing is lost.
    const auto line = mosaicLine(svc, to);
    while (std::ranges::find(line, svc.currentNodeID()) == line.end()) {
        if (!undoOn(*store.value()).getBool("moved")) break;
    }
    for (auto at = std::ranges::find(line, svc.currentNodeID()); at != line.end() && at + 1 != line.end(); ++at) {
        if (svc.selectBranch(*at, *(at + 1)).ok) store.value()->persistSetPrimary(*at, *(at + 1));
        (void)redoOn(*store.value());
    }
    auto view = keepMosaic(pkg, id, *store.value());
    if (!view.ok()) return heap(errorEnvelope(view.error()));
    if (svc.currentNodeID() != to) return heap(errorEnvelope(scrivi::ErrorCode::ioError, "that state could not be reached"));
    JsonDoc out;
    out.setSubDoc("mosaic", std::move(view.value()));
    return heap(okEnvelope(std::move(out)));
  });
}

// Both ways: the object file waits in `removed/`; its History stays where it is.
extern "C++" {
namespace {
const char* moveMosaic(const char* appSupportRoot, const char* mosaicID, bool restore) {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    const std::string id = S(mosaicID);
    if (!safeArcadeID(id, "mosaic_")) return notMosaicID();
    std::lock_guard lock(trunkMutex());
    SCRIVI_TRUNK_WORLD(world, appSupportRoot);
    auto svc = abiServices();
    const std::string live = mosaicPath(pkg, id), parked = join(join(pkg, "removed"), id + ".json");
    const std::string from = restore ? parked : live, to = restore ? live : parked;
    if (auto there = svc.fileSystem->exists(from); !there.ok() || !there.value())
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, (restore ? "no deleted Mosaic with that ID: " : "no Mosaic with that ID: ") + id));
    if (openMosaicSlot().pkg == pkg && openMosaicSlot().id == id) openMosaicSlot().close();
    if (auto r = svc.fileSystem->createDirectories(scrivi::util::parent(to)); !r.ok()) return heap(errorEnvelope(r.error()));
    if (auto r = svc.fileSystem->renamePath(from, to); !r.ok()) return heap(errorEnvelope(r.error()));
    JsonDoc out;
    if (restore) {
        auto d = readJsonFile(live);
        if (!d.ok()) return heap(errorEnvelope(d.error()));
        (void)indexObject(pkg, scrivi::ObjectKind::mosaic, d.value());
        out.setSubDoc("mosaic", mosaicHead(d.value()));
    } else {
        (void)scrivi::objects::ObjectIndex{svc}.eraseWorld(pkg, scrivi::ObjectID{id});
    }
    return heap(okEnvelope(std::move(out)));
}
}  // namespace
}  // extern "C++"

const char* scrivi_mosaic_delete(const char* appSupportRoot, const char* mosaicID) {
  return guarded([&]() -> const char* { return moveMosaic(appSupportRoot, mosaicID, false); });
}

const char* scrivi_mosaic_restore(const char* appSupportRoot, const char* mosaicID) {
  return guarded([&]() -> const char* { return moveMosaic(appSupportRoot, mosaicID, true); });
}

// EP-065 S8 (SP-302, T-0930): a new work from a Mosaic's order.
extern "C++" {
namespace {

// What a source work ties to its scenes, and where its Worlds are. Only read.
struct BeginSource {
    struct Tie { std::string objectID, name, worldID, note; scrivi::objects::RelationType type; std::string kind; bool pending = false; };
    std::map<std::string, std::vector<Tie>> ties;                      // sceneID → its World objects
    std::map<std::string, std::pair<std::string, std::string>> worlds;   // worldID → {name, package; "" when it cannot be reached}
};

// [I-0450]: how far each work being begun has come, by where it is going, for a progress bar to ask about from another thread.
class BeginProgress {
public:
    explicit BeginProgress(std::string root) : root_(std::move(root)) { std::lock_guard l(mutex()); all()[root_] = 0; }
    ~BeginProgress() { std::lock_guard l(mutex()); all().erase(root_); }
    BeginProgress(const BeginProgress&) = delete;
    BeginProgress& operator=(const BeginProgress&) = delete;
    void at(double fraction) const {   // never back: several hands copy at once
        std::lock_guard l(mutex());
        auto& now = all()[root_];
        now = std::max(now, fraction);
    }
    static std::optional<double> of(const std::string& root) {
        std::lock_guard l(mutex());
        const auto it = all().find(root);
        return it == all().end() ? std::nullopt : std::optional(it->second);
    }
private:
    static std::mutex& mutex() { static std::mutex m; return m; }
    static std::map<std::string, double>& all() { static std::map<std::string, double> a; return a; }
    std::string root_;
};
// Where each step ends, as a share of the whole: on a share the copy is nearly all of it, on this machine it is the least.
constexpr double kBeginRead = 0.05, kBeginWritten = 0.15, kBeginLinked = 0.2;

// SP-312 Q9: a tree of small files, several at once: over a share each one waits for the server, and one at a time a large work took 52 s.
std::error_code copyTree(const std::filesystem::path& from, const std::filesystem::path& to, const std::function<void(double)>& done) {
    namespace fs = std::filesystem;
    std::error_code ec;
    std::vector<fs::path> files;
    for (fs::recursive_directory_iterator it(from, ec), end; !ec && it != end; it.increment(ec)) {
        const auto rel = it->path().lexically_relative(from);
        if (it->is_directory(ec)) fs::create_directories(to / rel, ec);
        else files.push_back(rel);
        if (ec) return ec;
    }
    if (ec) return ec;
    std::atomic<std::size_t> next{0};
    std::array<std::error_code, 8> failed;
    {
        std::vector<std::jthread> hands;
        for (auto& f : failed)
            hands.emplace_back([&] {
                for (std::size_t i; !f && (i = next++) < files.size();) {
                    fs::copy_file(from / files[i], to / files[i], fs::copy_options::overwrite_existing, f);
                    done(double(i + 1) / double(files.size()));
                }
            });
    }
    for (const auto& f : failed) if (f) return f;
    return {};
}

std::optional<BeginSource> beginSource(const std::string& root, const std::set<std::string>& scenes, const std::function<void(double)>& done) {
    std::error_code ec;
    if (root.empty() || !std::filesystem::exists(join(root, "project.json"), ec)) return std::nullopt;
    scrivi::abi::ProjectCallGuard guard(root.c_str(), scrivi::abi::ProjectCallGuard::Kind::read, "scrivi_mosaic_begin");
    if (guard.refusedBehindHeldQueue()) return std::nullopt;
    auto svc = abiServices();
    BeginSource out;
    auto worlds = scrivi::worlds::WorldStore{svc}.listWorlds(root);
    auto edges = scrivi::objects::RelationshipStore{svc}.load(root);
    auto types = scrivi::objects::RelationTypeStore{svc}.load(root);
    if (!worlds.ok() || !edges.ok() || !types.ok()) return std::nullopt;
    for (const auto& w : worlds.value()) out.worlds[w.worldID] = {w.displayName, w.packagePath};
    scrivi::objects::EndpointResolver resolver{svc};
    scrivi::worlds::WorldStore::BindingCache cache;
    std::map<std::string, scrivi::objects::ResolvedEndpoint> found;   // each looked up once: a character is in many scenes
    // [I-0450] Which ends are scenes, from the order read side by side: the locator reads every sidecar one after another (12 s on a share).
    if (const auto order = keptOrder(root); order.ok()) for (const auto& s : order.value()) found[s.sceneID.value].isScene = true;
    svc.sceneLocator = nullptr;
    double at = 0;
    for (const auto& e : edges.value()) {
        done(at++ / double(edges.value().size()));
        const bool from = scenes.contains(e.fromID);
        if (from == scenes.contains(e.toID)) continue;
        const auto& objectID = from ? e.toID : e.fromID;
        auto known = found.find(objectID);
        if (known == found.end()) known = found.emplace(objectID, resolver.resolve(root, objectID, &cache)).first;
        const auto& r = known->second;
        if (r.isScene || !(r.found || r.pending()) || !scrivi::objectKindIsWorldScoped(r.kind)) continue;
        const auto type = std::ranges::find(types.value(), e.relationType, &scrivi::objects::RelationType::code);
        if (type == types.value().end()) continue;
        out.ties[from ? e.fromID : e.toID].push_back({objectID, r.displayName, r.worldID, e.note, *type, std::string(scrivi::objectKindName(r.kind)), r.pending()});
    }
    return out;
}

// [SP-312] Q1, Q2: every scene of a work as it is now, with what goes with it. None when any of it cannot be read. Only read.
// A preview only counts, so it does not wait for the work's History.
std::vector<scrivi::trunk::BeginScene> wholeWork(const std::string& projectID, const std::string& root, bool preview) {
    std::error_code ec;
    if (root.empty() || !std::filesystem::exists(join(root, "project.json"), ec)) return {};
    scrivi::abi::ProjectCallGuard guard(root.c_str(), scrivi::abi::ProjectCallGuard::Kind::unlocked, "scrivi_mosaic_begin");
    const auto order = keptOrder(root);
    if (!order.ok()) return {};
    std::string event, at;   // Q7: the revision it is at
    if (!preview) {
        std::lock_guard<std::mutex> lock(wholeHistoryMutex());
        const auto& svc = *wholeHistoryFor(root, true).history.service;
        event = svc.currentNodeID();
        if (const auto n = svc.nodes().find(event); n != svc.nodes().end()) at = n->second.timestamp;
    }
    scrivi::util::ReadThroughCache cache{singleton().fileSystem};
    std::vector<scrivi::AbsolutePath> paths;
    for (const auto& s : order.value()) { paths.push_back(join(root, s.metadataPath)); paths.push_back(join(root, s.contentPath)); }
    cache.prefetch(paths, singleton().fileSystem, kParallelReaders);
    std::vector<scrivi::trunk::BeginScene> out;
    std::string chapter;
    for (const auto& s : order.value()) {
        const auto side = cache.readTextFile(join(root, s.metadataPath));
        auto text = cache.readTextFile(join(root, s.contentPath));
        if (!side.ok() || !text.ok()) return {};
        auto meta = scrivi::schemas::parseSceneMeta(side.value());
        if (!meta.ok()) return {};
        auto& m = meta.value();
        scrivi::trunk::BeginScene b;
        b.opensChapter = out.empty() || s.chapterID.value != chapter;
        chapter = s.chapterID.value;
        if (b.opensChapter) b.chapterTitle = s.chapterTitle;
        b.title = b.sceneFrom = m.title;
        b.status = m.status;
        b.text = std::move(text.value());
        b.outline = std::move(m.outline);
        b.tags = std::move(m.tags);
        b.todo = std::move(m.todo);
        b.projectID = projectID;
        b.eventID = event;
        b.takenAt = at;
        b.sceneID = s.sceneID.value;
        b.chapterFrom = s.chapterTitle;
        b.length = b.text.size();
        out.push_back(std::move(b));
    }
    return out;
}

}  // namespace
}  // extern "C++"

const char* scrivi_mosaic_begin(const char* appSupportRoot, const char* mosaicID, const char* optionsJSON) {
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(appSupportRoot, "appSupportRoot");
    const std::string id = S(mosaicID);
    if (!safeArcadeID(id, "mosaic_")) return notMosaicID();
    const auto options = scrivi::util::parseJson(S(optionsJSON));
    if (!options.ok() || !options.value().isObject()) return parsedObjectError("optionsJSON");
    const auto& o = options.value();
    std::optional<BeginProgress> progress;
    if (!o.getBool("preview")) progress.emplace(o.getSubDoc("newProject").getString("projectRootPath"));
    JsonDoc state;
    std::string stateID;
    {
        std::lock_guard lock(trunkMutex());
        SCRIVI_TRUNK_WORLD(world, appSupportRoot);
        auto store = mosaicHistory(pkg, id);
        if (!store.ok()) return heap(errorEnvelope(store.error()));
        auto now = scrivi::util::parseJson(store.value()->service().headTextForScene(id));
        if (!now.ok()) return heap(errorEnvelope(now.error()));
        state = std::move(now.value());
        stateID = store.value()->service().currentNodeID();
    }
    const auto paths = o.getSubDoc("sources");
    std::map<std::string, std::vector<scrivi::trunk::BeginScene>> works;
    const auto ordered = state.getStringArray("order");
    for (std::size_t i = 0; i < state.arraySize("tiles"); ++i) {
        const auto t = state.arrayItem("tiles", i);
        const auto project = t.getString("projectID"), key = scrivi::trunk::workKey(t);
        if (t.getString("kind") != "work" || works.contains(key) || std::ranges::find(ordered, t.getString("id")) == ordered.end()) continue;
        works[key] = wholeWork(project, paths.getString(key), o.getBool("preview"));
    }
    auto plan = scrivi::trunk::planBegin(state, works);
    auto& scenes = plan.scenes;
    JsonDoc out;
    std::size_t words = 0, chapters = scenes.empty() ? 0 : 1;
    for (std::size_t i = 0; i < scenes.size(); ++i) {
        words += scrivi::util::countText(scenes[i].text).wordCount;
        if (i > 0 && scenes[i].opensChapter) ++chapters;
    }
    out.setInt64("chapterCount", static_cast<int64_t>(chapters));
    out.setInt64("sceneCount", static_cast<int64_t>(scenes.size()));
    out.setInt64("planned", static_cast<int64_t>(plan.planned));
    out.setInt64("words", static_cast<int64_t>(words));
    JsonDoc left;
    left.setInt64("works", static_cast<int64_t>(plan.unread.size()));
    left.setInt64("notes", static_cast<int64_t>(plan.notesLeft));
    out.setSubDoc("leftOut", std::move(left));
    out.setInt64("works", static_cast<int64_t>(plan.works));
    for (const auto& t : plan.unread) out.appendStringToArray("unread", t);
    if (o.getBool("preview")) return heap(okEnvelope(std::move(out)));
    if (!plan.unread.empty()) {   // [SP-312] Q3: its words are not in the Mosaic, so nothing is begun without them
        std::string names;
        for (const auto& t : plan.unread) names += (names.empty() ? "" : ", ") + t;
        return heap(errorEnvelope(scrivi::Error{scrivi::ErrorCode::ioError, "a work in the order cannot be read: " + names, {}, "workUnread"}));
    }
    if (scenes.empty())
        return heap(errorEnvelope(scrivi::Error{scrivi::ErrorCode::invalidArgument, "nothing in the order to begin a story from", {}, "nothingOrdered"}));

    // The sources, before the new work is touched: their ties, their Worlds, and when each passage was written.
    std::map<std::string, std::set<std::string>> scenesOf;   // where it is → its scenes used; its projectID or version when that is not known
    std::map<std::string, std::string> titleOf;
    const auto rootOf = [&](const std::string& key) { auto at = paths.getString(key); return at.empty() ? key : at; };
    // [SP-314] Q12: of a work's versions, the first whose History holds the passage.
    const auto versions = o.getSubDoc("versions");
    const auto holder = [&](const scrivi::trunk::BeginScene& s) {
        const auto held = versions.getStringArray(s.projectID);
        if (held.size() < 2) return rootOf(s.projectID);
        std::lock_guard<std::mutex> lock(wholeHistoryMutex());
        for (const auto& root : held) {
            std::error_code gone;
            if (std::filesystem::exists(join(root, "project.json"), gone) && wholeHistoryFor(root, true).history.service->nodes().contains(s.eventID)) return root;
        }
        return rootOf(s.projectID);
    };
    for (auto& s : scenes) {
        if (s.projectID.empty()) continue;
        s.source = s.source.empty() ? holder(s) : rootOf(s.source);
        scenesOf[s.source].insert(s.sceneID);
        titleOf[s.source] = s.workTitle;
    }
    std::map<std::string, std::string> wanted;   // worldID → a name for it, from the Mosaic's object tiles (Q5)
    for (std::size_t i = 0; i < state.arraySize("tiles"); ++i) {
        const auto t = state.arrayItem("tiles", i);
        if (t.getString("kind") != "object") continue;
        wanted.emplace(t.getString("worldID"), t.getString("displayName"));
        scenesOf[rootOf(t.getString("projectID"))];
    }
    std::map<std::string, std::string> skipped;   // name → why
    std::map<std::string, BeginSource> sources;
    std::map<std::string, std::pair<std::string, std::string>> worlds;
    progress->at(kBeginRead / 2);
    double sourcesRead = 0;
    for (const auto& [root, used] : scenesOf) {
        auto source = beginSource(root, used, [&](double f) { progress->at(kBeginRead / 2 * (1 + (sourcesRead + f) / double(scenesOf.size()))); });
        ++sourcesRead;
        if (!source) {
            if (!used.empty()) skipped[titleOf[root]] = "work";
            continue;
        }
        for (const auto& [w, at] : source->worlds)
            if (auto& known = worlds[w]; known.second.empty()) known = at;
        sources.emplace(root, std::move(*source));
        JsonDoc ask;
        std::vector<std::size_t> which;
        for (std::size_t i = 0; i < scenes.size(); ++i) {
            if (scenes[i].source != root || !scenes[i].takenAt.empty()) continue;
            JsonDoc p;
            p.setString("eventID", scenes[i].eventID);
            p.setString("sceneID", scenes[i].sceneID);
            p.setInt64("offsetUtf8", static_cast<int64_t>(scenes[i].offset));
            p.setInt64("length", static_cast<int64_t>(scenes[i].length));
            ask.appendToArray("passages", std::move(p));
            which.push_back(i);
        }
        if (which.empty()) continue;
        const char* raw = scrivi_trunk_follow(root.c_str(), ask.dump(-1).c_str());   // for `takenAt`; a work it cannot read has none
        const auto found = scrivi::util::parseJson(raw);
        scrivi_free(raw);
        if (!found.ok() || !found.value().getBool("ok")) continue;
        const auto r = found.value().getSubDoc("result");
        for (std::size_t k = 0; k < which.size(); ++k) scenes[which[k]].takenAt = r.arrayItem("passages", k).getString("takenAt");
    }

    progress->at(kBeginRead);
    const auto np = o.getSubDoc("newProject");
    const std::string root = np.getString("projectRootPath"), title = np.getString("title");
    if (root.empty() || title.empty())
        return heap(errorEnvelope(scrivi::ErrorCode::invalidArgument, "newProject needs its projectRootPath and title"));
    SCRIVI_PROJECT_WRITE(root.c_str());
    std::error_code ec;
    if (std::filesystem::exists(root, ec))   // never over anything already there — so a failure below removes only what this made
        return heap(errorEnvelope(scrivi::Error{scrivi::ErrorCode::invalidArgument, "something with that name is already there; choose another name or place", root, "exists"}));
    struct Undo {   // Q8: all or nothing, whatever ends it
        const std::string& root;
        bool done = false;
        ~Undo() { std::error_code e; if (!done) std::filesystem::remove_all(root, e); }
    } undo{root};
    std::filesystem::create_directories(root, ec);   // the place is taken, or refused, before anything is made
    if (ec) return heap(errorEnvelope(scrivi::Error{scrivi::ErrorCode::ioError, "the new work's folder could not be made: " + ec.message(), root, {}}));

    // Made on this machine's disk and then copied: written a file at a time where it goes, 100 passages took 80 s on a share (SP-311 Q5).
    const Scratch scratch;
    const std::string& build = scratch.root;

    auto svc = abiServices();
    const scrivi::AuthorshipRef author{scrivi::IdentityID{np.getString("identityID")}, scrivi::PersonaID{np.getString("personaID")},
                                       np.getString("displayName")};
    scrivi::CreateProjectRequest req;
    req.projectRootPath = build;
    req.appSupportRoot  = S(appSupportRoot);
    req.title           = title;
    req.slug            = np.getString("slug").empty() ? scrivi::util::makeSlug(title) : np.getString("slug");
    req.author          = author;
    auto created = core().createProject(req);
    if (!created.ok()) return heap(errorEnvelope(created.error()));
    const auto& c = created.value();
    if (const auto form = np.getString("form"); !form.empty() && form != "novel") {   // SP-247 Q5: no form reads as a Novel
        JsonDoc patch;
        patch.setString("form", form);
        if (auto r = scrivi::keep::setLiterary(*svc.fileSystem, build, patch); !r.ok()) return heap(errorEnvelope(r.error()));
    }
    if (!scenes[0].chapterTitle.empty()) {
        scrivi::manuscript::ChapterRenamer renamer{svc};
        auto path = renamer.findChapterMetadataPath(build, c.firstChapterID);
        if (!path.ok()) return heap(errorEnvelope(path.error()));
        if (auto r = renamer.rename({build, path.value(), scenes[0].chapterTitle}); !r.ok()) return heap(errorEnvelope(r.error()));
    }
    scrivi::manuscript::PasteFragmentRequest paste;
    paste.projectRootPath = build;
    paste.appSupportRoot  = req.appSupportRoot;
    paste.projectID       = c.project.projectID;
    paste.author          = author;
    paste.caretSceneID    = c.firstSceneID;
    paste.firstPieceNamesTarget = true;
    paste.onPiece = [&](std::size_t i) { progress->at(kBeginRead + (kBeginWritten - kBeginRead) * double(i) / double(scenes.size())); };
    for (std::size_t i = 0; i < scenes.size(); ++i) {
        const auto& s = scenes[i];
        scrivi::manuscript::FragmentPiece piece;
        piece.opensWith = i == 0 ? scrivi::manuscript::OpensWith::None
                        : s.opensChapter ? scrivi::manuscript::OpensWith::Chapter : scrivi::manuscript::OpensWith::Scene;
        piece.chapterTitle = s.chapterTitle;
        piece.sceneTitle = s.title;
        piece.text = s.text;
        scrivi::schemas::SceneMetaData seed;
        seed.sceneID.value = "seed";
        seed.status  = s.status.empty() ? "draft" : s.status;
        seed.outline = s.outline;
        seed.tags    = s.tags;
        seed.todo    = s.todo;
        if (!s.projectID.empty()) {
            JsonDoc from;
            from.setString("projectID", s.projectID);
            from.setString("workTitle", s.workTitle);
            from.setString("eventID", s.eventID);
            from.setString("sceneID", s.sceneID);
            from.setInt64("offsetUtf8", static_cast<int64_t>(s.offset));
            from.setInt64("length", static_cast<int64_t>(s.length));
            if (!s.chapterFrom.empty()) from.setString("chapterTitle", s.chapterFrom);
            if (!s.sceneFrom.empty()) from.setString("sceneTitle", s.sceneFrom);
            if (!s.takenAt.empty()) from.setString("takenAt", s.takenAt);
            from.setString("mosaicID", id);
            from.setString("mosaicEventID", stateID);
            seed.origin = from.dump(-1);
        }
        piece.sceneMeta = scrivi::schemas::serializeSceneMeta(seed);
        paste.fragment.pieces.push_back(std::move(piece));
    }
    auto pasted = scrivi::manuscript::FragmentPaster{svc}.paste(paste);
    if (!pasted.ok()) return heap(errorEnvelope(pasted.error()));
    std::vector<std::string> made{c.firstSceneID.value};
    for (const auto& s : pasted.value().createdSceneIDs) made.push_back(s.value);
    if (made.size() != scenes.size()) return heap(errorEnvelope(scrivi::ErrorCode::internalError, "the new work has not every scene"));
    scrivi::OpenSceneRequest first;   // it opens at its beginning: the paste left the writing place at its last scene
    first.projectRootPath = build;
    first.appSupportRoot  = req.appSupportRoot;
    first.projectID       = c.project.projectID;
    first.sceneID         = c.firstSceneID;
    if (auto r = core().openScene(first); !r.ok()) return heap(errorEnvelope(r.error()));

    progress->at(kBeginWritten);
    // Q5: the World objects its source scenes are tied to, by reference. Nothing here is fatal: what cannot be tied is said.
    scrivi::worlds::WorldStore worldStore{svc};
    std::map<std::string, bool> added;
    const auto addWorld = [&](const std::string& worldID) {
        if (const auto it = added.find(worldID); it != added.end()) return it->second;
        const auto w = worlds.find(worldID);
        return added[worldID] = w != worlds.end() && !w->second.second.empty() && worldStore.addWorld(build, w->second.second).ok();
    };
    for (const auto& [worldID, name] : wanted)
        if (!addWorld(worldID)) skipped[name] = "world";
    scrivi::objects::RelationshipStore graph{svc};
    scrivi::objects::RelationTypeStore types{svc};
    std::size_t links = 0;
    std::set<std::string> linkedKinds, typed;
    std::vector<scrivi::objects::RelationshipStore::Draft> drafts;
    std::vector<const BeginSource::Tie*> drafted;
    for (std::size_t i = 0; i < scenes.size(); ++i) {
        const auto source = sources.find(scenes[i].source);
        if (source == sources.end()) continue;
        const auto ties = source->second.ties.find(scenes[i].sceneID);
        if (ties == source->second.ties.end()) continue;
        for (const auto& t : ties->second) {
            if (t.pending || !addWorld(t.worldID)) { skipped[t.name] = "world"; continue; }
            if (typed.insert(t.type.code).second && !types.find(build, t.type.code).ok()) (void)types.upsert(build, t.type);   // the writer's own relation type
            drafts.push_back({t.objectID, made[i], t.type.code, t.note});   // `createMany` puts the ends the way the type wants them
            drafted.push_back(&t);
        }
    }
    const auto tied = graph.createMany(build, drafts);
    for (std::size_t i = 0; i < tied.size(); ++i) {
        if (tied[i].ok()) { ++links; linkedKinds.insert(drafted[i]->kind); }
        else skipped[drafted[i]->name] = "link";
    }

    progress->at(kBeginLinked);
    {   // Q6: its History begins here.
        auto& s = singleton();
        scrivi::history::HistoryStore history(historyDirFor(build), &s.fileSystem, &s.clock);
        bool loaded = false;
        if (!history.openOrCreate(mintHistoryID("ses"), nowTimestamp(), loaded))
            return heap(errorEnvelope(scrivi::ErrorCode::ioError, "the new work's History could not be begun"));
        scrivi::history::BarrierParams p;
        p.timestamp = nowTimestamp();
        p.barrierKind = "begin";
        p.barrierNote = "Begun from a Mosaic";
        for (std::size_t i = 0; i < scenes.size(); ++i) p.sceneTexts[made[i]] = scenes[i].text;
        (void)recordBarrierOn(history, p);
        history.recordClose();
        history.checkpoint();
    }
    for (const auto& [worldID, there] : added) {   // each World's path is kept relative to the work: from where it is going, not from here
        if (!there) continue;
        auto binding = worldStore.loadBinding(build, worldID);
        if (!binding.ok()) return heap(errorEnvelope(binding.error()));
        const auto rel = std::filesystem::relative(worlds.at(worldID).second, root, ec);
        binding.value().reference.lastKnownPath = ec ? std::string{} : rel.string();
        if (auto r = worldStore.saveBinding(build, binding.value()); !r.ok()) return heap(errorEnvelope(r.error()));
    }
    ec = copyTree(build, root, [&](double f) { progress->at(kBeginLinked + (1 - kBeginLinked) * f); });
    if (ec) return heap(errorEnvelope(scrivi::Error{scrivi::ErrorCode::ioError, "the new work could not be written: " + ec.message(), root, {}}));
    undo.done = true;
    out.setString("projectRoot", root);
    out.setString("projectID", c.project.projectID.value);
    out.setInt64("links", static_cast<int64_t>(links));
    for (const auto& k : linkedKinds) out.appendStringToArray("linkedKinds", k);
    for (const auto& [name, why] : skipped) {
        JsonDoc e;
        e.setString("name", name);
        e.setString("why", why);
        out.appendToArray("skipped", std::move(e));
    }
    return heap(okEnvelope(std::move(out)));
  });
}

// UNLOCKED: it never waits for the begin it asks about ([I-0450]).
const char* scrivi_mosaic_begin_progress(const char* projectRootPath) {
    SCRIVI_PROJECT_UNLOCKED(projectRootPath);
  return guarded([&]() -> const char* {
    JsonDoc out;
    if (const auto f = BeginProgress::of(S(projectRootPath))) {
        out.setDouble("fraction", *f);
        if (*f < kBeginRead) out.setBool("reading", true);
    }
    return heap(okEnvelope(std::move(out)));
  });
}

const char* scrivi_trunk_index_status(const char* projectRootPath) {
    SCRIVI_PROJECT_READ(projectRootPath);
  return guarded([&]() -> const char* {
    SCRIVI_REQUIRE_PATH(projectRootPath, "projectRootPath");
    const std::string root = S(projectRootPath);
    JsonDoc out;
    auto bytes = singleton().fileSystem.readTextFile(trunkIndexPath(root));
    std::vector<std::string> events;
    std::optional<scrivi::trunk::WordIndex> loaded;
    if (bytes.ok()) loaded = scrivi::trunk::WordIndex::deserialize(bytes.value(), events);
    if (!loaded) {
        out.setString("state", "missing");   // absent, torn, or from another version: the next search builds it
        return heap(okEnvelope(std::move(out)));
    }
    // Read and let go (not the walk's cache, which would keep the whole history in memory for a status line).
    scrivi::abi::projectLockEntry(projectRootPath).queue.waitFor(0, std::chrono::milliseconds(-1));
    const auto whole = scrivi::history::HistoryStore::loadWhole(historyDirFor(root), &singleton().fileSystem);
    const auto& nodes = whole.service->nodes();
    bool behind = events.size() != nodes.size();
    for (const auto& id : events) if (!behind && !nodes.contains(id)) behind = true;
    out.setString("state", behind ? "behind" : "built");
    out.setInt64("bytes", static_cast<int64_t>(bytes.value().size()));
    out.setInt64("events", static_cast<int64_t>(events.size()));
    out.setInt64("words", static_cast<int64_t>(loaded->hits.size()));
    out.setString("unicode", scrivi::trunk::unicodeVersion());
    return heap(okEnvelope(std::move(out)));
  });
}

} // extern "C"
