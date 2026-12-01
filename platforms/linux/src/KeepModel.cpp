#include "KeepModel.hpp"

#include "AsyncCall.hpp"
#include "ScriviBridge.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>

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
    int generation = 0;
    QHash<QString, Card> cards;
    QHash<QString, QList<QVariantMap>> frames;
    QHash<QString, QVariantMap> ghosts;
    QVariantList fixes;   // placeholder works whose project can now be read: replaced by the real ID
};

KeepModel::KeepModel(QString appSupportRoot, QObject* parent)
    : QObject(parent), appSupportRoot_(std::move(appSupportRoot))
{
    frameTimer_.setInterval(kFrameMs);
    connect(&frameTimer_, &QTimer::timeout, this, &KeepModel::advanceFrames);
}

void KeepModel::load()
{
    const QString root = appSupportRoot_;
    offThread<QVariantMap>(this, [root](ScriviBridge& b) {
        if (!QFileInfo::exists(QDir(root).filePath(QStringLiteral("keep.json")))) { return seedFromRecents(b, root); }
        const QVariantMap k = b.keepGet(root).value("keep").toMap();
        return k;
    }, [this](QVariantMap keep) {
        apply(keep);
        refresh();
    });
}

void KeepModel::apply(const QVariantMap& keep)
{
    works_.clear();
    for (const QVariant& v : keep.value("works").toList()) {
        const QVariantMap w = v.toMap();
        works_.append({w.value("projectID").toString(), w.value("lastPath").toString(), w.value("x").toDouble(),
                       w.value("y").toDouble(), w.value("scale", 1.0).toDouble(), w.value("z").toDouble()});
    }
    shelf_ = keep.value("shelf").toStringList();
    emit changed();
}

QList<KeepModel::Work> KeepModel::surfaceWorks() const
{
    QList<Work> out;
    for (const Work& w : works_) {
        if (!shelf_.contains(w.projectID)) { out.append(w); }
    }
    std::stable_sort(out.begin(), out.end(), [](const Work& a, const Work& b) { return a.z < b.z; });
    return out;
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
    const QVariantMap f = folios_.value(w.projectID);
    const double cell = kCardWidth * w.scale / kGridWidth;
    return {cell * (kGridWidth + volumeOffset(f)), cell * rowSpan(f)};
}

// Each work's summary (one cheap core call, never opening it — L3) and its Folio, grown from what the Keep last showed.
void KeepModel::refresh()
{
    for (const Work& w : works_) {
        if (!cards_.contains(w.projectID)) { cards_.insert(w.projectID, {}); }
    }
    QHash<QString, Seen> from = readSeen(appSupportRoot_);
    for (auto it = folios_.begin(); it != folios_.end(); ++it) { from.insert(it.key(), seenOf(*it)); }   // on screen wins
    const QList<Work> works = works_;
    const int generation = ++refreshGeneration_;
    offThread<Refreshed>(this, [works, from, generation](ScriviBridge& b) {
        Refreshed r;
        r.generation = generation;
        QSet<QString> admitted;
        for (const Work& w : works) { admitted.insert(w.projectID); }
        for (const Work& w : works) {
            Card card;
            const bool placeholder = w.projectID.startsWith(kPlaceholderPrefix);
            const QVariantMap s = QFileInfo::exists(w.lastPath) ? b.getProjectSummary(w.lastPath) : QVariantMap{};
            const QString id = s.value("projectID").toString();
            if (!QFileInfo::exists(w.lastPath)) {
                card = {CardState::Unavailable, {}, tr("It is not where it was — its drive may be away.")};
            } else if (id.isEmpty()) {
                card = {CardState::Unavailable, {}, tr("It cannot be read as an Inkwyn project.")};
            } else if (placeholder) {
                // Its project can be read at last: it takes its real ID, in the same place (or goes, if already there).
                QVariantList ops{op("remove", {{"projectID", w.projectID}})};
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
                r.frames.insert(id, growthFrames(b, id, from.contains(id) ? std::optional(from.value(id)) : std::nullopt, to));
                const QString suggestion = s.value("suggestion").toString();
                if (!suggestion.isEmpty()) {   // SP-247 Q12: the suggested form's mature Folio, drawn apart as a ghost
                    r.ghosts.insert(id, construction(b, id, {to.bar, to.bar, suggestion}).value("primary").toMap());
                }
            }
            r.cards.insert(w.projectID, card);
        }
        return r;
    }, [this](Refreshed r) { finishRefresh(r); });
}

void KeepModel::finishRefresh(const Refreshed& r)
{
    if (r.generation != refreshGeneration_) { return; }   // a newer refresh is on its way
    if (!r.fixes.isEmpty()) {
        const QString root = appSupportRoot_;
        const QVariantList fixes = r.fixes;
        offThread<QVariantMap>(this, [root, fixes](ScriviBridge& b) {
            QVariantMap keep;
            for (const QVariant& f : fixes) { keep = b.keepApply(root, f.toMap()).value("keep").toMap(); }
            return keep;
        }, [this](QVariantMap keep) {
            if (!keep.isEmpty()) { apply(keep); }
            refresh();
        });
    }
    QHash<QString, Seen> seen = readSeen(appSupportRoot_);
    for (auto it = r.cards.begin(); it != r.cards.end(); ++it) { cards_.insert(it.key(), it.value()); }
    for (const Work& w : works_) { ghosts_.remove(w.projectID); }
    for (auto it = r.ghosts.begin(); it != r.ghosts.end(); ++it) { ghosts_.insert(it.key(), it.value()); }
    for (auto it = r.frames.begin(); it != r.frames.end(); ++it) {
        if (it->isEmpty()) { continue; }
        seen.insert(it.key(), seenOf(it->last()));
        animate(it.key(), *it);
    }
    writeSeen(appSupportRoot_, seen);
    loaded_ = true;
    emit changed();
}

// shortcut: growth always animates; Reduce Motion (GNOME's enable-animations + Settings ▸ Keep, Epic Q3) arrives with
// Settings in S5 — until then a large change takes at most 1.5 s.
void KeepModel::animate(const QString& id, const QList<QVariantMap>& frames)
{
    folios_.insert(id, frames.first());   // at once: never a blank Folio while the first frame waits
    if (frames.size() > 1) {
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
    const QString root = appSupportRoot_;
    offThread<QVariantMap>(this, [root, o](ScriviBridge& b) {
        const QVariantMap r = b.keepApply(root, o);
        return b.lastCallFailed() ? QVariantMap{} : r.value("keep").toMap();
    }, [this, thenRefresh](QVariantMap keep) {
        if (keep.isEmpty()) {
            emit errorRaised(tr("The Keep could not be changed."));
            return;
        }
        apply(keep);
        if (thenRefresh) { refresh(); }
    });
}

void KeepModel::select(const QString& projectID)
{
    selected_ = projectID;
    double top = 0;
    const Work* w = nullptr;
    for (const Work& each : works_) {
        top = std::max(top, each.z);
        if (each.projectID == projectID) { w = &each; }
    }
    emit changed();
    if (w != nullptr && w->z < top) {
        for (Work& each : works_) {   // forward at once; the write follows
            if (each.projectID == projectID) { each.z = top + 1; }
        }
        change(op("restack", {{"projectID", projectID}, {"z", top + 1}}), false);
    }
}

void KeepModel::clearSelection()
{
    selected_.clear();
    emit changed();
}

void KeepModel::admit(const QString& projectID, const QString& path)
{
    if (projectID.isEmpty()) { return; }
    for (const Work& w : works_) {
        if (w.projectID == projectID) {
            if (w.lastPath != path) { change(op("setPath", {{"projectID", projectID}, {"lastPath", path}}), true); }
            return;
        }
    }
    QVariantList sized;
    double z = 0;
    for (const Work& w : works_) { z = std::max(z, w.z); }
    for (const Work& w : surfaceWorks()) {
        const QSizeF s = size(w);
        sized.append(QVariantMap{{"projectID", w.projectID}, {"x", w.x}, {"y", w.y}, {"width", s.width()}, {"height", s.height()}});
    }
    const QString root = appSupportRoot_;
    offThread<QVariantMap>(this, [root, projectID, path, sized, z](ScriviBridge& b) {
        const QVariantMap room = b.keepMakeRoom({{"works", sized}, {"incoming", QVariantMap{{"projectID", projectID},
                                                 {"width", kCardWidth}, {"height", kCardHeight}}}});
        if (b.lastCallFailed()) { return QVariantMap{}; }
        const QVariantMap at = room.value("position").toMap();
        QVariantList ops{op("admit", {{"projectID", projectID}, {"lastPath", path}, {"x", at.value("x")},
                                      {"y", at.value("y")}, {"z", z + 1}})};
        for (const QVariant& m : room.value("moves").toList()) { ops.append(op("move", m.toMap())); }
        const QVariantMap r = b.keepApply(root, op("batch", {{"ops", ops}}));   // one op (SP-246 Q11)
        return b.lastCallFailed() ? QVariantMap{} : r.value("keep").toMap();
    }, [this, path](QVariantMap keep) {
        if (keep.isEmpty()) {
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
        if (w.projectID == projectID) { path = w.lastPath; }
    }
    offThread<bool>(this, [path, literary](ScriviBridge& b) {
        b.setProjectLiterary(path, literary);
        return !b.lastCallFailed();
    }, [this, path](bool ok) {
        if (!ok) { emit errorRaised(tr("“%1” could not be changed.").arg(QFileInfo(path).fileName())); }
        refresh();
    });
}
