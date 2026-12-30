#include "KeepModel.hpp"

#include "AsyncCall.hpp"
#include "HistoryGate.hpp"
#include "KeepArtwork.hpp"
#include "ScriviBridge.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QProcess>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRandomGenerator>
#include <QUuid>
#include <QSet>
#include <QUndoStack>

#include <optional>

#include <algorithm>
#include <cmath>
#include <utility>

namespace {

QVariantMap op(const QString& name, QVariantMap fields = {})
{
    fields.insert(QStringLiteral("op"), name);
    return fields;
}

// The Keep's calls need no identity (device state, a closed project, or pure), so each worker builds its own bridge.
template <typename T>
void offThread(QObject* context, std::function<T(ScriviBridge&)> work, std::function<void(T)> done)
{
    AsyncCall::run<T>(context, [work = std::move(work)] { ScriviBridge b; return work(b); }, std::move(done), {}, 0);
}

// What the Keep last showed of a work — device-local, never in the project (Apple: `KeepModel.Seen`).
struct Seen {
    qint64  words = 0, bar = 0;
    QString form;
    bool operator==(const Seen&) const = default;
};

QString seenPath(const QString& root) { return QDir(root).filePath(QStringLiteral("keep-seen.json")); }

QHash<QString, Seen> readSeen(const QString& root)
{
    QHash<QString, Seen> out;
    QFile f(seenPath(root));   // boundary-ok: device state under appSupportRoot, not a package
    if (!f.open(QIODevice::ReadOnly)) { return out; }
    const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
    for (auto it = o.begin(); it != o.end(); ++it) {
        const QJsonObject s = it.value().toObject();
        out.insert(it.key(), {s.value("words").toInteger(), s.value("bar").toInteger(), s.value("form").toString()});
    }
    return out;
}

void writeSeen(const QString& root, const QHash<QString, Seen>& seen)
{
    QJsonObject o;
    for (auto it = seen.begin(); it != seen.end(); ++it) {
        o.insert(it.key(), QJsonObject{{"words", it->words}, {"bar", it->bar}, {"form", it->form}});
    }
    QFile f(seenPath(root));   // boundary-ok: device state under appSupportRoot, not a package
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) { f.write(QJsonDocument(o).toJson(QJsonDocument::Compact)); }
}

Seen seenOf(const QVariantMap& folio)
{
    return {folio.value("wordCount").toLongLong(), folio.value("bar").toLongLong(), folio.value("form").toString()};
}

QVariantMap construction(ScriviBridge& b, const QString& id, const Seen& s)
{
    return b.folioConstruction({{"projectID", id}, {"form", s.form}, {"words", s.words}, {"bar", s.bar}});
}

// Apple's `growthFrames`: the construction at words (and bar) stepped evenly from what was seen to what is, so the cells
// fill — or shred — in the construction's own order (K21.10). 0.3–1.5 s. One frame when there is nothing to animate.
QList<QVariantMap> growthFrames(ScriviBridge& b, const QString& id, const std::optional<Seen>& from, const Seen& to)
{
    const QVariantMap end = construction(b, id, to);
    if (end.isEmpty()) { return {}; }
    if (!from || from->form != to.form || *from == to || from->bar <= 0) { return {end}; }
    const double change = double(std::llabs(to.words - from->words)) / double(to.bar)
                        + double(std::llabs(to.bar - from->bar)) / double(std::max(from->bar, to.bar));
    const int n = std::max(2, int((0.3 + 1.2 * std::min(1.0, change)) * 30));
    QList<QVariantMap> frames;
    for (int i = 1; i < n; ++i) {
        const Seen s{from->words + (to.words - from->words) * i / n, from->bar + (to.bar - from->bar) * i / n, to.form};
        const QVariantMap f = construction(b, id, s);
        if (!f.isEmpty()) { frames.append(f); }
    }
    frames.append(end);
    return frames;
}

// SP-254 Q4: the first launch admits every recents entry (newest first), placed by Organize, and the recents list is then
// gone. A project that cannot be read is admitted under a placeholder ID (dimmed until it can be).
QVariantMap seedFromRecents(ScriviBridge& b, const QString& root)
{
    const QString recentsPath = QDir(root).filePath(QStringLiteral("recents.json"));
    QStringList paths;
    QFile f(recentsPath);   // boundary-ok: the retired recents list under appSupportRoot, read once
    if (f.open(QIODevice::ReadOnly)) {
        for (const QJsonValue& v : QJsonDocument::fromJson(f.readAll()).array()) {
            const QString p = v.toObject().value("path").toString();
            if (!p.isEmpty() && !paths.contains(p)) { paths.append(p); }
        }
        f.close();
    }
    QVariantList sized, ops;
    QHash<QString, QString> pathOf;
    for (const QString& p : paths) {
        QString id = b.getProjectSummary(p).value("projectID").toString();
        if (id.isEmpty()) { id = KeepModel::kPlaceholderPrefix + p; }
        if (pathOf.contains(id)) { continue; }   // two paths to one project: the newer
        pathOf.insert(id, p);
        sized.append(QVariantMap{{"projectID", id}, {"width", KeepModel::kCardWidth}, {"height", KeepModel::kCardHeight}});
    }
    if (!sized.isEmpty()) {
        const QVariantList positions = b.keepOrganize({{"order", "none"}, {"group", "none"}, {"spacing", "balanced"},
                                                       {"works", sized}}).value("positions").toList();
        int z = 0;
        for (const QVariant& v : positions) {
            const QVariantMap p = v.toMap();
            const QString id = p.value("projectID").toString();
            ops.append(op("admit", {{"projectID", id}, {"lastPath", pathOf.value(id)}, {"x", p.value("x")},
                                    {"y", p.value("y")}, {"z", ++z}}));
        }
    }
    // Always written — even empty — so the seed runs ONCE: keep.json now exists.
    const QVariantMap r = b.keepApply(root, op("batch", {{"ops", ops}}));
    if (b.lastCallFailed()) { return {}; }
    QFile::remove(recentsPath);   // Epic Q4: no recents list remains anywhere
    return r.value("keep").toMap();
}

} // namespace

struct KeepModel::Refreshed {
    QList<Work> works;   // as they were asked for
    QHash<QString, Card> cards;
    QHash<QString, QList<QVariantMap>> frames;
    QHash<QString, QVariantMap> ghosts;
    QHash<QString, QVariantMap> spines;   // a shelved work's construction NOW, for its spine
    QSet<QString> held;                   // shelved works whose Folio waits, as last seen, for their return (AC-K21)
    QVariantList fixes;   // placeholder works whose project can now be read: replaced by the real ID
};

KeepModel::KeepModel(QString appSupportRoot, QObject* parent)
    : QObject(parent), appSupportRoot_(std::move(appSupportRoot))
{
    frameTimer_.setInterval(kFrameMs);
    connect(&frameTimer_, &QTimer::timeout, this, &KeepModel::advanceFrames);
    {
        QFile f(preferencesPath());   // boundary-ok: this device's Keep preferences under appSupportRoot (SP-258 Q7)
        if (f.open(QIODevice::ReadOnly)) { prefs_ = QJsonDocument::fromJson(f.readAll()).object(); }
    }
    readSystemMotion();
    connect(qGuiApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
        if (state == Qt::ApplicationActive) { readSystemMotion(); }   // GNOME's switch may have changed meanwhile
    });
    undo_ = new QUndoStack(this);   // Epic Q5: the Keep's own; never a manuscript's; not kept across launches (SP-245 Q2)
    scrollRun_.setSingleShot(true);
    scrollRun_.setInterval(kScrollRunEndMs);
    connect(&scrollRun_, &QTimer::timeout, this, [this] { commit(tr("Change Size")); });
    drawTimer_.setInterval(16);
    connect(&drawTimer_, &QTimer::timeout, this, [this] {
        // The strokes for kDrawInMs, then the committed image (already in art_: a commit hands it straight over).
        for (auto it = drawing_.begin(); it != drawing_.end();) {
            it = it->clock.elapsed() >= kDrawInMs + 50 ? drawing_.erase(it) : std::next(it);
        }
        if (drawing_.isEmpty()) { drawTimer_.stop(); }
        emit changed();
    });
    glideTimer_.setInterval(16);
    connect(&glideTimer_, &QTimer::timeout, this, [this] {
        if (glideClock_.elapsed() >= kGlideMs) {
            glideTimer_.stop();
            glideFrom_.clear();
        }
        emit changed();
    });
}

void KeepModel::load()
{
    const QString root = appSupportRoot_;
    // Behind any write still queued: never read the Keep from under it (the Mac awaits `lastChange`).
    enqueue({{}, [root](ScriviBridge& b, const QVariantMap&) {
        if (!QFileInfo::exists(QDir(root).filePath(QStringLiteral("keep.json")))) { return seedFromRecents(b, root); }
        return b.keepGet(root).value("keep").toMap();
    }, [this](const QVariantMap& keep) {
        apply(keep);
        refresh();
    }});
}

// What the core holds becomes what is shown — except a work with a change on screen not yet committed (a drag, a run of
// Ctrl+wheel), which keeps it, whatever write lands meanwhile (an undo's included: else a size made just after Ctrl+Z was
// lost — found by keep_smoke §7). `glide`: an undo or redo, which the other Folios glide to (T-0724).
void KeepModel::apply(const QVariantMap& keep, bool glide)
{
    QHash<QString, Work> local;
    for (const Work& w : works_) {
        const Work c = committed_.value(w.id);
        if (w.id == dragging_ || w.x != c.x || w.y != c.y || w.scale != c.scale || w.z != c.z) { local.insert(w.id, w); }
    }
    if (glide) { beginGlide(dragging_); }
    for (const QString& id : local.keys()) { glideFrom_.remove(id); }   // what is in hand never glides
    QHash<QString, QString> wasAside, aside;   // version → projectID
    for (const Work& w : committed_) {
        if (!w.setAsideAt.isEmpty()) { wasAside.insert(w.version, w.projectID); }
    }
    QList<Work> now;
    for (const char* list : {"works", "trunk"}) {   // SP-314: the Keep's, then the Trunk's
        for (const QVariant& v : keep.value(QLatin1String(list)).toList()) {
            const QVariantMap m = v.toMap();
            Work w{m.value("projectID").toString(), m.value("lastPath").toString(), m.value("x").toDouble(),
                   m.value("y").toDouble(), m.value("scale", 1.0).toDouble(), m.value("z").toDouble(),
                   m.value("shelvedAt").toString(), m.value("setAsideAt").toString(), m.value("id").toString(), {}};
            w.id = w.setAsideAt.isEmpty() ? w.projectID : w.version;
            now.append(w);
        }
    }
    rekey(now);
    works_.clear();
    committed_.clear();
    bool unread = false;
    for (const Work& w : std::as_const(now)) {
        committed_.insert(w.id, w);
        const Work mine = local.value(w.id);
        works_.append(mine.version == w.version && local.contains(w.id) ? mine : w);
        works_.last().setAsideAt = w.setAsideAt;   // the core's alone: nothing in hand changes it
        if (!w.setAsideAt.isEmpty()) { aside.insert(w.version, w.projectID); }
        unread = unread || !cards_.contains(w.id);
    }
    const QStringList wasShelved = shelf_;
    // While later writes are queued, this result is older than what the screen shows: the Shelf keeps its order (else a spine
    // returned a moment ago flickered back until its write landed — found by keep_smoke §9). The last write brings it in line.
    if (jobs_.isEmpty()) {
        shelf_ = keep.value("shelf").toStringList();
        shelfSide_ = keep.value("shelfSide", QStringLiteral("right")).toString();
    }
    emit changed();
    bool returned = false;   // AC-K21: a work back from the Shelf (an undo included) shows the growth it made while away
    for (const QString& id : wasShelved) { returned = returned || (!shelf_.contains(id) && committed_.contains(id)); }
    if ((unread || returned) && loaded_) { refresh(); }   // an undone Remove: its card is read again
    refreshGround();
    for (auto it = aside.cbegin(); it != aside.cend(); ++it) {
        if (!wasAside.contains(it.key()) && withdraws_.value(it.key())) { emit withdrawalChanged(it.value(), true); }
    }
    for (auto it = wasAside.cbegin(); it != wasAside.cend(); ++it) {
        if (!aside.contains(it.key())) { emit withdrawalChanged(it.value(), false); }
    }
}

// A version that changes lists changes its key: what was read of it goes with it, and nothing of another version's stays under it.
void KeepModel::rekey(const QList<Work>& now)
{
    QHash<QString, QString> keyOf, from;   // version → its key until now; new key → that one, empty when it has just come
    for (const Work& w : std::as_const(committed_)) { keyOf.insert(w.version, w.id); }
    for (const Work& w : now) {
        if (const QString old = keyOf.take(w.version); old != w.id) { from.insert(w.id, old); }
    }
    if (from.isEmpty()) { return; }
    const auto move = [&](auto& held) {
        const auto was = held;
        for (auto it = from.cbegin(); it != from.cend(); ++it) { held.remove(it.key()); held.remove(it.value()); }
        for (auto it = from.cbegin(); it != from.cend(); ++it) {
            if (const auto had = was.constFind(it.value()); had != was.cend()) { held.insert(it.key(), *had); }
        }
    };
    move(cards_);
    move(folios_);
    move(ghosts_);
    move(spines_);
    move(pendingFrames_);
    move(art_);
    move(drawing_);
    const QSet<QString> tried = glyphTried_;
    for (auto it = from.cbegin(); it != from.cend(); ++it) { glyphTried_.remove(it.key()); glyphTried_.remove(it.value()); }
    for (auto it = from.cbegin(); it != from.cend(); ++it) { if (tried.contains(it.value())) { glyphTried_.insert(it.key()); } }
}

QList<KeepModel::Work> KeepModel::setAsideWorks() const
{
    QList<Work> out;
    for (const Work& w : works_) {
        if (!w.setAsideAt.isEmpty()) { out.append(w); }
    }
    std::stable_sort(out.begin(), out.end(), [](const Work& a, const Work& b) { return a.setAsideAt > b.setAsideAt; });
    return out;
}

void KeepModel::setAside(const QString& id, bool withdraw)
{
    if (!committed_.contains(id)) { return; }
    withdraws_.insert(committed_.value(id).version, withdraw);
    if (selected_ == id) { selected_.clear(); }
    record(tr("Set Aside"), op("setAside", {{"projectID", id}}));
}

void KeepModel::resume(const QString& id) { record(tr("Resume Production"), op("resume", {{"id", work(id).version}})); }

void KeepModel::resumeInstead(const QString& id)
{
    const Work w = work(id);
    replaceKept(tr("Resume Production"), w.projectID, op("resume", {{"id", w.version}}));
}

// Its place becomes `with`'s: on the surface, whether or not it stood on the Shelf.
void KeepModel::replaceKept(const QString& name, const QString& projectID, const QVariantMap& with)
{
    const Work kept = committed_.value(projectID);
    if (kept.id.isEmpty()) { return; }
    QVariantMap in = with;
    in.insert(QStringLiteral("x"), kept.x);
    in.insert(QStringLiteral("y"), kept.y);
    if (selected_ == projectID) { selected_.clear(); }
    withdraws_.insert(kept.version, false);   // the work's editions stay in the Hall
    record(name, op("batch", {{"ops", QVariantList{op("setAside", {{"projectID", projectID}}), in}}}));
}

QList<KeepModel::Work> KeepModel::surfaceWorks() const
{
    QList<Work> out;
    const double t = glideFrom_.isEmpty() ? 1.0 : std::min(1.0, glideClock_.elapsed() / double(kGlideMs));
    const double e = 1 - std::pow(1 - t, 3);   // ease out — never a bounce (T-0724)
    for (Work w : works_) {
        if (!onSurface(w)) { continue; }
        if (const auto it = glideFrom_.constFind(w.id); it != glideFrom_.cend() && t < 1) {
            w.x = it->x + (w.x - it->x) * e;
            w.y = it->y + (w.y - it->y) * e;
            w.scale = it->scale + (w.scale - it->scale) * e;
        }
        out.append(w);
    }
    std::stable_sort(out.begin(), out.end(), [](const Work& a, const Work& b) { return a.z < b.z; });
    return out;
}

KeepModel::Work KeepModel::work(const QString& id) const
{
    Work found;
    for (const Work& w : works_) {
        if (w.id == id || w.version == id) { return w; }
        if (w.projectID == id && w.setAsideAt >= found.setAsideAt) { found = w; }
    }
    return found;
}

QList<KeepModel::Work> KeepModel::versionsOf(const QString& projectID) const
{
    QList<Work> out;
    for (const Work& w : works_) { if (w.projectID == projectID) { out.append(w); } }
    std::ranges::stable_sort(out, [](const Work& a, const Work& b) {
        return a.setAsideAt.isEmpty() != b.setAsideAt.isEmpty() ? a.setAsideAt.isEmpty() : a.setAsideAt > b.setAsideAt;
    });
    return out;
}

QString KeepModel::folderOf(const Work& w) const
{
    return versionsOf(w.projectID).size() > 1 ? QFileInfo(w.lastPath).completeBaseName() : QString();
}

QStringList KeepModel::pathsOf(const QString& projectID) const
{
    QStringList out;
    for (const Work& w : versionsOf(projectID)) { out.append(w.lastPath); }
    return out;
}

QVariantMap KeepModel::textAt(const QStringList& paths, const QString& eventID, const QString& sceneID)
{
    QVariantMap first;
    for (qsizetype i = 0; i < paths.size(); ++i) {
        QVariantMap r = HistoryGate::missing(paths.at(i));
        if (r.isEmpty()) { r = ScriviBridge::historyTextAt(paths.at(i), eventID, sceneID); }
        if (r.value(QStringLiteral("texts")).toMap().contains(sceneID)) { r.insert(QStringLiteral("at"), i); return r; }
        if (i == 0) { first = r; }
    }
    return first;
}

void KeepModel::findHolding(QObject* context, const QVariantMap& from, std::function<void(const Work&)> done) const
{
    const QList<Work> held = versionsOf(from.value(QStringLiteral("projectID")).toString());
    if (held.size() < 2) { done(held.value(0)); return; }
    HistoryGate::ask(context, true, [paths = pathsOf(held.first().projectID), event = from.value(QStringLiteral("eventID")).toString(),
                                     scene = from.value(QStringLiteral("sceneID")).toString()] { return textAt(paths, event, scene); },
                     [held, done = std::move(done)](const QVariantMap& r) { done(held.value(r.value(QStringLiteral("at"), 0).toInt())); });
}

int KeepModel::volumeOffset(const QVariantMap& f)
{
    if (f.isEmpty()) { return 0; }
    return kBehindStep * (f.value("retiredCount").toInt() + (f.contains("growing") ? 1 : 0));
}

int KeepModel::rowSpan(const QVariantMap& f)
{
    if (f.isEmpty()) { return kNascentHeight; }
    return f.value("primary").toMap().value("envelopeHeight").toInt() + volumeOffset(f);
}

QSizeF KeepModel::size(const Work& w) const
{
    const QVariantMap f = folios_.value(w.id);
    const double cell = kCardWidth * w.scale / kGridWidth;
    return {cell * (kGridWidth + volumeOffset(f)), cell * rowSpan(f)};
}

// Each work's summary (one cheap core call, never opening it — L3) and its Folio, grown from what the Keep last showed.
void KeepModel::refresh()
{
    if (refreshing_) { refreshAgain_ = true; return; }
    refreshing_ = true;
    for (const Work& w : works_) {
        if (!cards_.contains(w.id)) { cards_.insert(w.id, {}); }
    }
    QHash<QString, Seen> from = readSeen(appSupportRoot_);
    for (auto it = folios_.begin(); it != folios_.end(); ++it) { from.insert(it.key(), seenOf(*it)); }   // on screen wins
    const QList<Work> works = works_;
    const QStringList shelved = shelf_;
    offThread<Refreshed>(this, [works, from, shelved](ScriviBridge& b) {
        Refreshed r;
        r.works = works;
        QSet<QString> admitted;
        for (const Work& w : works) { admitted.insert(w.id); }
        for (const Work& w : works) {
            Card card;
            const bool placeholder = w.id.startsWith(kPlaceholderPrefix);
            const QVariantMap s = QFileInfo::exists(w.lastPath) ? b.getProjectSummary(w.lastPath) : QVariantMap{};
            const QString id = s.value("projectID").toString();
            if (!QFileInfo::exists(w.lastPath)) {
                card = {CardState::Unavailable, {}, tr("It is not where it was — its drive may be away.")};
            } else if (id.isEmpty()) {
                card = {CardState::Unavailable, {}, tr("It cannot be read as an Inkwyn project.")};
            } else if (placeholder) {
                // Its project can be read at last: it takes its real ID, in the same place (or goes, if already there).
                QVariantList ops{op("remove", {{"projectID", w.id}})};
                if (!admitted.contains(id)) {
                    ops.append(op("admit", {{"projectID", id}, {"lastPath", w.lastPath}, {"x", w.x}, {"y", w.y},
                                            {"scale", w.scale}, {"z", w.z}}));
                }
                r.fixes.append(op("batch", {{"ops", ops}}));
                continue;
            } else if (id != w.projectID) {
                card = {CardState::Unavailable, {}, tr("Another project is in its place.")};
            } else {
                card = {CardState::Ready, s, {}};
                const Seen to{s.value("wordCount").toLongLong(), s.value("bar").toLongLong(), s.value("form").toString()};
                // AC-K21: a shelved Folio keeps what the writer last saw; it reconciles — visibly — when it returns.
                if (shelved.contains(w.id) && from.contains(w.id)) {
                    r.held.insert(w.id);
                    r.frames.insert(w.id, {construction(b, id, from.value(w.id))});
                    r.spines.insert(w.id, construction(b, id, to));
                    r.cards.insert(w.id, card);
                    continue;
                }
                r.frames.insert(w.id, growthFrames(b, id, from.contains(w.id) ? std::optional(from.value(w.id)) : std::nullopt, to));
                const QString suggestion = s.value("suggestion").toString();
                if (!suggestion.isEmpty()) {   // SP-247 Q12: the suggested form's mature Folio, drawn apart as a ghost
                    r.ghosts.insert(w.id, construction(b, id, {to.bar, to.bar, suggestion}).value("primary").toMap());
                }
            }
            r.cards.insert(w.id, card);
        }
        return r;
    }, [this](Refreshed r) { finishRefresh(r); });
}

void KeepModel::finishRefresh(const Refreshed& r)
{
    refreshing_ = false;
    // Asked for meanwhile, or a version has changed lists since: this one is out of date.
    const bool moved = std::ranges::any_of(r.works, [this](const Work& w) { return committed_.contains(w.id) && committed_.value(w.id).version != w.version; });
    if (std::exchange(refreshAgain_, false) || moved) { refresh(); return; }
    if (!r.fixes.isEmpty()) {
        // Not undo entries: the placeholder only takes the ID it always had.
        write([fixes = r.fixes] { return op("batch", {{"ops", fixes}}); },
              [this](bool ok, const QVariantMap& keep, const QVariantMap&) {
                  if (ok) { apply(keep); }
                  refresh();
              });
    }
    QHash<QString, Seen> seen = readSeen(appSupportRoot_);
    for (auto it = r.cards.begin(); it != r.cards.end(); ++it) { cards_.insert(it.key(), it.value()); }
    for (const Work& w : works_) { ghosts_.remove(w.id); }
    for (auto it = r.ghosts.begin(); it != r.ghosts.end(); ++it) { ghosts_.insert(it.key(), it.value()); }
    spines_ = r.spines;
    for (auto it = r.frames.begin(); it != r.frames.end(); ++it) {
        if (it->isEmpty()) { continue; }
        if (r.held.contains(it.key())) {   // held: the state last seen, not remembered anew
            if (!folios_.contains(it.key())) { folios_.insert(it.key(), it->last()); }
            continue;
        }
        seen.insert(it.key(), seenOf(it->last()));
        animate(it.key(), *it);
    }
    writeSeen(appSupportRoot_, seen);
    loaded_ = true;
    emit changed();
    loadArt();
    giveGlyphs();
}

// Growth shows frame by frame (a large change takes at most 1.5 s); under Reduce Motion, its final state at once (SP-258 Q6).
void KeepModel::animate(const QString& id, const QList<QVariantMap>& frames)
{
    folios_.insert(id, reduceMotion() ? frames.last() : frames.first());   // never a blank Folio while the first frame waits
    if (frames.size() > 1 && !reduceMotion()) {
        stirWeave(centreOf(id), 0.8);   // SP-259 Q6: growth, a pulse
        pendingFrames_.insert(id, frames.mid(1));
        if (!frameTimer_.isActive()) { frameTimer_.start(); }
    } else {
        pendingFrames_.remove(id);
    }
}

void KeepModel::advanceFrames()
{
    for (auto it = pendingFrames_.begin(); it != pendingFrames_.end();) {
        folios_.insert(it.key(), it->takeFirst());
        it = it->isEmpty() ? pendingFrames_.erase(it) : std::next(it);
    }
    if (pendingFrames_.isEmpty()) { frameTimer_.stop(); }
    emit changed();
}

void KeepModel::change(const QVariantMap& o, bool thenRefresh)
{
    write([o] { return o; }, [this, thenRefresh](bool ok, const QVariantMap& keep, const QVariantMap&) {
        if (!ok) {
            emit errorRaised(tr("The Keep could not be changed."));
            return;
        }
        apply(keep);
        if (thenRefresh) { refresh(); }
    });
}

void KeepModel::enqueue(Job job)
{
    jobs_.append(std::move(job));
    runNext();
}

void KeepModel::runNext()
{
    if (writing_ || jobs_.isEmpty()) { return; }
    Job job = jobs_.takeFirst();
    const QVariantMap o = job.op ? job.op() : QVariantMap{};
    if (job.op && o.isEmpty()) {   // an entry whose write never landed: nothing to apply
        job.done({});
        runNext();
        return;
    }
    writing_ = true;
    offThread<QVariantMap>(this, [work = std::move(job.work), o](ScriviBridge& b) { return work(b, o); },
                           [this, done = std::move(job.done)](QVariantMap r) {
                               writing_ = false;
                               done(r);
                               runNext();
                           });
}

void KeepModel::write(std::function<QVariantMap()> o, std::function<void(bool, const QVariantMap&, const QVariantMap&)> done)
{
    const QString root = appSupportRoot_;
    enqueue({std::move(o), [root](ScriviBridge& b, const QVariantMap& op) {
        const QVariantMap r = b.keepApply(root, op);
        return b.lastCallFailed() ? QVariantMap{} : r;
    }, [done = std::move(done)](const QVariantMap& r) {
        done(!r.isEmpty(), r.value("keep").toMap(), r.value("inverse").toMap());
    }});
}

// ---- Spatial undo (Epic Q5; the Mac's SP-248 T-0723) --------------------------------------------------------------------
// An entry holds ONE op: after its write lands, the core's inverse (what undoes it); after an undo, that undo's inverse
// (what redoes it) — and so on. It is registered at once and filled when the write lands; the queue keeps the order.

struct KeepModel::EntryState {
    QVariantMap op;
    bool dead = false;   // its write was refused: undo / redo drop it (SP-248 Q2)
};

namespace {
class KeepCommand : public QUndoCommand
{
public:
    KeepCommand(KeepModel* m, const QString& name, std::shared_ptr<KeepModel::EntryState> st)
        : QUndoCommand(name), m_(m), st_(std::move(st)) {}
    void undo() override { step(); }
    void redo() override
    {
        if (first_) { first_ = false; return; }   // pushed: the change is already made and being written
        step();
    }

private:
    void step()
    {
        if (st_->dead) { setObsolete(true); return; }
        m_->replay(st_);
    }
    KeepModel* m_;
    std::shared_ptr<KeepModel::EntryState> st_;
    bool first_ = true;
};
} // namespace

void KeepModel::record(const QString& name, const QVariantMap& o)
{
    auto st = std::make_shared<EntryState>();
    undo_->push(new KeepCommand(this, name, st));
    write([o] { return o; }, [this, st](bool ok, const QVariantMap& keep, const QVariantMap& inverse) {
        if (!ok) {
            st->dead = true;
            emit errorRaised(tr("The Keep could not be changed."));
            return;
        }
        st->op = inverse;
        apply(keep);
    });
}

void KeepModel::replay(const std::shared_ptr<EntryState>& st)
{
    write([st] { return st->op; }, [this, st](bool ok, const QVariantMap& keep, const QVariantMap& inverse) {
        if (!ok) {
            st->dead = true;
            emit errorRaised(tr("That can no longer be undone."));
            return;
        }
        st->op = inverse;
        apply(keep, true);
    });
}

// ---- Handling ----------------------------------------------------------------------------------------------------------

void KeepModel::beginGlide(const QString& except)
{
    if (reduceMotion()) { return; }   // SP-258 Q6: each lands where it goes
    QHash<QString, Work> shown;
    for (const Work& w : surfaceWorks()) {
        if (w.id != except) { shown.insert(w.id, w); }
    }
    glideFrom_ = shown;
    glideClock_.start();
    glideTimer_.start();
}

// Within the soft bounds: a quarter of the Folio's shorter side stays on the surface (K22.1 — no total loss, no bounce).
void KeepModel::place(const QString& id, double x, double y)
{
    for (Work& w : works_) {
        if (w.id != id) { continue; }
        const QSizeF s = size(w);
        const double keep = std::min(s.width(), s.height()) / 4;
        w.x = std::clamp(x, keep - s.width(), kSurfaceWidth - keep);
        w.y = std::clamp(y, keep - s.height(), kSurfaceHeight - keep);
    }
    emit changed();
}

void KeepModel::commit(const QString& name, const QVariantList& extra)
{
    QVariantList ops;
    for (const Work& w : works_) {
        if (!committed_.contains(w.id)) { continue; }
        const Work c = committed_.value(w.id);
        if (w.z != c.z) { ops.append(op("restack", {{"projectID", w.id}, {"z", w.z}})); }
        if (w.scale != c.scale) { ops.append(op("scale", {{"projectID", w.id}, {"scale", w.scale}})); }
        if (w.x != c.x || w.y != c.y) { ops.append(op("move", {{"projectID", w.id}, {"x", w.x}, {"y", w.y}})); }
        committed_.insert(w.id, w);
    }
    ops += extra;   // a gesture's own op — onto or off the Shelf — rides with what it changed on the way
    if (ops.isEmpty()) { return; }
    record(name, ops.size() == 1 ? ops.first().toMap() : op("batch", {{"ops", ops}}));
}

void KeepModel::beginDrag(const QString& id)
{
    selected_ = id;
    dragging_ = id;
    double top = 0;
    for (const Work& w : works_) { top = std::max(top, w.z); }
    for (Work& w : works_) {
        if (w.id == id && w.z < top) { w.z = top + 1; }   // forward on screen; the drag's entry carries it (SP-248 Q1)
    }
    emit changed();
}

void KeepModel::dragTo(const QString& id, double x, double y) { place(id, x, y); }

void KeepModel::endDrag()
{
    dragging_.clear();
    commit(tr("Move"));
}

void KeepModel::rummage(const QString& id)
{
    const Work d = work(id);
    if (d.id.isEmpty()) { return; }
    stirWeave(centreOf(id), 1.4);   // SP-259 Q6: each shake, another disturbance
    const QSizeF ds = size(d);
    QVariantList others;
    for (const Work& w : works_) {
        if (w.id == id || !onSurface(w)) { continue; }
        const QSizeF s = size(w);
        others.append(QVariantMap{{"projectID", w.id}, {"x", w.x}, {"y", w.y}, {"width", s.width()}, {"height", s.height()}});
    }
    ScriviBridge b;   // pure, no I/O: on the UI thread, as the Mac
    const QVariantList moves = b.keepRummage({{"dragged", QVariantMap{{"projectID", id}, {"x", d.x}, {"y", d.y},
                                                                      {"width", ds.width()}, {"height", ds.height()}}},
                                              {"works", others}}).value("moves").toList();
    if (moves.isEmpty()) { return; }
    beginGlide(id);   // the pushed glide; the dragged follows the pointer
    for (const QVariant& m : moves) {
        const QVariantMap mm = m.toMap();
        for (Work& w : works_) {
            if (w.id == mm.value("projectID").toString()) { w.x = mm.value("x").toDouble(); w.y = mm.value("y").toDouble(); }
        }
    }
    emit changed();
}

void KeepModel::scaleLocally(const QString& id, double scale)
{
    for (Work& w : works_) {
        if (w.id != id) { continue; }
        const double k = std::clamp(scale, kMinScale, kMaxScale);
        const QSizeF old = size(w);
        const QSizeF now = old * (k / w.scale);
        w.x += (old.width() - now.width()) / 2;   // about its centre
        w.y += (old.height() - now.height()) / 2;
        w.scale = k;
    }
    emit changed();
}

void KeepModel::scrollScale(const QString& id, double notches)
{
    if (scrollRun_.isActive() && scrollTarget_ != id) { commit(tr("Change Size")); }   // another Folio: its own entry
    scrollTarget_ = id;
    scaleLocally(id, work(id).scale * std::pow(kSizeStep, notches));
    scrollRun_.start();   // SP-248 Q3: a run of notches is one entry, 0.5 s after the last
}

void KeepModel::revert(const QString& id)
{
    for (Work& w : works_) {
        if (w.id == id && committed_.contains(id)) { w = committed_.value(id); }
    }
    emit changed();
}

void KeepModel::moveBy(const QString& id, double dx, double dy)
{
    const Work w = work(id);
    if (w.id.isEmpty()) { return; }
    beginGlide();
    place(id, w.x + dx, w.y + dy);
    commit(tr("Move"));
}

void KeepModel::setScale(const QString& id, double scale)
{
    beginGlide();
    scaleLocally(id, scale);
    commit(tr("Change Size"));
}

void KeepModel::bringToFront(const QString& id)
{
    double top = 0;
    for (const Work& w : works_) { top = std::max(top, w.z); }
    for (Work& w : works_) {
        if (w.id == id) { w.z = top + 1; }
    }
    commit(tr("Bring to Front"));
}

void KeepModel::sendToBack(const QString& id)
{
    double bottom = 0;
    for (const Work& w : works_) { bottom = std::min(bottom, w.z); }
    for (Work& w : works_) {
        if (w.id == id) { w.z = bottom - 1; }
    }
    commit(tr("Send to Back"));
}

// SP-254 Q7 (amended — user, 2026-12-01: "dimmed Folios are easily removed from the Keep, even when they cannot be found"):
// forgets the work's place by its projectID; never looks for the work, never touches it on disk. Undo brings it back exactly.
void KeepModel::remove(const QString& id)
{
    if (!committed_.contains(id)) { return; }
    works_.erase(std::remove_if(works_.begin(), works_.end(), [&](const Work& w) { return w.id == id; }), works_.end());
    committed_.remove(id);
    shelf_.removeAll(id);   // a shelved work leaves the Shelf too (the core's undo puts it back in its slot)
    cards_.remove(id);
    folios_.remove(id);
    ghosts_.remove(id);
    pendingFrames_.remove(id);
    if (selected_ == id) { selected_.clear(); }
    emit changed();
    record(tr("Remove from the Keep"), op("remove", {{"projectID", id}}));
}
// ---- The Shelf (SP-256; the Mac's SP-249) ------------------------------------------------------------------------------

void KeepModel::setShelfExpanded(bool open)
{
    if (open == shelfExpanded_) { return; }
    shelfExpanded_ = open;
    emit changed();
}

// SP-249 Q2: onto the Shelf at `index` (0 = the front). From a drag, the dragged Folio's own move is dropped (it goes to the
// Shelf, not there) and any pushes on the way ride in the entry.
void KeepModel::placeOnShelf(const QString& id, int index)
{
    if (!committed_.contains(id) || shelf_.contains(id)) { return; }
    emit shelfTransfer(id, true);   // before the dragged place is reverted: the morph starts where the Folio is shown
    revert(id);
    dragging_.clear();
    if (selected_ == id) { selected_.clear(); }
    const int at = std::clamp(index, 0, int(shelf_.size()));
    shelf_.insert(at, id);
    commit(tr("Place on Shelf"), {op("shelve", {{"projectID", id}, {"index", at}})});
    emit changed();
}

// SP-249 Q3: back onto the Keep, in front, at its old scale — where it was, or with its top-left at `at`.
void KeepModel::returnToKeep(const QString& id, std::optional<QPointF> at)
{
    if (!shelf_.contains(id)) { return; }
    emit shelfTransfer(id, false);
    shelf_.removeAll(id);
    double top = 0;
    for (const Work& w : works_) { top = std::max(top, w.z); }
    for (Work& w : works_) {
        if (w.id == id) { w.z = top + 1; }
    }
    if (at) { place(id, at->x(), at->y()); }
    selected_ = id;
    commit(tr("Return to the Keep"), {op("unshelve", {{"projectID", id}})});
    emit changed();
    refresh();   // AC-K21: what it grew while away shows now (the summaries do not wait on keep.json)
}

void KeepModel::reorderShelf(const QString& id, int index)
{
    const int from = int(shelf_.indexOf(id));
    if (from < 0) { return; }
    const int to = std::clamp(index, 0, int(shelf_.size()) - 1);
    if (to == from) { return; }
    shelf_.move(from, to);
    emit changed();
    record(tr("Reorder the Shelf"), op("reorderShelf", {{"projectID", id}, {"index", to}}));
}

void KeepModel::arrangeShelf(ShelfOrder order, bool descending)
{
    QList<QPair<QString, QString>> known;
    QStringList unread;
    for (const QString& id : shelf_) {
        const Card c = cards_.value(id);
        if (c.state != CardState::Ready) { unread.append(id); continue; }
        const QVariantMap& s = c.summary;
        QString key;
        switch (order) {
        case ShelfOrder::Title: key = s.value("title").toString(); break;
        case ShelfOrder::LastModified: key = s.value("modifiedAt").toString(); break;
        case ShelfOrder::DateShelved: key = work(id).shelvedAt; break;
        case ShelfOrder::Extent: key = QStringLiteral("%1").arg(s.value("wordCount").toLongLong(), 12, 10, QLatin1Char('0')); break;
        case ShelfOrder::Form: {
            const QString f = s.value("form").toString();
            key = QString::number(f == QLatin1String("shortStory") ? 0 : f == QLatin1String("novella") ? 1 : 2);
            break;
        }
        case ShelfOrder::PenName:
            for (const QVariant& a : s.value("authors").toList()) {
                if (!a.toMap().value("unnamed").toBool()) { key = a.toMap().value("displayName").toString(); break; }
            }
            break;
        }
        known.append({id, key});
    }
    std::stable_sort(known.begin(), known.end(), [descending](const auto& a, const auto& b) {
        const int c = QString::localeAwareCompare(a.second, b.second);
        return descending ? c > 0 : c < 0;
    });
    QStringList target;
    for (const auto& k : known) { target.append(k.first); }
    target += unread;   // unread works last
    if (target == shelf_) { return; }
    shelf_ = target;
    emit changed();
    QVariantList ops;
    for (int i = 0; i < target.size(); ++i) { ops.append(op("reorderShelf", {{"projectID", target.at(i)}, {"index", i}})); }
    record(tr("Arrange the Shelf"), op("batch", {{"ops", ops}}));
}

void KeepModel::setShelfSide(const QString& side)
{
    if (side == shelfSide_) { return; }
    shelfSide_ = side;
    emit changed();
    change(op("setShelfSide", {{"side", side}}), false);
}

// ---- Organize… (SP-249 Q7) -----------------------------------------------------------------------------------------------

QString KeepModel::preferencesPath() const { return QDir(appSupportRoot_).filePath(QStringLiteral("keep-preferences.json")); }

KeepModel::OrganizeOptions KeepModel::organizeOptions() const
{
    QFile f(preferencesPath());   // boundary-ok: this device's Keep preferences under appSupportRoot (SP-256 Q5)
    OrganizeOptions o;
    if (!f.open(QIODevice::ReadOnly)) { return o; }
    const QJsonObject j = QJsonDocument::fromJson(f.readAll()).object().value("organize").toObject();
    o.order = j.value("order").toString(o.order);
    o.group = j.value("group").toString(o.group);
    o.spacing = j.value("spacing").toString(o.spacing);
    o.descending = j.value("descending").toBool(false);
    return o;
}

void KeepModel::organize(const OrganizeOptions& o)
{
    {   // remember the choices (SP-256 Q5): this file is S5's Keep Settings too, so the rest of it is kept
        QFile f(preferencesPath());   // boundary-ok: this device's Keep preferences under appSupportRoot
        QJsonObject all;
        if (f.open(QIODevice::ReadOnly)) { all = QJsonDocument::fromJson(f.readAll()).object(); f.close(); }
        all.insert("organize", QJsonObject{{"order", o.order}, {"group", o.group}, {"spacing", o.spacing}, {"descending", o.descending}});
        if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) { f.write(QJsonDocument(all).toJson()); }
        prefs_ = all;
    }
    QVariantList sized;
    for (const Work& w : surfaceWorks()) {
        const QSizeF size = this->size(work(w.id));
        QVariantMap m{{"projectID", w.id}, {"width", size.width()}, {"height", size.height()}};
        const Card c = cards_.value(w.id);
        if (c.state == CardState::Ready) {   // what Organize… orders and groups by (an unreadable work has none)
            const QVariantMap& s = c.summary;
            m.insert("title", s.value("title"));
            m.insert("created", s.value("createdAt"));
            m.insert("lastModified", s.value("modifiedAt"));
            m.insert("form", s.value("form"));
            m.insert("extent", s.value("wordCount").toDouble());
            for (const QVariant& a : s.value("authors").toList()) {
                if (!a.toMap().value("unnamed").toBool()) { m.insert("penName", a.toMap().value("displayName")); break; }
            }
        }
        sized.append(m);
    }
    if (sized.isEmpty()) { return; }
    ScriviBridge b;   // pure
    // SP-249 Q9: clear of the Shelf's strip, which lies over the Keep's edge.
    const QVariantList positions = b.keepOrganize({{"order", o.order}, {"descending", o.descending}, {"group", o.group},
                                                   {"spacing", o.spacing}, {"works", sized},
                                                   {"surface", QVariantMap{{"width", kSurfaceWidth - kShelfReserve},
                                                                           {"height", kSurfaceHeight}}}})
                                       .value("positions").toList();
    if (b.lastCallFailed() || positions.isEmpty()) {
        emit errorRaised(tr("The Keep could not be organized."));
        return;
    }
    const double dx = shelfSide_ == QLatin1String("left") ? kShelfReserve : 0;
    beginGlide();
    for (const QVariant& v : positions) {
        const QVariantMap p = v.toMap();
        for (Work& w : works_) {
            if (w.id == p.value("projectID").toString()) { w.x = p.value("x").toDouble() + dx; w.y = p.value("y").toDouble(); }
        }
    }
    emit changed();
    commit(tr("Organize"));
}

void KeepModel::select(const QString& projectID)
{
    selected_ = projectID;
    stirWeave(centreOf(projectID));   // SP-259 Q6: a selection, a small disturbance
    double top = 0;
    const Work* w = nullptr;
    for (const Work& each : works_) {
        top = std::max(top, each.z);
        if (each.id == projectID) { w = &each; }
    }
    emit changed();
    if (w != nullptr && w->z < top) {
        for (Work& each : works_) {   // forward at once; the write follows — selection, never an undo entry (SP-248 Q1)
            if (each.id == projectID) { each.z = top + 1; }
        }
        if (committed_.contains(projectID)) { committed_[projectID].z = top + 1; }
        change(op("restack", {{"projectID", projectID}, {"z", top + 1}}), false);
    }
}

void KeepModel::clearSelection()
{
    selected_.clear();
    emit changed();
}

void KeepModel::findKeptCopy(const QString& path, const QString& projectID, std::function<void(const QString&)> done)
{
    if (projectID.isEmpty() && std::ranges::any_of(works_, [&](const Work& w) {
            return w.lastPath == path && w.setAsideAt.isEmpty() && !w.id.startsWith(kPlaceholderPrefix); })) {
        done({});   // the Keep's own place for it: nothing to read
        return;
    }
    offThread<QString>(this, [works = works_, path, projectID](ScriviBridge& b) {
        const QString id = projectID.isEmpty() ? b.getProjectSummary(path).value("projectID").toString() : projectID;
        for (const Work& w : works) {
            if (w.id != id) { continue; }
            if (w.lastPath != path && QFileInfo::exists(w.lastPath)
                && QFileInfo(w.lastPath).canonicalFilePath() != QFileInfo(path).canonicalFilePath()
                && b.getProjectSummary(w.lastPath).value("projectID").toString() == id) {
                return w.lastPath;
            }
            break;
        }
        return QString{};
    }, std::move(done));
}

namespace {
// The version set aside that is this very package; empty when none is.
QString asideAt(const QList<KeepModel::Work>& works, const QString& projectID, const QString& path)
{
    const auto it = std::ranges::find_if(works, [&](const KeepModel::Work& w) {
        return w.projectID == projectID && !w.setAsideAt.isEmpty() && QDir::cleanPath(w.lastPath) == QDir::cleanPath(path); });
    return it == works.end() ? QString() : it->version;
}
} // namespace

void KeepModel::admitInstead(const QString& projectID, const QString& path)
{
    const Work kept = work(projectID);
    if (kept.id != projectID || kept.lastPath == path) { admit(projectID, path); return; }   // it has gone meanwhile
    const QString aside = asideAt(works_, projectID, path);
    replaceKept(tr("Set Aside"), projectID, !aside.isEmpty() ? op("resume", {{"id", aside}})
                                                             : op("admit", {{"projectID", projectID}, {"lastPath", path}, {"z", kept.z}}));
}

void KeepModel::admit(const QString& projectID, const QString& path)
{
    if (projectID.isEmpty()) { return; }
    for (const Work& w : works_) {
        if (w.id == projectID) {
            if (w.lastPath == path) { return; }
            // [SP-293] T-0897: repoint the Keep only when the work has MOVED; never to a copy while the original is there.
            findKeptCopy(path, projectID, [this, projectID, path](const QString& kept) {
                if (!kept.isEmpty()) {
                    emit errorRaised(tr("“%1” is another version of “%2”, which is in the Keep. Inkwyn has opened it, but has not "
                                        "added it to the Keep.").arg(QFileInfo(path).fileName(), QFileInfo(kept).fileName()));
                    return;
                }
                change(op("setPath", {{"projectID", projectID}, {"lastPath", path}}), true);
            });
            return;
        }
    }
    if (const QString aside = asideAt(works_, projectID, path); !aside.isEmpty()) { resume(aside); return; }
    QVariantList sized;
    double z = 0;
    for (const Work& w : works_) { z = std::max(z, w.z); }
    for (const Work& w : surfaceWorks()) {
        const QSizeF s = size(w);
        sized.append(QVariantMap{{"projectID", w.id}, {"x", w.x}, {"y", w.y}, {"width", s.width()}, {"height", s.height()}});
    }
    ScriviBridge b;   // pure, no I/O (the Mac calls it on the main thread too)
    const QVariantMap room = b.keepMakeRoom({{"works", sized}, {"incoming", QVariantMap{{"projectID", projectID},
                                             {"width", kCardWidth}, {"height", kCardHeight}}}});
    if (b.lastCallFailed()) {
        emit errorRaised(tr("“%1” could not be added to the Keep.").arg(QFileInfo(path).fileName()));
        return;
    }
    const QVariantMap at = room.value("position").toMap();
    QVariantList ops{op("admit", {{"projectID", projectID}, {"lastPath", path}, {"x", at.value("x")},
                                  {"y", at.value("y")}, {"z", z + 1}})};
    for (const QVariant& m : room.value("moves").toList()) { ops.append(op("move", m.toMap())); }
    // One op (SP-246 Q11); not an undo entry — admission rides on creating or adding the work (SP-247 Q11).
    write([o = op("batch", {{"ops", ops}})] { return o; }, [this, path](bool ok, const QVariantMap& keep, const QVariantMap&) {
        if (!ok) {
            emit errorRaised(tr("“%1” could not be added to the Keep.").arg(QFileInfo(path).fileName()));
            return;
        }
        apply(keep);
        refresh();
    });
}

void KeepModel::setLiterary(const QString& projectID, const QVariantMap& literary)
{
    QString path;
    for (const Work& w : works_) {
        if (w.id == projectID) { path = w.lastPath; }
    }
    offThread<bool>(this, [path, literary](ScriviBridge& b) {
        b.setProjectLiterary(path, literary);
        return !b.lastCallFailed();
    }, [this, path](bool ok) {
        if (!ok) { emit errorRaised(tr("“%1” could not be changed.").arg(QFileInfo(path).fileName())); }
        refresh();
    });
}

// ---- Artwork (SP-257; the Mac's KeepModel Artwork section, SP-250 / SP-251) ----------------------------------------------

namespace {

// A committed entry as its Folio draws it: its image (read now, off the UI thread) and its design's colours.
std::optional<KeepModel::Art> artOf(const QVariantMap& entry, const QString& root)
{
    // boundary-ok: the committed image the core wrote into the package (`artwork/<entryID>.png`), read to be drawn — the
    // Mac's GlyphArt.load; the core has no image call and the summary names the file.
    const QImage image(QDir(root).filePath(entry.value("image").toString()));
    if (image.isNull()) { return std::nullopt; }
    const QVariantMap design = entry.value("design").toMap();
    const QVariantMap colour = design.value("colour").toMap();
    const QVariantMap focus = design.value("focus").toMap();
    KeepModel::Art a;
    a.entryID = entry.value("entryID").toString();
    a.image = image;
    a.field = QColor(colour.value("field").toString());
    if (!a.field.isValid()) { a.field = Qt::gray; }
    a.fieldDark = QColor::fromRgbF(a.field.redF() * KeepModel::kFieldDarken, a.field.greenF() * KeepModel::kFieldDarken,
                                   a.field.blueF() * KeepModel::kFieldDarken);
    a.ink = QColor(colour.value("ink").toString());
    a.mode = entry.value("mode").toString();
    a.style = design.value("style").toString();
    if (!focus.isEmpty()) { a.focus = {focus.value("x").toDouble(), focus.value("y").toDouble()}; }
    return a;
}

// The summary's `artwork` ({entryID, image, mode, field, ink, focus?}) as an entry artOf reads.
QVariantMap entryOfSummary(const QVariantMap& a)
{
    QVariantMap design{{"colour", QVariantMap{{"field", a.value("field")}, {"ink", a.value("ink")}}}};
    if (a.contains("focus")) { design.insert("focus", a.value("focus")); }
    return {{"entryID", a.value("entryID")}, {"image", a.value("image")}, {"mode", a.value("mode")}, {"design", design}};
}

// The message of the last failed call on this worker's bridge.
struct Failure {
    QString message;
    explicit Failure(ScriviBridge& b)
    {
        QObject::connect(&b, &ScriviBridge::errorOccurred, [this](int, const QString& m) { message = m; });
    }
};

// Hands the drawn image to the core through a temporary file, which the core copies into the package.
QVariantMap commitImage(ScriviBridge& b, const QString& root, const QString& mode, const QVariantMap& design, const QImage& image)
{
    const QString tmp = QDir::temp().filePath(QStringLiteral("inkwyn-art-%1.png").arg(QUuid::createUuid().toString(QUuid::WithoutBraces)));
    if (!image.save(tmp, "PNG")) { return {}; }   // boundary-ok: a temp file outside any package; scrivi_artwork_commit copies it in
    const QVariantMap r = b.artworkCommit(root, {{"mode", mode}, {"design", design}}, tmp);
    QDir().remove(tmp);
    return b.lastCallFailed() ? QVariantMap{} : r;
}

struct ArtDone {
    QString id, error;
    std::optional<KeepModel::Art> art;
    QVariantMap drawIn;   // the design to draw in, if any
};

}   // namespace

std::optional<KeepModel::Art> KeepModel::art(const QString& id) const
{
    return art_.contains(id) ? std::optional(art_.value(id)) : std::nullopt;
}

std::optional<KeepModel::DrawIn> KeepModel::drawingIn(const QString& id) const
{
    const auto it = drawing_.constFind(id);
    if (it == drawing_.constEnd()) { return std::nullopt; }
    return DrawIn{it->design, std::min(1.0, double(it->clock.elapsed()) / kDrawInMs)};
}

QString KeepModel::artworkMode(const QString& id) const
{
    const QString m = cards_.value(id).summary.value("artwork").toMap().value("mode").toString();
    return m.isEmpty() ? QStringLiteral("glyph") : m;
}

QStringList KeepModel::takenColours(const QString& except) const
{
    QStringList taken;
    for (auto it = cards_.begin(); it != cards_.end(); ++it) {
        const QString f = it->summary.value("artwork").toMap().value("field").toString();
        if (it.key() != except && !f.isEmpty()) { taken.append(f); }
    }
    return taken;
}

QString KeepModel::artworkStyle() const
{
    QFile f(preferencesPath());   // boundary-ok: this device's Keep preferences (SP-257 Q2); set in Settings ▸ Keep (SP-258)
    if (!f.open(QIODevice::ReadOnly)) { return {}; }
    const QString style = QJsonDocument::fromJson(f.readAll()).object().value("artworkStyle").toString();
    return (style == "mixed" || style == "kanji" || style == "rune") ? style : QString();   // Any: the core chooses
}

void KeepModel::loadArt()
{
    QList<QPair<QString, QVariantMap>> wanted;   // (projectID, entry)
    QHash<QString, QString> roots;
    for (const Work& w : works_) {
        const Card c = cards_.value(w.id);
        const QVariantMap a = c.summary.value("artwork").toMap();
        const QString entryID = a.value("entryID").toString();
        if (c.state != CardState::Ready || entryID.isEmpty() || artLoading_.contains(entryID)) { continue; }
        if (art_.contains(w.id) && art_.value(w.id).entryID == entryID) { continue; }
        artLoading_.insert(entryID);
        wanted.append({w.id, entryOfSummary(a)});
        roots.insert(w.id, w.lastPath);
    }
    if (wanted.isEmpty()) { return; }
    offThread<QList<ArtDone>>(this, [wanted, roots](ScriviBridge& b) {
        QList<ArtDone> out;
        for (const auto& [id, entry] : wanted) {
            // The summary names the image and its colours; the History holds the whole design (its style, for AT-SPI).
            QVariantMap full = entry;
            for (const QVariant& e : b.artworkHistory(roots.value(id)).value("entries").toList()) {
                if (e.toMap().value("entryID") == entry.value("entryID")) { full = e.toMap(); }
            }
            out.append({id, {}, artOf(full, roots.value(id)), {}});
        }
        return out;
    }, [this, wanted, roots](QList<ArtDone> loaded) {
        for (const auto& [id, entry] : wanted) { artLoading_.remove(entry.value("entryID").toString()); }
        bool moved = false;
        for (const ArtDone& d : loaded) {
            if (!d.art) { continue; }
            if (work(d.id).lastPath != roots.value(d.id)) { moved = true; continue; }   // another version stands there now
            art_.insert(d.id, *d.art);
        }
        if (moved) { loadArt(); }
        emit changed();
    });
}

// Q6 / R2-Q4: every available work on the Keep or the Shelf has art — a new one, one just added, and (once) one admitted
// before this build. Art made elsewhere (the Mac) is shown, never replaced; a dimmed work cannot be written and is skipped.
void KeepModel::giveGlyphs()
{
    QStringList bare;
    for (const Work& w : works_) {
        const Card c = cards_.value(w.id);
        if (glyphTried_.contains(w.id) || c.state != CardState::Ready || c.summary.contains("artwork")) { continue; }
        glyphTried_.insert(w.id);
        bare.append(w.id);
    }
    if (!bare.isEmpty()) { commitGenerated(bare, false); }
}

void KeepModel::anotherSymbol(const QString& id) { commitGenerated({id}, artworkMode(id) == "design"); }

void KeepModel::newArtwork(const QString& id, bool design) { commitGenerated({id}, design); }

// Generates a glyph in the writer's style (Any: the core chooses) or a Generated Design, draws it, and commits the drawing
// with its design — one History entry each. The colour is the farthest from the OTHER works' (R2-Q3).
void KeepModel::commitGenerated(const QStringList& ids, bool design)
{
    const QString style = design ? QStringLiteral("design") : artworkStyle();
    QList<std::tuple<QString, QString, QStringList>> targets;   // id, project root, colours to avoid
    for (const QString& id : ids) {
        for (const Work& w : works_) {
            if (w.id == id) { targets.append({id, w.lastPath, takenColours(id)}); }
        }
    }
    offThread<QList<ArtDone>>(this, [targets, style, design](ScriviBridge& b) {
        Failure failure(b);
        QList<ArtDone> out;
        QStringList given;   // a batch's earlier colours count as taken too
        for (const auto& [id, root, avoid] : targets) {
            QVariantList avoidList;
            for (const QString& c : avoid + given) { avoidList.append(c); }
            QVariantMap input{{"seed", QString::asprintf("%016llx", static_cast<unsigned long long>(QRandomGenerator::global()->generate64()))},
                              {"avoid", avoidList}};   // a fresh random seed, never the projectID (K24)
            if (!style.isEmpty()) { input.insert("style", style); }
            const QVariantMap d = b.artworkGenerate(input);
            const QVariantMap r = d.value("strokes").toList().isEmpty() ? QVariantMap{}
                                : commitImage(b, root, design ? "design" : "glyph", d, KeepArtwork::render(d));
            if (r.isEmpty()) {
                out.append({id, failure.message.isEmpty() ? tr("The glyph could not be drawn.") : failure.message, {}, {}});
                continue;
            }
            given.append(d.value("colour").toMap().value("field").toString());
            out.append({id, {}, artOf(r.value("entry").toMap(), root), d});
        }
        return out;
    }, [this](QList<ArtDone> done) {
        for (const ArtDone& d : done) {
            if (!d.error.isEmpty()) {
                emit errorRaised(tr("The artwork of “%1” could not be changed: %2").arg(QFileInfo(work(d.id).lastPath).fileName(), d.error));
                continue;
            }
            if (d.art) { art_.insert(d.id, *d.art); }
            startDrawIn(d.id, d.drawIn);
        }
        refresh();
    });
}

// SP-251 D3: Use This Cover — the writer's image (≤ 1600 px), its focus and its average colour, as a new entry.
void KeepModel::commitCover(const QString& id, const QImage& image, QPointF focus)
{
    const auto [field, ink] = averageColour(image);
    const QVariantMap design{{"style", "cover"}, {"focus", QVariantMap{{"x", focus.x()}, {"y", focus.y()}}},
                             {"colour", QVariantMap{{"field", field}, {"ink", ink}}}};
    const QString root = work(id).lastPath;
    offThread<ArtDone>(this, [id, root, design, image](ScriviBridge& b) {
        Failure failure(b);
        const QVariantMap r = commitImage(b, root, "cover", design, image);
        if (r.isEmpty()) { return ArtDone{id, failure.message.isEmpty() ? tr("The cover could not be read.") : failure.message, {}, {}}; }
        return ArtDone{id, {}, artOf(r.value("entry").toMap(), root), {}};
    }, [this](ArtDone d) {
        if (!d.error.isEmpty()) { emit errorRaised(tr("The artwork of “%1” could not be changed: %2").arg(QFileInfo(work(d.id).lastPath).fileName(), d.error)); }
        if (d.art) { art_.insert(d.id, *d.art); }   // a cover simply appears (D4)
        refresh();
    });
}

// K24: Use This Design — a new entry copying an earlier one; nothing is lost. It draws itself in, as a new one does (D4).
void KeepModel::restoreArtwork(const QString& id, const QString& entryID, std::function<void()> done)
{
    const QString root = work(id).lastPath;
    offThread<ArtDone>(this, [id, root, entryID](ScriviBridge& b) {
        Failure failure(b);
        const QVariantMap r = b.artworkRestore(root, entryID);
        if (b.lastCallFailed()) { return ArtDone{id, failure.message, {}, {}}; }
        const QVariantMap entry = r.value("entry").toMap();
        return ArtDone{id, {}, artOf(entry, root), entry.value("mode") == "cover" ? QVariantMap{} : entry.value("design").toMap()};
    }, [this, done = std::move(done)](ArtDone d) {
        if (!d.error.isEmpty()) { emit errorRaised(tr("The artwork of “%1” could not be changed: %2").arg(QFileInfo(work(d.id).lastPath).fileName(), d.error)); }
        if (d.art) { art_.insert(d.id, *d.art); }
        startDrawIn(d.id, d.drawIn);
        refresh();
        if (done) { done(); }
    });
}

void KeepModel::readArtworkHistory(const QString& id, std::function<void(QVariantMap, QHash<QString, QImage>)> done)
{
    struct Read { QVariantMap history; QHash<QString, QImage> images; };
    const QString root = work(id).lastPath;
    offThread<Read>(this, [root](ScriviBridge& b) {
        Read r;
        r.history = b.artworkHistory(root);
        for (const QVariant& e : r.history.value("entries").toList()) {
            if (const auto a = artOf(e.toMap(), root)) { r.images.insert(a->entryID, a->image); }
        }
        return r;
    }, [done = std::move(done)](Read r) { done(r.history, r.images); });
}

// T-0757 (D4): the design draws itself in on its Folio, then gives way to its image; under Reduce Motion it simply appears.
void KeepModel::startDrawIn(const QString& id, const QVariantMap& design)
{
    if (design.value("strokes").toList().isEmpty() || reduceMotion()) { return; }
    Drawing d{design, {}};
    d.clock.start();
    drawing_.insert(id, d);
    drawTimer_.start();
}

std::pair<QString, QString> KeepModel::averageColour(const QImage& image)
{
    if (image.isNull()) { return {QStringLiteral("#808080"), QStringLiteral("#f4f1ea")}; }
    const QColor c = image.convertToFormat(QImage::Format_RGB32).scaled(1, 1, Qt::IgnoreAspectRatio, Qt::SmoothTransformation).pixelColor(0, 0);
    const double lum = (0.2126 * c.red() + 0.7152 * c.green() + 0.0722 * c.blue()) / 255;
    return {c.name(QColor::HexRgb), lum > 0.55 ? QStringLiteral("#1e1e1e") : QStringLiteral("#f4f1ea")};
}

// ---- Settings ▸ Keep and At startup (SP-258 Q7, Q8) ----------------------------------------------------------------------

QVariant KeepModel::preference(const QString& key, const QVariant& fallback) const
{
    return prefs_.contains(key) ? prefs_.value(key).toVariant() : fallback;
}

void KeepModel::setPreference(const QString& key, const QVariant& value)
{
    QFile f(preferencesPath());   // boundary-ok: this device's Keep preferences under appSupportRoot (SP-258 Q7)
    QJsonObject all;   // read again: Organize… writes this file too
    if (f.open(QIODevice::ReadOnly)) { all = QJsonDocument::fromJson(f.readAll()).object(); f.close(); }
    if (value.isValid()) { all.insert(key, QJsonValue::fromVariant(value)); } else { all.remove(key); }
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) { f.write(QJsonDocument(all).toJson()); }
    prefs_ = all;
    if (key == QLatin1String("groundComplexity") || key == QLatin1String("weaveDensity")) { refreshGround(); }   // the core again
    emit changed();
}

void KeepModel::restoreKeepDefaults()
{
    for (const char* key : {"groundActivity", "groundProminence", "groundComplexity", "weaveActivity", "weaveDensity",
                            "weaveResponsiveness", "rest", "reduceMotion", "artworkStyle"}) {
        setPreference(QString::fromLatin1(key), {});
    }
    setShelfSide(QStringLiteral("right"));
}

QString KeepModel::startupBehavior() const
{
    const QString s = preference(QStringLiteral("startup")).toString();
    return s == QLatin1String("previousDestination") || s == QLatin1String("keep") ? s : QStringLiteral("resumeWorkspace");
}

// ---- Reduce Motion (SP-258 Q6) ---------------------------------------------------------------------------------------------

bool KeepModel::reduceMotion() const { return systemReducesMotion_ || preference(QStringLiteral("reduceMotion")).toBool(); }

void KeepModel::readSystemMotion()
{
    auto* p = new QProcess(this);
    connect(p, &QProcess::finished, this, [this, p](int code, QProcess::ExitStatus) {
        const bool reduce = code == 0 && p->readAllStandardOutput().trimmed() == "false";
        p->deleteLater();
        if (reduce != systemReducesMotion_) {
            systemReducesMotion_ = reduce;
            emit changed();
        }
    });
    connect(p, &QProcess::errorOccurred, p, &QObject::deleteLater);   // no gsettings: animations stay on
    p->start(QStringLiteral("gsettings"), {QStringLiteral("get"), QStringLiteral("org.gnome.desktop.interface"),
                                           QStringLiteral("enable-animations")});
}

// ---- The Ground (SP-258, T-0758) -------------------------------------------------------------------------------------------

// The base for the works ON the Keep (never the Shelf), made again when they or the complexity change (SP-252 Q2, Q4).
void KeepModel::refreshGround()
{
    QStringList members;
    for (const Work& w : works_) {
        if (onSurface(w)) { members.append(w.id); }
    }
    members.sort();
    const QString complexity = preference(QStringLiteral("groundComplexity"), QStringLiteral("balanced")).toString();
    const QString density = preference(QStringLiteral("weaveDensity"), QStringLiteral("normal")).toString();
    const QString key = members.join(u'\n') + u'|' + complexity + u'|' + density;
    if (key == groundKey_) { return; }
    groundKey_ = key;
    const int generation = ++groundGeneration_;
    // SP-259: the Weave for the same works, its own seed — on the same change and the same clock as the Ground.
    offThread<QVariantMap>(this, [members, complexity, density](ScriviBridge& b) {
        return QVariantMap{{"ground", b.keepGround({{"membership", members}, {"complexity", complexity}})},
                           {"weave", b.keepWeave({{"membership", members}, {"density", density}})}};
    }, [this, generation](QVariantMap both) {
        const QVariantMap next = both.value("ground").toMap(), nextWeave = both.value("weave").toMap();
        if (generation != groundGeneration_ || !next.contains(QStringLiteral("primitives")) || !nextWeave.contains(QStringLiteral("paths"))) {
            return;
        }
        if (!ground_.isEmpty() && !reduceMotion()) {   // the old turns into the new (Q4); under Reduce Motion it simply appears
            previousGround_ = ground_;
            previousWeave_ = weave_;   // SP-253 Q5: the old Weave fades as the new one comes
            groundChanged_.start();
        }
        ground_ = next;
        weave_ = nextWeave;
        emit changed();
    });
}

std::optional<double> KeepModel::groundChange() const
{
    if (previousGround_.isEmpty() || !groundChanged_.isValid() || reduceMotion()) { return std::nullopt; }
    const double p = groundChanged_.elapsed() / double(kGroundRecomposeMs);
    return p < 1 ? std::optional<double>(p) : std::nullopt;
}

KeepGround::Style KeepModel::groundStyle(bool dark) const
{
    const bool still = reduceMotion() || preference(QStringLiteral("rest")).toBool();
    return {KeepGround::prominenceOpacity(preference(QStringLiteral("groundProminence")).toString()), dark,
            still ? 0.0 : KeepGround::activityScale(preference(QStringLiteral("groundActivity")).toString())};
}

bool KeepModel::groundMoves() const
{
    if (ground_.isEmpty()) { return false; }
    return groundStyle(false).activity > 0 || (!weave_.isEmpty() && weaveActivity() > 0) || groundChange().has_value()
           || awakeningMs().has_value() || !weaveTouches().isEmpty();
}

double KeepModel::weaveActivity() const
{
    if (reduceMotion() || preference(QStringLiteral("rest")).toBool()) { return 0; }
    return KeepGround::activityScale(preference(QStringLiteral("weaveActivity")).toString());
}

// ---- The Weave answers the hand (SP-259 T-0764; the Mac's KeepModel.WeaveTouch, T-0739) ----------------------------------

// 0…1: a passing touch rises in 0.12 s and fades by 1.6 s; a held one stays until released, then relaxes over 0.8 s — monotone
// both ways, so nothing springs back (TU-07).
double KeepModel::WeaveTouch::envelope(double now) const
{
    const double age = now - start;
    if (age < 0) { return 0; }
    const double rise = std::min(age / 0.12, 1.0);
    if (held || released >= 0) {
        if (released < 0) { return rise; }
        const double t = std::clamp((now - released) / kTouchRelax, 0.0, 1.0);
        return rise * (1 - t * t * (3 - 2 * t));
    }
    const double fade = std::clamp((age - 1.2) / 0.4, 0.0, 1.0);
    return rise * std::exp(-std::max(age - 0.12, 0.0) / 0.45) * (1 - fade * fade * (3 - 2 * fade));
}

bool KeepModel::WeaveTouch::ended(double now) const
{
    if (held) { return false; }
    if (released >= 0) { return now - released >= kTouchRelax; }
    return now - start >= kTouchSpan;
}

bool KeepModel::weaveResponds() const
{
    return !reduceMotion() && preference(QStringLiteral("weaveResponsiveness"), QStringLiteral("gentle")).toString() != QLatin1String("off");
}

QPointF KeepModel::centreOf(const QString& projectID) const
{
    for (const Work& w : works_) {
        if (w.id == projectID) { const QSizeF s = size(w); return {w.x + s.width() / 2, w.y + s.height() / 2}; }
    }
    return {qQNaN(), qQNaN()};
}

void KeepModel::stirWeave(QPointF at, double strength)
{
    if (!weaveResponds() || std::isnan(at.x())) { return; }
    if (!touchClock_.isValid()) { touchClock_.start(); }
    const double now = touchClock_.elapsed() / 1000.0;
    touches_.removeIf([now](const WeaveTouch& t) { return t.ended(now); });
    touches_.append({.at = at, .start = now, .strength = strength});
    emit changed();   // the frame gate wakes
}

void KeepModel::holdWeave(QPointF at)
{
    if (!weaveResponds() || std::isnan(at.x())) { return; }
    if (!touchClock_.isValid()) { touchClock_.start(); }
    for (WeaveTouch& t : touches_) {
        if (t.held) { t.at = at; return; }
    }
    touches_.append({.at = at, .start = touchClock_.elapsed() / 1000.0, .held = true});
    emit changed();
}

void KeepModel::releaseWeave()
{
    for (WeaveTouch& t : touches_) {
        if (t.held) { t.held = false; t.released = touchClock_.elapsed() / 1000.0; }
    }
}

QList<KeepWeave::Touch> KeepModel::weaveTouches() const
{
    if (touches_.isEmpty() || !touchClock_.isValid()) { return {}; }
    const double now = touchClock_.elapsed() / 1000.0;
    touches_.removeIf([now](const WeaveTouch& t) { return t.ended(now); });   // what has ended: the frames may pause again
    const QString r = preference(QStringLiteral("weaveResponsiveness"), QStringLiteral("gentle")).toString();
    const double amplitude = reduceMotion() || r == QLatin1String("off") ? 0 : r == QLatin1String("lively") ? 11 : 5;
    QList<KeepWeave::Touch> out;
    if (amplitude == 0) { touches_.clear(); return out; }
    for (const WeaveTouch& t : touches_) { out.append({t.at, t.envelope(now) * t.strength * amplitude}); }
    return out;
}

// ---- The Awakening (SP-258, T-0759) ----------------------------------------------------------------------------------------

void KeepModel::awaken()
{
    if (awakened_ || !loaded_ || ground_.isEmpty()) { return; }
    awakened_ = true;
    if (reduceMotion()) { return; }   // the finished Keep at once
    arrivalOrder_.clear();
    const QList<Work> shown = surfaceWorks();   // back to front, as they stand
    for (int i = 0; i < shown.size(); ++i) { arrivalOrder_.insert(shown[i].id, i); }
    arrivalStep_ = shown.isEmpty() ? 0 : std::min(0.09, 1.1 / shown.size());
    awakening_.start();
    qApp->installEventFilter(this);
    emit changed();
}

void KeepModel::endAwakening()
{
    if (!awakening_.isValid()) { return; }
    awakening_.invalidate();
    qApp->removeEventFilter(this);
    emit changed();
}

std::optional<double> KeepModel::awakeningMs() const
{
    if (!awakening_.isValid() || awakening_.elapsed() >= kAwakeningMs) { return std::nullopt; }
    return double(awakening_.elapsed());
}

// R2-Q2: each Folio fades up and settles, staggered back to front — 0.35 s in, then one every ≤ 0.09 s, each over 0.5 s.
double KeepModel::arrival(const QString& projectID) const
{
    const std::optional<double> ms = awakeningMs();
    if (!ms || !arrivalOrder_.contains(projectID)) { return 1; }
    const double x = std::clamp((*ms / 1000 - (0.35 + arrivalOrder_.value(projectID) * arrivalStep_)) / 0.5, 0.0, 1.0);
    return 1 - (1 - x) * (1 - x);   // ease out
}

bool KeepModel::eventFilter(QObject* watched, QEvent* event)
{
    const QEvent::Type t = event->type();
    if (t == QEvent::KeyPress || t == QEvent::MouseButtonPress) { endAwakening(); }   // works at once, and ends it there
    return QObject::eventFilter(watched, event);
}

