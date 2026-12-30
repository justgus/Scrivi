// EP-069 S2 (SP-285, T-0864–T-0867) — ARRANGING THE ARCADE on Linux, as the Mac's EP-064 left it (`ArcadeModel.swift`
// :667–935 and :1091–1180, `ArcadeView.swift`): its own Undo (Q1), the commands (Q2), dragging with the Mac's zones (Q3, Q4),
// Organize… and Find… (Q5, Q6), Settings ▸ Arcade without the sky (Q7). The arches and their drawing are ArcadeSurface.cpp's.
//
// ⚠️ Every write runs off the UI thread, ONE AT A TIME, in the order made (as the Hall's, HallArrange.cpp): an undo entry is
// pushed at once and filled with the core's inverses when its write lands, so a later undo waits for it. Unlike the Hall's, an
// entry holds a LIST of steps: Remove from the Arcade is `arcade_remove` per work, undone by `arcade_restore` and the arches.

#include "FixedMenu.hpp"
#include "ArcadeSurface.hpp"

#include "AsyncCall.hpp"
#include "HallGround.hpp"
#include "KeepModel.hpp"
#include "KeepSettings.hpp"
#include "ScriviBridge.hpp"

#include <QAccessible>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDrag>
#include <QDragMoveEvent>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QKeyEvent>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QShortcut>
#include <QTimer>
#include <QUndoStack>
#include <QVBoxLayout>

#include <algorithm>

// ---- The Arcade's own Undo (Q1) -------------------------------------------------------------------------------------------

struct ArcadeSurface::Entry {
    QVariantList steps;   // after its write lands: the inverses, in order; after an undo, that undo's — and so on
    bool dead = false;    // its write was refused: undo / redo drop it
};

namespace {

QString s(const char* t) { return QString::fromUtf8(t); }

class ArcadeCommand : public QUndoCommand
{
public:
    ArcadeCommand(const QString& name, std::shared_ptr<ArcadeSurface::Entry> e,
                  std::function<void(const std::shared_ptr<ArcadeSurface::Entry>&)> replay)
        : QUndoCommand(name), entry_(std::move(e)), replay_(std::move(replay)) {}
    void undo() override { step(); }
    void redo() override
    {
        if (first_) { first_ = false; return; }   // pushed: the change is already being written
        step();
    }

private:
    void step()
    {
        if (entry_->dead) { setObsolete(true); return; }
        replay_(entry_);
    }
    std::shared_ptr<ArcadeSurface::Entry> entry_;
    std::function<void(const std::shared_ptr<ArcadeSurface::Entry>&)> replay_;
    bool first_ = true;
};

QVariantMap arrange(const QVariantMap& op) { return {{s("arrange"), op}}; }
QVariantMap batch(const QVariantList& ops) { return ops.size() == 1 ? ops.first().toMap() : QVariantMap{{s("op"), s("batch")}, {s("ops"), ops}}; }
QVariantMap collectionOp(const QVariantMap& op, const QVariant& index = {})
{
    QVariantMap o{{s("op"), s("collection")}, {s("collectionOp"), op}};
    if (index.isValid()) { o.insert(s("index"), index); }
    return o;
}

// The Mac's `ArcadeOrganizeSheet.direction`: the direction named for the key.
QString directionName(const QString& key, bool ascending)
{
    if (key == QLatin1String("added")) { return ascending ? QObject::tr("Oldest First") : QObject::tr("Newest First"); }
    if (key == QLatin1String("accessed")) { return ascending ? QObject::tr("Least Recent First") : QObject::tr("Most Recent First"); }
    if (key == QLatin1String("size")) { return ascending ? QObject::tr("Smallest First") : QObject::tr("Largest First"); }
    return ascending ? QObject::tr("A to Z") : QObject::tr("Z to A");
}

} // namespace

// A gesture's steps written; its inverses kept for its Undo. `failure` says what could not be done.
void ArcadeSurface::record(const QString& undoName, const QVariantList& steps, const QString& failure, const QString& notice,
                           const std::function<void()>& landed)
{
    auto entry = std::make_shared<Entry>();
    undo_->push(new ArcadeCommand(undoName, entry, [this](const std::shared_ptr<Entry>& e) { replay(e); }));
    write([steps] { return steps; }, [this, entry, failure, notice, landed](bool ok, const QVariantList& inverses) {
        if (!ok) {
            entry->dead = true;
            QMessageBox::warning(this, tr("The Arcade"), failure);
            return;
        }
        entry->steps = inverses;
        if (!notice.isEmpty()) { showNotice(notice); }
        if (landed) { landed(); }
    });
}

void ArcadeSurface::change(const QVariantMap& op, const QString& undoName, const QString& notice)
{
    record(undoName, {arrange(op)}, tr("The Arcade could not be arranged."), notice);
}

void ArcadeSurface::recorded(const QVariantMap& inverse, const QString& undoName)
{
    if (inverse.isEmpty()) { return; }
    auto entry = std::make_shared<Entry>();
    entry->steps = {arrange(inverse)};
    undo_->push(new ArcadeCommand(undoName, entry, [this](const std::shared_ptr<Entry>& e) { replay(e); }));
}

void ArcadeSurface::replay(const std::shared_ptr<Entry>& e)
{
    write([e] { return e->steps; }, [this, e](bool ok, const QVariantList& inverses) {
        if (!ok) {
            e->dead = true;
            QMessageBox::warning(this, tr("The Arcade"), tr("That can no longer be undone."));
            return;
        }
        e->steps = inverses;
    });
}

void ArcadeSurface::write(const std::function<QVariantList()>& steps, const std::function<void(bool, const QVariantList&)>& done)
{
    jobs_.append({steps, done});
    runNext();
}

void ArcadeSurface::runNext()
{
    if (writing_ || jobs_.isEmpty()) { return; }
    const Job job = jobs_.takeFirst();
    const QVariantList steps = job.steps();
    if (steps.isEmpty()) {   // an entry whose write never landed: nothing to apply
        job.done(false, {});
        runNext();
        return;
    }
    writing_ = true;
    // SP-287 Q3: an import may carry minutes of documents; giving up would not stop it.
    const bool slow = std::any_of(steps.begin(), steps.end(), [](const QVariant& v) { return v.toMap().contains(QStringLiteral("import")); });
    AsyncCall::run<QVariantMap>(this, [root = appSupportRoot_, steps] {
        ScriviBridge b;
        QVariantList inverses;
        QVariantMap latest;
        bool reread = false;
        for (const QVariant& v : steps) {
            const QVariantMap st = v.toMap();
            if (st.contains(QStringLiteral("arrange"))) {
                const QVariantMap r = b.arcadeArrange(root, st.value(QStringLiteral("arrange")).toMap());
                if (b.lastCallFailed()) { return QVariantMap{{QStringLiteral("failed"), true}}; }
                latest = r;
                inverses.prepend(arrange(r.value(QStringLiteral("inverse")).toMap()));
            } else if (st.contains(QStringLiteral("remove"))) {
                const QString id = st.value(QStringLiteral("remove")).toString();
                b.arcadeRemove(root, id);
                if (b.lastCallFailed()) { return QVariantMap{{QStringLiteral("failed"), true}}; }
                inverses.prepend(arrange({{"op", "restore"}, {"arches", st.value(QStringLiteral("arches"))}, {"spacing", st.value(QStringLiteral("spacing"))}}));
                inverses.prepend(QVariantMap{{QStringLiteral("restore"), id}});
                reread = true;
            } else if (st.contains(QStringLiteral("import"))) {   // SP-287 Q5: its inverse deletes the Collection, its works stay
                const QVariantMap r = b.arcadeImportCollection(root, st.value(QStringLiteral("import")).toString(),
                                                               {{QStringLiteral("copies"), st.value(QStringLiteral("copies")).toBool()}});
                if (b.lastCallFailed()) { return QVariantMap{{QStringLiteral("failed"), true}}; }
                inverses.prepend(arrange(r.value(QStringLiteral("inverse")).toMap()));
                reread = true;
            } else if (st.contains(QStringLiteral("restore"))) {
                const QString id = st.value(QStringLiteral("restore")).toString();
                b.arcadeRestore(root, id);
                if (b.lastCallFailed()) { return QVariantMap{{QStringLiteral("failed"), true}}; }
                const QVariantMap a = b.arcadeArrangement(root);
                QStringList arches;
                for (const QVariant& x : a.value(QStringLiteral("arches")).toList()) {
                    const QVariantMap m = x.toMap();
                    arches.append(m.value(m.contains(QStringLiteral("collectionID")) ? QStringLiteral("collectionID") : QStringLiteral("collectedID")).toString());
                }
                inverses.prepend(QVariantMap{{"remove", id}, {"arches", arches}, {"spacing", a.value(QStringLiteral("spacing"))}});
                reread = true;
            }
        }
        return QVariantMap{{"inverses", inverses}, {"latest", latest}, {"reread", reread || latest.isEmpty()}};
    }, [this, done = job.done](QVariantMap r) {
        writing_ = false;
        const bool ok = !r.value(QStringLiteral("failed")).toBool();
        if (!ok || r.value(QStringLiteral("reread")).toBool()) { load(); }
        else { applyArrangement(r.value(QStringLiteral("latest")).toMap()); }
        if (finding_) { runFind(); }   // Q5: run again after each change while open
        done(ok, r.value(QStringLiteral("inverses")).toList());
        runNext();
    }, [this, done = job.done] {
        writing_ = false;
        load();
        done(false, {});
        runNext();
    }, slow ? 0 : AsyncCall::kDefaultTimeoutMs);
}

// ---- The commands (Q2), each one Undo, on every work chosen (I-0397) -------------------------------------------------------

int ArcadeSurface::archIndex(const QString& id) const
{
    for (int i = 0; i < arches_.size(); ++i) {
        if (arches_.at(i).id == id) { return i; }
    }
    return -1;
}

QList<ArcadeSurface::Occurrence> ArcadeSurface::actedOn(const Occurrence& o) const
{
    if (!selection_.contains(o)) { return {o}; }
    QList<Occurrence> out;
    for (const Occurrence& p : selection_) {
        if (!p.work.isEmpty()) { out.append(p); }
    }
    return out;
}

// The Mac's dropOp: `work` from `from` (its own arch, or a Collection) to `t` — Move or Copy — and the Undo's name.
// I-0414: chosen works dropped between arches (`index` among the arches as shown) — each an arch of its own, side by side
// before the first arch at or after `index` that is not one of them, in the selection's order. Simulated one op at a time, so
// every index is the one the core reads (the arch's place among the others, itself taken out).
QVariantList ArcadeSurface::spaceOps(const QList<Occurrence>& picked, int index, bool copy) const
{
    QStringList arches;
    for (const Arch& a : arches_) { arches.append(a.id); }
    QSet<QString> chosen;
    for (const Occurrence& p : picked) { chosen.insert(p.work); }
    QString anchor;
    for (int i = std::max(0, index); i < arches.size(); ++i) {
        if (!chosen.contains(arches.at(i))) { anchor = arches.at(i); break; }
    }
    QVariantList ops;
    QStringList seen;
    for (const Occurrence& p : picked) {
        if (seen.contains(p.work)) { continue; }
        seen.append(p.work);
        const bool standing = arches.removeAll(p.work) > 0;
        const int at = anchor.isEmpty() ? int(arches.size()) : int(arches.indexOf(anchor));
        arches.insert(at, p.work);
        ops.append(standing ? QVariantMap{{"op", "place"}, {"arch", p.work}, {"index", at}}
                            : QVariantMap{{"op", "standAlone"}, {"work", p.work}, {"index", at}});
        if (!copy && p.arch != p.work) { ops.append(collectionOp({{"op", "removeMember"}, {"collection", p.arch}, {"work", p.work}})); }
    }
    return ops;
}

// SP-269 Q10: a work dropped into a carousel comes to its front, in the same Undo.
QVariantMap ArcadeSurface::fronting(const QVariantMap& op, const QString& collection, const QString& work) const
{
    const GroupPresenter* g = presenters_.value(collection);
    return g != nullptr && g->isCarousel() ? batch({op, QVariantMap{{"op", "setFeatured"}, {"collection", collection}, {"work", work}}}) : op;
}

QVariantMap ArcadeSurface::dropOp(const QString& w, const QString& from, const Target& t, bool copy, QString& name) const
{
    const bool fromCollection = from != w;
    if (t.zone == Zone::Into) {
        name = copy ? tr("Copy to Collection") : tr("Move to Collection");
        QVariantMap op;
        if (fromCollection) {
            op = collectionOp(copy ? QVariantMap{{"op", "copy"}, {"to", t.arch}, {"work", w}, {"index", t.index}}
                                   : QVariantMap{{"op", "move"}, {"from", from}, {"to", t.arch}, {"work", w}, {"index", t.index}});
        } else {
            const QVariantMap add = collectionOp({{"op", "add"}, {"collection", t.arch}, {"work", w}, {"index", t.index}});
            op = copy ? add : batch({add, QVariantMap{{"op", "unstand"}, {"work", w}}});
        }
        return op;
    }
    // An arch of its own at `t.index` among the arches (as the core reads it once the work is taken out of them).
    int index = t.index;
    if (const int at = archIndex(w); at >= 0 && at < index) { --index; }
    const QVariantMap stand{{"op", "standAlone"}, {"work", w}, {"index", index}};
    name = copy ? tr("Copy to Its Own Arch") : tr("Move to Its Own Arch");
    return copy ? stand : batch({stand, collectionOp({{"op", "removeMember"}, {"collection", from}, {"work", w}})});
}

void ArcadeSurface::sendTo(const Occurrence& o, const QString& collection, bool copy)
{
    const Arch* c = arch(collection);
    if (c == nullptr) { return; }
    QVariantList ops;
    QStringList sent;
    QString name;
    for (const Occurrence& p : actedOn(o)) {
        if (c->members.contains(p.work) || sent.contains(p.work)) { continue; }
        ops.append(dropOp(p.work, p.arch, {Zone::Into, collection, int(c->members.size() + sent.size())}, copy, name));
        sent.append(p.work);
    }
    if (ops.isEmpty()) { return; }
    change(batch(ops), name);
    if (sent.size() > 1) { selection_.clear(); }
}

// Q4: a Collection named. From a selection: those standing alone move in, those in another Collection are copied (Mac Q8);
// Move to / Copy to ▸ New Collection…: after the first one's arch, moved or copied as chosen.
void ArcadeSurface::newCollection(const QList<Occurrence>& picked, bool copy, bool fromSelection)
{
    QStringList members;
    for (const Occurrence& o : picked) {
        if (!o.work.isEmpty() && !members.contains(o.work)) { members.append(o.work); }
    }
    if ((members.isEmpty() && !fromSelection) || !askNewCollection) { return; }   // from the menu with nothing chosen: an empty one
    const auto [name, description] = askNewCollection(QString());
    if (name.trimmed().isEmpty()) { return; }
    const int first = picked.isEmpty() ? 0 : archIndex(picked.first().arch);
    QVariantList ops{collectionOp({{"op", "create"}, {"name", name.trimmed()}, {"description", description}, {"members", members}},
                                  fromSelection ? QVariant(first) : QVariant(first + 1))};
    for (const Occurrence& o : picked) {
        if (o.work.isEmpty()) { continue; }
        if (copy) { continue; }   // copied: each stays where it is
        if (o.arch == o.work) { ops.append(QVariantMap{{"op", "unstand"}, {"work", o.work}}); }
        else if (!fromSelection) { ops.append(collectionOp({{"op", "removeMember"}, {"collection", o.arch}, {"work", o.work}})); }
    }
    change(batch(ops), fromSelection ? tr("New Collection") : copy ? tr("Copy to New Collection") : tr("Move to New Collection"));
    if (picked.size() > 1 || fromSelection) { selection_.clear(); }
}

// An arch of its own, after the one it is in; placed from the last arch back, so an earlier one never shifts a later place.
void ArcadeSurface::standAlone(const Occurrence& o)
{
    QList<QPair<QString, int>> placed;
    for (const Occurrence& p : actedOn(o)) {
        if (p.work.isEmpty() || archIndex(p.work) >= 0 || std::any_of(placed.begin(), placed.end(), [&](const auto& x) { return x.first == p.work; })) { continue; }
        placed.append({p.work, archIndex(p.arch) + 1});
    }
    std::stable_sort(placed.begin(), placed.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
    QVariantList ops;
    for (const auto& [w, at] : placed) { ops.append(QVariantMap{{"op", "standAlone"}, {"work", w}, {"index", at}}); }
    if (!ops.isEmpty()) { change(batch(ops), tr("Stand Alone")); }
}

void ArcadeSurface::removeFromCollection(const Occurrence& o)
{
    QVariantList ops;
    for (const Occurrence& p : actedOn(o)) {
        if (!p.work.isEmpty() && p.arch != p.work) { ops.append(collectionOp({{"op", "removeMember"}, {"collection", p.arch}, {"work", p.work}})); }
    }
    if (!ops.isEmpty()) { change(batch(ops), tr("Remove from Collection")); }
}

// Move Earlier / Later: a member within its Collection, or an arch among the arches.
void ArcadeSurface::nudge(const Occurrence& o, int by)
{
    const QString name = by < 0 ? tr("Move Earlier") : tr("Move Later");
    const Arch* a = arch(o.arch);
    if (a == nullptr) { return; }
    if (!o.work.isEmpty() && a->collection) {
        const int i = int(a->members.indexOf(o.work)), to = i + by;
        if (i < 0 || to < 0 || to >= a->members.size()) { return; }
        change(collectionOp({{"op", "reorder"}, {"collection", o.arch}, {"work", o.work}, {"index", to}}), name);
        return;
    }
    const int i = archIndex(o.arch), to = i + by;
    if (i < 0 || to < 0 || to >= arches_.size()) { return; }
    change({{"op", "place"}, {"arch", o.arch}, {"index", to}}, name);
}

void ArcadeSurface::editCollection(const QString& id, bool describe)
{
    const Arch* a = arch(id);
    if (a == nullptr || !askText) { return; }
    bool ok = false;
    const QString old = describe ? a->description : a->name;
    QString text = askText(describe ? tr("Describe Collection") : tr("Rename Collection"), old, describe, ok);
    if (!ok) { return; }
    if (!describe) { text = text.trimmed(); }
    if ((!describe && text.isEmpty()) || text == old) { return; }
    change(collectionOp(describe ? QVariantMap{{"op", "describe"}, {"collection", id}, {"description", text}}
                                 : QVariantMap{{"op", "rename"}, {"collection", id}, {"name", text}}),
           describe ? tr("Describe Collection") : tr("Rename Collection"));
}

// Mac Q12: no question asked — its works stay; one Undo, from the notice too.
void ArcadeSurface::deleteCollection(const QString& id)
{
    selection_.removeIf([&](const Occurrence& o) { return o.arch == id; });
    change(collectionOp({{"op", "delete"}, {"collection", id}}), tr("Delete Collection"), tr("Collection deleted."));
}

// Mac Q12: the work leaves the Arcade and every Collection; one Undo puts it back where it was.
void ArcadeSurface::remove(const Occurrence& o)
{
    QStringList ids;
    for (const Occurrence& p : actedOn(o)) {
        if (!p.work.isEmpty() && !ids.contains(p.work)) { ids.append(p.work); }
    }
    if (ids.isEmpty()) { return; }
    selection_.removeIf([&](const Occurrence& p) { return ids.contains(p.work); });
    QStringList arches;   // each step's arrangement is the one before any removal: undone, the last restore puts it back whole
    for (const Arch& a : std::as_const(arches_)) { arches.append(a.id); }
    QVariantList steps;
    for (const QString& id : std::as_const(ids)) { steps.append(QVariantMap{{"remove", id}, {"arches", arches}, {"spacing", spacing_}}); }
    record(tr("Remove from the Arcade"), steps, tr("It could not be removed."), tr("Removed from the Arcade."));
}

void ArcadeSurface::addArrangeCommands(QMenu* m, const Occurrence& o)
{
    const Arch* a = arch(o.arch);
    if (a == nullptr) { return; }
    const int at = archIndex(o.arch);
    if (!o.work.isEmpty()) {
        for (const bool copy : {false, true}) {
            QMenu* sub = m->addMenu(copy ? tr("Copy to Collection") : tr("Move to Collection"));
            for (const Arch& c : std::as_const(arches_)) {
                if (!c.collection || c.id == o.arch) { continue; }
                sub->addAction(c.name, this, [this, o, id = c.id, copy] { sendTo(o, id, copy); })->setEnabled(!c.members.contains(o.work));
            }
            if (!sub->isEmpty()) { sub->addSeparator(); }
            sub->addAction(tr("New Collection…"), this, [this, o, copy] { newCollection(actedOn(o), copy, false); });
        }
        if (a->collection) {
            if (archIndex(o.work) < 0) { m->addAction(tr("Stand Alone"), this, [this, o] { standAlone(o); }); }
            m->addAction(tr("Remove from Collection"), this, [this, o] { removeFromCollection(o); });
        }
        m->addSeparator();
        const int i = a->collection ? int(a->members.indexOf(o.work)) : at;
        const int n = a->collection ? int(a->members.size()) : int(arches_.size());
        QAction* earlier = m->addAction(tr("Move Earlier"), this, [this, o] { nudge(o, -1); });
        earlier->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Left));
        earlier->setEnabled(i > 0);
        QAction* later = m->addAction(tr("Move Later"), this, [this, o] { nudge(o, 1); });
        later->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Right));
        later->setEnabled(i >= 0 && i < n - 1);
        m->addSeparator();
        m->addAction(tr("Remove from the Arcade"), this, [this, o] { remove(o); });
    } else {
        m->addAction(tr("Rename…"), this, [this, id = o.arch] { editCollection(id, false); });
        m->addAction(tr("Describe…"), this, [this, id = o.arch] { editCollection(id, true); });
        m->addSeparator();
        QAction* earlier = m->addAction(tr("Move Earlier"), this, [this, o] { nudge(o, -1); });
        earlier->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Left));
        earlier->setEnabled(at > 0);
        QAction* later = m->addAction(tr("Move Later"), this, [this, o] { nudge(o, 1); });
        later->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Right));
        later->setEnabled(at >= 0 && at < arches_.size() - 1);
        m->addSeparator();
        m->addAction(tr("Delete Collection"), this, [this, id = o.arch] { deleteCollection(id); });
    }
    m->addSeparator();
}

// The destination menu's: Undo / Redo with the action's name; the Arcade's; then those of the work or Collection last chosen.
void ArcadeSurface::addDestinationCommands(QMenu* m)
{
    auto* chosen = new QMenu(m);
    addCommands(chosen, selection_.isEmpty() ? Occurrence{} : selection_.last());
    m->addAction(undo_->canUndo() ? tr("Undo %1").arg(undo_->undoText()) : tr("Undo"), undo_, &QUndoStack::undo)->setEnabled(undo_->canUndo());
    m->addAction(undo_->canRedo() ? tr("Redo %1").arg(undo_->redoText()) : tr("Redo"), undo_, &QUndoStack::redo)->setEnabled(undo_->canRedo());
    m->addSeparator();
    FixedMenu::add(m, chosen, {tr("Add a Work…"), tr("Add a Folder…"), tr("Import Collection…"), tr("Export Collection…")});
    QList<Occurrence> works;
    for (const Occurrence& o : selection_) {
        if (!o.work.isEmpty()) { works.append(o); }
    }
    m->addAction(tr("New Collection…"), this, [this, works] { newCollection(works, false, true); });
    m->addAction(tr("Organize…"), this, &ArcadeSurface::organizeShown)->setEnabled(!arches_.isEmpty());
    QAction* find = m->addAction(tr("Find…"), this, &ArcadeSurface::showFind);
    find->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_F));
    find->setEnabled(!arches_.isEmpty());
    m->addAction(selecting_ ? tr("Done Selecting") : tr("Select Works"), this, [this] { selecting_ = !selecting_; });
    FixedMenu::add(m, chosen, {QStringLiteral("-"), tr("Read") + u'|' + tr("Resume"), tr("Open for Reference"), tr("Restart"),
                               tr("Mark as Read") + u'|' + tr("Mark as Unread"), tr("Open in Another App"), QStringLiteral("-"), tr("Get Info…"),
                               tr("Associate a File…"), QStringLiteral("-"), u'>' + tr("Move to Collection"), u'>' + tr("Copy to Collection"),
                               tr("Stand Alone"), tr("Remove from Collection"), tr("Rename…"), tr("Describe…"), tr("Move Earlier"),
                               tr("Move Later"), QStringLiteral("-"), tr("Remove from the Arcade"), tr("Delete Collection")});
}

// ---- The notice (Q2): six seconds, with its Undo ---------------------------------------------------------------------------

void ArcadeSurface::showNotice(const QString& text)
{
    noticeText_->setText(text);
    noticeBar_->adjustSize();
    noticeBar_->show();
    noticeBar_->raise();
    placeOverlays();
    if (QAccessibleInterface* me = QAccessible::queryAccessibleInterface(noticeText_)) {   // Q9: said, not only shown
        QAccessibleEvent ev(me, QAccessible::Alert);
        QAccessible::updateAccessibility(&ev);
    }
    QTimer::singleShot(6000, noticeBar_, [this, text] { if (noticeText_->text() == text) { noticeBar_->hide(); noticeText_->clear(); } });
}

QString ArcadeSurface::notice() const { return noticeBar_->isVisible() ? noticeText_->text() : QString(); }

void ArcadeSurface::placeOverlays()
{
    if (noticeBar_ == nullptr) { return; }
    const int w = width() - 20;   // clear of the scroll bar
    findBar_->setFixedWidth(std::min(560, w - 40));
    // At the top, as the Mac's and Ubuntu's own (SP-285 live pass): above the arches, clear of the destination menu at the left.
    findBar_->move(std::max((w - findBar_->width()) / 2, 72), 10);
    noticeBar_->move((w - noticeBar_->width()) / 2, height() - 64 - noticeBar_->height());   // above Add a Story
}

// ---- Dragging (Q3) — the Mac's ArchDrop and SpaceDrop ---------------------------------------------------------------------

void ArcadeSurface::mouseMoveEvent(QMouseEvent* e)
{
    if (!ringPress_.arch.isEmpty()) {   // SP-286 Q4: a drag on a carousel's ring turns it
        GroupPresenter* g = presenters_.value(ringPress_.arch);
        const double dx = e->position().x() - pressAt_.x();
        if (g != nullptr && (e->buttons() & Qt::LeftButton)) {
            if (!ringDragging_ && std::abs(dx) >= 6) { g->beginDrag(); ringDragging_ = true; }
            if (ringDragging_) { g->dragBy(dx); }
        }
        return;
    }
    if (!(e->buttons() & Qt::LeftButton) || pressed_.arch.isEmpty()
        || (e->position().toPoint() - pressAt_).manhattanLength() < QApplication::startDragDistance()) {
        return;
    }
    const Occurrence o = pressed_;
    pressed_ = {};
    auto* mime = new QMimeData;
    mime->setData(QString::fromLatin1(kArcadeMime), (o.arch + u'\n' + o.work).toUtf8());
    auto* drag = new QDrag(this);
    drag->setMimeData(mime);
    const QRectF r = o.work.isEmpty() ? plateOf(o.arch) : rectOf(o);
    QPixmap face(r.size().toSize());
    face.fill(Qt::transparent);
    render(&face, QPoint(), QRegion(r.toAlignedRect()), QWidget::DrawChildren);
    drag->setPixmap(face);
    drag->setHotSpot(e->position().toPoint() - r.topLeft().toPoint());
    drag->exec(Qt::MoveAction);   // Escape cancels
    hint_ = {};
    ground_->release();
    update();
}

void ArcadeSurface::mouseReleaseEvent(QMouseEvent* e)
{
    if (!ringPress_.arch.isEmpty()) {   // released: a drag settles on a cover; a click on a back cover brings it round
        if (GroupPresenter* g = presenters_.value(ringPress_.arch)) {
            if (ringDragging_) { g->endDrag(); }
            else if (!ringPress_.work.isEmpty()) { g->turnTo(ringPress_.work); }
        }
        ringPress_ = {};
        ringDragging_ = false;
        return;
    }
    // A press on a chosen cover waited, in case it was dragged with the others: not dragged, it is the one chosen.
    if (e->button() == Qt::LeftButton && !pressed_.arch.isEmpty() && selection_.contains(pressed_) && selection_.size() > 1
        && !(e->modifiers() & (Qt::ControlModifier | Qt::ShiftModifier))) {
        select(pressed_);
    }
    pressed_ = {};
}

void ArcadeSurface::dragMoveEvent(QDragMoveEvent* e)
{
    if (!e->mimeData()->hasFormat(QString::fromLatin1(kArcadeMime))) {
        if (e->mimeData()->hasUrls()) { e->acceptProposedAction(); }
        return;
    }
    const QStringList d = QString::fromUtf8(e->mimeData()->data(QString::fromLatin1(kArcadeMime))).split(u'\n');
    const Target t = targetAt({d.value(0), d.value(1)}, e->position());
    if (t.arch != hint_.arch || t.zone != hint_.zone || t.index != hint_.index) {
        hint_ = t;
        if (!t.arch.isEmpty()) { ground_->hold(plateOf(t.arch).center()); } else { ground_->release(); }
        update();
        // Q9: the drop target said (the surface's description changes, and AT-SPI announces it)
        const QString on = t.arch.isEmpty() ? QString() : nameOf({t.arch, arch(t.arch) && arch(t.arch)->collection ? QString() : t.arch});
        setAccessibleDescription(t.zone == Zone::Before ? tr("Before %1").arg(on)
                                 : t.zone == Zone::After ? tr("After %1").arg(on)
                                 : t.zone == Zone::Into ? tr("Into %1").arg(on)
                                 : t.zone == Zone::Onto ? tr("Onto %1, to make a Collection").arg(on)
                                 : t.zone == Zone::End ? tr("At the end") : QString());
    }
    if (t.zone == Zone::None) { e->ignore(); } else { e->acceptProposedAction(); }
}

void ArcadeSurface::dragLeaveEvent(QDragLeaveEvent*)
{
    hint_ = {};
    setAccessibleDescription(QString());
    ground_->release();
    update();
}

ArcadeSurface::Target ArcadeSurface::targetAt(const Occurrence& d, QPointF at) const
{
    const QPointF p = at + QPointF(0, scrollY());
    double lowest = 0;
    for (int i = 0; i < placed_.size(); ++i) {
        const Placed& pl = placed_.at(i);
        lowest = std::max(lowest, pl.rect.bottom());
        if (!pl.rect.contains(p)) { continue; }
        const double x = p.x() - pl.rect.left(), w = pl.rect.width(), edge = std::max(18.0, w * 0.16);
        const int index = archIndex(pl.arch);
        if (x < edge) { return pl.arch == d.arch && d.work.isEmpty() ? Target{} : Target{Zone::Before, pl.arch, index}; }
        if (x > w - edge) { return pl.arch == d.arch && d.work.isEmpty() ? Target{} : Target{Zone::After, pl.arch, index + 1}; }
        if (d.work.isEmpty()) { return {}; }   // a Collection's plate only moves between arches
        const Arch* a = arch(pl.arch);
        if (a == nullptr) { return {}; }
        if (a->collection) {
            if (d.arch != a->id && a->members.contains(d.work)) { return {}; }
            if (const GroupPresenter* g = presenters_.value(a->id); g != nullptr && g->isCarousel()) {
                return {Zone::Into, a->id, g->frontIndex() + 1};   // SP-269 Q10: after its front only
            }
            int into = 0;
            for (const auto& c : pl.covers) {
                if (c.second.center().x() < p.x()) { ++into; }
            }
            return {Zone::Into, a->id, into};
        }
        return d.arch == d.work && a->id != d.work ? Target{Zone::Onto, a->id, index} : Target{};   // converging
    }
    if (p.y() > lowest && !placed_.isEmpty()) { return {Zone::End, QString(), int(arches_.size())}; }   // below every arch
    return {};
}

bool ArcadeSurface::drop(const Occurrence& d, const Target& t)
{
    if (t.zone == Zone::None || d.arch.isEmpty()) { return false; }
    if (d.work.isEmpty()) {   // a Collection's arch moves among the arches
        int to = t.index;
        if (const int from = archIndex(d.arch); from >= 0) {
            if (from < to) { --to; }
            if (to != from) { change({{"op", "place"}, {"arch", d.arch}, {"index", to}}, tr("Move")); }
        }
        return true;
    }
    if (t.zone == Zone::Onto) {   // two works standing alone become a Collection, named (Q4)
        if (!askNewCollection) { return false; }
        const auto [name, description] = askNewCollection(work(t.arch).value(QStringLiteral("title")).toString());
        if (name.trimmed().isEmpty()) { return false; }
        // I-0414: with every chosen work — those standing alone move in, those in another Collection are copied (Mac Q8).
        QStringList members{t.arch};
        QVariantList ops;
        for (const Occurrence& p : actedOn(d)) {
            if (p.work.isEmpty() || members.contains(p.work)) { continue; }
            members.append(p.work);
            if (p.arch == p.work) { ops.append(QVariantMap{{"op", "unstand"}, {"work", p.work}}); }
        }
        ops.prepend(QVariantMap{{"op", "unstand"}, {"work", t.arch}});
        ops.prepend(collectionOp({{"op", "create"}, {"name", name.trimmed()}, {"description", description}, {"members", members}}, archIndex(t.arch)));
        change(batch(ops), tr("New Collection"));
        if (members.size() > 2) { selection_.clear(); }
        return true;
    }
    if (t.zone == Zone::Into && d.arch == t.arch) {   // reordered within its own Collection
        const Arch* c = arch(t.arch);
        const int i = int(c->members.indexOf(d.work));
        const int to = t.index > i ? t.index - 1 : t.index;
        if (i >= 0 && to != i) {
            change(fronting(collectionOp({{"op", "reorder"}, {"collection", t.arch}, {"work", d.work}, {"index", to}}), t.arch, d.work), tr("Reorder"));
        }
        return true;
    }
    if (t.zone != Zone::Into) {   // I-0414: between arches, every chosen work — each an arch of its own there, side by side
        QList<Occurrence> picked;
        for (const Occurrence& p : actedOn(d)) {
            if (!p.work.isEmpty()) { picked.append(p); }
        }
        if (picked.size() > 1) {
            const bool fromCollection = std::any_of(picked.begin(), picked.end(), [](const Occurrence& p) { return p.arch != p.work; });
            const int choice = !fromCollection ? 1 : askMoveCopy ? askMoveCopy(work(d.work).value(QStringLiteral("title")).toString()) : 0;
            if (choice == 0) { return false; }
            change(batch(spaceOps(picked, t.index, choice == 2)),
                   !fromCollection ? tr("Move") : choice == 2 ? tr("Copy to Its Own Arch") : tr("Move to Its Own Arch"));
            selection_.clear();
            return true;
        }
    }
    if (t.zone != Zone::Into && d.arch == d.work) {   // its own arch moves
        int to = t.index;
        const int from = archIndex(d.arch);
        if (from >= 0 && from < to) { --to; }
        if (from >= 0 && to != from) { change({{"op", "place"}, {"arch", d.arch}, {"index", to}}, tr("Move")); }
        return true;
    }
    // From a Collection, or into another one: Move / Copy / Cancel (Mac Q7).
    const int choice = askMoveCopy ? askMoveCopy(work(d.work).value(QStringLiteral("title")).toString()) : 0;
    if (choice == 0) { return false; }
    QString name;
    if (t.zone == Zone::Into) {   // I-0414: a chosen cover takes every chosen work with it, in the selection's order, one Undo
        const Arch* c = arch(t.arch);
        QVariantList ops;
        QStringList sent;
        for (const Occurrence& p : actedOn(d)) {
            if (c == nullptr || c->members.contains(p.work) || sent.contains(p.work)) { continue; }
            ops.append(dropOp(p.work, p.arch, {Zone::Into, t.arch, t.index + int(sent.size())}, choice == 2, name));
            sent.append(p.work);
        }
        if (ops.isEmpty()) { return false; }
        change(fronting(batch(ops), t.arch, d.work), name);
        if (sent.size() > 1) { selection_.clear(); }
        return true;
    }
    change(dropOp(d.work, d.arch, t, choice == 2, name), name);
    return true;
}

void ArcadeSurface::paintHint(QPainter& g)
{
    if (hint_.zone == Zone::None) { return; }
    const QColor c = palette().color(QPalette::Highlight);
    g.save();
    g.setPen(QPen(c, 3, Qt::SolidLine, Qt::RoundCap));
    g.setBrush(Qt::NoBrush);
    for (const Placed& p : std::as_const(placed_)) {
        if (hint_.zone == Zone::End) { break; }
        if (p.arch != hint_.arch) { continue; }
        switch (hint_.zone) {
        case Zone::Before: g.drawLine(QPointF(p.rect.left() - 6, p.rect.top()), QPointF(p.rect.left() - 6, p.rect.bottom())); break;
        case Zone::After: g.drawLine(QPointF(p.rect.right() + 6, p.rect.top()), QPointF(p.rect.right() + 6, p.rect.bottom())); break;
        case Zone::Into: {   // a bar where it would go among the members
            const int i = hint_.index;
            if (const GroupPresenter* ring = presenters_.value(p.arch); ring != nullptr && ring->isCarousel()) {   // after its front
                const QRectF f = p.covers.value(ring->frontIndex()).second;
                g.drawLine(QPointF(f.right() + 4, f.top() - 4), QPointF(f.right() + 4, f.bottom() + 4));
                break;
            }
            const double x = p.covers.isEmpty() ? p.rect.center().x()
                             : i < p.covers.size() ? p.covers.at(i).second.left() - 4 : p.covers.last().second.right() + 4;
            const QRectF r = p.covers.isEmpty() ? p.rect : p.covers.first().second;
            g.drawLine(QPointF(x, r.top() - 4), QPointF(x, r.bottom() + 4));
            break;
        }
        case Zone::Onto: g.drawRoundedRect(p.rect.adjusted(-4, -4, 4, 4), 8, 8); break;
        default: break;
        }
    }
    if (hint_.zone == Zone::End && !placed_.isEmpty()) {
        const Placed& last = placed_.last();
        g.drawLine(QPointF(last.rect.right() + 10, last.rect.top()), QPointF(last.rect.right() + 10, last.rect.bottom()));
    }
    g.restore();
}

// ---- Organize… (Q6) ---------------------------------------------------------------------------------------------------------

void ArcadeSurface::organizeShown()
{
    QVariantMap choice{{"key", "manual"}, {"ascending", true}, {"spacing", spacing_}};
    if (!askOrganize || !askOrganize(choice)) { return; }
    organize(choice.value(QStringLiteral("key")).toString(), choice.value(QStringLiteral("ascending")).toBool(),
             choice.value(QStringLiteral("spacing")).toString());
}

// Mac Q13: the arches' order and the spacing, one Undo.
void ArcadeSurface::organize(const QString& key, bool ascending, const QString& spacing)
{
    QVariantList ops{QVariantMap{{"op", "organize"}, {"key", key}, {"ascending", ascending}}};
    if (spacing != spacing_) { ops.append(QVariantMap{{"op", "setSpacing"}, {"spacing", spacing}}); }
    change({{"op", "batch"}, {"ops", ops}}, tr("Organize"));
}

void ArcadeSurface::setSpacing(const QString& spacing)
{
    if (spacing == spacing_) { return; }
    write([spacing] { return QVariantList{arrange({{"op", "setSpacing"}, {"spacing", spacing}})}; }, [this](bool ok, const QVariantList&) {
        if (!ok) { QMessageBox::warning(this, tr("The Arcade"), tr("The spacing could not be changed.")); }
    });
}

// ---- Find… (Q5) -------------------------------------------------------------------------------------------------------------

void ArcadeSurface::showFind()
{
    if (arches_.isEmpty()) { return; }
    finding_ = true;
    findBar_->show();
    placeOverlays();
    findField_->setFocus();
    findField_->selectAll();
    runFind();
}

void ArcadeSurface::endFind()
{
    if (!finding_) { return; }
    finding_ = false;
    matches_.clear();
    matchAt_ = -1;
    findFront_.clear();   // SP-269 Q9: each carousel turns back to the front it keeps
    for (auto it = presenters_.cbegin(); it != presenters_.cend(); ++it) { it.value()->follow(featured_.value(it.key())); }
    findBar_->hide();
    placeOverlays();
    setFocus();
    update();
}

bool ArcadeSurface::recedes(const Occurrence& o) const
{
    if (!finding_ || findField_->text().trimmed().isEmpty()) { return false; }
    if (!o.work.isEmpty()) { return !matches_.contains(o); }
    return std::none_of(matches_.begin(), matches_.end(), [&](const Occurrence& m) { return m.arch == o.arch; });
}

void ArcadeSurface::runFind()
{
    const QString query = findField_->text().trimmed();
    AsyncCall::run<QVariantMap>(this, [root = appSupportRoot_, query] {
        return query.isEmpty() ? QVariantMap{} : ScriviBridge().arcadeFind(root, query);
    }, [this, query](QVariantMap r) {
        if (!finding_ || findField_->text().trimmed() != query) { return; }   // a later keystroke has its own
        matches_.clear();
        for (const QVariant& v : r.value(QStringLiteral("matches")).toList()) {
            const QVariantMap m = v.toMap();
            matches_.append({m.value(QStringLiteral("arch")).toString(), m.value(QStringLiteral("work")).toString()});
        }
        findCount_->setText(query.isEmpty() ? QString() : matches_.isEmpty() ? tr("No matches") : QString());
        matchAt_ = -1;
        if (!matches_.isEmpty()) { findStep(1); } else { update(); }
    }, {}, AsyncCall::kDefaultTimeoutMs);
}

void ArcadeSurface::findStep(int by)
{
    if (!finding_ || matches_.isEmpty()) { return; }
    const int n = int(matches_.size());
    matchAt_ = matchAt_ < 0 ? (by > 0 ? 0 : n - 1) : (matchAt_ + by + n) % n;
    const Occurrence m = matches_.at(matchAt_);
    if (!m.work.isEmpty() && m.arch != m.work) {   // SP-269 Q9: a carousel turns to its match, for the Find only (LA6)
        findFront_.insert(m.arch, m.work);
        if (GroupPresenter* g = presenters_.value(m.arch)) { g->follow(m.work); }
    }
    selection_ = {m};
    scrollToShow(m.work.isEmpty() ? plateOf(m.arch) : rectOf(m));
    findCount_->setText(tr("%1 of %2").arg(matchAt_ + 1).arg(n));
    update();
    announceFocus();
}

// ---- Settings ▸ Arcade (Q7): the Mac's pane less its Sky, which S7 adds -------------------------------------------------

QWidget* ArcadeSurface::settingsPane(QWidget* parent)
{
    auto* pane = new QWidget(parent);
    pane->setObjectName(QStringLiteral("arcadeSettings"));
    auto* layout = new QVBoxLayout(pane);
    auto* arches = new QGroupBox(tr("Arches"), pane);
    auto* af = new QFormLayout(arches);
    auto* spacing = new QComboBox(arches);
    spacing->setObjectName(QStringLiteral("arcadeSpacing"));
    for (const auto& [k, label] : {std::pair{QStringLiteral("compact"), tr("Compact")}, std::pair{QStringLiteral("balanced"), tr("Balanced")},
                                   std::pair{QStringLiteral("spacious"), tr("Spacious")}}) {
        spacing->addItem(label, k);
    }
    const auto showSpacing = [this, spacing] {
        const QSignalBlocker quiet(spacing);
        spacing->setCurrentIndex(std::max(0, spacing->findData(spacing_)));
    };
    showSpacing();
    connect(this, &ArcadeSurface::loaded, spacing, showSpacing);
    connect(spacing, &QComboBox::currentIndexChanged, this, [this, spacing] { setSpacing(spacing->currentData().toString()); });
    af->addRow(tr("Spacing:"), spacing);
    KeepSettings::addArcadeSettings(layout, keep_, pane, arches, [spacing] {   // through the box, so it shows it too
        spacing->setCurrentIndex(spacing->findData(QStringLiteral("balanced")));
    });
    layout->addStretch();
    if (!loaded_) { load(); }
    return pane;
}

// ---- Built once (the constructor) -----------------------------------------------------------------------------------------

void ArcadeSurface::buildArrangement()
{
    undo_ = new QUndoStack(this);   // Q1: the Arcade's own; never the Keep's or the Hall's; not kept across launches

    noticeBar_ = new QWidget(this);
    noticeBar_->setObjectName(QStringLiteral("arcadeNotice"));
    noticeBar_->setAutoFillBackground(true);
    auto* nl = new QHBoxLayout(noticeBar_);
    nl->setContentsMargins(12, 6, 6, 6);
    noticeText_ = new QLabel(noticeBar_);
    auto* undoButton = new QPushButton(tr("Undo"), noticeBar_);
    nl->addWidget(noticeText_);
    nl->addWidget(undoButton);
    noticeBar_->hide();
    connect(undoButton, &QPushButton::clicked, this, [this] { undo_->undo(); noticeBar_->hide(); noticeText_->clear(); });

    findBar_ = new QWidget(this);   // Q5, amended by the live pass: at the top
    findBar_->setObjectName(QStringLiteral("arcadeFindBar"));
    findBar_->setAutoFillBackground(true);
    auto* row = new QHBoxLayout(findBar_);
    row->setContentsMargins(8, 6, 8, 6);
    findField_ = new QLineEdit(findBar_);
    findField_->setObjectName(QStringLiteral("arcadeFindField"));
    findField_->setPlaceholderText(tr("Title, subtitle, contributor or Collection"));
    findField_->setAccessibleName(tr("Find in the Arcade"));
    findField_->setClearButtonEnabled(true);
    findCount_ = new QLabel(findBar_);
    auto* previous = new QPushButton(tr("Previous"), findBar_);
    previous->setAccessibleName(tr("Previous Match"));
    auto* next = new QPushButton(tr("Next"), findBar_);
    next->setAccessibleName(tr("Next Match"));
    auto* done = new QPushButton(tr("Done"), findBar_);
    row->addWidget(findField_, 1);
    row->addWidget(findCount_);
    row->addWidget(previous);
    row->addWidget(next);
    row->addWidget(done);
    findBar_->hide();
    connect(findField_, &QLineEdit::textChanged, this, &ArcadeSurface::runFind);
    connect(findField_, &QLineEdit::returnPressed, this, [this] {
        findStep((QApplication::keyboardModifiers() & Qt::ShiftModifier) != 0 ? -1 : 1);
    });
    connect(previous, &QPushButton::clicked, this, [this] { findStep(-1); });
    connect(next, &QPushButton::clicked, this, [this] { findStep(1); });
    connect(done, &QPushButton::clicked, this, &ArcadeSurface::endFind);
    // Ctrl+G / Ctrl+Shift+G typed in the field: the field takes the key (neither Edit ▸ Find Next nor the arches see it, found by
    // the smoke), so it steps here, claiming the key first so no shortcut ever runs it twice.
    struct StepKeys : QObject {
        std::function<void(int)> step;
        bool eventFilter(QObject*, QEvent* e) override {
            if (e->type() != QEvent::ShortcutOverride && e->type() != QEvent::KeyPress) { return false; }
            auto* k = static_cast<QKeyEvent*>(e);
            if (k->key() != Qt::Key_G || (k->modifiers() & Qt::ControlModifier) == 0) { return false; }
            if (e->type() == QEvent::ShortcutOverride) { e->accept(); return true; }
            step((k->modifiers() & Qt::ShiftModifier) != 0 ? -1 : 1);
            return true;
        }
    };
    auto* stepKeys = new StepKeys;
    stepKeys->setParent(findField_);
    stepKeys->step = [this](int by) { findStep(by); };
    findField_->installEventFilter(stepKeys);
    auto* escape = new QShortcut(QKeySequence(Qt::Key_Escape), findBar_);   // in the field; on the arches, keyPressEvent's
    escape->setContext(Qt::WidgetWithChildrenShortcut);
    connect(escape, &QShortcut::activated, this, &ArcadeSurface::endFind);

    // The dialogs (tests replace them).
    askMoveCopy = [this](const QString& title) {
        QMessageBox box(QMessageBox::Question, tr("The Arcade"), tr("Move or copy “%1”?").arg(title), QMessageBox::NoButton, this);
        QPushButton* move = box.addButton(tr("Move"), QMessageBox::AcceptRole);
        QPushButton* copy = box.addButton(tr("Copy"), QMessageBox::ActionRole);
        box.addButton(QMessageBox::Cancel);
        box.setDefaultButton(move);
        box.exec();
        return box.clickedButton() == move ? 1 : box.clickedButton() == copy ? 2 : 0;
    };
    askNewCollection = [this](const QString& suggested) -> QPair<QString, QString> {
        QDialog dlg(this);
        dlg.setWindowTitle(tr("New Collection"));
        auto* form = new QFormLayout;
        auto* name = new QLineEdit(suggested, &dlg);
        name->setObjectName(QStringLiteral("arcadeCollectionName"));
        auto* description = new QPlainTextEdit(&dlg);
        description->setObjectName(QStringLiteral("arcadeCollectionDescription"));
        description->setTabChangesFocus(true);
        description->setFixedHeight(description->fontMetrics().lineSpacing() * 4 + 12);
        form->addRow(tr("Name:"), name);
        form->addRow(tr("Description:"), description);
        auto* buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, &dlg);
        QPushButton* create = buttons->addButton(tr("Create"), QDialogButtonBox::AcceptRole);
        create->setDefault(true);
        create->setEnabled(!suggested.trimmed().isEmpty());
        connect(name, &QLineEdit::textChanged, create, [create](const QString& t) { create->setEnabled(!t.trimmed().isEmpty()); });
        connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
        auto* v = new QVBoxLayout(&dlg);
        v->addLayout(form);
        v->addWidget(buttons);
        if (dlg.exec() != QDialog::Accepted) { return {}; }
        return {name->text(), description->toPlainText()};
    };
    askText = [this](const QString& title, const QString& old, bool multiline, bool& ok) {
        return multiline ? QInputDialog::getMultiLineText(this, title, tr("Description:"), old, &ok)
                         : QInputDialog::getText(this, title, tr("Name:"), QLineEdit::Normal, old, &ok);
    };
    askOrganize = [this](QVariantMap& choice) {
        QDialog dlg(this);
        dlg.setWindowTitle(tr("Organize the Arcade"));
        auto* form = new QFormLayout;
        auto* key = new QComboBox(&dlg);
        key->setObjectName(QStringLiteral("arcadeOrganizeKey"));
        for (const auto& [k, label] : {std::pair{QStringLiteral("manual"), tr("Manual")}, std::pair{QStringLiteral("title"), tr("Title")},
                                       std::pair{QStringLiteral("author"), tr("Author")}, std::pair{QStringLiteral("added"), tr("Date Added")},
                                       std::pair{QStringLiteral("accessed"), tr("Last Accessed")}, std::pair{QStringLiteral("size"), tr("Size")}}) {
            key->addItem(label, k);
        }
        auto* direction = new QComboBox(&dlg);
        direction->setObjectName(QStringLiteral("arcadeOrganizeDirection"));
        const auto names = [direction, key] {
            const QString k = key->currentData().toString();
            direction->clear();
            direction->addItem(directionName(k, true), true);
            direction->addItem(directionName(k, false), false);
            direction->setEnabled(k != QLatin1String("manual"));
        };
        key->setCurrentIndex(std::max(0, key->findData(choice.value(QStringLiteral("key")))));
        names();
        direction->setCurrentIndex(std::max(0, direction->findData(choice.value(QStringLiteral("ascending")).toBool())));
        connect(key, &QComboBox::currentIndexChanged, &dlg, names);
        auto* spacing = new QComboBox(&dlg);
        spacing->setObjectName(QStringLiteral("arcadeOrganizeSpacing"));
        for (const auto& [k, label] : {std::pair{QStringLiteral("compact"), tr("Compact")}, std::pair{QStringLiteral("balanced"), tr("Balanced")},
                                       std::pair{QStringLiteral("spacious"), tr("Spacious")}}) {
            spacing->addItem(label, k);
        }
        spacing->setCurrentIndex(std::max(0, spacing->findData(choice.value(QStringLiteral("spacing")))));
        form->addRow(tr("Order by:"), key);
        form->addRow(tr("Order:"), direction);
        form->addRow(tr("Spacing:"), spacing);
        auto* note = new QLabel(tr("A Collection is ordered by its name for Title, by its most recently opened work for Last Accessed, "
                                   "and by its first work otherwise. The order inside each Collection is kept."), &dlg);
        note->setWordWrap(true);
        auto* buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, &dlg);
        buttons->addButton(tr("Organize"), QDialogButtonBox::AcceptRole)->setDefault(true);
        connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
        auto* v = new QVBoxLayout(&dlg);
        v->addLayout(form);
        v->addWidget(note);
        v->addWidget(buttons);
        if (dlg.exec() != QDialog::Accepted) { return false; }
        choice.insert(QStringLiteral("key"), key->currentData());
        choice.insert(QStringLiteral("ascending"), direction->currentData());
        choice.insert(QStringLiteral("spacing"), spacing->currentData());
        return true;
    };
}
