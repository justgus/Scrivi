#include "MosaicModel.hpp"

#include "HistoryGate.hpp"
#include "ScriviBridge.hpp"

#include <QDateTime>
#include <QLocale>
#include <QMenu>
#include <QSettings>

#include <algorithm>
#include <cmath>

namespace {

// How each is looked at, on this device: never in its History. Not the Keep's preferences — those arrange the Trunk again at each write.
const QString kOpenKey = QStringLiteral("trunk/mosaic/open"), kDraftKey = QStringLiteral("trunk/mosaic/draft"),
              kViewKey = QStringLiteral("trunk/mosaic/views/");

QString str(const QVariantMap& m, const char* key) { return m.value(QLatin1String(key)).toString(); }

QString why(const QVariantMap& r)
{
    const QString s = str(r, "errorMessage");
    return s.isEmpty() ? MosaicModel::tr("it could not be read") : s;
}

MosaicModel::Tile tileOf(const QVariantMap& m)
{
    MosaicModel::Tile t;
    t.id = str(m, "id");
    t.kind = str(m, "kind");
    t.at = {m.value(QStringLiteral("x")).toDouble(), m.value(QStringLiteral("y")).toDouble()};
    t.text = str(m, "text");
    t.projectID = str(m, "projectID");
    t.title = t.kind == QLatin1String("object") ? str(m, "displayName") : str(m, "title");
    t.from = m.value(QStringLiteral("provenance")).toMap();
    if (t.kind == QLatin1String("passage")) {
        t.card = TrunkSurface::passage(t.id, t.text, t.from);
        t.card.text = t.card.text.left(1500);   // a whole chapter is never laid out
    }
    return t;
}

QSizeF sizeOfTile(const MosaicModel::Tile& t, const QHash<QString, QSizeF>& works)
{
    if (t.kind == QLatin1String("passage")) { return t.card.frame.size(); }
    if (t.kind == QLatin1String("work")) { return works.value(t.projectID, {KeepModel::kCardWidth, KeepModel::kCardHeight}); }
    return t.kind == QLatin1String("object") ? QSizeF(190, 90) : QSizeF(200, 140);
}

// The first clear place for `size` at or after `from`, reading left to right in a row's width, then down.
QPointF clearSpot(const QSizeF& size, const QList<QRectF>& frames, const QPointF& from)
{
    constexpr double gap = MosaicModel::kPassageGap;
    for (double y = from.y();; y += 40) {
        double x = from.x();
        while (x == from.x() || x + size.width() <= from.x() + TrunkSurface::kRowWidth) {
            const QRectF r = QRectF(QPointF(x, y), size).adjusted(1 - gap, 1 - gap, gap - 1, gap - 1);
            const auto hit = std::ranges::find_if(frames, [&](const QRectF& f) { return f.intersects(r); });
            if (hit == frames.end()) { return {x, y}; }
            x = hit->right() + gap;
        }
    }
}

QVariantMap placedAt(QVariantMap tile, const QPointF& p)
{
    tile.insert(QStringLiteral("x"), qRound64(p.x()));
    tile.insert(QStringLiteral("y"), qRound64(p.y()));
    return tile;
}

QVariantMap adding(const QVariantMap& tile) { return {{QStringLiteral("op"), QStringLiteral("add")}, {QStringLiteral("tiles"), QVariantList{tile}}}; }
QVariantMap ops(const QVariantMap& op) { return {{QStringLiteral("ops"), QVariantList{op}}}; }

QVariant cameraMap(const std::optional<TrunkSurface::Camera>& c) { return c ? QVariant(QVariantList{c->zoom, c->x, c->y}) : QVariant(); }
std::optional<TrunkSurface::Camera> cameraOf(const QVariant& v)
{
    const QVariantList l = v.toList();
    if (l.size() != 3) { return std::nullopt; }
    return TrunkSurface::Camera{std::clamp(l[0].toDouble(), TrunkSurface::kMinZoom, TrunkSurface::kMaxZoom), l[1].toDouble(), l[2].toDouble()};
}

} // namespace

MosaicModel::MosaicModel(QString appSupportRoot, KeepModel* keep, QObject* parent) : QObject(parent), root_(std::move(appSupportRoot)), keep_(keep)
{
    pool_.setMaxThreadCount(1);
    pool_.setExpiryTimeout(-1);
}

MosaicModel::~MosaicModel()
{
    blockSignals(true);
    endNote();
    pool_.waitForDone();   // every change already made
}

void MosaicModel::inTurn(Work work, std::function<void(const QVariantMap&)> done)
{
    ++asked_;
    pool_.start([this, work = std::move(work), done = std::move(done), root = root_] {
        ScriviBridge b;
        const QVariantMap r = work(b, root);
        QMetaObject::invokeMethod(this, [this, done, r] { --asked_; done(r); }, Qt::QueuedConnection);
    });
}

void MosaicModel::ask(const QString& failing, std::function<QVariantMap(ScriviBridge&, const QString&, const QString&)> work,
                      std::function<void(bool, const QStringList&)> done)
{
    if (!mosaic_) { return; }
    const QString id = mosaic_->id;
    const auto showIt = [this, id](const QVariantMap& r) {
        if (waiting_ == 0 && openID() == id && r.contains(QStringLiteral("mosaic"))) { show(r.value(QStringLiteral("mosaic")).toMap()); }
    };
    ++waiting_;
    inTurn([work = std::move(work), id](ScriviBridge& b, const QString& root) { return work(b, root, id); },
           [this, failing, id, showIt, done = std::move(done)](const QVariantMap& r) {
        --waiting_;
        const bool ok = r.contains(QStringLiteral("mosaic"));
        if (ok) {
            showIt(r);
        } else {
            emit errorRaised(tr("%1: %2").arg(failing, why(r)));   // what the screen ran ahead with is taken back
            inTurn([id](ScriviBridge& b, const QString& root) { return b.mosaicGet(root, id); }, showIt);
        }
        if (done) { done(ok, r.value(QStringLiteral("made")).toStringList()); }
    });
}

void MosaicModel::change(const QString& failing, const QVariantMap& op, std::function<void(bool, const QStringList&)> done)
{
    ask(failing, [op](ScriviBridge& b, const QString& root, const QString& id) { return b.mosaicApply(root, id, ops(op)); }, std::move(done));
}

void MosaicModel::show(const QVariantMap& m)
{
    Mosaic next;
    next.id = str(m, "mosaicID");
    next.name = str(m, "name");
    next.eventID = str(m, "eventID");
    next.undo = str(m, "undo");
    next.redo = str(m, "redo");
    next.order = m.value(QStringLiteral("order")).toStringList();
    for (const QVariant& v : m.value(QStringLiteral("tiles")).toList()) { next.tiles.append(tileOf(v.toMap())); }
    for (const QVariant& v : m.value(QStringLiteral("links")).toList()) {
        const QVariantMap l = v.toMap();
        next.links.append({str(l, "id"), str(l, "from"), str(l, "to"), str(l, "direction"), str(l, "name"), str(l, "note")});
    }
    mosaic_ = std::move(next);
    if (tile(editing_) == nullptr) { editing_.clear(); }
    if (const auto h = std::ranges::find(all_, mosaic_->id, &Head::id); h != all_.end()) {
        h->tiles = int(mosaic_->tiles.size());
        if (h->name != mosaic_->name) { h->name = mosaic_->name; emit listChanged(); }
    }
    emit changed();
}

void MosaicModel::setList(const QVariantMap& r)
{
    all_.clear();
    for (const QVariant& v : r.value(QStringLiteral("mosaics")).toList()) {
        const QVariantMap m = v.toMap();
        all_.append({str(m, "mosaicID"), str(m, "name"), str(m, "createdAt"), m.value(QStringLiteral("tiles")).toInt()});
    }
    emit listChanged();
}

const MosaicModel::Tile* MosaicModel::tile(const QString& id) const
{
    if (!mosaic_ || id.isEmpty()) { return nullptr; }
    const auto it = std::ranges::find(mosaic_->tiles, id, &Tile::id);
    return it == mosaic_->tiles.end() ? nullptr : &*it;
}

QString MosaicModel::nameOf(const Head& h)
{
    if (!h.name.isEmpty()) { return h.name; }
    const QDateTime t = QDateTime::fromString(h.createdAt, Qt::ISODateWithMs);
    return t.isValid() ? tr("Untitled, %1").arg(QLocale().toString(t.toLocalTime().date(), QStringLiteral("d MMM"))) : tr("Untitled");
}

QString MosaicModel::openName() const
{
    if (!mosaic_) { return {}; }
    const auto h = std::ranges::find(all_, mosaic_->id, &Head::id);
    return nameOf({mosaic_->id, mosaic_->name, h == all_.end() ? QString() : h->createdAt});
}

// ---- Finding, making, naming, deleting ---------------------------------------------------------------------------------------

void MosaicModel::load()
{
    inTurn([](ScriviBridge& b, const QString& root) { return b.mosaicList(root); }, [this](const QVariantMap& r) {
        if (r.contains(QStringLiteral("errorMessage"))) { emit errorRaised(tr("The Mosaics could not be read: %1").arg(why(r))); return; }
        setList(r);
        const QString id = QSettings().value(kOpenKey).toString();
        if (!std::exchange(restored_, true) && !mosaic_ && wanted_.isEmpty() && std::ranges::find(all_, id, &Head::id) != all_.end()) { open(id); }
    });
}

void MosaicModel::open(const QString& id, std::function<void()> then)
{
    if (id == openID()) { if (then) { then(); } return; }
    endNote();
    wanted_ = id;
    inTurn([id](ScriviBridge& b, const QString& root) { return b.mosaicGet(root, id); }, [this, id, then = std::move(then)](const QVariantMap& r) {
        if (wanted_ != id) { return; }
        if (!r.contains(QStringLiteral("mosaic"))) {
            wanted_ = openID();
            emit errorRaised(tr("This Mosaic could not be opened: %1").arg(why(r)));
            emit changed();   // the tab pressed gives way to the one shown
            return;
        }
        leave();
        show(r.value(QStringLiteral("mosaic")).toMap());
        QSettings().setValue(kOpenKey, id);
        const QStringList d = QSettings().value(kDraftKey).toStringList();
        if (d.size() == 3 && d[0] == id) {   // typed, and never finished
            if (tile(d[1]) != nullptr) { write(d[1], d[2]); } else { QSettings().remove(kDraftKey); }
        }
        if (then) { then(); }
    });
}

void MosaicModel::leave()
{
    mosaic_.reset();
    editing_.clear();
}

void MosaicModel::close()
{
    endNote();
    wanted_.clear();
    leave();
    QSettings().remove(kOpenKey);
    emit changed();
}

void MosaicModel::create()
{
    inTurn([](ScriviBridge& b, const QString& root) {
        QVariantMap r = b.mosaicCreate(root, QString());
        if (r.contains(QStringLiteral("mosaic"))) { r.insert(b.mosaicList(root)); }
        return r;
    }, [this](const QVariantMap& r) {
        const QString id = str(r.value(QStringLiteral("mosaic")).toMap(), "mosaicID");
        if (id.isEmpty()) { emit errorRaised(tr("The Mosaic could not be made: %1").arg(why(r))); return; }
        setList(r);
        open(id);
    });
}

void MosaicModel::rename(const QString& name)
{
    if (!mosaic_ || mosaic_->name == name) { return; }
    change(tr("It could not be renamed"), {{QStringLiteral("op"), QStringLiteral("rename")}, {QStringLiteral("name"), name}});
}

void MosaicModel::remove()
{
    const auto h = std::ranges::find(all_, openID(), &Head::id);
    if (!mosaic_ || h == all_.end()) { return; }
    endNote();
    inTurn([id = h->id](ScriviBridge& b, const QString& root) { return b.mosaicDelete(root, id); }, [this, head = *h](const QVariantMap& r) {
        if (r.contains(QStringLiteral("errorMessage"))) { emit errorRaised(tr("The Mosaic could not be deleted: %1").arg(why(r))); return; }
        all_.removeIf([&](const Head& o) { return o.id == head.id; });
        deleted_ = head;
        sayingDeleted_ = true;
        if (openID() == head.id) { close(); }
        emit listChanged();
        emit changed();
    });
}

void MosaicModel::undoDelete()
{
    if (!deleted_) { return; }
    inTurn([id = deleted_->id](ScriviBridge& b, const QString& root) {
        const QVariantMap r = b.mosaicRestore(root, id);
        return r.contains(QStringLiteral("mosaic")) ? b.mosaicList(root) : r;
    }, [this](const QVariantMap& r) {
        if (r.contains(QStringLiteral("errorMessage"))) { emit errorRaised(tr("The Mosaic could not be brought back: %1").arg(why(r))); return; }
        deleted_.reset();
        sayingDeleted_ = false;
        setList(r);
        emit changed();
    });
}

void MosaicModel::dismissDeleted()
{
    sayingDeleted_ = false;
    emit changed();
}

// ---- Adding ----------------------------------------------------------------------------------------------------------------------

void MosaicModel::fillMenu(QMenu* menu, const std::function<void(const QString&)>& chosen)
{
    menu->addAction(tr("New Mosaic"), this, [chosen] { chosen({}); });
    if (!all_.isEmpty()) { menu->addSeparator(); }
    for (auto h = all_.crbegin(); h != all_.crend(); ++h) {
        menu->addAction(nameOf(*h).replace(u'&', QStringLiteral("&&")), this, [chosen, id = h->id] { chosen(id); });
    }
}

QVariantMap MosaicModel::passageTile(const QString& text, const QVariantMap& from)
{
    return {{QStringLiteral("kind"), QStringLiteral("passage")}, {QStringLiteral("text"), text}, {QStringLiteral("provenance"), from}};
}

void MosaicModel::add(QVariantMap tile, const QString& id, std::function<void(const Head&)> added)
{
    QHash<QString, QSizeF> works;   // the Keep's, read here on the UI thread
    for (const KeepModel::Work& w : keep_->works()) { works.insert(w.projectID, keep_->size(w)); }
    inTurn([tile, id, works](ScriviBridge& b, const QString& root) {   // made, placed and listed in one turn: nothing comes between
        const QVariantMap at = id.isEmpty() ? b.mosaicCreate(root, QString()) : b.mosaicGet(root, id);
        const QVariantMap m = at.value(QStringLiteral("mosaic")).toMap();
        if (m.isEmpty()) { return at; }
        QList<QRectF> frames;
        QRectF box;
        for (const QVariant& v : m.value(QStringLiteral("tiles")).toList()) {
            const Tile t = tileOf(v.toMap());
            frames.append({t.at, sizeOfTile(t, works)});
            box |= frames.last();
        }
        const QPointF spot = clearSpot(sizeOfTile(tileOf(tile), works), frames, box.topLeft());
        QVariantMap r = b.mosaicApply(root, str(m, "mosaicID"), ops(adding(placedAt(tile, spot))));
        if (r.contains(QStringLiteral("mosaic"))) { r.insert(b.mosaicList(root)); }
        return r;
    }, [this, added = std::move(added)](const QVariantMap& r) {
        const QVariantMap m = r.value(QStringLiteral("mosaic")).toMap();
        if (m.isEmpty()) { emit errorRaised(tr("It could not be added: %1").arg(why(r))); return; }
        const QString into = str(m, "mosaicID");
        setList(r);
        if (waiting_ == 0 && openID() == into) { show(m); }   // left open behind the Spyglass
        const auto h = std::ranges::find(all_, into, &Head::id);
        if (added && h != all_.end()) { added(*h); }
    });
}

void MosaicModel::addPassage(const QVariantMap& from, const QString& id, std::function<void(const Head&)> added)
{
    const QString path = keep_->work(str(from, "projectID")).lastPath;
    if (path.isEmpty()) { emit errorRaised(tr("Its work is not in the Keep or the Trunk, so it cannot be read.")); return; }
    ++reading_;
    emit changed();
    HistoryGate::ask(this, true, [path, event = str(from, "eventID"), scene = str(from, "sceneID")] {
        const QVariantMap gone = HistoryGate::missing(path);
        return gone.isEmpty() ? ScriviBridge::historyTextAt(path, event, scene) : gone;
    }, [this, from, id, added = std::move(added)](const QVariantMap& r) {
        --reading_;
        emit changed();
        const QByteArray scene = r.value(QStringLiteral("texts")).toMap().value(str(from, "sceneID")).toString().toUtf8();
        const qint64 at = from.value(QStringLiteral("offsetUtf8")).toLongLong(), length = from.value(QStringLiteral("length")).toLongLong();
        if (at < 0 || length <= 0 || at + length > scene.size()) {
            emit errorRaised(r.contains(QStringLiteral("errorMessage")) ? tr("It could not be read: %1").arg(why(r))
                                                                        : tr("The passage is not in the work's history."));
            return;
        }
        add(passageTile(QString::fromUtf8(scene.mid(at, length)), from), id, added);
    });
}

// ---- The layout ---------------------------------------------------------------------------------------------------------------------

MosaicModel::Kept MosaicModel::kept(const QString& id)
{
    const QVariantMap m = QSettings().value(kViewKey + id).toMap();
    return {m.value(QStringLiteral("ordered")).toBool(), cameraOf(m.value(QStringLiteral("free"))), cameraOf(m.value(QStringLiteral("inOrder")))};
}

void MosaicModel::keep(const QString& id, const Kept& k)
{
    QSettings().setValue(kViewKey + id, QVariantMap{{QStringLiteral("ordered"), k.ordered}, {QStringLiteral("free"), cameraMap(k.free)},
                                                    {QStringLiteral("inOrder"), cameraMap(k.inOrder)}});
}

QSizeF MosaicModel::sizeOf(const Tile& t) const
{
    const KeepModel::Work w = t.kind == QLatin1String("work") ? keep_->work(t.projectID) : KeepModel::Work{};
    return sizeOfTile(t, w.projectID.isEmpty() ? QHash<QString, QSizeF>{} : QHash<QString, QSizeF>{{w.projectID, keep_->size(w)}});
}

void MosaicModel::addHere(QVariantMap tile, const QRectF& clearOf, const QList<QRectF>& frames, std::function<void(const QString&)> made)
{
    const QPointF spot = clearSpot(clearOf.size(), frames, clearOf.topLeft());
    change(tr("It could not be added"), adding(placedAt(std::move(tile), spot)), [made = std::move(made)](bool, const QStringList& ids) {
        if (made && !ids.isEmpty()) { made(ids.first()); }
    });
}

void MosaicModel::removeItems(const QStringList& ids)
{
    if (ids.isEmpty()) { return; }
    endNote();
    change(tr("It could not be removed"), {{QStringLiteral("op"), QStringLiteral("remove")}, {QStringLiteral("ids"), ids}});
}

void MosaicModel::move(const QSet<QString>& ids, QPointF by)
{
    if (!mosaic_ || by.toPoint().isNull()) { return; }
    QVariantList places;
    for (Tile& t : mosaic_->tiles) {
        if (!ids.contains(t.id)) { continue; }
        t.at += QPointF(by.toPoint());
        places.append(placedAt({{QStringLiteral("id"), t.id}}, t.at));
    }
    if (places.isEmpty()) { return; }
    change(tr("It could not be moved"), {{QStringLiteral("op"), QStringLiteral("move")}, {QStringLiteral("tiles"), places}});
    emit changed();   // at once: a dropped tile never springs back while the core writes
}

void MosaicModel::connectTiles(const QString& a, const QString& b)
{
    if (a == b || a.isEmpty() || b.isEmpty()) { return; }
    change(tr("They could not be connected"), {{QStringLiteral("op"), QStringLiteral("link")}, {QStringLiteral("from"), a}, {QStringLiteral("to"), b}});
}

void MosaicModel::editLink(const Link& l, bool reverse)
{
    change(tr("The connection could not be changed"),
           {{QStringLiteral("op"), QStringLiteral("editLink")}, {QStringLiteral("id"), l.id}, {QStringLiteral("direction"), l.direction},
            {QStringLiteral("name"), l.name}, {QStringLiteral("note"), l.note}, {QStringLiteral("reverse"), reverse}});
}

void MosaicModel::setOrder(const QStringList& ids)
{
    if (!mosaic_ || mosaic_->order == ids) { return; }
    mosaic_->order = ids;
    change(tr("The order could not be changed"), {{QStringLiteral("op"), QStringLiteral("order")}, {QStringLiteral("ids"), ids}});
    emit changed();
}

// They join its end as they lie: top to bottom, then left to right.
void MosaicModel::addToOrder(const QSet<QString>& ids)
{
    if (!mosaic_) { return; }
    QList<Tile> joining;
    for (const Tile& t : mosaic_->tiles) {
        if (ids.contains(t.id) && t.kind != QLatin1String("object") && !mosaic_->order.contains(t.id)) { joining.append(t); }
    }
    std::ranges::stable_sort(joining, [](const Tile& a, const Tile& b) { return std::pair(a.at.y(), a.at.x()) < std::pair(b.at.y(), b.at.x()); });
    QStringList order = mosaic_->order;
    for (const Tile& t : joining) { order.append(t.id); }
    setOrder(order);
}

void MosaicModel::shift(const QString& id, int by)
{
    if (!mosaic_) { return; }
    QStringList order = mosaic_->order;
    const qsizetype i = order.indexOf(id), to = i + by;
    if (i < 0 || to < 0 || to >= order.size()) { return; }
    order.swapItemsAt(i, to);
    setOrder(order);
}

// ---- A note's words -------------------------------------------------------------------------------------------------------------------

void MosaicModel::beginNote(const QString& id)
{
    if (editing_ == id) { return; }
    endNote();
    const Tile* t = tile(id);
    if (t == nullptr || t->kind != QLatin1String("note")) { return; }
    draft_ = t->text;
    editing_ = id;
    emit changed();
}

void MosaicModel::type(const QString& text)
{
    if (editing_.isEmpty() || text == draft_) { return; }
    draft_ = text;
    QSettings().setValue(kDraftKey, QStringList{openID(), editing_, text});
}

void MosaicModel::endNote()
{
    if (editing_.isEmpty()) { return; }
    write(std::exchange(editing_, QString()), draft_);
    emit changed();
}

void MosaicModel::write(const QString& note, const QString& text)
{
    const QStringList draft{openID(), note, text};
    const auto forget = [draft] { if (QSettings s; s.value(kDraftKey).toStringList() == draft) { s.remove(kDraftKey); } };
    const auto t = std::ranges::find(mosaic_->tiles, note, &Tile::id);
    if (t == mosaic_->tiles.end() || t->text == text) { forget(); return; }
    t->text = text;
    change(tr("The note could not be saved"), {{QStringLiteral("op"), QStringLiteral("note")}, {QStringLiteral("id"), note}, {QStringLiteral("text"), text}},
           [forget](bool ok, const QStringList&) { if (ok) { forget(); } });   // refused: kept, and tried again when it is next opened
}

// ---- Undo and earlier states -----------------------------------------------------------------------------------------------------------

QString MosaicModel::titleOf(const QString& act)
{
    static const QHash<QString, const char*> names{
        {QStringLiteral("create"), QT_TR_NOOP("New Mosaic")}, {QStringLiteral("add"), QT_TR_NOOP("Add")}, {QStringLiteral("remove"), QT_TR_NOOP("Remove")},
        {QStringLiteral("move"), QT_TR_NOOP("Move")}, {QStringLiteral("note"), QT_TR_NOOP("Edit Note")}, {QStringLiteral("link"), QT_TR_NOOP("Connect")},
        {QStringLiteral("editLink"), QT_TR_NOOP("Edit Connection")}, {QStringLiteral("order"), QT_TR_NOOP("Change Order")},
        {QStringLiteral("rename"), QT_TR_NOOP("Rename")}, {QStringLiteral("follow"), QT_TR_NOOP("Change Following")},
        {QStringLiteral("adopt"), QT_TR_NOOP("Adopt Newer Words")}, {QStringLiteral("annotate"), QT_TR_NOOP("Change Tags and To Dos")}};
    return tr(names.value(act, QT_TR_NOOP("Change")));
}

QString MosaicModel::undoTitle() const
{
    if (mosaic_) { return mosaic_->undo.isEmpty() ? QString() : titleOf(mosaic_->undo); }
    return deleted_ ? tr("Delete Mosaic") : QString();
}

QString MosaicModel::redoTitle() const { return mosaic_ && !mosaic_->redo.isEmpty() ? titleOf(mosaic_->redo) : QString(); }

void MosaicModel::undo()
{
    if (!mosaic_) { undoDelete(); return; }
    endNote();
    ask(tr("It could not be undone"), [](ScriviBridge& b, const QString& root, const QString& id) { return b.mosaicUndo(root, id); });
}

void MosaicModel::redo()
{
    endNote();
    ask(tr("It could not be redone"), [](ScriviBridge& b, const QString& root, const QString& id) { return b.mosaicRedo(root, id); });
}

void MosaicModel::states(std::function<void(const QVariantList&)> done)
{
    if (!mosaic_) { return; }
    inTurn([id = mosaic_->id](ScriviBridge& b, const QString& root) { return b.mosaicStates(root, id); },
           [this, id = mosaic_->id, done = std::move(done)](const QVariantMap& r) {
        if (!r.contains(QStringLiteral("states"))) { emit errorRaised(tr("Its earlier states could not be read: %1").arg(why(r))); return; }
        if (openID() == id) { done(r.value(QStringLiteral("states")).toList()); }
    });
}

void MosaicModel::goTo(const QString& eventID)
{
    endNote();
    ask(tr("That state could not be shown"), [eventID](ScriviBridge& b, const QString& root, const QString& id) { return b.mosaicGoTo(root, id, eventID); });
}
