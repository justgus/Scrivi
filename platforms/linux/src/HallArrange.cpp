// EP-068 S3 (SP-281, T-0851–T-0853) — THE HALL'S ARRANGEMENT on Linux, as the Mac's SP-264 left it (`HallModel.swift`,
// `HallView.swift`): its own Undo (Q2), drag and Groups with a command for each gesture (Q3–Q5), Organize… (Q6, and SP-281 Q9:
// each work's editions grouped, the latest on top), Find… (Q7). The grid and its drawing are HallSurface.cpp's.
//
// ⚠️ Every write to hall.json runs off the UI thread, ONE AT A TIME, in the order made (the Keep's queue, KeepModel.cpp): an
// undo entry is pushed at once and filled with the core's inverse when its write lands, so a later undo waits for it.

#include "HallSurface.hpp"

#include "AsyncCall.hpp"
#include "GroupPresenter.hpp"
#include "HallGround.hpp"
#include "ScriviBridge.hpp"

#include <algorithm>

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPushButton>
#include <QShortcut>
#include <QUndoStack>
#include <QVBoxLayout>

// ---- The Hall's own Undo (Q2) -------------------------------------------------------------------------------------------
// An entry holds ONE op: after its write lands, the core's inverse; after an undo, that undo's inverse — and so on.

struct HallSurface::Entry {
    QVariantMap op;
    bool dead = false;   // its write was refused: undo / redo drop it
};

namespace {

class HallCommand : public QUndoCommand
{
public:
    HallCommand(HallSurface* hall, const QString& name, std::shared_ptr<HallSurface::Entry> e,
                std::function<void(const std::shared_ptr<HallSurface::Entry>&)> replay)
        : QUndoCommand(name), entry_(std::move(e)), replay_(std::move(replay)) { Q_UNUSED(hall); }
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
    std::shared_ptr<HallSurface::Entry> entry_;
    std::function<void(const std::shared_ptr<HallSurface::Entry>&)> replay_;
    bool first_ = true;
};

QVariantMap op(const QString& name, const QString& tab, const QVariantMap& rest = {})
{
    QVariantMap o = rest;
    o.insert(QStringLiteral("op"), name);
    o.insert(QStringLiteral("tab"), tab);
    return o;
}

// {project, on} as the core's op, from what the Hall holds when its turn comes: each edition told from the project that is not
// yet so. Empty when there is none. Runs off the UI thread.
QVariantMap withdrawal(ScriviBridge& b, const QString& root, const QVariantMap& o)
{
    const QStringList already = b.hallGet(root).value(QStringLiteral("withdrawn")).toStringList();
    const bool on = o.value(QStringLiteral("on")).toBool();
    QVariantList ops;
    for (const QVariant& v : b.bibliographyListEditions(root).value(QStringLiteral("editions")).toList()) {
        const QVariantMap e = v.toMap();
        const QString id = e.value(QStringLiteral("editionID")).toString();
        if (e.value(QStringLiteral("source")).toMap().value(QStringLiteral("projectID")) != o.value(QStringLiteral("project"))
            || already.contains(id) == on) { continue; }
        ops.append(QVariantMap{{QStringLiteral("op"), on ? QStringLiteral("withdraw") : QStringLiteral("unwithdraw")},
                               {QStringLiteral("edition"), id}});
    }
    return ops.isEmpty() ? QVariantMap{} : QVariantMap{{QStringLiteral("op"), QStringLiteral("batch")}, {QStringLiteral("ops"), ops}};
}

// The Mac's `HallOrganizeSheet.direction`: the direction named for the key.
QString directionName(const QString& key, bool ascending)
{
    if (key == QLatin1String("told")) { return ascending ? QObject::tr("Oldest First") : QObject::tr("Newest First"); }
    if (key == QLatin1String("length")) { return ascending ? QObject::tr("Shortest First") : QObject::tr("Longest First"); }
    return ascending ? QObject::tr("A to Z") : QObject::tr("Z to A");
}

} // namespace

void HallSurface::change(const QVariantMap& o, const QString& undoName)
{
    auto entry = std::make_shared<Entry>();
    undo_->push(new HallCommand(this, undoName, entry, [this](const std::shared_ptr<Entry>& e) { replay(e); }));
    write([o] { return o; }, [this, entry](bool ok, const QVariantMap& r) {
        if (!ok) {
            entry->dead = true;
            tell(tr("The Hall"), tr("The Hall could not be arranged."));
            return;
        }
        entry->op = r.value(QStringLiteral("inverse")).toMap();
    });
}

void HallSurface::replay(const std::shared_ptr<Entry>& e)
{
    write([e] { return e->op; }, [this, e](bool ok, const QVariantMap& r) {
        if (!ok) {
            e->dead = true;
            tell(tr("The Hall"), tr("That can no longer be undone."));
            return;
        }
        e->op = r.value(QStringLiteral("inverse")).toMap();
    });
}

void HallSurface::setAsideEdition(const QString& id)
{
    const QVariantMap e = editions_.value(id);
    if (e.isEmpty() || !confirmSetAside(titleOf(e))) { return; }
    change({{QStringLiteral("op"), QStringLiteral("withdraw")}, {QStringLiteral("edition"), id}}, tr("Set Aside"));
}

// shortcut: the exact tab places come back only within the launch, as on the Mac; after a restart a returned edition rejoins its
// tabs where the core puts it. Persist the inverse if that matters.
void HallSurface::setWithdrawn(const QString& project, bool on)
{
    write([this, project, on] {
        const QVariantMap exact = on ? QVariantMap{} : unwithdrawals_.take(project);
        return exact.isEmpty() ? QVariantMap{{QStringLiteral("project"), project}, {QStringLiteral("on"), on}} : exact;
    }, [this, project, on](bool ok, const QVariantMap& r) {
        if (!ok) { tell(tr("The Hall"), tr("The Hall could not be changed.")); return; }
        if (on && r.contains(QStringLiteral("inverse"))) { unwithdrawals_.insert(project, r.value(QStringLiteral("inverse")).toMap()); }
    });
}

void HallSurface::write(const std::function<QVariantMap()>& o, const std::function<void(bool, const QVariantMap&)>& done)
{
    jobs_.append({o, done});
    runNext();
}

void HallSurface::runNext()
{
    if (writing_ || jobs_.isEmpty()) { return; }
    const Job job = jobs_.takeFirst();
    const QVariantMap o = job.op();
    if (o.isEmpty()) {   // an entry whose write never landed: nothing to apply
        job.done(false, {});
        runNext();
        return;
    }
    writing_ = true;
    AsyncCall::run<QVariantMap>(this, [root = root_, o] {
        ScriviBridge b;
        const QVariantMap told = o.contains(QStringLiteral("project")) ? withdrawal(b, root, o) : o;
        if (told.isEmpty()) { return b.hallGet(root); }   // no edition to change: the Hall as it stands
        const QVariantMap r = b.hallApply(root, told);
        return b.lastCallFailed() ? QVariantMap{} : r;
    }, [this, done = job.done](QVariantMap r) {
        writing_ = false;
        if (!r.isEmpty()) { applyHall(r); }
        done(!r.isEmpty(), r);
        runNext();
    }, [this, done = job.done] {
        writing_ = false;
        done(false, {});
        runNext();
    }, AsyncCall::kDefaultTimeoutMs);
}

void HallSurface::applyHall(const QVariantMap& hall)
{
    ++writesLanded_;
    tabs_ = hall.value(QStringLiteral("tabs")).toList();
    if (const QString sp = hall.value(QStringLiteral("spacing")).toString(); !sp.isEmpty() && sp != spacing_) {
        spacing_ = sp;
        applySpacing();
    }
    for (auto it = open_.begin(); it != open_.end();) { it = isGroup(*it) ? std::next(it) : open_.erase(it); }   // gone: closed
    rebuildGrid();
}

// ---- The shown tab ------------------------------------------------------------------------------------------------------

QVariantList HallSurface::shownItems() const
{
    for (const QVariant& tv : tabs_) {
        const QVariantMap t = tv.toMap();
        if (t.value(QStringLiteral("id")).toString() == shownTab_) { return t.value(QStringLiteral("items")).toList(); }
    }
    return {};
}

namespace {
QString idOf(const QVariantMap& item)
{
    return item.contains(QStringLiteral("groupID")) ? item.value(QStringLiteral("groupID")).toString()
                                                    : item.value(QStringLiteral("editionID")).toString();
}
} // namespace

int HallSurface::indexOf(const QString& item) const
{
    const QVariantList items = shownItems();
    for (int i = 0; i < items.size(); ++i) {
        if (idOf(items.at(i).toMap()) == item) { return i; }
    }
    return -1;
}

QString HallSurface::groupOf(const QString& edition) const
{
    for (const QVariant& v : shownItems()) {
        const QVariantMap item = v.toMap();
        if (item.value(QStringLiteral("members")).toStringList().contains(edition)) { return item.value(QStringLiteral("groupID")).toString(); }
    }
    return {};
}

bool HallSurface::isGroup(const QString& item) const
{
    const int i = indexOf(item);
    return i >= 0 && shownItems().at(i).toMap().contains(QStringLiteral("groupID"));
}

QListWidgetItem* HallSurface::cellItem(const QString& cell) const
{
    for (int i = 0; i < grid_->count(); ++i) {
        QListWidgetItem* it = grid_->item(i);
        const QString c = it->data(kCellRole).toString();
        if ((c.isEmpty() ? it->data(Qt::UserRole).toString() : c) == cell) { return it; }
    }
    return nullptr;
}

// ---- Spacing (Q6) -------------------------------------------------------------------------------------------------------

QSize HallSurface::coverSize(const QString& spacing)
{
    const int w = spacing == QLatin1String("compact") ? 130 : spacing == QLatin1String("spacious") ? 180 : 150;   // the Mac's lower bound
    return {w, w * 3 / 2};
}

int HallSurface::gapFor(const QString& spacing)
{
    return spacing == QLatin1String("compact") ? 18 : spacing == QLatin1String("spacious") ? 44 : 28;
}

void HallSurface::applySpacing()
{
    const QSize c = coverSize(spacing_);
    grid_->setIconSize(c);   // each cell's size is its item's (rebuildGrid): a band is wider than a cell (SP-286 Q7)
    ground_->reach = c.width() + gapFor(spacing_);   // a disturbance spreads about a cell (the Mac's coverWidth)
}

// ---- Drag and drop (Q4) — the Mac's HallDrop ----------------------------------------------------------------------------

std::optional<HallSurface::Zone> HallSurface::zoneFor(const QString& dragged, const QListWidgetItem* cell, double x) const
{
    if (cell == nullptr || dragged.isEmpty()) { return std::nullopt; }
    const QString member = cell->data(kCellRole).toString().isEmpty() ? cell->data(kGroupRole).toString() : QString();
    const QString target = cell->data(kCellRole).toString();
    const bool draggedTop = indexOf(dragged) >= 0;
    const bool draggedEdition = draggedTop && !isGroup(dragged);
    if (!member.isEmpty()) {   // onto an open Group's member: into that Group
        return draggedEdition && member != dragged ? std::optional(Zone::Onto) : std::nullopt;
    }
    if (target == dragged) { return std::nullopt; }
    if (x < 0.25) { return Zone::Before; }
    if (x > 0.75) { return Zone::After; }
    return draggedEdition ? std::optional(Zone::Onto) : std::nullopt;   // Groups do not nest
}

bool HallSurface::drop(const QString& dragged, const QListWidgetItem* cell, Zone zone)
{
    const double x = zone == Zone::Before ? 0.1 : zone == Zone::After ? 0.9 : 0.5;
    if (zoneFor(dragged, cell, x) != zone) { return false; }
    if (zone == Zone::Onto) {
        const QString target = cell->data(kCellRole).toString();
        grouping(dragged, target.isEmpty() ? cell->data(kGroupRole).toString() : target);
        return true;
    }
    const int t = indexOf(cell->data(kCellRole).toString());
    if (t < 0) { return false; }
    const int after = zone == Zone::After ? 1 : 0;
    if (const int from = indexOf(dragged); from >= 0) {
        move(dragged, t + after - (from < t ? 1 : 0));
    } else {
        removeFromGroup(dragged, t + after);
    }
    return true;
}

// Q6: a Group is made deliberately and named — the target's title by default; onto a Group, its name. Cancel changes nothing.
void HallSurface::grouping(const QString& dragged, const QString& target)
{
    const int at = indexOf(target);
    if (at < 0) { return; }
    const QVariantMap item = shownItems().at(at).toMap();
    const bool group = item.contains(QStringLiteral("groupID"));
    const QString old = group ? item.value(QStringLiteral("name")).toString() : titleOf(editions_.value(target));
    const QString name = askGroupName ? askGroupName(tr("Name the Group"), old).trimmed() : QString();
    if (name.isEmpty()) { return; }
    if (group) {
        QVariantList ops{op(QStringLiteral("addToGroup"), shownTab_, {{QStringLiteral("group"), target}, {QStringLiteral("edition"), dragged}})};
        if (name != old) { ops.append(op(QStringLiteral("renameGroup"), shownTab_, {{QStringLiteral("group"), target}, {QStringLiteral("name"), name}})); }
        change({{QStringLiteral("op"), QStringLiteral("batch")}, {QStringLiteral("ops"), ops}}, tr("Add to Group"));
    } else {
        change(op(QStringLiteral("group"), shownTab_, {{QStringLiteral("name"), name}, {QStringLiteral("members"), QStringList{target, dragged}}}), tr("Group"));
    }
}

// ---- The commands (Q5) --------------------------------------------------------------------------------------------------

void HallSurface::move(const QString& item, int index, const QString& undoName)
{
    const int from = indexOf(item), n = static_cast<int>(shownItems().size());
    if (from < 0 || index == from || index < 0 || index >= n) { return; }
    change(op(QStringLiteral("reorder"), shownTab_, {{QStringLiteral("item"), item}, {QStringLiteral("index"), index}}),
           undoName.isEmpty() ? tr("Move") : undoName);
}

void HallSurface::nudge(const QString& item, int by)
{
    if (const int from = indexOf(item); from >= 0) { move(item, from + by); }
}

void HallSurface::removeFromGroup(const QString& edition, int index)
{
    const QString g = groupOf(edition);
    const int at = indexOf(g);
    if (g.isEmpty() || at < 0) { return; }
    change(op(QStringLiteral("removeFromGroup"), shownTab_, {{QStringLiteral("edition"), edition}, {QStringLiteral("index"), index < 0 ? at + 1 : index}}),
           tr("Remove from Group"));
}

void HallSurface::ungroup(const QString& group)
{
    open_.remove(group);
    change(op(QStringLiteral("ungroup"), shownTab_, {{QStringLiteral("group"), group}}), tr("Ungroup"));
}

void HallSurface::renameGroup(const QString& group)
{
    const int at = indexOf(group);
    if (at < 0) { return; }
    const QString old = shownItems().at(at).toMap().value(QStringLiteral("name")).toString();
    const QString name = askRename ? askRename(old).trimmed() : QString();
    if (name.isEmpty() || name == old) { return; }
    change(op(QStringLiteral("renameGroup"), shownTab_, {{QStringLiteral("group"), group}, {QStringLiteral("name"), name}}), tr("Rename Group"));
}

void HallSurface::groupWith(const QString& edition)
{
    const QString target = chooseGroupTarget ? chooseGroupTarget(edition) : QString();
    if (!target.isEmpty() && target != edition) { grouping(edition, target); }
}

void HallSurface::toggleOpen(const QString& group)
{
    if (group.isEmpty()) { return; }
    if (!open_.remove(group)) { open_.insert(group); }
    rebuildGrid();
    if (QListWidgetItem* cell = cellItem(group)) { grid_->setCurrentItem(cell); }
}

void HallSurface::addArrangeCommands(QMenu* menu, const QListWidgetItem* cell)
{
    if (cell == nullptr) { return; }
    const QString top = cell->data(kCellRole).toString(), edition = cell->data(Qt::UserRole).toString();
    if (top.isEmpty()) {   // an open Group's member
        menu->addAction(tr("Remove from Group"), this, [this, edition] { removeFromGroup(edition); });
        return;
    }
    const int at = indexOf(top), n = static_cast<int>(shownItems().size());
    if (at < 0) { return; }
    if (isGroup(top)) {
        menu->addAction(isOpen(top) ? tr("Close Group") : tr("Open Group"), this, [this, top] { toggleOpen(top); });
        menu->addAction(tr("Rename Group…"), this, [this, top] { renameGroup(top); });
        menu->addAction(tr("Ungroup"), this, [this, top] { ungroup(top); });
    } else {
        menu->addAction(tr("Group with…"), this, [this, top] { groupWith(top); })->setEnabled(n >= 2);
    }
    QAction* earlier = menu->addAction(tr("Move Earlier"), this, [this, top] { nudge(top, -1); });
    earlier->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Left));
    earlier->setEnabled(at > 0);
    QAction* later = menu->addAction(tr("Move Later"), this, [this, top] { nudge(top, 1); });
    later->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Right));
    later->setEnabled(at < n - 1);
}

// The destination menu's: Undo / Redo (Q2), Organize…, Find… (Q5).
void HallSurface::addDestinationArrangeCommands(QMenu* menu)
{
    menu->addAction(undo_->canUndo() ? tr("Undo %1").arg(undo_->undoText()) : tr("Undo"), undo_, &QUndoStack::undo)->setEnabled(undo_->canUndo());
    menu->addAction(undo_->canRedo() ? tr("Redo %1").arg(undo_->redoText()) : tr("Redo"), undo_, &QUndoStack::redo)->setEnabled(undo_->canRedo());
    menu->addSeparator();
    const bool any = !shownItems().isEmpty() && !isUnavailable();
    menu->addAction(tr("Organize…"), this, &HallSurface::organizeShown)->setEnabled(any);
    menu->addAction(tr("Find…"), this, &HallSurface::showFind)->setEnabled(any);
}

// ---- Organize… (Q6; SP-281 Q9) ------------------------------------------------------------------------------------------

void HallSurface::organizeShown()
{
    QVariantMap shown;   // SP-281 Q10: opens on how the tab was last organized (the shared hall.json)
    for (const QVariant& tv : tabs_) { if (tv.toMap().value(QStringLiteral("id")).toString() == shownTab_) { shown = tv.toMap(); } }
    QVariantMap choice{{QStringLiteral("key"), shown.value(QStringLiteral("order"), QStringLiteral("manual"))},
                       {QStringLiteral("ascending"), shown.value(QStringLiteral("ascending")).toBool()},
                       {QStringLiteral("spacing"), spacing_}, {QStringLiteral("groupEditions"), shown.value(QStringLiteral("groupEditions")).toBool()}};
    if (!askOrganize || !askOrganize(choice)) { return; }
    organize(choice.value(QStringLiteral("key")).toString(), choice.value(QStringLiteral("ascending")).toBool(),
             choice.value(QStringLiteral("spacing")).toString(), choice.value(QStringLiteral("groupEditions")).toBool());
}

void HallSurface::organize(const QString& key, bool ascending, const QString& spacing, bool groupEditions)
{
    const QVariantMap order = op(QStringLiteral("organize"), shownTab_, {{QStringLiteral("key"), key}, {QStringLiteral("ascending"), ascending},
                                                                         {QStringLiteral("groupEditions"), groupEditions}});
    QVariantList ops{order};
    if (spacing != spacing_) { ops.append(QVariantMap{{QStringLiteral("op"), QStringLiteral("setSpacing")}, {QStringLiteral("spacing"), spacing}}); }
    change({{QStringLiteral("op"), QStringLiteral("batch")}, {QStringLiteral("ops"), ops}}, tr("Organize"));
}

// ---- Find… (Q7) ---------------------------------------------------------------------------------------------------------

void HallSurface::showFind()
{
    finding_ = true;
    findBar_->show();
    findField_->setFocus();
    findField_->selectAll();
    runFind();
}

void HallSurface::endFind()
{
    if (!finding_) { return; }
    finding_ = false;
    matches_.clear();
    matchAt_ = -1;
    findFront_.clear();   // SP-269 Q9: each band turns back to the front it keeps
    for (auto it = bands_.cbegin(); it != bands_.cend(); ++it) { it.value()->follow(featuredOf(it.key())); }
    findBar_->hide();
    for (int i = 0; i < grid_->count(); ++i) { grid_->item(i)->setFlags(grid_->item(i)->flags() | Qt::ItemIsEnabled); }   // nothing recedes
    grid_->setFocus();
}

void HallSurface::runFind()
{
    const QString query = findField_->text().trimmed();
    AsyncCall::run<QVariantMap>(this, [root = root_, tab = shownTab_, query] {
        return query.isEmpty() ? QVariantMap{} : ScriviBridge().hallFind(root, tab, query);
    }, [this, query](QVariantMap r) {
        if (!finding_ || findField_->text().trimmed() != query) { return; }   // a later keystroke has its own
        const QStringList found = r.value(QStringLiteral("editionIDs")).toStringList();
        // A closed Group stands for a matching member; an open Group's member is its own cell.
        QStringList cells;
        for (const QString& e : found) {
            const QString g = groupOf(e);
            const QString cell = !g.isEmpty() && !isOpen(g) ? g : e;
            if (!cells.contains(cell)) { cells.append(cell); }
        }
        matches_ = cells;
        for (int i = 0; i < grid_->count(); ++i) {   // the rest recede; nothing moves
            QListWidgetItem* it = grid_->item(i);
            const QString c = it->data(kCellRole).toString().isEmpty() ? it->data(Qt::UserRole).toString() : it->data(kCellRole).toString();
            bool match = query.isEmpty() || cells.contains(c);
            if (const GroupPresenter* b = band(it->data(kBandRole).toString()); b != nullptr && !match) {   // SP-286: any member
                match = std::any_of(b->ids().begin(), b->ids().end(), [&](const QString& m) { return cells.contains(m); });
            }
            it->setFlags(match ? (it->flags() | Qt::ItemIsEnabled) : (it->flags() & ~Qt::ItemIsEnabled));   // faded and grey
        }
        findCount_->setText(query.isEmpty() ? QString() : cells.isEmpty() ? tr("No matches") : tr("%1 of %2").arg(1).arg(cells.size()));
        matchAt_ = -1;
        if (!cells.isEmpty()) { findStep(1); }
    }, {}, AsyncCall::kDefaultTimeoutMs);
}

void HallSurface::findStep(int by)
{
    if (matches_.isEmpty()) { return; }
    matchAt_ = matchAt_ < 0 ? (by > 0 ? 0 : static_cast<int>(matches_.size()) - 1)
                            : (matchAt_ + by + static_cast<int>(matches_.size())) % static_cast<int>(matches_.size());
    QListWidgetItem* cell = cellItem(matches_.at(matchAt_));
    if (const QString g = groupOf(matches_.at(matchAt_)); cell == nullptr && band(g) != nullptr) {   // SP-286 Q6: on a band
        findFront_.insert(g, matches_.at(matchAt_));
        if (band(g)->isCarousel()) { band(g)->follow(matches_.at(matchAt_)); }
        else { chooseInBand(g, matches_.at(matchAt_)); }
        cell = bandItem(g);
    }
    if (cell != nullptr) {
        grid_->setCurrentItem(cell);
        grid_->scrollToItem(cell);
    }
    findCount_->setText(tr("%1 of %2").arg(matchAt_ + 1).arg(matches_.size()));
}

// ---- Built once (the constructor) ---------------------------------------------------------------------------------------

void HallSurface::buildArrangement()
{
    undo_ = new QUndoStack(this);   // Q2: the Hall's own; never the Keep's; not kept across launches

    // Q7: the find bar, above the grid.
    findBar_ = new QWidget(this);
    findBar_->setObjectName(QStringLiteral("hallFindBar"));
    auto* row = new QHBoxLayout(findBar_);
    row->setContentsMargins(0, 0, 0, 0);
    findField_ = new QLineEdit(findBar_);
    findField_->setObjectName(QStringLiteral("hallFindField"));
    findField_->setPlaceholderText(tr("Title, subtitle, name, form or year"));
    findField_->setAccessibleName(tr("Find in the Hall"));
    findField_->setClearButtonEnabled(true);
    findCount_ = new QLabel(findBar_);
    findCount_->setObjectName(QStringLiteral("hallFindCount"));
    auto* previous = new QPushButton(tr("Previous"), findBar_);
    auto* next = new QPushButton(tr("Next"), findBar_);
    auto* done = new QPushButton(tr("Done"), findBar_);
    row->addWidget(findField_, 1);
    row->addWidget(findCount_);
    row->addWidget(previous);
    row->addWidget(next);
    row->addWidget(done);
    findBar_->hide();
    if (auto* layout = qobject_cast<QVBoxLayout*>(this->layout())) { layout->insertWidget(layout->indexOf(grid_), findBar_); }
    connect(findField_, &QLineEdit::textChanged, this, &HallSurface::runFind);
    connect(findField_, &QLineEdit::returnPressed, this, [this] {   // Return: next; Shift+Return: previous
        findStep((QGuiApplication::keyboardModifiers() & Qt::ShiftModifier) != 0 ? -1 : 1);
    });
    connect(previous, &QPushButton::clicked, this, [this] { findStep(-1); });
    connect(next, &QPushButton::clicked, this, [this] { findStep(1); });
    connect(done, &QPushButton::clicked, this, &HallSurface::endFind);
    auto* escape = new QShortcut(QKeySequence(Qt::Key_Escape), this);   // anywhere in the Hall, while Find… runs
    escape->setContext(Qt::WidgetWithChildrenShortcut);
    connect(escape, &QShortcut::activated, this, &HallSurface::endFind);

    // The dialogs (tests replace them).
    askGroupName = [this](const QString& title, const QString& suggested) {
        bool ok = false;
        const QString name = QInputDialog::getText(this, title, tr("Name:"), QLineEdit::Normal, suggested, &ok);
        return ok ? name : QString();
    };
    askRename = [this](const QString& old) {
        bool ok = false;
        const QString name = QInputDialog::getText(this, tr("Rename Group"), tr("Name:"), QLineEdit::Normal, old, &ok);
        return ok ? name : QString();
    };
    chooseGroupTarget = [this](const QString& edition) -> QString {   // Group with…: the tab's other covers and Groups
        QStringList labels, ids;
        for (const QVariant& v : shownItems()) {
            const QVariantMap item = v.toMap();
            const QString id = idOf(item);
            if (id == edition) { continue; }
            ids.append(id);
            labels.append(item.contains(QStringLiteral("groupID"))
                              ? tr("%1 (Group)").arg(item.value(QStringLiteral("name")).toString())
                              : titleOf(editions_.value(id)) + QStringLiteral(" — ") + editionCaption(editions_.value(id)));
        }
        if (ids.isEmpty()) { return {}; }
        bool ok = false;
        const QString chosen = QInputDialog::getItem(this, tr("Group with…"), tr("Group “%1” with:").arg(titleOf(editions_.value(edition))),
                                                     labels, 0, false, &ok);
        return ok ? ids.value(labels.indexOf(chosen)) : QString();
    };
    askOrganize = [this](QVariantMap& choice) {
        QDialog dlg(this);
        dlg.setWindowTitle(tr("Organize %1").arg(tabBar_->tabText(tabBar_->currentIndex())));
        auto* form = new QFormLayout;
        auto* key = new QComboBox(&dlg);
        key->setObjectName(QStringLiteral("hallOrganizeKey"));
        for (const auto& [k, label] : {std::pair{QStringLiteral("manual"), tr("Manual")}, std::pair{QStringLiteral("told"), tr("Told")},
                                       std::pair{QStringLiteral("title"), tr("Title")},
                                       std::pair{QStringLiteral("form"), tr("Form")}, std::pair{QStringLiteral("length"), tr("Length")}}) {
            key->addItem(label, k);
        }
        auto* direction = new QComboBox(&dlg);
        direction->setObjectName(QStringLiteral("hallOrganizeDirection"));
        const auto names = [direction, key] {   // named for the key; told: newest first, the rest ascending (the Mac's default)
            const QString k = key->currentData().toString();
            direction->clear();
            direction->addItem(directionName(k, false), false);
            direction->addItem(directionName(k, true), true);
            direction->setCurrentIndex(k == QLatin1String("told") ? 0 : 1);
            direction->setEnabled(k != QLatin1String("manual"));   // Q11: Manual keeps the order as it is
        };
        key->setCurrentIndex(std::max(0, key->findData(choice.value(QStringLiteral("key")))));
        names();
        direction->setCurrentIndex(direction->findData(choice.value(QStringLiteral("ascending")).toBool()));
        connect(key, &QComboBox::currentIndexChanged, &dlg, names);
        auto* editions = new QCheckBox(tr("Group each work’s editions, the latest on top"), &dlg);
        editions->setObjectName(QStringLiteral("hallOrganizeEditions"));
        editions->setChecked(choice.value(QStringLiteral("groupEditions")).toBool());
        auto* spacing = new QComboBox(&dlg);
        spacing->setObjectName(QStringLiteral("hallOrganizeSpacing"));
        for (const auto& [k, label] : {std::pair{QStringLiteral("compact"), tr("Compact")}, std::pair{QStringLiteral("balanced"), tr("Balanced")},
                                       std::pair{QStringLiteral("spacious"), tr("Spacious")}}) {
            spacing->addItem(label, k);
        }
        spacing->setCurrentIndex(spacing->findData(spacing_));
        form->addRow(tr("Order by:"), key);
        form->addRow(tr("Order:"), direction);
        form->addRow(QString(), editions);
        form->addRow(tr("Spacing:"), spacing);
        auto* note = new QLabel(tr("Groups move as one, keeping their own order. Spacing is this device's, for every pen name."), &dlg);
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
        choice.insert(QStringLiteral("groupEditions"), editions->isChecked());
        return true;
    };
}
