#include "ScriviBridge.hpp"

#include "AsyncCall.hpp"
#include "PackageFolderDialog.hpp"

#include <QCoreApplication>
#include <QFileDialog>
#include <QThread>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>

#include <scrivi/scrivi.h>

#include <atomic>

// SP-173 (D5): see ScriviBridge::lastCallFailed(). Starts false: no call has failed before this thread's first call.
static thread_local bool tlsLastCallFailed = false;

bool ScriviBridge::lastCallFailed() const { return tlsLastCallFailed; }

// SP-173 (D2): the project revision the last call on THIS thread reported (-1 when it carried none). Per thread, as the
// failure flag, so a worker's call cannot change what the main thread reads.
static thread_local qint64 tlsLastRevision = -1;

qint64 ScriviBridge::lastRevision() const { return tlsLastRevision; }

// SP-173 (Q1, user: "concerned that [an exclusive lock] will increase delays"): every wait for a project's lock the core
// reported (`lockWaitMs`, present when ≥ 1 ms), summed across all threads, so the load log can print what the lock COST.
static std::atomic<qint64> gLockWaitTotalMs{0};
static std::atomic<qint64> gLockWaitCount{0};
static std::atomic<qint64> gLockWaitMaxMs{0};

ScriviBridge::LockWaitStats ScriviBridge::lockWaitStats()
{
    return {gLockWaitTotalMs.load(), gLockWaitCount.load(), gLockWaitMaxMs.load()};
}

static std::atomic<qint64> gGuiThreadCalls{0};   // EP-053 S2a baseline
static bool onGuiThread()
{
    return QCoreApplication::instance() != nullptr && QThread::currentThread() == QCoreApplication::instance()->thread();
}
std::function<void(const ScriviBridge::GuiCoreCall&)>& ScriviBridge::guiCoreCallObserver()
{
    static std::function<void(const GuiCoreCall&)> observer;
    return observer;
}

std::function<void(const ScriviBridge::GuiCoreCall&)>& ScriviBridge::workerCoreCallObserver()
{
    static std::function<void(const GuiCoreCall&)> observer;
    return observer;
}

// [SP-188] AC11: hands a project call's `trace` (and its lock wait) to the GUI-thread or the worker observer. Both envelope
// readers call it.
static void reportGuiCoreCall(const QJsonObject& root)
{
    auto& observer = onGuiThread() ? ScriviBridge::guiCoreCallObserver() : ScriviBridge::workerCoreCallObserver();
    if (!root.contains(QStringLiteral("trace")) || !observer) { return; }
    const QJsonObject t = root.value(QStringLiteral("trace")).toObject();
    observer({t.value(QStringLiteral("endpoint")).toString(),
                                         static_cast<qint64>(t.value(QStringLiteral("ms")).toDouble()),
                                         static_cast<qint64>(t.value(QStringLiteral("fileOps")).toDouble()),
                                         static_cast<qint64>(root.value(QStringLiteral("lockWaitMs")).toDouble())});
}
qint64 ScriviBridge::guiThreadCallCount() { return gGuiThreadCalls.load(); }

// RAII guard for the heap-allocated JSON strings ScriviCore returns. Every
// scrivi_* return value MUST reach scrivi_free() exactly once; this makes that
// automatic across early returns.
namespace {
class ScriviString
{
public:
    explicit ScriviString(const char* p) : ptr_(p) {}
    ~ScriviString() { scrivi_free(ptr_); }
    ScriviString(const ScriviString&) = delete;
    ScriviString& operator=(const ScriviString&) = delete;

    [[nodiscard]] QString toQString() const
    {
        return ptr_ ? QString::fromUtf8(ptr_) : QString();
    }

private:
    const char* ptr_;
};
} // namespace

// ---------------------------------------------------------------------------
// I-0191 / AC6 — the `qstring.toUtf8().constData()` pattern is SAFE AS WRITTEN.
// ---------------------------------------------------------------------------
//
// Every scrivi_* call below passes `qstring.toUtf8().constData()`: a pointer into
// a TEMPORARY QByteArray. That shape is the classic dangling-pointer bug, and
// I-0191 asked whether it was the source of the junk `appSupportRoot` bytes that
// produced control-character directories in the repo root.
//
// Audited 2026-09-07: it is NOT. A temporary lives until the end of the FULL
// EXPRESSION that created it, which here is the scrivi_* call itself — so every
// pointer is valid for the whole duration of the callee. Checked mechanically
// across platforms/linux/src: all 265 occurrences are direct call arguments, and
// NONE is ever bound to a variable, captured by a lambda, or kept past the call.
//
// ⚠️ The rule that keeps it safe: NEVER hoist one of these into a local.
//
//     const char* p = s.toUtf8().constData();   // ⚠️ DANGLING — QByteArray dies here
//     scrivi_foo(p);                            //    reads freed memory
//
// Bind the QByteArray first if a pointer must outlive the expression:
//
//     const QByteArray bytes = s.toUtf8();
//     scrivi_foo(bytes.constData());            // ✅ valid while `bytes` is in scope
//
// Compare I-0122 (commit b3a86ce): a stack-use-after-scope that stayed green for
// weeks because arm64 happened to leave the freed bytes intact, and only the
// x86-64 sanitized CI leg could see it. A local repro on the dev Mac is not
// evidence for this class of defect.

ScriviBridge::ScriviBridge(QObject* parent) : QObject(parent) {}

ScriviBridge::ScriviBridge(const Identity& identity, QObject* parent)
    : QObject(parent),
      ready_(identity.ready),
      identityID_(identity.identityID),
      personaID_(identity.personaID),
      displayName_(identity.displayName)
{
}

WorkerBridge::Handle WorkerBridge::handleFor(ScriviBridge* source)
{
    // ⚠️ `deleteLater`, not `delete`: the last owner may be the worker, and the relay belongs to the GUI thread.
    std::shared_ptr<ScriviBridgeRelay> relay(new ScriviBridgeRelay, [](ScriviBridgeRelay* r) { r->deleteLater(); });
    if (source != nullptr) {
        // ⚠️ QUEUED: the worker emits on its own thread; the listeners (an error label) are widgets.
        QObject::connect(relay.get(), &ScriviBridgeRelay::errorOccurred, source, &ScriviBridge::errorOccurred,
                         Qt::QueuedConnection);
    }
    return {source != nullptr ? source->identity() : ScriviBridge::Identity{}, std::move(relay)};
}

WorkerBridge::WorkerBridge(const Handle& handle) : relay_(handle.relay), bridge_(handle.identity)
{
    // DIRECT: the relay re-emits on this (the worker's) thread; its own connections are the queued ones.
    QObject::connect(&bridge_, &ScriviBridge::errorOccurred, relay_.get(), &ScriviBridgeRelay::errorOccurred,
                     Qt::DirectConnection);
}

void ScriviBridge::bootstrap(const QString& displayName,
                             const QString& appSupportRoot)
{
    if (ready_) {
        return;   // idempotent — identity is resolved once per process
    }

    const QVariantMap result = ensureLocalIdentity(displayName, appSupportRoot);
    if (result.isEmpty() || !result.contains(QStringLiteral("identityID"))) {
        // ensureLocalIdentity already emitted errorOccurred; leave ready_ false.
        return;
    }

    identityID_  = result.value(QStringLiteral("identityID")).toString();
    personaID_   = result.value(QStringLiteral("defaultPersonaID")).toString();
    displayName_ = result.value(QStringLiteral("displayName")).toString();
    ready_       = true;
    emit readyChanged();
}

QVariantMap ScriviBridge::ensureLocalIdentity(const QString& displayName,
                                              const QString& appSupportRoot)
{
    const ScriviString envelope(
        scrivi_ensure_local_identity(displayName.toUtf8().constData(),
                                     appSupportRoot.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::createProject(const QString& projectRootPath,
                                        const QString& appSupportRoot,
                                        const QString& title,
                                        const QString& slug,
                                        const QString& author)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }

    const ScriviString envelope(
        scrivi_create_project(projectRootPath.toUtf8().constData(),
                              appSupportRoot.toUtf8().constData(),
                              title.toUtf8().constData(),
                              slug.toUtf8().constData(),
                              identityID_.toUtf8().constData(),
                              personaID_.toUtf8().constData(),
                              (author.trimmed().isEmpty() ? displayName_ : author.trimmed()).toUtf8().constData()));
    QVariantMap created = parseEnvelope(envelope.toQString());
    if (!created.isEmpty()) {
        rememberPenName(appSupportRoot, author);   // SP-210 Q3: a name typed as an author joins the menu
    }
    return created;
}

void ScriviBridge::rememberPenName(const QString& appSupportRoot, const QString& name)
{
    const QString n = name.trimmed();
    if (n.isEmpty()) {
        return;
    }
    const QVariantMap menu = getPenNames(appSupportRoot);
    QStringList names = menu.value(QStringLiteral("penNames")).toStringList();
    if (names.contains(n)) {
        return;
    }
    QString def = menu.value(QStringLiteral("default")).toString();
    names.append(n);
    putPenNames(appSupportRoot, names, def.isEmpty() ? n : def);   // the first name becomes the default
}

namespace {
// T-0628 (SP-315 Q9): what was kept while the project was away is saved before anything reads the project; if it went away
// again halfway, that is the open's answer.
QString openEnvelope(const QByteArray& root, const QByteArray& appSupport, const QByteArray& identity)
{
    const ScriviString kept(scrivi_restore_kept_writes(root.constData(), appSupport.constData()));
    if (!QJsonDocument::fromJson(kept.toQString().toUtf8()).object().value(QStringLiteral("ok")).toBool()) { return kept.toQString(); }
    const ScriviString opened(scrivi_open_project(root.constData(), appSupport.constData(), identity.constData()));
    return opened.toQString();
}
}  // namespace

QVariantMap ScriviBridge::openProject(const QString& projectRootPath,
                                      const QString& appSupportRoot)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }

    const QString envelope = openEnvelope(projectRootPath.toUtf8(), appSupportRoot.toUtf8(), identityID_.toUtf8());
    // parseEnvelope returns the ok "result" (carrying "mode" for ready /
    // repairRequired) or, for a cannotOpen / other error envelope, emits
    // errorOccurred and returns {}.
    return parseEnvelope(envelope);
}

QVariantList ScriviBridge::keptConflicts(const QString& projectRootPath, const QString& appSupportRoot)
{
    const ScriviString envelope(scrivi_restore_kept_writes(projectRootPath.toUtf8().constData(), appSupportRoot.toUtf8().constData()));
    return QJsonDocument::fromJson(envelope.toQString().toUtf8()).object().value(QStringLiteral("result")).toObject()
        .value(QStringLiteral("conflicts")).toArray().toVariantList();
}

void ScriviBridge::forgetKeptConflicts(const QString& projectRootPath, const QString& appSupportRoot)
{
    scrivi_free(scrivi_forget_kept_conflicts(projectRootPath.toUtf8().constData(), appSupportRoot.toUtf8().constData()));
}

bool ScriviBridge::keepHeldWrites(const QString& projectRootPath, const QString& appSupportRoot)
{
    const ScriviString envelope(scrivi_keep_held_writes(projectRootPath.toUtf8().constData(), appSupportRoot.toUtf8().constData()));
    parseEnvelope(envelope.toQString());
    return !lastCallFailed();
}

void ScriviBridge::openProjectAsync(const QString& projectRootPath,
                                    const QString& appSupportRoot)
{
    // SP-144 / [I-0232]. See the header for the measurement this removes.
    if (!ready_) {
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        emit projectOpenFailed();
        return;
    }

    // ⚠️ ONLY THE C ABI CALL CROSSES TO THE WORKER THREAD. `AsyncCall`'s header
    // states the rule: the callable may touch the C ABI and its own locals, and
    // NOTHING owned by the UI thread. ✅ So the worker returns the RAW envelope
    // STRING, and `parseEnvelope` — which emits `errorOccurred` and mutates
    // `tlsLastCallFailed` — runs in `onDone`, back on the UI thread.
    //
    // ⚠️ THAT SPLIT IS THE WHOLE POINT, and getting it wrong is [I-0199]: the
    // shipped [I-0195] fix touched `progressBar_` from off the UI thread, which
    // is why its progress bar never appeared.
    //
    // ⚠️ Captured BY VALUE — a QString reference into a QML frame can dangle
    // long before the worker finishes.
    const QByteArray rootUtf8     = projectRootPath.toUtf8();
    const QByteArray appSupUtf8   = appSupportRoot.toUtf8();
    const QByteArray identityUtf8 = identityID_.toUtf8();

    AsyncCall::run<QString>(
        this,
        [rootUtf8, appSupUtf8, identityUtf8]() -> QString {
            return openEnvelope(rootUtf8, appSupUtf8, identityUtf8);
        },
        // ⚠️ Takes QString BY VALUE, matching `AsyncCall::run`'s
        // `std::function<void(T)>` exactly — a `const T&` parameter does not
        // deduce against it.
        [this](QString envelope) {
            const QVariantMap result = parseEnvelope(envelope);

            // ⚠️ AN EMPTY MAP IS AMBIGUOUS AND MUST NOT BE THE TEST. `parseEnvelope`
            // returns {} both for a FAILED call and for an ok envelope with an
            // empty result — `appendToArray` omits a key entirely for an empty
            // list, so `{}` is a legitimate success shape. ✅ `lastCallFailed()`
            // exists precisely to separate the two, and is set by the
            // `parseEnvelope` call immediately above.
            if (lastCallFailed()) {
                // errorOccurred already fired with the detail.
                emit projectOpenFailed();
                return;
            }
            emit projectOpened(result);
        },
        [this]() {
            // ⚠️ The worker is still parked inside a blocking read — it is not
            // cancelled and must not be re-fired in a loop. See AsyncCall.hpp.
            emit projectOpenTimedOut();
        },
        AsyncCall::kProjectOpenTimeoutMs);
}

void ScriviBridge::closeProject(const QString& projectRootPath)
{
    // EP-039 T-0512. ⚠️ Deliberately does NOT check `ready_` and does NOT emit
    // errorOccurred: this runs on a TEARDOWN path, where the useful behaviour is to
    // release whatever the core is holding and say nothing. ✅ Closing a project the
    // core never indexed is a no-op by design, so there is no failure to report.
    if (projectRootPath.isEmpty()) { return; }
    const ScriviString envelope(
        scrivi_close_project(projectRootPath.toUtf8().constData()));
    Q_UNUSED(envelope);
}

QVariantMap ScriviBridge::openScene(const QString& projectRootPath,
                                    const QString& appSupportRoot,
                                    const QString& projectID,
                                    const QString& sceneID)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }

    const ScriviString envelope(
        scrivi_open_scene(projectRootPath.toUtf8().constData(),
                          appSupportRoot.toUtf8().constData(),
                          projectID.toUtf8().constData(),
                          sceneID.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::openSceneForBulkLoad(const QString& projectRootPath,
                                               const QString& appSupportRoot,
                                               const QString& projectID,
                                               const QString& sceneID)
{
    // SP-144 — see the header. Differs from openScene ONLY in the endpoint it
    // calls; the envelope, the error handling and the restore are identical.
    if (!ready_) {
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }

    const ScriviString envelope(
        scrivi_open_scene_for_bulk_load(projectRootPath.toUtf8().constData(),
                                        appSupportRoot.toUtf8().constData(),
                                        projectID.toUtf8().constData(),
                                        sceneID.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::setExpandedChapters(const QString& projectRootPath,
                                              const QString& appSupportRoot,
                                              const QString& projectID,
                                              const QStringList& chapterIDs)
{
    const QByteArray json = QJsonDocument(QJsonArray::fromStringList(chapterIDs)).toJson(QJsonDocument::Compact);
    const ScriviString envelope(
        scrivi_set_expanded_chapters(projectRootPath.toUtf8().constData(),
                                     appSupportRoot.toUtf8().constData(),
                                     projectID.toUtf8().constData(),
                                     json.constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::saveScene(const QString& projectID,
                                    const QString& projectRootPath,
                                    const QString& appSupportRoot,
                                    const QString& sceneID,
                                    const QString& sceneMetadataPath,
                                    const QString& sceneContentPath,
                                    const QString& markdown,
                                    long long selectionAnchor,
                                    long long selectionFocus,
                                    double scroll)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }

    const ScriviString envelope(
        scrivi_save_scene(projectID.toUtf8().constData(),
                          projectRootPath.toUtf8().constData(),
                          appSupportRoot.toUtf8().constData(),
                          sceneID.toUtf8().constData(),
                          sceneMetadataPath.toUtf8().constData(),
                          sceneContentPath.toUtf8().constData(),
                          markdown.toUtf8().constData(),
                          selectionAnchor,
                          selectionFocus,
                          scroll,
                          identityID_.toUtf8().constData(),
                          personaID_.toUtf8().constData(),
                          displayName_.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::enqueueSaveScenes(const QString& projectID, const QString& projectRootPath,
                                            const QString& appSupportRoot, const QVariantList& scenes)
{
    if (!ready_) {
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const QJsonObject request{{QStringLiteral("projectID"), projectID},
                              {QStringLiteral("appSupportRoot"), appSupportRoot},
                              {QStringLiteral("identityID"), identityID_},
                              {QStringLiteral("personaID"), personaID_},
                              {QStringLiteral("displayName"), displayName_},
                              {QStringLiteral("scenes"), QJsonArray::fromVariantList(scenes)}};
    const ScriviString envelope(scrivi_enqueue_save_scenes(
        projectRootPath.toUtf8().constData(), QJsonDocument(request).toJson(QJsonDocument::Compact).constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::waitForWrites(const QString& projectRootPath, qint64 ticket, qint64 timeoutMs)
{
    const ScriviString envelope(scrivi_wait_for_writes(projectRootPath.toUtf8().constData(), ticket, timeoutMs));
    return parseEnvelope(envelope.toQString());
}

qint64 ScriviBridge::enqueueRangeOp(const QString& projectRootPath, QJsonObject op, const QString& rangeJson,
                                    const QString& displayName)
{
    if (!ready_) {
        tlsLastCallFailed = true;   // never reaches parseEnvelope; see fragmentPaste
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return 0;
    }
    op.insert(QStringLiteral("range"), QJsonDocument::fromJson(rangeJson.toUtf8()).object());
    op.insert(QStringLiteral("identityID"), identityID_);
    op.insert(QStringLiteral("personaID"), personaID_);
    op.insert(QStringLiteral("displayName"), displayName);
    const ScriviString envelope(scrivi_enqueue_range_op(projectRootPath.toUtf8().constData(),
                                                        QJsonDocument(op).toJson(QJsonDocument::Compact).constData()));
    return parseEnvelope(envelope.toQString()).value(QStringLiteral("ticket")).toLongLong();
}

qint64 ScriviBridge::enqueueRangePaste(const QString& projectRootPath, const QString& rangeJson, const QString& caretSceneID,
                                       long long caretByteOffset, const QString& caretSceneText, const QString& displayName)
{
    return enqueueRangeOp(projectRootPath,
                          {{QStringLiteral("op"), QStringLiteral("paste")}, {QStringLiteral("caretSceneID"), caretSceneID},
                           {QStringLiteral("caretByteOffset"), caretByteOffset},
                           {QStringLiteral("caretSceneText"), caretSceneText}},
                          rangeJson, displayName);
}

qint64 ScriviBridge::enqueueRangeCut(const QString& projectRootPath, const QString& rangeJson, const QString& displayName)
{
    return enqueueRangeOp(projectRootPath, {{QStringLiteral("op"), QStringLiteral("cut")}}, rangeJson, displayName);
}

qint64 ScriviBridge::enqueueRangeRelabel(const QString& projectRootPath, const QString& rangeJson,
                                         const QString& targetChapterID, const QString& displayName)
{
    return enqueueRangeOp(projectRootPath,
                          {{QStringLiteral("op"), QStringLiteral("relabel")},
                           {QStringLiteral("targetChapterID"), targetChapterID}},
                          rangeJson, displayName);
}

QVariantMap ScriviBridge::createScene(const QString& projectRootPath,
                                      const QString& appSupportRoot,
                                      const QString& projectID,
                                      const QString& chapterID,
                                      const QString& afterSceneID)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }

    const ScriviString envelope(
        scrivi_create_scene(projectRootPath.toUtf8().constData(),
                            appSupportRoot.toUtf8().constData(),
                            projectID.toUtf8().constData(),
                            chapterID.toUtf8().constData(),
                            afterSceneID.toUtf8().constData(),
                            "" /* beforeSceneID — Apple-only for now (EP-026 will surface it) */,
                            identityID_.toUtf8().constData(),
                            personaID_.toUtf8().constData(),
                            displayName_.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::createChapter(const QString& projectRootPath,
                                        const QString& appSupportRoot,
                                        const QString& projectID,
                                        const QString& afterChapterID)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }

    // afterChapterID positions the new chapter right after that chapter (born in place,
    // no reorder needed — EP-027 P6). Empty → append at the manuscript end.
    const ScriviString envelope(
        scrivi_create_chapter(projectRootPath.toUtf8().constData(),
                              appSupportRoot.toUtf8().constData(),
                              projectID.toUtf8().constData(),
                              identityID_.toUtf8().constData(),
                              personaID_.toUtf8().constData(),
                              displayName_.toUtf8().constData(),
                              afterChapterID.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::deleteScene(const QString& projectRootPath,
                                      const QString& sceneID)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }

    // Delete takes no author identity — it is a structural removal, not an authored
    // edit. Just the project root + the target sceneID.
    const ScriviString envelope(
        scrivi_delete_scene(projectRootPath.toUtf8().constData(),
                            sceneID.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::deleteChapter(const QString& projectRootPath,
                                        const QString& chapterID)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }

    // Removes the chapter and every scene it contains. The "chapter + all its scenes"
    // confirmation is the caller's responsibility (EditorShell, T-0251).
    const ScriviString envelope(
        scrivi_delete_chapter(projectRootPath.toUtf8().constData(),
                              chapterID.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::reorderScene(const QString& projectRootPath,
                                       const QString& sceneID,
                                       const QString& sourceChapterID,
                                       const QString& targetChapterID,
                                       const QString& afterSceneID)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }

    // Moves the scene within its chapter (source == target) or across chapters. No
    // author identity — a reorder is a structural move, not an authored edit. An empty
    // afterSceneID places it first in the target chapter.
    const ScriviString envelope(
        scrivi_reorder_scene(projectRootPath.toUtf8().constData(),
                             sceneID.toUtf8().constData(),
                             sourceChapterID.toUtf8().constData(),
                             targetChapterID.toUtf8().constData(),
                             afterSceneID.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::reorderChapter(const QString& projectRootPath,
                                         const QString& chapterID,
                                         const QString& afterChapterID)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }

    // Moves the chapter to sit after afterChapterID (empty = front). No author identity.
    const ScriviString envelope(
        scrivi_reorder_chapter(projectRootPath.toUtf8().constData(),
                               chapterID.toUtf8().constData(),
                               afterChapterID.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::renameScene(const QString& projectRootPath,
                                      const QString& metadataPath,
                                      const QString& newTitle)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }

    // Writes the scene's sidecar `title`. A blank/whitespace title is passed through
    // as-is (ScriviCore stores it empty = "no custom title"); the caller decides the
    // navigator fallback. No author identity — rename is a metadata edit, not authored.
    const ScriviString envelope(
        scrivi_rename_scene(projectRootPath.toUtf8().constData(),
                            metadataPath.toUtf8().constData(),
                            newTitle.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::renameChapter(const QString& projectRootPath,
                                        const QString& metadataPath,
                                        const QString& newTitle)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }

    // `metadataPath` is the CHAPTER's metadata path (open_project's
    // `chapterMetadataPath`). Blank/whitespace clears the custom title.
    const ScriviString envelope(
        scrivi_rename_chapter(projectRootPath.toUtf8().constData(),
                              metadataPath.toUtf8().constData(),
                              newTitle.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::getTimeline(const QString& projectRootPath)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }

    // Read-only; no author identity. Returns {timelineID, epochLabel, projectID,
    // createdAt}. The timeline C ABI is already exported (EP-016) — scrivi.h untouched.
    const ScriviString envelope(
        scrivi_get_timeline(projectRootPath.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::getSceneStoryTime(const QString& projectRootPath,
                                            const QString& sceneID)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }

    // Read-only; no author identity. Returns the scene's story-time block
    // (gapMs/durationMs drive the dot chain; offsetSource/bandID for later sprints).
    const ScriviString envelope(
        scrivi_get_scene_story_time(projectRootPath.toUtf8().constData(),
                                    sceneID.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::setSceneStoryTime(const QString& projectRootPath,
                                            const QString& sceneID,
                                            long long offsetMs,
                                            const QString& source,
                                            long long gapMs,
                                            long long durationMs,
                                            const QString& durationSource)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }

    // Structural (timeline placement), no author identity. `gapMs` is canonical; the
    // endpoint recomputes/persists this scene's block. Chain propagation to later
    // scenes is the caller's job (EditorShell, T-0328), one setSceneStoryTime each.
    const ScriviString envelope(
        scrivi_set_scene_story_time(projectRootPath.toUtf8().constData(),
                                    sceneID.toUtf8().constData(),
                                    offsetMs,
                                    source.toUtf8().constData(),
                                    gapMs,
                                    durationMs,
                                    durationSource.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::getStoryStructure(const QString& projectRootPath)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(
        scrivi_get_story_structure(projectRootPath.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::setStoryStructure(const QString& projectRootPath,
                                            const QString& structureID,
                                            const QString& bandLayoutJSON)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(
        scrivi_set_story_structure(projectRootPath.toUtf8().constData(),
                                   structureID.toUtf8().constData(),
                                   bandLayoutJSON.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::updateBandLayout(const QString& projectRootPath,
                                           const QString& bandLayoutJSON)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(
        scrivi_update_band_layout(projectRootPath.toUtf8().constData(),
                                  bandLayoutJSON.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::removeStoryStructure(const QString& projectRootPath)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(
        scrivi_remove_story_structure(projectRootPath.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::assignSceneToBand(const QString& projectRootPath,
                                            const QString& sceneID,
                                            const QString& bandID)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(
        scrivi_assign_scene_to_band(projectRootPath.toUtf8().constData(),
                                    sceneID.toUtf8().constData(),
                                    bandID.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::unassignSceneFromBand(const QString& projectRootPath,
                                                const QString& sceneID)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(
        scrivi_unassign_scene_from_band(projectRootPath.toUtf8().constData(),
                                        sceneID.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

// --- Historical events + imported timelines + export (EP-025 / SP-082, T-0340) ---
// Thin wrappers over the timeline-events C ABI (scrivi.h 270-291, complete since
// EP-016; untouched). Same shape as the story-structure wrappers above: ready_ guard,
// RAII ScriviString, parseEnvelope. No author identity (empty identity args) — a
// historical event is worldbuilding data, not an authored persona artefact, matching
// how story-time is written (T-0325).

QVariantMap ScriviBridge::createHistoricalEvent(const QString& projectRootPath,
                                                const QString& title,
                                                long long offsetMs,
                                                const QString& description,
                                                const QString& tagsJSON)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(
        scrivi_create_historical_event(projectRootPath.toUtf8().constData(),
                                       title.toUtf8().constData(),
                                       static_cast<int64_t>(offsetMs),
                                       description.toUtf8().constData(),
                                       tagsJSON.toUtf8().constData(),
                                       "", "", ""));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::updateHistoricalEvent(const QString& projectRootPath,
                                                const QString& eventID,
                                                const QString& title,
                                                long long offsetMs,
                                                const QString& description,
                                                const QString& tagsJSON)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(
        scrivi_update_historical_event(projectRootPath.toUtf8().constData(),
                                       eventID.toUtf8().constData(),
                                       title.toUtf8().constData(),
                                       static_cast<int64_t>(offsetMs),
                                       description.toUtf8().constData(),
                                       tagsJSON.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::deleteHistoricalEvent(const QString& projectRootPath,
                                                const QString& eventID)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(
        scrivi_delete_historical_event(projectRootPath.toUtf8().constData(),
                                       eventID.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::getInspectorLayout(const QString& projectRootPath)
{
    if (!ready_) {
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(
        scrivi_get_inspector_layout(projectRootPath.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::getProjectSettings(const QString& projectRootPath)
{
    if (!ready_) {
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_get_project_settings(projectRootPath.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::putProjectSettings(const QString& projectRootPath, const QString& documentJson)
{
    if (!ready_) {
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_put_project_settings(projectRootPath.toUtf8().constData(),
                                                            documentJson.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::getAuthors(const QString& rootPath, const QString& projectRootPath)
{
    if (!ready_) {
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_get_authors(rootPath.toUtf8().constData(), identityID_.toUtf8().constData(),
                                                   projectRootPath.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::setAuthors(const QString& rootPath, const QVariantList& authors)
{
    QJsonArray list;
    for (const QVariant& a : authors) {
        const QVariantMap m = a.toMap();
        QJsonObject o{{QStringLiteral("displayName"), m.value(QStringLiteral("displayName")).toString()}};
        const QString id = m.value(QStringLiteral("personaID")).toString();
        if (!id.isEmpty()) {
            o.insert(QStringLiteral("personaID"), id);
        }
        list.append(o);
    }
    const QByteArray json = QJsonDocument(QJsonObject{{QStringLiteral("authors"), list}}).toJson(QJsonDocument::Compact);
    const ScriviString envelope(scrivi_set_authors(rootPath.toUtf8().constData(), json.constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::setWritingAs(const QString& rootPath, const QString& personaID)
{
    if (!ready_) {
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_set_writing_as(rootPath.toUtf8().constData(), identityID_.toUtf8().constData(),
                                                      personaID.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::getPenNames(const QString& appSupportRoot)
{
    const ScriviString envelope(scrivi_get_pen_names(appSupportRoot.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::putPenNames(const QString& appSupportRoot, const QStringList& penNames, const QString& defaultName)
{
    const QJsonObject doc{{QStringLiteral("penNames"), QJsonArray::fromStringList(penNames)},
                          {QStringLiteral("default"), defaultName}};
    const QByteArray json = QJsonDocument(doc).toJson(QJsonDocument::Compact);
    const ScriviString envelope(scrivi_put_pen_names(appSupportRoot.toUtf8().constData(), json.constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::renamePenName(const QString& appSupportRoot, const QString& penNameID, const QString& newName)
{
    const ScriviString envelope(scrivi_rename_pen_name(appSupportRoot.toUtf8().constData(), penNameID.toUtf8().constData(),
                                                       newName.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

void ScriviBridge::adoptWritingAs(const QString& personaID, const QString& displayName)
{
    personaID_   = personaID;
    displayName_ = displayName;
}

QVariantMap ScriviBridge::setProjectTitle(const QString& projectRootPath, const QString& title)
{
    if (!ready_) {
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_set_project_title(projectRootPath.toUtf8().constData(),
                                                         title.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::putInspectorLayout(const QString& projectRootPath,
                                             const QString& documentJson)
{
    if (!ready_) {
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(
        scrivi_put_inspector_layout(projectRootPath.toUtf8().constData(),
                                    documentJson.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::listHistoricalEvents(const QString& projectRootPath)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(
        scrivi_list_historical_events(projectRootPath.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::importExternalTimeline(const QString& projectRootPath,
                                                 const QString& timelineJSON,
                                                 long long epochOffsetMs,
                                                 const QString& assignedGreyShade)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(
        scrivi_import_external_timeline(projectRootPath.toUtf8().constData(),
                                        timelineJSON.toUtf8().constData(),
                                        static_cast<int64_t>(epochOffsetMs),
                                        assignedGreyShade.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::updateImportedTimelineOffset(const QString& projectRootPath,
                                                       const QString& timelineID,
                                                       long long epochOffsetMs)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(
        scrivi_update_imported_timeline_offset(projectRootPath.toUtf8().constData(),
                                               timelineID.toUtf8().constData(),
                                               static_cast<int64_t>(epochOffsetMs)));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::setImportedTimelineVisible(const QString& projectRootPath,
                                                     const QString& timelineID,
                                                     bool visible)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(
        scrivi_set_imported_timeline_visible(projectRootPath.toUtf8().constData(),
                                             timelineID.toUtf8().constData(),
                                             visible ? 1 : 0));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::listImportedTimelines(const QString& projectRootPath)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(
        scrivi_list_imported_timelines(projectRootPath.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::removeImportedTimeline(const QString& projectRootPath,
                                                 const QString& timelineID)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(
        scrivi_remove_imported_timeline(projectRootPath.toUtf8().constData(),
                                        timelineID.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::exportProjectTimeline(const QString& projectRootPath)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(
        scrivi_export_project_timeline(projectRootPath.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QString ScriviBridge::chooseFolder(const QString& startDir)
{
    // Widgets QFileDialog in directory mode: selects the folder itself (not a
    // child) and offers "New Folder", so the user can pick an empty dir or make
    // one. ShowDirsOnly keeps files out of the view. Returns "" on cancel.
    //
    // ⚠️ I-0185: this is the CREATE-LOCATION picker and it is deliberately left
    // package-UNAWARE. Here the writer is choosing an ordinary parent directory
    // to put a new project in, so descending into folders is exactly right.
    // ⚠️ Choosing an EXISTING project is a different question — see
    // choosePackage() below.
    const QString dir = QFileDialog::getExistingDirectory(
        nullptr,
        QStringLiteral("Choose Project Location"),
        startDir,
        QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks);
    return dir;   // already an absolute local path (not a URL)
}

QString ScriviBridge::choosePackage(const QString& startDir)
{
    // ⚠️ I-0185: a `.inkwyn` project is a DIRECTORY, so the ordinary picker walks
    // INTO it and the writer finds herself looking at `manuscript/` and
    // `objects/` rather than at the project she just double-clicked. It still
    // worked — the dialog returns the directory it is viewing — but it makes her
    // doubt she chose the right thing, on the app's single most common action.
    return PackageFolderDialog::choose(nullptr, QStringLiteral("Open Project"), startDir);
}

// ====================================================================
// EP-034 SP-121 — ABI parity completion (T-0461 / T-0462 / T-0463)
//
// See the block comment in ScriviBridge.hpp for why these ship without a
// UI consumer, and for the identity/`scrivi_free` contracts they follow.
// ====================================================================

QVariantMap ScriviBridge::addComment(const QString& projectRootPath, const QString& scopeKind, const QString& targetID, const QString& body)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_add_comment(projectRootPath.toUtf8().constData(),
                                        scopeKind.toUtf8().constData(),
                                        targetID.toUtf8().constData(),
                                        body.toUtf8().constData(),
                                        identityID_.toUtf8().constData(),
                                        personaID_.toUtf8().constData(),
                                        displayName_.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::addWorld(const QString& projectRootPath, const QString& packagePath)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_add_world(projectRootPath.toUtf8().constData(),
                                      packagePath.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::applyRepair(const QString& issueID, const QString& projectRootPath, const QString& appSupportRoot, const QString& actionKind, const QString& targetPath)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_apply_repair(issueID.toUtf8().constData(),
                                         projectRootPath.toUtf8().constData(),
                                         appSupportRoot.toUtf8().constData(),
                                         actionKind.toUtf8().constData(),
                                         targetPath.toUtf8().constData(),
                                         identityID_.toUtf8().constData(),
                                         personaID_.toUtf8().constData(),
                                         displayName_.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::clearSceneStoryTime(const QString& projectRootPath, const QString& sceneID)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_clear_scene_story_time(projectRootPath.toUtf8().constData(),
                                                   sceneID.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::createEdge(const QString& projectRootPath, const QString& fromID, const QString& toID, const QString& relationTypeCode, const QString& note)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_create_edge(projectRootPath.toUtf8().constData(),
                                        fromID.toUtf8().constData(),
                                        toID.toUtf8().constData(),
                                        relationTypeCode.toUtf8().constData(),
                                        note.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::createObject(const QString& projectRootPath, const QString& objectKind, const QString& displayName, const QString& slug, const QString& worldID)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_create_object(projectRootPath.toUtf8().constData(),
                                          objectKind.toUtf8().constData(),
                                          displayName.toUtf8().constData(),
                                          slug.toUtf8().constData(),
                                          identityID_.toUtf8().constData(),
                                          personaID_.toUtf8().constData(),
                                          displayName_.toUtf8().constData(),
                                          worldID.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::createSnapshot(const QString& projectRootPath, const QString& displayName, const QString& label, const QString& note)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_create_snapshot(projectRootPath.toUtf8().constData(),
                                            identityID_.toUtf8().constData(),
                                            personaID_.toUtf8().constData(),
                                            displayName.toUtf8().constData(),
                                            label.toUtf8().constData(),
                                            note.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::createWorld(const QString& projectRootPath, const QString& packagePath, const QString& displayName, const QString& epochLabel)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_create_world(projectRootPath.toUtf8().constData(),
                                         packagePath.toUtf8().constData(),
                                         displayName.toUtf8().constData(),
                                         epochLabel.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::deleteEdge(const QString& projectRootPath, const QString& edgeID)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_delete_edge(projectRootPath.toUtf8().constData(),
                                        edgeID.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::deleteObject(const QString& projectRootPath, const QString& objectKind, const QString& objectID, const QString& worldID)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_delete_object(projectRootPath.toUtf8().constData(),
                                          objectKind.toUtf8().constData(),
                                          objectID.toUtf8().constData(),
                                          worldID.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::enableGitSnapshots(const QString& projectRootPath, const QString& displayName, const QString& initialSnapshotLabel)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_enable_git_snapshots(projectRootPath.toUtf8().constData(),
                                                 identityID_.toUtf8().constData(),
                                                 personaID_.toUtf8().constData(),
                                                 displayName.toUtf8().constData(),
                                                 initialSnapshotLabel.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::extractSearchableText(const QString& projectRootPath)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_extract_searchable_text(projectRootPath.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::fragmentCut(const QString& projectRootPath, const QString& spansJson)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_fragment_cut(projectRootPath.toUtf8().constData(),
                                         spansJson.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::fragmentExtract(const QString& projectRootPath, const QString& spansJson)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_fragment_extract(projectRootPath.toUtf8().constData(),
                                             spansJson.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::fragmentPaste(const QString& projectRootPath, const QString& appSupportRoot, const QString& projectID, const QString& fragmentJson, const QString& caretSceneID, long long caretByteOffset, const QString& displayName)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_fragment_paste(projectRootPath.toUtf8().constData(),
                                           appSupportRoot.toUtf8().constData(),
                                           projectID.toUtf8().constData(),
                                           fragmentJson.toUtf8().constData(),
                                           caretSceneID.toUtf8().constData(),
                                           caretByteOffset,
                                           identityID_.toUtf8().constData(),
                                           personaID_.toUtf8().constData(),
                                           displayName.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::rangeRead(const QString& projectRootPath, const QString& startSceneID, long long startByte,
                                    const QString& endSceneID, long long endByte)
{
    const ScriviString envelope(scrivi_range_read(projectRootPath.toUtf8().constData(),
                                                  startSceneID.toUtf8().constData(), startByte,
                                                  endSceneID.toUtf8().constData(), endByte));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::rangeVerifyRead(const QString& projectRootPath, const QString& requestJson)
{
    const ScriviString envelope(scrivi_range_verify_read(projectRootPath.toUtf8().constData(), requestJson.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::rangePaste(const QString& projectRootPath, const QString& rangeJson, const QString& caretSceneID,
                                     long long caretByteOffset, const QString& caretSceneText, const QString& displayName)
{
    if (!ready_) {
        tlsLastCallFailed = true;   // never reaches parseEnvelope; see fragmentPaste
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_range_paste(projectRootPath.toUtf8().constData(),
                                                   rangeJson.toUtf8().constData(),
                                                   caretSceneID.toUtf8().constData(),
                                                   caretByteOffset,
                                                   caretSceneText.toUtf8().constData(),
                                                   identityID_.toUtf8().constData(),
                                                   personaID_.toUtf8().constData(),
                                                   displayName.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::rangeCut(const QString& projectRootPath, const QString& rangeJson, const QString& displayName)
{
    if (!ready_) {
        tlsLastCallFailed = true;   // never reaches parseEnvelope; see fragmentPaste
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_range_cut(projectRootPath.toUtf8().constData(),
                                                 rangeJson.toUtf8().constData(),
                                                 identityID_.toUtf8().constData(),
                                                 personaID_.toUtf8().constData(),
                                                 displayName.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::rangeRelabel(const QString& projectRootPath, const QString& rangeJson,
                                       const QString& targetChapterID, const QString& displayName)
{
    if (!ready_) {
        tlsLastCallFailed = true;   // never reaches parseEnvelope; see fragmentPaste
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_range_relabel(projectRootPath.toUtf8().constData(),
                                                     rangeJson.toUtf8().constData(),
                                                     targetChapterID.toUtf8().constData(),
                                                     identityID_.toUtf8().constData(),
                                                     personaID_.toUtf8().constData(),
                                                     displayName.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::fragmentUncutPaste(const QString& projectRootPath, const QString& fragmentJson, const QString& targetSceneID, const QString& createdIDsJson)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_fragment_uncut_paste(projectRootPath.toUtf8().constData(),
                                                 fragmentJson.toUtf8().constData(),
                                                 targetSceneID.toUtf8().constData(),
                                                 createdIDsJson.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::getSceneNotes(const QString& projectRootPath, const QString& sceneID)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_get_scene_notes(projectRootPath.toUtf8().constData(),
                                            sceneID.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::getWorldBinding(const QString& projectRootPath, const QString& worldID)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_get_world_binding(projectRootPath.toUtf8().constData(),
                                              worldID.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::getWorldStatus(const QString& projectRootPath, const QString& worldID)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_get_world_status(projectRootPath.toUtf8().constData(),
                                             worldID.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::importAsset(const QString& projectRootPath, const QString& sourcePath, const QString& category, const QString& title, const QString& worldID, const QString& projectID)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_import_asset(projectRootPath.toUtf8().constData(),
                                         sourcePath.toUtf8().constData(),
                                         category.toUtf8().constData(),
                                         title.toUtf8().constData(),
                                         identityID_.toUtf8().constData(),
                                         personaID_.toUtf8().constData(),
                                         displayName_.toUtf8().constData(),
                                         worldID.toUtf8().constData(),
                                         projectID.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::importFromInbox(const QString& projectRootPath, const QString& filename, const QString& action, const QString& category)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_import_from_inbox(projectRootPath.toUtf8().constData(),
                                              filename.toUtf8().constData(),
                                              action.toUtf8().constData(),
                                              category.toUtf8().constData(),
                                              identityID_.toUtf8().constData(),
                                              personaID_.toUtf8().constData(),
                                              displayName_.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::listAssets(const QString& projectRootPath, const QString& category, const QString& worldID)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_list_assets(projectRootPath.toUtf8().constData(),
                                        category.toUtf8().constData(),
                                        worldID.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::listComments(const QString& projectRootPath, const QString& scopeKind, const QString& targetID)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_list_comments(projectRootPath.toUtf8().constData(),
                                          scopeKind.toUtf8().constData(),
                                          targetID.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::listEdgesFor(const QString& projectRootPath, const QString& endpointID)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_list_edges_for(projectRootPath.toUtf8().constData(),
                                           endpointID.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::listInbox(const QString& projectRootPath)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_list_inbox(projectRootPath.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::listObjectKinds()
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_list_object_kinds());
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::listObjects(const QString& projectRootPath, const QString& kindOrNull)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_list_objects(projectRootPath.toUtf8().constData(),
                                         kindOrNull.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::listOrphanedObjects(const QString& projectRootPath)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_list_orphaned_objects(projectRootPath.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::listPendingEdges(const QString& projectRootPath)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_list_pending_edges(projectRootPath.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::getProjectMetrics(const QString& projectRootPath)
{
    if (!ready_) {
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_get_project_metrics(projectRootPath.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::listRelationTypes(const QString& projectRootPath)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_list_relation_types(projectRootPath.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

// [SP-206] The envelope's result, or — on failure — its message and detail, which parseEnvelope does not keep.
static QVariantMap withErrorDetail(const QString& json, QVariantMap result, bool failed)
{
    if (failed) {
        const QJsonObject err = QJsonDocument::fromJson(json.toUtf8()).object().value(QStringLiteral("error")).toObject();
        result.insert(QStringLiteral("errorMessage"), err.value(QStringLiteral("message")).toString());
        result.insert(QStringLiteral("errorDetail"), err.value(QStringLiteral("detail")).toString());
    }
    return result;
}

QVariantMap ScriviBridge::exportArchive(const QString& projectRootPath, const QString& archivePath, bool includeWorlds)
{
    const ScriviString envelope(scrivi_export_archive(projectRootPath.toUtf8().constData(),
                                                      archivePath.toUtf8().constData(), includeWorlds ? 1 : 0));
    const QString json = envelope.toQString();
    QVariantMap result = parseEnvelope(json);
    return withErrorDetail(json, std::move(result), lastCallFailed());
}

QVariantMap ScriviBridge::importArchive(const QString& archivePath, const QString& destFolderPath, const QVariantMap& options)
{
    const QByteArray opts = QJsonDocument(QJsonObject::fromVariantMap(options)).toJson(QJsonDocument::Compact);
    const ScriviString envelope(scrivi_import_archive(archivePath.toUtf8().constData(),
                                                      destFolderPath.toUtf8().constData(), opts.constData()));
    const QString json = envelope.toQString();
    QVariantMap result = parseEnvelope(json);
    return withErrorDetail(json, std::move(result), lastCallFailed());
}

QVariantMap ScriviBridge::exportManuscript(const QString& projectRootPath, const QVariantMap& options)
{
    const QByteArray opts = QJsonDocument(QJsonObject::fromVariantMap(options)).toJson(QJsonDocument::Compact);
    const ScriviString envelope(scrivi_export_manuscript(projectRootPath.toUtf8().constData(), opts.constData()));
    const QString json = envelope.toQString();
    QVariantMap result = parseEnvelope(json);
    return withErrorDetail(json, std::move(result), lastCallFailed());
}

QVariantMap ScriviBridge::importManuscript(const QString& sourcePath, const QString& newProjectRoot,
                                           const QString& appSupportRoot)
{
    QJsonObject options;
    if (!newProjectRoot.isEmpty()) {
        if (!ready_) {
            tlsLastCallFailed = true;   // never reaches parseEnvelope; see fragmentPaste
            emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
            return {};
        }
        const QString pen = getPenNames(appSupportRoot).value(QStringLiteral("default")).toString();
        options.insert(QStringLiteral("newProject"),
                       QJsonObject{{QStringLiteral("projectRootPath"), newProjectRoot},
                                   {QStringLiteral("appSupportRoot"), appSupportRoot},
                                   {QStringLiteral("identityID"), identityID_},
                                   {QStringLiteral("personaID"), personaID_},
                                   {QStringLiteral("displayName"), pen.isEmpty() ? QStringLiteral("Scrivi") : pen}});
    }
    const QByteArray opts = QJsonDocument(options).toJson(QJsonDocument::Compact);
    const ScriviString envelope(scrivi_import_manuscript(sourcePath.toUtf8().constData(), opts.constData()));
    const QString json = envelope.toQString();
    QVariantMap result = parseEnvelope(json);
    return withErrorDetail(json, std::move(result), lastCallFailed());
}

QVariantMap ScriviBridge::listWorlds(const QString& projectRootPath)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_list_worlds(projectRootPath.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::openObject(const QString& projectRootPath, const QString& objectKind, const QString& objectID, const QString& worldID)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_open_object(projectRootPath.toUtf8().constData(),
                                        objectKind.toUtf8().constData(),
                                        objectID.toUtf8().constData(),
                                        worldID.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::promoteObject(const QString& projectRootPath, const QString& objectID, const QString& targetKind, const QString& worldIDOrNull)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_promote_object(projectRootPath.toUtf8().constData(),
                                           objectID.toUtf8().constData(),
                                           targetKind.toUtf8().constData(),
                                           worldIDOrNull.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::relinkWorld(const QString& projectRootPath, const QString& worldID, const QString& newPackagePath)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_relink_world(projectRootPath.toUtf8().constData(),
                                         worldID.toUtf8().constData(),
                                         newPackagePath.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::removeAsset(const QString& projectRootPath, const QString& assetID, const QString& worldID, const QString& projectID)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_remove_asset(projectRootPath.toUtf8().constData(),
                                         assetID.toUtf8().constData(),
                                         worldID.toUtf8().constData(),
                                         projectID.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::removeWorldReference(const QString& projectRootPath, const QString& worldID)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_remove_world_reference(projectRootPath.toUtf8().constData(),
                                                   worldID.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::resolveComment(const QString& projectRootPath, const QString& scopeKind, const QString& targetID, const QString& commentID, const QString& resolverDisplayName)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_resolve_comment(projectRootPath.toUtf8().constData(),
                                            scopeKind.toUtf8().constData(),
                                            targetID.toUtf8().constData(),
                                            commentID.toUtf8().constData(),
                                            identityID_.toUtf8().constData(),
                                            personaID_.toUtf8().constData(),
                                            resolverDisplayName.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::resolveTimelineProjectTimes(const QString& projectRootPath, const QString& worldID, const QString& timelineID)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_resolve_timeline_project_times(projectRootPath.toUtf8().constData(),
                                                           worldID.toUtf8().constData(),
                                                           timelineID.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::saveObject(const QString& projectRootPath, const QString& objectKind, const QString& objectJson)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_save_object(projectRootPath.toUtf8().constData(),
                                        objectKind.toUtf8().constData(),
                                        objectJson.toUtf8().constData(),
                                        identityID_.toUtf8().constData(),
                                        personaID_.toUtf8().constData(),
                                        displayName_.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::scanForExternalChanges(const QString& projectRootPath, const QString& appSupportRoot, int includeGitStatus)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_scan_for_external_changes(projectRootPath.toUtf8().constData(),
                                                      appSupportRoot.toUtf8().constData(),
                                                      includeGitStatus));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::setSceneOutline(const QString& projectRootPath, const QString& sceneID, const QString& outline)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_set_scene_outline(projectRootPath.toUtf8().constData(),
                                              sceneID.toUtf8().constData(),
                                              outline.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::setSceneTags(const QString& projectRootPath, const QString& sceneID, const QString& tagsJson)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_set_scene_tags(projectRootPath.toUtf8().constData(),
                                           sceneID.toUtf8().constData(),
                                           tagsJson.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::setSceneTodo(const QString& projectRootPath, const QString& sceneID, const QString& todoJson)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_set_scene_todo(projectRootPath.toUtf8().constData(),
                                           sceneID.toUtf8().constData(),
                                           todoJson.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::setTimelineEpochLabel(const QString& projectRootPath, const QString& label)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_set_timeline_epoch_label(projectRootPath.toUtf8().constData(),
                                                     label.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::setTimelineEpochOffset(const QString& projectRootPath, const QString& worldID, const QString& timelineID, long long epochOffsetMs)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_set_timeline_epoch_offset(projectRootPath.toUtf8().constData(),
                                                      worldID.toUtf8().constData(),
                                                      timelineID.toUtf8().constData(),
                                                      epochOffsetMs));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::setWorldEpochOffset(const QString& projectRootPath, const QString& worldID, long long epochOffsetMs)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_set_world_epoch_offset(projectRootPath.toUtf8().constData(),
                                                   worldID.toUtf8().constData(),
                                                   epochOffsetMs));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::upsertRelationType(const QString& projectRootPath, const QString& relationTypeJson)
{
    if (!ready_) {
        // Never reaches parseEnvelope, so the flag is set here too — otherwise
        // lastCallFailed() would report the PREVIOUS call.
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_upsert_relation_type(projectRootPath.toUtf8().constData(),
                                                 relationTypeJson.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

namespace {
// One `scrivi_markdown_*` envelope's result, or nullopt when the call failed.
std::optional<QJsonObject> markdownResult(const char* raw)
{
    if (raw == nullptr) {
        return std::nullopt;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(QByteArray(raw));
    scrivi_free(raw);
    const QJsonObject root = doc.object();
    if (!root.value(QStringLiteral("ok")).toBool()) {
        return std::nullopt;
    }
    return root.value(QStringLiteral("result")).toObject();
}

MarkdownRange markdownRange(const QJsonValue& v)
{
    const QJsonObject o = v.toObject();
    const int loc = o.value(QStringLiteral("location")).toInt();
    return {loc, loc + o.value(QStringLiteral("length")).toInt()};
}

std::optional<MarkdownEdit> markdownCommandEdit(const char* raw)
{
    const auto r = markdownResult(raw);
    if (!r || r->value(QStringLiteral("refused")).toBool()) {
        return std::nullopt;
    }
    return MarkdownEdit{markdownRange(r->value(QStringLiteral("range"))), r->value(QStringLiteral("replacement")).toString(),
                        markdownRange(r->value(QStringLiteral("selection")))};
}
}   // namespace

std::optional<MarkdownRange> ScriviBridge::markdownWordRange(const QString& scene, int caret)
{
    const auto r = markdownResult(scrivi_markdown_word_range(scene.toUtf8().constData(), caret));
    if (!r || !r->value(QStringLiteral("found")).toBool()) {
        return std::nullopt;
    }
    return markdownRange(r->value(QStringLiteral("range")));
}

std::optional<MarkdownEdit> ScriviBridge::markdownEmphasisEdit(const QString& scene, int start, int end, int bit, int caret)
{
    return markdownCommandEdit(scrivi_markdown_emphasis_edit(scene.toUtf8().constData(), start, end - start, bit, caret));
}

std::optional<MarkdownEdit> ScriviBridge::markdownParagraphEdit(const QString& scene, int start, int end, const QString& format)
{
    return markdownCommandEdit(scrivi_markdown_paragraph_edit(scene.toUtf8().constData(), start, end - start,
                                                              format.toUtf8().constData()));
}

std::optional<MarkdownEdit> ScriviBridge::markdownListReturnEdit(const QString& scene, int caret)
{
    return markdownCommandEdit(scrivi_markdown_list_return_edit(scene.toUtf8().constData(), caret));
}

std::pair<int, int> ScriviBridge::markdownEditWindow(const QString& scene, int start, int end)
{
    const qsizetype back = start >= 2 ? scene.lastIndexOf(QStringLiteral("\n\n"), start - 2) : -1;
    const qsizetype fwd = scene.indexOf(QStringLiteral("\n\n"), end);
    return {back < 0 ? 0 : int(back) + 2, fwd < 0 ? int(scene.size()) : int(fwd) + 2};
}

std::optional<MarkdownEdit> ScriviBridge::markdownBalancedEdit(const QString& scene, int start, int end,
                                                               const QString& replacement, bool keepsOwnFormatting)
{
    // ✅ [I-0333] (SP-201, as Apple's `ScriviEngine.markdownBalancedEdit`): the core reads only the blocks the edit
    // touches, so only those are sent — a Replace All sent every match its whole scene.
    const auto [w0, w1] = markdownEditWindow(scene, start, end);
    const QString window = scene.mid(w0, w1 - w0);
    const auto r = markdownResult(scrivi_markdown_balanced_edit(window.toUtf8().constData(), start - w0, end - start,
                                                                replacement.toUtf8().constData(), keepsOwnFormatting ? 1 : 0));
    if (!r || r->value(QStringLiteral("plain")).toBool()) {
        return std::nullopt;
    }
    const int caret = r->value(QStringLiteral("caret")).toInt() + w0;
    MarkdownRange range = markdownRange(r->value(QStringLiteral("range")));
    range.start += w0;
    range.end += w0;
    return MarkdownEdit{range, r->value(QStringLiteral("replacement")).toString(), {caret, caret}};
}

std::pair<QString, QString> ScriviBridge::markdownBalancedCopy(const QString& scene, int start, int end)
{
    const auto r = markdownResult(scrivi_markdown_balanced_copy(scene.toUtf8().constData(), start, end - start));
    if (!r) {
        const QString raw = scene.mid(start, end - start);
        return {raw, raw};
    }
    return {r->value(QStringLiteral("source")).toString(), r->value(QStringLiteral("presented")).toString()};
}

std::pair<int, int> ScriviBridge::markdownWithBlockMark(const QString& scene, int start, int end)
{
    const auto r = markdownResult(scrivi_markdown_with_block_mark(scene.toUtf8().constData(), start, end - start));
    if (!r) {
        return {start, end};
    }
    const MarkdownRange range = markdownRange(r->value(QStringLiteral("range")));
    return {range.start, range.end};
}

int ScriviBridge::markdownStyleAtCaret(const QString& scene, int caret)
{
    const auto r = markdownResult(scrivi_markdown_style_at_caret(scene.toUtf8().constData(), caret));
    return r ? r->value(QStringLiteral("style")).toInt() : 0;
}

QStringList ScriviBridge::markdownBalancePastePieces(const QStringList& pieces, int caretStyle)
{
    const QByteArray json = QJsonDocument(QJsonArray::fromStringList(pieces)).toJson(QJsonDocument::Compact);
    const auto r = markdownResult(scrivi_markdown_balance_paste_pieces(json.constData(), caretStyle));
    // ⚠️ `pieces` is OMITTED when empty — `count` says how many there are.
    if (!r || r->value(QStringLiteral("count")).toInt() != pieces.size()) {
        return pieces;
    }
    QStringList out;
    for (const QJsonValue& v : r->value(QStringLiteral("pieces")).toArray()) {
        out.append(v.toString());
    }
    return out.size() == pieces.size() ? out : pieces;
}

QList<ScriviBridge::PositionCluster> ScriviBridge::clusterPositions(const QList<qint64>& at, qint64 min, qint64 max, qint64 slices)
{
    QJsonArray items;
    for (int i = 0; i < at.size(); ++i) { items.append(QJsonObject{{QStringLiteral("id"), QString::number(i)}, {QStringLiteral("at"), at.at(i)}}); }
    const QByteArray in = QJsonDocument(QJsonObject{{QStringLiteral("items"), items}, {QStringLiteral("min"), min},
                                                    {QStringLiteral("max"), max}, {QStringLiteral("slices"), slices}}).toJson(QJsonDocument::Compact);
    const char* raw = scrivi_cluster_positions(in.constData());
    if (raw == nullptr) { return {}; }
    const QJsonObject root = QJsonDocument::fromJson(QByteArray(raw)).object();
    scrivi_free(raw);
    QList<PositionCluster> out;
    for (const QJsonValue& v : root.value(QStringLiteral("result")).toObject().value(QStringLiteral("clusters")).toArray()) {
        const QJsonObject o = v.toObject();
        PositionCluster c{o.value(QStringLiteral("slice")).toInteger(), o.value(QStringLiteral("anchor")).toInteger(), {}};
        for (const QJsonValue& m : o.value(QStringLiteral("members")).toArray()) { c.members.append(m.toString().toInt()); }
        out.append(c);
    }
    return out;
}

QString ScriviBridge::arcadeEpubNote(const QString& epubRoot, const QString& href, const QString& id)
{
    const char* raw = scrivi_arcade_epub_note(epubRoot.toUtf8().constData(), href.toUtf8().constData(), id.toUtf8().constData());
    if (raw == nullptr) { return {}; }
    const QString text = QJsonDocument::fromJson(QByteArray(raw)).object().value(QStringLiteral("result")).toObject().value(QStringLiteral("text")).toString();
    scrivi_free(raw);
    return text;
}

ScriviBridge::ReaderText ScriviBridge::readerText(const QString& markdown)
{
    const char* raw = scrivi_reader_text(markdown.toUtf8().constData());
    if (raw == nullptr) { return {}; }
    const QJsonObject r = QJsonDocument::fromJson(QByteArray(raw)).object().value(QStringLiteral("result")).toObject();
    scrivi_free(raw);
    ReaderText out{r.value(QStringLiteral("text")).toString(), {}, {}, {}, {}};
    for (const QJsonValue& v : r.value(QStringLiteral("segments")).toArray()) {
        const QJsonObject o = v.toObject();
        out.segments.append({o.value(QStringLiteral("drawn")).toInt(), o.value(QStringLiteral("source")).toInt(), o.value(QStringLiteral("length")).toInt()});
    }
    for (const QJsonValue& v : r.value(QStringLiteral("links")).toArray()) {
        const QJsonObject o = v.toObject();
        out.links.append({o.value(QStringLiteral("drawn")).toInt(), o.value(QStringLiteral("length")).toInt(), o.value(QStringLiteral("target")).toString()});
    }
    for (const QJsonValue& v : r.value(QStringLiteral("targets")).toArray()) {
        const QJsonObject o = v.toObject();
        QStringList names;
        for (const QJsonValue& n : o.value(QStringLiteral("names")).toArray()) { names.append(n.toString()); }
        out.targets.append({o.value(QStringLiteral("drawn")).toInt(), names});
    }
    for (const QJsonValue& v : r.value(QStringLiteral("styles")).toArray()) {
        const QJsonObject o = v.toObject();
        out.styles.append({o.value(QStringLiteral("drawn")).toInt(), o.value(QStringLiteral("length")).toInt(), o.value(QStringLiteral("style")).toInt()});
    }
    return out;
}

int ScriviBridge::ReaderText::linkAt(int drawn) const
{
    for (int i = 0; i < links.size(); ++i) {
        if (drawn >= links.at(i).drawn && drawn < links.at(i).drawn + links.at(i).length) { return i; }
    }
    return -1;
}

int ScriviBridge::ReaderText::find(const QString& query, int from, bool forward) const
{
    if (query.isEmpty()) { return -1; }
    if (forward) {
        const qsizetype hit = text.indexOf(query, from, Qt::CaseInsensitive);
        return int(hit >= 0 ? hit : text.indexOf(query, 0, Qt::CaseInsensitive));
    }
    const qsizetype last = from - query.size();   // wholly before `from`
    const qsizetype hit = last >= 0 ? text.lastIndexOf(query, last, Qt::CaseInsensitive) : -1;
    return int(hit >= 0 ? hit : text.lastIndexOf(query, -1, Qt::CaseInsensitive));
}

int ScriviBridge::ReaderText::targetOf(const QString& name) const
{
    for (const ReaderTarget& t : targets) {
        if (t.names.contains(name)) { return t.drawn; }
    }
    return -1;
}

// A source position inside a segment maps straight across; one the reader never draws (a marker, link syntax, the gap)
// snaps to the next drawn unit for a start (`end` false) or just after the previous one for an end (`end` true), so a
// selection that begins or ends on a hidden `*` still covers the same words.
int ScriviBridge::ReaderText::drawnAt(int source, bool end) const
{
    int previousEnd = 0;
    for (const ReaderSegment& s : segments) {
        if (source < s.source) { return end ? previousEnd : s.drawn; }
        if (source < s.source + s.length || (end && source == s.source + s.length)) { return s.drawn + (source - s.source); }
        previousEnd = s.drawn + s.length;
    }
    return end ? previousEnd : int(text.size());
}

int ScriviBridge::ReaderText::sourceAt(int drawn, bool end) const
{
    int previousEnd = 0;
    for (const ReaderSegment& s : segments) {
        if (drawn < s.drawn) { return end ? previousEnd : s.source; }
        if (drawn < s.drawn + s.length || (end && drawn == s.drawn + s.length)) { return s.source + (drawn - s.drawn); }
        previousEnd = s.source + s.length;
    }
    return previousEnd;
}

MarkdownAnalysis ScriviBridge::analyzeMarkdown(const QString& block)
{
    const QByteArray utf8 = block.toUtf8();
    const char* raw = scrivi_analyze_markdown(utf8.constData());
    if (raw == nullptr) {
        return {};
    }
    const QJsonDocument doc = QJsonDocument::fromJson(QByteArray(raw));
    scrivi_free(raw);
    const QJsonObject root = doc.object();
    if (!root.value(QStringLiteral("ok")).toBool()) {
        return {};
    }
    const QJsonObject r = root.value(QStringLiteral("result")).toObject();

    // UTF-8 byte → UTF-16 unit. Every byte of a scalar maps to the scalar's FIRST unit; a range end
    // maps to the unit after the scalar, so a range covers both units of 👋.
    QVector<int> u16(utf8.size() + 1, 0);
    {
        int b = 0, u = 0;
        for (int i = 0; i < block.size(); ++i) {
            const QChar c = block.at(i);
            if (c.isLowSurrogate()) {
                continue;   // counted with its high surrogate
            }
            const bool pair = c.isHighSurrogate() && i + 1 < block.size() && block.at(i + 1).isLowSurrogate();
            const uint cp = pair ? QChar::surrogateToUcs4(c, block.at(i + 1)) : c.unicode();
            const int nb = cp < 0x80 ? 1 : cp < 0x800 ? 2 : cp < 0x10000 ? 3 : 4;
            for (int k = 0; k < nb && b + k < u16.size(); ++k) {
                u16[b + k] = u;
            }
            b += nb;
            u += pair ? 2 : 1;
        }
        if (b < u16.size()) {
            u16[b] = u;
        }
    }
    auto at = [&](const QJsonValue& v) { return u16.value(v.toInt(), block.size()); };
    auto range = [&](const QJsonValue& v) {
        const QJsonObject o = v.toObject();
        return MarkdownRange{at(o.value(QStringLiteral("start"))), at(o.value(QStringLiteral("end")))};
    };

    MarkdownAnalysis a;
    for (const QJsonValue& v : r.value(QStringLiteral("headings")).toArray()) {
        const QJsonObject o = v.toObject();
        a.headings.append({range(o.value(QStringLiteral("line"))), range(o.value(QStringLiteral("prefix"))),
                           o.value(QStringLiteral("level")).toInt()});
    }
    for (const QJsonValue& v : r.value(QStringLiteral("listItems")).toArray()) {
        const QJsonObject o = v.toObject();
        a.listItems.append({range(o.value(QStringLiteral("line"))), range(o.value(QStringLiteral("prefix"))),
                            o.value(QStringLiteral("ordered")).toBool(), o.value(QStringLiteral("number")).toInt()});
    }
    for (const QJsonValue& v : r.value(QStringLiteral("markers")).toArray()) {
        const QJsonObject o = v.toObject();
        a.markers.append({range(o.value(QStringLiteral("range"))), o.value(QStringLiteral("opens")).toBool()});
    }
    const QJsonArray runs = r.value(QStringLiteral("styleRuns")).toArray();
    if (!runs.isEmpty()) {
        a.styles = QVector<std::uint8_t>(block.size(), 0);
        for (const QJsonValue& v : runs) {
            const QJsonObject o = v.toObject();
            const MarkdownRange rr = range(o.value(QStringLiteral("range")));
            for (int i = rr.start; i < rr.end && i < a.styles.size(); ++i) {
                a.styles[i] = std::uint8_t(o.value(QStringLiteral("bits")).toInt());
            }
        }
    }
    for (const QJsonValue& v : r.value(QStringLiteral("spans")).toArray()) {
        a.spans.append(range(v));
    }
    return a;
}

// ---------------------------------------------------------------------------
// EP-066 S1 (SP-254, T-0741) — the Keep.
// ---------------------------------------------------------------------------
static QByteArray keepJson(const QVariantMap& m)
{
    return QJsonDocument(QJsonObject::fromVariantMap(m)).toJson(QJsonDocument::Compact);
}

QVariantMap ScriviBridge::keepGet(const QString& appSupportRoot)
{
    const ScriviString envelope(scrivi_keep_get(appSupportRoot.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::keepApply(const QString& appSupportRoot, const QVariantMap& op)
{
    const ScriviString envelope(scrivi_keep_apply(appSupportRoot.toUtf8().constData(), keepJson(op).constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::getProjectSummary(const QString& projectRootPath)
{
    const ScriviString envelope(scrivi_get_project_summary(projectRootPath.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::setProjectLiterary(const QString& projectRootPath, const QVariantMap& literary)
{
    const ScriviString envelope(scrivi_set_project_literary(projectRootPath.toUtf8().constData(), keepJson(literary).constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::folioConstruction(const QVariantMap& input)
{
    const ScriviString envelope(scrivi_folio_construction(keepJson(input).constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::keepOrganize(const QVariantMap& input)
{
    const ScriviString envelope(scrivi_keep_organize(keepJson(input).constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::keepMakeRoom(const QVariantMap& input)
{
    const ScriviString envelope(scrivi_keep_make_room(keepJson(input).constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::keepRummage(const QVariantMap& input)
{
    const ScriviString envelope(scrivi_keep_rummage(keepJson(input).constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::keepGround(const QVariantMap& input)
{
    const ScriviString envelope(scrivi_keep_ground(keepJson(input).constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::keepWeave(const QVariantMap& input)
{
    const ScriviString envelope(scrivi_keep_weave(keepJson(input).constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::keepWeaveCrossings(const QVariantMap& input)
{
    const ScriviString envelope(scrivi_keep_weave_crossings(keepJson(input).constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::artworkGenerate(const QVariantMap& input)
{
    const ScriviString envelope(scrivi_artwork_generate(keepJson(input).constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::artworkHistory(const QString& projectRootPath)
{
    const ScriviString envelope(scrivi_artwork_history(projectRootPath.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::artworkCommit(const QString& projectRootPath, const QVariantMap& commit, const QString& imagePath)
{
    const ScriviString envelope(scrivi_artwork_commit(projectRootPath.toUtf8().constData(), keepJson(commit).constData(),
                                                      imagePath.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::artworkRestore(const QString& projectRootPath, const QString& entryID)
{
    const ScriviString envelope(scrivi_artwork_restore(projectRootPath.toUtf8().constData(), entryID.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

// ---------------------------------------------------------------------------
// EP-068 S1 (SP-276, T-0835) — the Hall and the Bibliography.
// ---------------------------------------------------------------------------
static QByteArray utf8(const QString& s) { return s.toUtf8(); }
#define SCRIVI_HALL_CALL(expr)                                                         \
    const ScriviString envelope(expr);                                                 \
    const QString json = envelope.toQString();                                         \
    QVariantMap result = parseEnvelope(json);                                          \
    return withErrorDetail(json, std::move(result), lastCallFailed())

QVariantMap ScriviBridge::hallGet(const QString& root) { SCRIVI_HALL_CALL(scrivi_hall_get(utf8(root).constData())); }
QVariantMap ScriviBridge::hallApply(const QString& root, const QVariantMap& op)
{
    SCRIVI_HALL_CALL(scrivi_hall_apply(utf8(root).constData(), keepJson(op).constData()));
}
QVariantMap ScriviBridge::hallFolderGet(const QString& root) { SCRIVI_HALL_CALL(scrivi_hall_folder_get(utf8(root).constData())); }
QVariantMap ScriviBridge::hallFolderSet(const QString& root, const QString& folder)
{
    SCRIVI_HALL_CALL(scrivi_hall_folder_set(utf8(root).constData(), keepJson({{QStringLiteral("folder"), folder}}).constData()));
}
QVariantMap ScriviBridge::hallFolderCopyIn(const QString& root) { SCRIVI_HALL_CALL(scrivi_hall_folder_copy_in(utf8(root).constData())); }
QVariantMap ScriviBridge::hallFind(const QString& root, const QString& tabID, const QString& query)
{
    SCRIVI_HALL_CALL(scrivi_hall_find(utf8(root).constData(), utf8(tabID).constData(), utf8(query).constData()));
}
QVariantMap ScriviBridge::hallTree(const QVariantMap& input) { SCRIVI_HALL_CALL(scrivi_hall_tree(keepJson(input).constData())); }
QVariantMap ScriviBridge::hallSeason(const QVariantMap& input) { SCRIVI_HALL_CALL(scrivi_hall_season(keepJson(input).constData())); }
QVariantMap ScriviBridge::bibliographyTell(const QString& root, const QString& projectRootPath)
{
    SCRIVI_HALL_CALL(scrivi_bibliography_tell(utf8(root).constData(), utf8(projectRootPath).constData()));
}
QVariantMap ScriviBridge::bibliographyListEditions(const QString& root)
{
    SCRIVI_HALL_CALL(scrivi_bibliography_list_editions(utf8(root).constData()));
}
QVariantMap ScriviBridge::bibliographyGetEdition(const QString& root, const QString& editionID)
{
    SCRIVI_HALL_CALL(scrivi_bibliography_get_edition(utf8(root).constData(), utf8(editionID).constData()));
}
QVariantMap ScriviBridge::bibliographyFindDuplicateEditions(const QString& root)
{
    SCRIVI_HALL_CALL(scrivi_bibliography_find_duplicate_editions(utf8(root).constData()));
}
QVariantMap ScriviBridge::bibliographyCollapseDuplicateEditions(const QString& root, const QStringList& editionIDs)
{
    const QByteArray ids = keepJson({{QStringLiteral("editionIDs"), editionIDs}});
    SCRIVI_HALL_CALL(scrivi_bibliography_collapse_duplicate_editions(utf8(root).constData(), ids.constData()));
}
QVariantMap ScriviBridge::bibliographyAdmit(const QString& root, const QString& sourcePath, const QVariantMap& options)
{
    SCRIVI_HALL_CALL(scrivi_bibliography_admit(utf8(root).constData(), utf8(sourcePath).constData(), keepJson(options).constData()));
}
QVariantMap ScriviBridge::bibliographyMakeWorkingCopy(const QString& root, const QString& editionID, const QVariantMap& options)
{
    SCRIVI_HALL_CALL(scrivi_bibliography_make_working_copy(utf8(root).constData(), utf8(editionID).constData(),
                                                           keepJson(options).constData()));
}
QVariantMap ScriviBridge::bibliographyExportEdition(const QString& root, const QString& editionID, const QVariantMap& options)
{
    SCRIVI_HALL_CALL(scrivi_bibliography_export_edition(utf8(root).constData(), utf8(editionID).constData(),
                                                        keepJson(options).constData()));
}
QVariantMap ScriviBridge::bibliographyExport(const QString& root, const QVariantMap& options)
{
    SCRIVI_HALL_CALL(scrivi_bibliography_export(utf8(root).constData(), keepJson(options).constData()));
}

// EP-069 S1 (SP-284, T-0860) — the Arcade (26; contracts in scrivi.h). Device state under appSupportRoot, except link's project.
QVariantMap ScriviBridge::arcadeAdmit(const QString& root, const QString& sourcePath, const QVariantMap& options)
{
    SCRIVI_HALL_CALL(scrivi_arcade_admit(utf8(root).constData(), utf8(sourcePath).constData(), keepJson(options).constData()));
}
QVariantMap ScriviBridge::arcadeList(const QString& root)
{
    SCRIVI_HALL_CALL(scrivi_arcade_list(utf8(root).constData()));
}
QVariantMap ScriviBridge::arcadeGet(const QString& root, const QString& collectedID)
{
    SCRIVI_HALL_CALL(scrivi_arcade_get(utf8(root).constData(), utf8(collectedID).constData()));
}
QVariantMap ScriviBridge::arcadeUpdate(const QString& root, const QString& collectedID, const QVariantMap& patch)
{
    SCRIVI_HALL_CALL(scrivi_arcade_update(utf8(root).constData(), utf8(collectedID).constData(), keepJson(patch).constData()));
}
QVariantMap ScriviBridge::arcadeSetCover(const QString& root, const QString& collectedID, const QVariantMap& cover)
{
    SCRIVI_HALL_CALL(scrivi_arcade_set_cover(utf8(root).constData(), utf8(collectedID).constData(), keepJson(cover).constData()));
}
QVariantMap ScriviBridge::arcadeRemove(const QString& root, const QString& collectedID)
{
    SCRIVI_HALL_CALL(scrivi_arcade_remove(utf8(root).constData(), utf8(collectedID).constData()));
}
QVariantMap ScriviBridge::arcadeRestore(const QString& root, const QString& collectedID)
{
    SCRIVI_HALL_CALL(scrivi_arcade_restore(utf8(root).constData(), utf8(collectedID).constData()));
}
QVariantMap ScriviBridge::arcadeCollections(const QString& root)
{
    SCRIVI_HALL_CALL(scrivi_arcade_collections(utf8(root).constData()));
}
QVariantMap ScriviBridge::arcadeCollectionApply(const QString& root, const QVariantMap& op)
{
    SCRIVI_HALL_CALL(scrivi_arcade_collection_apply(utf8(root).constData(), keepJson(op).constData()));
}
QVariantMap ScriviBridge::arcadeHistory(const QString& root, const QString& objectID)
{
    SCRIVI_HALL_CALL(scrivi_arcade_history(utf8(root).constData(), utf8(objectID).constData()));
}
QVariantMap ScriviBridge::arcadeArrangement(const QString& root)
{
    SCRIVI_HALL_CALL(scrivi_arcade_arrangement(utf8(root).constData()));
}
QVariantMap ScriviBridge::arcadeArrange(const QString& root, const QVariantMap& op)
{
    SCRIVI_HALL_CALL(scrivi_arcade_arrange(utf8(root).constData(), keepJson(op).constData()));
}
QVariantMap ScriviBridge::arcadeFind(const QString& root, const QString& query)
{
    SCRIVI_HALL_CALL(scrivi_arcade_find(utf8(root).constData(), utf8(query).constData()));
}
QVariantMap ScriviBridge::arcadeExportCollection(const QString& root, const QString& collectionID, const QString& destPath, const QVariantMap& options)
{
    SCRIVI_HALL_CALL(scrivi_arcade_export_collection(utf8(root).constData(), utf8(collectionID).constData(), utf8(destPath).constData(), keepJson(options).constData()));
}
QVariantMap ScriviBridge::arcadeImportCollection(const QString& root, const QString& packagePath, const QVariantMap& options)
{
    SCRIVI_HALL_CALL(scrivi_arcade_import_collection(utf8(root).constData(), utf8(packagePath).constData(), keepJson(options).constData()));
}
QVariantMap ScriviBridge::arcadeAssociate(const QString& root, const QString& collectedID, const QString& sourcePath, const QVariantMap& options)
{
    SCRIVI_HALL_CALL(scrivi_arcade_associate(utf8(root).constData(), utf8(collectedID).constData(), utf8(sourcePath).constData(), keepJson(options).constData()));
}
QVariantMap ScriviBridge::arcadeOpen(const QString& root, const QString& collectedID)
{
    SCRIVI_HALL_CALL(scrivi_arcade_open(utf8(root).constData(), utf8(collectedID).constData()));
}
QVariantMap ScriviBridge::arcadeSetReading(const QString& root, const QString& collectedID, const QVariantMap& options)
{
    SCRIVI_HALL_CALL(scrivi_arcade_set_reading(utf8(root).constData(), utf8(collectedID).constData(), keepJson(options).constData()));
}
QVariantMap ScriviBridge::arcadeMarks(const QString& root, const QString& collectedID)
{
    SCRIVI_HALL_CALL(scrivi_arcade_marks(utf8(root).constData(), utf8(collectedID).constData()));
}
QVariantMap ScriviBridge::arcadeMarkApply(const QString& root, const QVariantMap& op)
{
    SCRIVI_HALL_CALL(scrivi_arcade_mark_apply(utf8(root).constData(), keepJson(op).constData()));
}
QVariantMap ScriviBridge::arcadeLink(const QString& projectRootPath, const QString& root, const QVariantMap& op)
{
    SCRIVI_HALL_CALL(scrivi_arcade_link(utf8(projectRootPath).constData(), utf8(root).constData(), keepJson(op).constData()));
}
QVariantMap ScriviBridge::arcadeMarkLinks(const QString& root, const QString& markID, const QStringList& projectPaths)
{
    SCRIVI_HALL_CALL(scrivi_arcade_mark_links(utf8(root).constData(), utf8(markID).constData(), keepJson({{QStringLiteral("projects"), projectPaths}}).constData()));
}
QVariantMap ScriviBridge::arcadeMark(const QString& root, const QString& markID)
{
    SCRIVI_HALL_CALL(scrivi_arcade_mark(utf8(root).constData(), utf8(markID).constData()));
}
QVariantMap ScriviBridge::arcadeQuotation(const QString& root, const QString& markID)
{
    SCRIVI_HALL_CALL(scrivi_arcade_quotation(utf8(root).constData(), utf8(markID).constData()));
}
QVariantMap ScriviBridge::listScenes(const QString& projectRootPath)
{
    SCRIVI_HALL_CALL(scrivi_list_scenes(utf8(projectRootPath).constData()));
}
QVariantMap ScriviBridge::updateEdge(const QString& projectRootPath, const QString& edgeID, const QString& note)
{
    SCRIVI_HALL_CALL(scrivi_update_edge(utf8(projectRootPath).constData(), utf8(edgeID).constData(), utf8(note).constData()));
}
QVariantMap ScriviBridge::arcadeSky(const QVariantMap& input)
{
    SCRIVI_HALL_CALL(scrivi_arcade_sky(keepJson(input).constData()));
}
QVariantMap ScriviBridge::arcadeSkyPlaces(const QVariantMap& input)
{
    SCRIVI_HALL_CALL(scrivi_arcade_sky_places(keepJson(input).constData()));
}
QVariantMap ScriviBridge::groupGeometry(const QVariantMap& input)
{
    SCRIVI_HALL_CALL(scrivi_group_geometry(keepJson(input).constData()));
}
// EP-070 S1 (SP-304, T-0939) — the Trunk and its Mosaics.
QVariantMap ScriviBridge::trunkAdmit(const QString& root, const QVariantMap& entry)
{
    SCRIVI_HALL_CALL(scrivi_trunk_admit(utf8(root).constData(), keepJson(entry).constData()));
}
QVariantMap ScriviBridge::trunkList(const QString& root)
{
    SCRIVI_HALL_CALL(scrivi_trunk_list(utf8(root).constData()));
}
QVariantMap ScriviBridge::trunkGet(const QString& root, const QString& entryID)
{
    SCRIVI_HALL_CALL(scrivi_trunk_get(utf8(root).constData(), utf8(entryID).constData()));
}
QVariantMap ScriviBridge::trunkRemove(const QString& root, const QString& entryID)
{
    SCRIVI_HALL_CALL(scrivi_trunk_remove(utf8(root).constData(), utf8(entryID).constData()));
}
QVariantMap ScriviBridge::trunkRestore(const QString& root, const QString& entryID)
{
    SCRIVI_HALL_CALL(scrivi_trunk_restore(utf8(root).constData(), utf8(entryID).constData()));
}
QVariantMap ScriviBridge::trunkNoteCut(const QString& root, const QString& entryID, const QVariantMap& cut)
{
    SCRIVI_HALL_CALL(scrivi_trunk_note_cut(utf8(root).constData(), utf8(entryID).constData(), keepJson(cut).constData()));
}
QVariantMap ScriviBridge::trunkCuts(const QString& root, const QString& projectID, const QString& packagePath)
{
    SCRIVI_HALL_CALL(scrivi_trunk_cuts(utf8(root).constData(), utf8(projectID).constData(), utf8(packagePath).constData()));
}
QVariantMap ScriviBridge::trunkHistory(const QString& root, const QString& entryID)
{
    SCRIVI_HALL_CALL(scrivi_trunk_history(utf8(root).constData(), utf8(entryID).constData()));
}
QVariantMap ScriviBridge::trunkParseQuery(const QVariantMap& query)
{
    SCRIVI_HALL_CALL(scrivi_trunk_parse_query(keepJson(query).constData()));
}
QVariantMap ScriviBridge::trunkSearchWork(const QString& projectRootPath, const QVariantMap& query)
{
    SCRIVI_HALL_CALL(scrivi_trunk_search_work(utf8(projectRootPath).constData(), keepJson(query).constData()));
}
QVariantMap ScriviBridge::trunkSearchEntries(const QString& root, const QVariantMap& query)
{
    SCRIVI_HALL_CALL(scrivi_trunk_search_entries(utf8(root).constData(), keepJson(query).constData()));
}
QVariantMap ScriviBridge::trunkIndexStatus(const QString& projectRootPath)
{
    SCRIVI_HALL_CALL(scrivi_trunk_index_status(utf8(projectRootPath).constData()));
}
QVariantMap ScriviBridge::trunkWorkProfile(const QString& projectRootPath)
{
    SCRIVI_HALL_CALL(scrivi_trunk_work_profile(utf8(projectRootPath).constData()));
}
QVariantMap ScriviBridge::trunkDiscover(const QVariantMap& input)
{
    SCRIVI_HALL_CALL(scrivi_trunk_discover(keepJson(input).constData()));
}
QVariantMap ScriviBridge::trunkWorkAt(const QString& projectRootPath, const QString& eventID)
{
    SCRIVI_HALL_CALL(scrivi_trunk_work_at(utf8(projectRootPath).constData(), utf8(eventID).constData()));
}
QVariantMap ScriviBridge::trunkRevisions(const QString& projectRootPath, const QVariantMap& options)
{
    SCRIVI_HALL_CALL(scrivi_trunk_revisions(utf8(projectRootPath).constData(), keepJson(options).constData()));
}
QVariantMap ScriviBridge::trunkFollow(const QString& projectRootPath, const QVariantMap& passages)
{
    SCRIVI_HALL_CALL(scrivi_trunk_follow(utf8(projectRootPath).constData(), keepJson(passages).constData()));
}
QVariantMap ScriviBridge::trunkGround(const QVariantMap& input)
{
    SCRIVI_HALL_CALL(scrivi_trunk_ground(keepJson(input).constData()));
}
QVariantMap ScriviBridge::mosaicList(const QString& root)
{
    SCRIVI_HALL_CALL(scrivi_mosaic_list(utf8(root).constData()));
}
QVariantMap ScriviBridge::mosaicCreate(const QString& root, const QString& name)
{
    SCRIVI_HALL_CALL(scrivi_mosaic_create(utf8(root).constData(), utf8(name).constData()));
}
QVariantMap ScriviBridge::mosaicGet(const QString& root, const QString& mosaicID)
{
    SCRIVI_HALL_CALL(scrivi_mosaic_get(utf8(root).constData(), utf8(mosaicID).constData()));
}
QVariantMap ScriviBridge::mosaicApply(const QString& root, const QString& mosaicID, const QVariantMap& ops)
{
    SCRIVI_HALL_CALL(scrivi_mosaic_apply(utf8(root).constData(), utf8(mosaicID).constData(), keepJson(ops).constData()));
}
QVariantMap ScriviBridge::mosaicUndo(const QString& root, const QString& mosaicID)
{
    SCRIVI_HALL_CALL(scrivi_mosaic_undo(utf8(root).constData(), utf8(mosaicID).constData()));
}
QVariantMap ScriviBridge::mosaicRedo(const QString& root, const QString& mosaicID)
{
    SCRIVI_HALL_CALL(scrivi_mosaic_redo(utf8(root).constData(), utf8(mosaicID).constData()));
}
QVariantMap ScriviBridge::mosaicStates(const QString& root, const QString& mosaicID)
{
    SCRIVI_HALL_CALL(scrivi_mosaic_states(utf8(root).constData(), utf8(mosaicID).constData()));
}
QVariantMap ScriviBridge::mosaicGoTo(const QString& root, const QString& mosaicID, const QString& eventID)
{
    SCRIVI_HALL_CALL(scrivi_mosaic_go_to(utf8(root).constData(), utf8(mosaicID).constData(), utf8(eventID).constData()));
}
QVariantMap ScriviBridge::mosaicDelete(const QString& root, const QString& mosaicID)
{
    SCRIVI_HALL_CALL(scrivi_mosaic_delete(utf8(root).constData(), utf8(mosaicID).constData()));
}
QVariantMap ScriviBridge::mosaicRestore(const QString& root, const QString& mosaicID)
{
    SCRIVI_HALL_CALL(scrivi_mosaic_restore(utf8(root).constData(), utf8(mosaicID).constData()));
}
QVariantMap ScriviBridge::mosaicBegin(const QString& root, const QString& mosaicID, const QVariantMap& options)
{
    SCRIVI_HALL_CALL(scrivi_mosaic_begin(utf8(root).constData(), utf8(mosaicID).constData(), keepJson(options).constData()));
}
QVariantMap ScriviBridge::mosaicBeginProgress(const QString& projectRootPath)
{
    SCRIVI_HALL_CALL(scrivi_mosaic_begin_progress(utf8(projectRootPath).constData()));
}
#undef SCRIVI_HALL_CALL

QVariantMap ScriviBridge::parseEnvelope(const QString& json)
{
    // Cleared on entry and set on every failure path below, so lastCallFailed()
    // describes exactly the call that just returned. See its declaration for why
    // an empty result map alone cannot carry this.
    tlsLastCallFailed = false;
    tlsLastRevision = -1;
    if (onGuiThread()) {
        ++gGuiThreadCalls;   // EP-053 S2a baseline
    }

    QJsonParseError parseError;
    const QJsonDocument doc =
        QJsonDocument::fromJson(json.toUtf8(), &parseError);

    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Malformed ScriviCore envelope: %1")
                                   .arg(parseError.errorString()));
        return {};
    }

    const QJsonObject root = doc.object();
    // SP-173 (D2): every project envelope carries the project's revision, ok or not.
    if (root.contains(QStringLiteral("revision"))) {
        tlsLastRevision = static_cast<qint64>(root.value(QStringLiteral("revision")).toDouble());
    }
    reportGuiCoreCall(root);
    if (root.contains(QStringLiteral("lockWaitMs"))) {
        const qint64 waited = static_cast<qint64>(root.value(QStringLiteral("lockWaitMs")).toDouble());
        gLockWaitTotalMs += waited;
        ++gLockWaitCount;
        qint64 seen = gLockWaitMaxMs.load();
        while (waited > seen && !gLockWaitMaxMs.compare_exchange_weak(seen, waited)) {}
    }

    if (!root.value(QStringLiteral("ok")).toBool()) {
        const QJsonObject err = root.value(QStringLiteral("error")).toObject();
        tlsLastCallFailed = true;
        emit errorOccurred(err.value(QStringLiteral("code")).toInt(),
                           err.value(QStringLiteral("message")).toString(
                               QStringLiteral("Unknown ScriviCore error")));
        return {};
    }

    return root.value(QStringLiteral("result")).toObject().toVariantMap();
}

// SP-173 / I-0285 (D3) — the timeline's five reads in ONE call under ONE project lock. Safe on a worker thread: the bridge
// keeps no state across a call except the per-thread failure flag and revision. Result: {timeline, storyTimes,
// storyStructure, historicalEvents, importedTimelines}, a failing part replaced by "<part>Error"; lastRevision() is the state
// all five describe.
QVariantMap ScriviBridge::loadTimeline(const QString& projectRootPath)
{
    if (!ready_) {
        tlsLastCallFailed = true;
        tlsLastRevision = -1;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_load_timeline(projectRootPath.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

// SP-197 (EP-052 S3, Background Writes v0.2 R3b) — the Inspector's one read for a scene. Safe on a worker thread, as
// loadTimeline. Result: {notes, edges, objects, worlds[, citations]}, each its endpoint's result or "<part>Error".
QVariantMap ScriviBridge::loadSceneInspector(const QString& projectRootPath, const QString& sceneID, bool includeCitations)
{
    if (!ready_) {
        tlsLastCallFailed = true;
        tlsLastRevision = -1;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_load_scene_inspector(projectRootPath.toUtf8().constData(),
                                                            sceneID.toUtf8().constData(), includeCitations ? 1 : 0));
    return parseEnvelope(envelope.toQString());
}

QVariantMap ScriviBridge::listStoryTimes(const QString& projectRootPath)
{
    if (!ready_) {
        tlsLastCallFailed = true;
        emit errorOccurred(-1, QStringLiteral("Identity not bootstrapped"));
        return {};
    }
    const ScriviString envelope(scrivi_list_story_times(projectRootPath.toUtf8().constData()));
    return parseEnvelope(envelope.toQString());
}

// SP-173 (D4) — the project's current revision, touching no file; -1 on failure. Asked on the main thread just before a
// background result is applied.
qint64 ScriviBridge::projectRevision(const QString& projectRootPath)
{
    const ScriviString envelope(scrivi_get_project_revision(projectRootPath.toUtf8().constData()));
    parseEnvelope(envelope.toQString());
    return tlsLastCallFailed ? -1 : tlsLastRevision;
}

// SP-173 / I-0285 (fix 3) — many scenes' texts in ONE call, read in parallel inside the core. Worker-safe. Returns
// sceneID → markdown; a scene the core could not read is absent (and logged), never an empty string mistaken for text.
QHash<QString, QString> ScriviBridge::readSceneTexts(const QString& projectRootPath, const QStringList& sceneIDs)
{
    QHash<QString, QString> out;
    if (sceneIDs.isEmpty()) {
        return out;
    }
    const QByteArray idsJson = QJsonDocument(QJsonArray::fromStringList(sceneIDs)).toJson(QJsonDocument::Compact);
    const ScriviString envelope(
        scrivi_read_scene_texts(projectRootPath.toUtf8().constData(), idsJson.constData()));
    const QVariantMap r = parseEnvelope(envelope.toQString());
    for (const QVariant& v : r.value(QStringLiteral("scenes")).toList()) {
        const QVariantMap s = v.toMap();
        out.insert(s.value(QStringLiteral("sceneID")).toString(), s.value(QStringLiteral("markdown")).toString());
    }
    for (const QVariant& v : r.value(QStringLiteral("failed")).toList()) {
        const QVariantMap f = v.toMap();
        qWarning("[SP-173] scene text not read: %s — %s", qUtf8Printable(f.value(QStringLiteral("sceneID")).toString()),
                 qUtf8Printable(f.value(QStringLiteral("message")).toString()));
    }
    return out;
}

// ── EP-026 S2 (SP-178 / T-0605): the undo history and its capture rules ─────────────────────────────────────────────
namespace {
// Best-effort, as Apple's `try?`: parse, LOG a failure, and return {} — ⛔ never `errorOccurred` (see the header).
QVariantMap historyEnvelope(const char* endpoint, const char* json)
{
    const ScriviString envelope(json);   // ✅ freed by RAII, as every other endpoint here
    const QString text = envelope.toQString();
    tlsLastCallFailed = false;
    const QJsonObject root = QJsonDocument::fromJson(text.toUtf8()).object();
    reportGuiCoreCall(root);
    if (!root.value(QStringLiteral("ok")).toBool()) {
        tlsLastCallFailed = true;
        qWarning("[EP-026] %s failed: %s", endpoint,
                 qUtf8Printable(root.value(QStringLiteral("error")).toObject().value(QStringLiteral("message")).toString(text)));
        return {};
    }
    return root.value(QStringLiteral("result")).toObject().toVariantMap();
}
QByteArray u8(const QString& s) { return s.toUtf8(); }
}   // namespace

QVariantMap ScriviBridge::historyOpen(const QString& root)
{
    return historyEnvelope("scrivi_history_open", scrivi_history_open(u8(root).constData()));
}

QVariantMap ScriviBridge::historyValidateScene(const QString& root, const QString& sceneID, const QString& diskText)
{
    return historyEnvelope("scrivi_history_validate_scene",
                           scrivi_history_validate_scene(u8(root).constData(), u8(sceneID).constData(),
                                                         u8(diskText).constData()));
}

QVariantMap ScriviBridge::historyNoteScenePersisted(const QString& root, const QString& sceneID, const QString& diskText)
{
    return historyEnvelope("scrivi_history_note_scene_persisted",
                           scrivi_history_note_scene_persisted(u8(root).constData(), u8(sceneID).constData(),
                                                               u8(diskText).constData()));
}

QVariantMap ScriviBridge::historyClose(const QString& root)
{
    return historyEnvelope("scrivi_history_close", scrivi_history_close(u8(root).constData()));
}

QVariantMap ScriviBridge::captureNoteEdit(const QString& root, const QString& sceneID, const QString& text,
                                          int caretUtf16, const QString& textBefore, qint64 nowMs)
{
    return historyEnvelope("scrivi_capture_note_edit",
                           scrivi_capture_note_edit(u8(root).constData(), u8(sceneID).constData(), u8(text).constData(),
                                                    caretUtf16, u8(textBefore).constData(), nowMs));
}

QVariantMap ScriviBridge::captureCaretMoved(const QString& root, const QString& sceneID, bool editInFlight, bool applying)
{
    return historyEnvelope("scrivi_capture_caret_moved",
                           scrivi_capture_caret_moved(u8(root).constData(), u8(sceneID).constData(),
                                                      editInFlight ? 1 : 0, applying ? 1 : 0));
}

QVariantMap ScriviBridge::captureBegin(const QString& root, const QString& kind, const QString& bufferID)
{
    return historyEnvelope("scrivi_capture_begin",
                           scrivi_capture_begin(u8(root).constData(), u8(kind).constData(), u8(bufferID).constData()));
}

QVariantMap ScriviBridge::buffersLoad(const QString& root, const QString& bufferID, const QString& text,
                                      const QString& rangeJson)
{
    return historyEnvelope("scrivi_buffers_load",
                           scrivi_buffers_load(u8(root).constData(), u8(bufferID).constData(), u8(text).constData(),
                                               u8(rangeJson).constData()));
}

QVariantMap ScriviBridge::buffersGet(const QString& root, const QString& bufferID)
{
    return historyEnvelope("scrivi_buffers_get", scrivi_buffers_get(u8(root).constData(), u8(bufferID).constData()));
}

QVariantMap ScriviBridge::buffersList(const QString& root)
{
    return historyEnvelope("scrivi_buffers_list", scrivi_buffers_list(u8(root).constData()));
}

QVariantMap ScriviBridge::buffersClear(const QString& root, const QString& bufferID)
{
    return historyEnvelope("scrivi_buffers_clear", scrivi_buffers_clear(u8(root).constData(), u8(bufferID).constData()));
}

QVariantMap ScriviBridge::captureFlush(const QString& root, const QString& trigger, const QString& kind)
{
    return historyEnvelope("scrivi_capture_flush",
                           scrivi_capture_flush(u8(root).constData(), u8(trigger).constData(), u8(kind).constData()));
}

QVariantMap ScriviBridge::captureBeforeSave(const QString& root, qint64 nowMs)
{
    return historyEnvelope("scrivi_capture_before_save", scrivi_capture_before_save(u8(root).constData(), nowMs));
}

QVariantMap ScriviBridge::captureIdle(const QString& root, qint64 nowMs)
{
    return historyEnvelope("scrivi_capture_idle", scrivi_capture_idle(u8(root).constData(), nowMs));
}

QVariantMap ScriviBridge::captureGroupedEdit(const QString& root, const QString& editsJson, const QString& kind)
{
    return historyEnvelope("scrivi_capture_grouped_edit",
                           scrivi_capture_grouped_edit(u8(root).constData(), u8(editsJson).constData(),
                                                       u8(kind).constData()));
}

QVariantMap ScriviBridge::captureRecordBarrier(const QString& root, const QString& paramsJson)
{
    return historyEnvelope("scrivi_capture_record_barrier",
                           scrivi_capture_record_barrier(u8(root).constData(), u8(paramsJson).constData()));
}

QVariantMap ScriviBridge::captureUndo(const QString& root)
{
    return historyEnvelope("scrivi_capture_undo", scrivi_capture_undo(u8(root).constData()));
}

QVariantMap ScriviBridge::captureRedo(const QString& root)
{
    return historyEnvelope("scrivi_capture_redo", scrivi_capture_redo(u8(root).constData()));
}

QVariantMap ScriviBridge::captureNoteApplied(const QString& root, const QString& sceneID, const QString& text)
{
    return historyEnvelope("scrivi_capture_note_applied",
                           scrivi_capture_note_applied(u8(root).constData(), u8(sceneID).constData(),
                                                       u8(text).constData()));
}

QVariantMap ScriviBridge::captureState(const QString& root)
{
    return historyEnvelope("scrivi_capture_state", scrivi_capture_state(u8(root).constData()));
}

// ── EP-026 S3 (SP-204 / T-0662): branching ──
QVariantMap ScriviBridge::historySelectBranch(const QString& root, const QString& forkNodeID, const QString& childEventID)
{
    return historyEnvelope("scrivi_history_select_branch",
                           scrivi_history_select_branch(u8(root).constData(), u8(forkNodeID).constData(),
                                                        u8(childEventID).constData()));
}

QVariantMap ScriviBridge::historyGetTree(const QString& root, int maxNodes)
{
    const QByteArray params =
        QJsonDocument(QJsonObject{{QStringLiteral("maxNodes"), maxNodes}}).toJson(QJsonDocument::Compact);
    return historyEnvelope("scrivi_history_get_tree", scrivi_history_get_tree(u8(root).constData(), params.constData()));
}

QVariantMap ScriviBridge::historyListStaleBranches(const QString& root)
{
    return historyEnvelope("scrivi_history_list_stale_branches", scrivi_history_list_stale_branches(u8(root).constData()));
}

QVariantMap ScriviBridge::historyPurgeBranch(const QString& root, const QString& branchRootEventID)
{
    return historyEnvelope("scrivi_history_purge_branch",
                           scrivi_history_purge_branch(u8(root).constData(), u8(branchRootEventID).constData()));
}

QVariantMap ScriviBridge::historyDeleteBranch(const QString& root, const QString& branchRootEventID)
{
    return historyEnvelope("scrivi_history_delete_branch",
                           scrivi_history_delete_branch(u8(root).constData(), u8(branchRootEventID).constData()));
}

QVariantMap ScriviBridge::historyWalk(const QString& root, const QString& afterEventID, int limit)
{
    QJsonObject o{{QStringLiteral("limit"), limit}};
    if (!afterEventID.isEmpty()) {
        o.insert(QStringLiteral("afterEventID"), afterEventID);
    }
    const QByteArray json = QJsonDocument(o).toJson(QJsonDocument::Compact);
    return historyEnvelope("scrivi_history_walk", scrivi_history_walk(u8(root).constData(), json.constData()));
}

QVariantMap ScriviBridge::historyTextAt(const QString& root, const QString& eventID, const QString& sceneID)
{
    return historyEnvelope("scrivi_history_text_at",
                           scrivi_history_text_at(u8(root).constData(), u8(eventID).constData(), u8(sceneID).constData()));
}

QVariantMap ScriviBridge::historyGetSettings(const QString& root)
{
    return historyEnvelope("scrivi_history_get_settings", scrivi_history_get_settings(u8(root).constData()));
}

QVariantMap ScriviBridge::getProjectFileInfo(const QString& root)
{
    return historyEnvelope("scrivi_get_project_file_info", scrivi_get_project_file_info(u8(root).constData()));
}

QVariantMap ScriviBridge::historySetSettings(const QString& root, const QVariantMap& settings)
{
    const QByteArray json = QJsonDocument(QJsonObject::fromVariantMap(settings)).toJson(QJsonDocument::Compact);
    return historyEnvelope("scrivi_history_set_settings", scrivi_history_set_settings(u8(root).constData(), json.constData()));
}
