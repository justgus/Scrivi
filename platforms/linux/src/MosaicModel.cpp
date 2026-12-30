#include "MosaicModel.hpp"

#include "HistoryGate.hpp"
#include "ScriviBridge.hpp"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QLocale>
#include <QMenu>
#include <QPointer>
#include <QSettings>
#include <QThread>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <memory>
#include <thread>
#include <tuple>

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
    t.version = str(m, "version");
    t.title = t.kind == QLatin1String("object") ? str(m, "displayName") : str(m, "title");
    t.from = m.value(QStringLiteral("provenance")).toMap();
    t.follows = m.value(QStringLiteral("follow")).toBool();
    t.seen = str(m, "seen");
    t.tags = m.value(QStringLiteral("tags")).toStringList();
    for (const QVariant& v : m.value(QStringLiteral("todo")).toList()) { t.todo.append({str(v.toMap(), "text"), v.toMap().value(QStringLiteral("done")).toBool()}); }
    t.objectID = str(m, "objectID");
    t.objectKind = str(m, "objectKind");
    t.worldID = str(m, "worldID");
    if (t.kind == QLatin1String("passage")) {
        t.card = TrunkSurface::passage(t.id, t.text, t.from);
        t.card.text = t.card.text.left(1500);   // a whole chapter is never laid out
    }
    return t;
}

QSizeF sizeOfTile(const MosaicModel::Tile& t, const QHash<QString, QSizeF>& works)
{
    if (t.kind == QLatin1String("passage")) { return t.card.frame.size(); }
    if (t.kind == QLatin1String("work")) { return works.value(t.version.isEmpty() ? t.projectID : t.version, {KeepModel::kCardWidth, KeepModel::kCardHeight}); }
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

ScriviBridge ready() { return ScriviBridge(ScriviBridge::Identity{.ready = true, .identityID = {}, .personaID = {}, .displayName = {}}); }   // only to read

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
    connect(keep_, &KeepModel::changed, this, [this] {   // a Mosaic can open before the Keep has read where its works are
        for (auto it = askedAt_.cbegin(); it != askedAt_.cend(); ++it) { if (keep_->work(it.key()).lastPath != it.value()) { lookAgain(); return; } }
    });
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
    changeAll(failing, {op}, std::move(done));
}

void MosaicModel::changeAll(const QString& failing, const QVariantList& all, std::function<void(bool, const QStringList&)> done)
{
    if (all.isEmpty()) { return; }
    ask(failing, [all](ScriviBridge& b, const QString& root, const QString& id) { return b.mosaicApply(root, id, {{QStringLiteral("ops"), all}}); }, std::move(done));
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
    // What is not known yet: a Mosaic just opened, a passage that follows now or holds other words, an object just added.
    if (std::ranges::any_of(mosaic_->tiles, [this](const Tile& t) { return t.follows && standing(t).isEmpty(); })) { checkFollowed(); }
    if (std::ranges::any_of(mosaic_->tiles, [this](const Tile& t) { return !t.objectID.isEmpty() && object(t).isEmpty() && !objectAway(t); })) { refreshObjects(); }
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
    standings_.clear();
    objects_.clear();
    objectsAsked_.clear();
    askedAt_.clear();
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
    for (const KeepModel::Work& w : keep_->works()) {
        works.insert(w.version, keep_->size(w));
        if (!works.contains(w.projectID)) { works.insert(w.projectID, keep_->size(w)); }   // the Keep's come first
    }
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
    const QStringList paths = keep_->pathsOf(str(from, "projectID"));
    if (paths.isEmpty()) { emit errorRaised(tr("Its work is not in the Keep or the Trunk, so it cannot be read.")); return; }
    ++reading_;
    emit changed();
    HistoryGate::ask(this, true, [paths, event = str(from, "eventID"), scene = str(from, "sceneID")] { return KeepModel::textAt(paths, event, scene); }, [this, from, id, added = std::move(added)](const QVariantMap& r) {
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
    const KeepModel::Work w = t.kind == QLatin1String("work") ? workOf(t) : KeepModel::Work{};
    return sizeOfTile(t, w.id.isEmpty() ? QHash<QString, QSizeF>{} : QHash<QString, QSizeF>{{t.version.isEmpty() ? t.projectID : t.version, keep_->size(w)}});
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

// ---- Following -------------------------------------------------------------------------------------------------------------------------------

void MosaicModel::lookAgain()
{
    if (!mosaic_) { return; }
    checkFollowed();
    refreshObjects();
}

// Each work once, through the gate every whole-history read shares, before the searches still waiting.
void MosaicModel::checkFollowed()
{
    if (looking_ > 0) { lookAgain_ = true; return; }
    if (!mosaic_) { return; }
    QHash<QString, QList<Tile>> byWork;
    for (const Tile& t : std::as_const(mosaic_->tiles)) { if (t.follows) { byWork[str(t.from, "projectID")].append(t); } }
    looking_ = int(byWork.size());
    for (auto it = byWork.cbegin(); it != byWork.cend(); ++it) {
        QVariantList passages;
        for (const Tile& t : it.value()) { passages.append(t.from); }
        askedAt_[it.key()] = keep_->work(it.key()).lastPath;
        HistoryGate::ask(this, true, [path = keep_->work(it.key()).lastPath, passages] {
            const QVariantMap gone = HistoryGate::missing(path);
            ScriviBridge b;
            return gone.isEmpty() ? b.trunkFollow(path, {{QStringLiteral("passages"), passages}}) : gone;
        }, [this, mosaic = mosaic_->id, asked = it.value()](const QVariantMap& r) {
            --looking_;
            const QVariantList now = r.value(QStringLiteral("passages")).toList();
            for (qsizetype i = 0; i < asked.size() && openID() == mosaic; ++i) {
                standings_.insert(asked.at(i).id, {asked.at(i).from, now.size() == asked.size() ? now.at(i).toMap() : QVariantMap{{QStringLiteral("state"), QStringLiteral("away")}}});
            }
            if (looking_ == 0 && std::exchange(lookAgain_, false)) { checkFollowed(); }
            emit changed();
        });
    }
    if (looking_ > 0) { emit changed(); }
}

QVariantMap MosaicModel::standing(const Tile& t) const
{
    const Standing s = standings_.value(t.id);
    return t.follows && s.from == t.from ? s.now : QVariantMap();
}

QVariantMap MosaicModel::newer(const Tile& t) const
{
    const QVariantMap s = standing(t);
    return str(s, "state") == QLatin1String("newer") && str(s.value(QStringLiteral("provenance")).toMap(), "eventID") != t.seen ? s : QVariantMap();
}

QString MosaicModel::mark(const Tile& t) const
{
    if (!t.follows) { return {}; }
    const QVariantMap s = standing(t);
    const QString state = str(s, "state");
    const QString says = !newer(t).isEmpty() ? tr("Newer revision") : state == QLatin1String("gone") ? tr("No longer in the work")
                         : state == QLatin1String("unresolved") ? tr("Could not be traced") : state == QLatin1String("away") ? tr("Work not available") : tr("Following");
    return s.value(QStringLiteral("otherBranch")).toBool() ? tr("%1 · another branch").arg(says) : says;
}

void MosaicModel::follow(const QStringList& ids, bool on)
{
    QVariantList all;
    for (const QString& id : ids) {
        const Tile* t = tile(id);
        if (t == nullptr || t->kind != QLatin1String("passage") || t->follows == on) { continue; }
        all.append(QVariantMap{{QStringLiteral("op"), QStringLiteral("follow")}, {QStringLiteral("id"), id}, {QStringLiteral("on"), on}});
    }
    changeAll(tr("That could not be changed"), all);
}

void MosaicModel::adopt(const QString& id, const QVariantMap& n)
{
    change(tr("The newer words could not be adopted"), {{QStringLiteral("op"), QStringLiteral("adopt")}, {QStringLiteral("id"), id},
                                                        {QStringLiteral("text"), str(n, "text")}, {QStringLiteral("provenance"), n.value(QStringLiteral("provenance"))}});
}

// This revision is not said again; a later one is.
void MosaicModel::keepMine(const QString& id, const QVariantMap& n)
{
    change(tr("That could not be changed"), {{QStringLiteral("op"), QStringLiteral("follow")}, {QStringLiteral("id"), id}, {QStringLiteral("on"), true},
                                             {QStringLiteral("seen"), str(n.value(QStringLiteral("provenance")).toMap(), "eventID")}});
}

// ---- World objects ---------------------------------------------------------------------------------------------------------------------------

void MosaicModel::refreshObjects()
{
    if (!mosaic_) { return; }
    QSet<QString> works;
    for (const Tile& t : std::as_const(mosaic_->tiles)) { if (!t.objectID.isEmpty()) { works.insert(t.projectID); } }
    for (const QString& id : std::as_const(works)) {
        const int asking = ++objectsAsked_[id];
        askedAt_[id] = keep_->work(id).lastPath;
        AsyncCall::run<QVariantMap>(this, [path = keep_->work(id).lastPath] {
            const QVariantMap gone = HistoryGate::missing(path);
            return gone.isEmpty() ? ready().listObjects(path, QString()) : gone;
        }, [this, id, asking](const QVariantMap& r) {
            if (objectsAsked_.value(id) != asking) { return; }
            QHash<QString, QVariantMap>& now = objects_[id];
            now.clear();
            for (const QVariant& v : r.value(QStringLiteral("objects")).toList()) { now.insert(str(v.toMap(), "objectID"), v.toMap()); }
            emit changed();
        }, {}, 0);
    }
}

QVariantMap MosaicModel::object(const Tile& t) const { return objects_.value(t.projectID).value(t.objectID); }
bool MosaicModel::objectAway(const Tile& t) const { return !t.objectID.isEmpty() && objects_.contains(t.projectID) && object(t).isEmpty(); }
QString MosaicModel::kindName(const QString& kind) { return kind.left(1).toUpper() + kind.mid(1); }

QString MosaicModel::objectName(const Tile& t) const
{
    const QString now = str(object(t), "displayName");
    return !now.isEmpty() ? now : t.title.isEmpty() ? tr("Unnamed") : t.title;
}

void MosaicModel::objectChoices(QObject* context, QSet<QString> works, std::function<void(const QVariantList&, int, const QStringList&)> each) const
{
    if (mosaic_) { for (const Tile& t : mosaic_->tiles) { works.insert(t.from.isEmpty() ? t.projectID : str(t.from, "projectID")); } }
    struct Found { QMap<std::tuple<QString, QString, QString>, QVariantMap> all; int left = 0; QStringList unread; };
    const auto found = std::make_shared<Found>();
    QList<KeepModel::Work> some = keep_->works();
    some.removeIf([&](const KeepModel::Work& w) { return !works.contains(w.projectID); });
    found->left = int(some.size());
    if (some.isEmpty()) { each({}, 0, {}); return; }
    for (const KeepModel::Work& w : std::as_const(some)) {   // every version: an object may be tied in one alone
        HistoryGate::ask(context, true, [path = w.lastPath] {
            const QVariantMap gone = HistoryGate::missing(path);
            ScriviBridge b;
            return gone.isEmpty() ? b.trunkWorkProfile(path) : gone;
        }, [found, each, id = w.projectID, title = TrunkSurface::called(TrunkSurface::titleOf(*keep_, w.id), keep_->folderOf(w), QStringLiteral(" — "))](const QVariantMap& r) {
            --found->left;
            if (!r.contains(QStringLiteral("objects"))) { found->unread.append(title); }
            for (const QVariant& v : r.value(QStringLiteral("objects")).toList()) {
                QVariantMap o = v.toMap();
                o.insert(QStringLiteral("projectID"), id);   // the first work that has it: it is read through that one
                const auto key = std::tuple(str(o, "kind"), str(o, "displayName").toCaseFolded(), str(o, "objectID"));
                if (!found->all.contains(key)) { found->all.insert(key, o); }
            }
            QVariantList out;
            for (const QVariantMap& o : std::as_const(found->all)) { out.append(o); }
            each(out, found->left, found->unread);
        });
    }
}

// ---- Tags and To Dos ---------------------------------------------------------------------------------------------------------------------------

void MosaicModel::setTags(const QString& id, const QStringList& tags)
{
    if (!mosaic_) { return; }
    const auto t = std::ranges::find(mosaic_->tiles, id, &Tile::id);
    if (t == mosaic_->tiles.end() || t->tags == tags) { return; }
    t->tags = tags;
    change(tr("The tags could not be changed"), {{QStringLiteral("op"), QStringLiteral("annotate")}, {QStringLiteral("id"), id}, {QStringLiteral("tags"), tags}});
    emit changed();
}

void MosaicModel::setTodo(const QString& id, const QList<Todo>& todo)
{
    if (!mosaic_) { return; }
    const auto t = std::ranges::find(mosaic_->tiles, id, &Tile::id);
    if (t == mosaic_->tiles.end() || t->todo == todo) { return; }
    t->todo = todo;
    QVariantList items;
    for (const Todo& i : todo) { items.append(QVariantMap{{QStringLiteral("text"), i.text}, {QStringLiteral("done"), i.done}}); }
    change(tr("The To Dos could not be changed"), {{QStringLiteral("op"), QStringLiteral("annotate")}, {QStringLiteral("id"), id}, {QStringLiteral("todo"), items}});
    emit changed();
}

void MosaicModel::sourceTags(QObject* context, const Tile& t, std::function<void(const QStringList&)> done) const
{
    QStringList scenes;
    for (const QVariant& v : t.from.value(QStringLiteral("scenes")).toList()) { scenes.append(str(v.toMap(), "sceneID")); }
    if (scenes.isEmpty()) { scenes.append(str(t.from, "sceneID")); }
    AsyncCall::run<QStringList>(context, [path = keep_->work(str(t.from, "projectID")).lastPath, scenes] {
        QStringList tags;
        if (HistoryGate::missing(path).isEmpty()) {
            ScriviBridge b = ready();
            for (const QString& s : scenes) { tags += b.getSceneNotes(path, s).value(QStringLiteral("tags")).toStringList(); }
        }
        tags.removeDuplicates();
        return tags;
    }, [done = std::move(done)](const QStringList& tags) { done(tags); }, {}, 0);
}

QString MosaicModel::todoSays(const Tile& t)
{
    const auto left = std::ranges::count(t.todo, false, &Todo::done);
    return t.todo.isEmpty() ? QString() : left == 0 ? tr("All done") : tr("%1 to do").arg(left);
}

// ---- Undo and earlier states -----------------------------------------------------------------------------------------------------------

QString MosaicModel::whyNotBegin() const
{
    if (making_) { return tr("Another story is being made"); }
    const bool any = mosaic_ && std::ranges::any_of(mosaic_->order, [this](const QString& id) {
        const Tile* t = tile(id);
        return t != nullptr && (t->kind == QLatin1String("passage") || t->kind == QLatin1String("note") || t->kind == QLatin1String("work"));
    });
    return any ? QString() : tr("Put passages, notes or Folios in the order first");
}

int MosaicModel::newerInOrder() const
{
    if (!mosaic_) { return 0; }
    return int(std::ranges::count_if(mosaic_->order, [this](const QString& id) { const Tile* t = tile(id); return t != nullptr && !newer(*t).isEmpty(); }));
}

QVariantMap MosaicModel::sources() const
{
    QVariantMap out;
    for (const Tile& t : mosaic_->tiles) {
        const QString id = t.kind == QLatin1String("passage") ? str(t.from, "projectID") : t.version.isEmpty() ? t.projectID : t.version;
        const QString path = id.isEmpty() ? QString() : keep_->work(id).lastPath;
        if (!path.isEmpty()) { out.insert(id, path); }   // one that is not here is said by the core
    }
    return out;
}

QVariantMap MosaicModel::versions() const
{
    QVariantMap out;
    for (const Tile& t : mosaic_->tiles) {
        const QString id = str(t.from, "projectID");
        if (const QStringList paths = keep_->pathsOf(id); paths.size() > 1) { out.insert(id, paths); }
    }
    return out;
}

void MosaicModel::previewBegin(QObject* context, std::function<void(const QVariantMap&)> done)
{
    if (!mosaic_) { return; }
    endNote();
    inTurn([id = mosaic_->id, from = sources()](ScriviBridge& b, const QString& root) { return b.mosaicBegin(root, id, {{QStringLiteral("preview"), true}, {QStringLiteral("sources"), from}}); },
           [context = QPointer(context), done = std::move(done)](const QVariantMap& r) { if (context) { done(r); } });
}

void MosaicModel::begin(const QVariantMap& newProject, QObject* context, std::function<void(const QVariantMap&)> done)
{
    if (!mosaic_) { return; }
    const QVariantMap options{{QStringLiteral("sources"), sources()}, {QStringLiteral("versions"), versions()}, {QStringLiteral("newProject"), newProject}};
    making_ = true;
    emit changed();
    const auto finish = [self = QPointer(this), context = QPointer(context), done = std::move(done)](const QVariantMap& r) {
        if (self) { self->making_ = false; emit self->changed(); }
        if (context) { done(r); }
    };
    inTurn([](ScriviBridge&, const QString&) { return QVariantMap{}; }, [this, id = mosaic_->id, path = str(newProject, "projectRootPath"), options, finish](const QVariantMap&) {
        // [I-0450] Its own thread, for as long as it takes; the gate is given back once the sources are read.
        HistoryGate::ask(qApp, true, [root = root_, id, path, options, finish] {
            const auto over = std::make_shared<std::atomic<bool>>(false);
            std::thread([=] {
                ScriviBridge b;
                const QVariantMap r = b.mosaicBegin(root, id, options);
                *over = true;
                QMetaObject::invokeMethod(qApp, [finish, r] { finish(r); }, Qt::QueuedConnection);
            }).detach();   // quitting waits for it (LandingWindow::whenStoryMade)
            for (ScriviBridge b; !*over; QThread::msleep(20)) {
                const QVariantMap p = b.mosaicBeginProgress(path);
                if (p.contains(QStringLiteral("fraction")) && !p.contains(QStringLiteral("reading"))) { break; }
            }
            return QVariantMap{};
        }, [](const QVariantMap&) {});
    });
}

void MosaicModel::checkPlace(const QString& path, QObject* context, std::function<void(const QString&)> done)
{
    inTurn([path](ScriviBridge&, const QString&) {   // off the UI thread: the place may be on a slow drive
        if (QFileInfo::exists(path)) { return QVariantMap{{QStringLiteral("why"), tr("something with that name is already there. Choose another name or place.")}}; }
        if (!QDir().mkdir(path)) { return QVariantMap{{QStringLiteral("why"), tr("Inkwyn cannot make a folder there. Choose another place.")}}; }
        QDir().rmdir(path);
        return QVariantMap{};
    }, [context = QPointer(context), done = std::move(done)](const QVariantMap& r) { if (context) { done(r.value(QStringLiteral("why")).toString()); } });
}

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
