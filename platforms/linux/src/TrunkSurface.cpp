#include "FixedMenu.hpp"
#include "TrunkSurface.hpp"

#include "MosaicModel.hpp"
#include "AsyncCall.hpp"
#include "KeepSettings.hpp"
#include "KeepSurface.hpp"
#include "ScriviBridge.hpp"

#include <QAccessible>
#include <QAccessibleWidget>
#include <QFileInfo>
#include <QPushButton>
#include <QMessageBox>
#include <QApplication>
#include <QContextMenuEvent>
#include <QDateTime>
#include <QLineEdit>
#include <QListWidget>
#include <QLocale>
#include <QMenu>
#include <QMouseEvent>
#include <QNativeGestureEvent>
#include <QPainter>
#include <QPointer>
#include <QRegularExpression>
#include <QTextLayout>
#include <QToolButton>
#include <QWheelEvent>
#include <QWindow>

#include <algorithm>
#include <cmath>

using Object = TrunkSurface::Object;

namespace {

const QString kCameraKey = QStringLiteral("scrivi.trunk.camera.v1");   // the Mac's key
constexpr int kCameraSaveMs = 500;
constexpr double kWheelNotch = 60;   // pixels a mouse wheel's notch moves the surface

// The Mac's `TrunkObject.entryKind`: a Fragment up to about 150 words, a Gathering above.
Object::Kind entryKind(const QString& text)
{
    static const QRegularExpression space(QStringLiteral("\\s+"));
    return text.split(space, Qt::SkipEmptyParts).size() <= 150 ? Object::Kind::Fragment : Object::Kind::Gathering;
}

// "Chapter · Scene", and how many more scenes it crosses.
QString placeOf(const QVariantMap& provenance)
{
    QStringList parts{provenance.value(QStringLiteral("chapterTitle")).toString(), provenance.value(QStringLiteral("sceneTitle")).toString()};
    parts.removeAll(QString());
    QString s = parts.join(QStringLiteral(" · "));
    const QVariantList spans = provenance.value(QStringLiteral("scenes")).toList();
    // Only the scenes with text in it: a whole scene's cut also names the untouched one beside it, at length 0.
    const auto more = std::ranges::count_if(spans, [](const QVariant& v) { return v.toMap().value(QStringLiteral("length")).toLongLong() > 0; }) - 1;
    if (!s.isEmpty() && more > 0) { s += more == 1 ? TrunkSurface::tr(" and 1 more scene") : TrunkSurface::tr(" and %1 more scenes").arg(more); }
    return s;
}

// Its text's first line, without a heading's — what tells two passages from one place apart.
QString openingOf(const QString& text)
{
    for (const QString& line : text.split(u'\n')) {
        const QString t = line.trimmed();
        if (!t.isEmpty() && !t.startsWith(u'#')) { return t; }
    }
    return {};
}

QFont sized(QFont f, double px, QFont::Weight weight = QFont::Normal)
{
    f.setPixelSize(int(std::lround(px)));
    f.setWeight(weight);
    return f;
}

// ---- AT-SPI: each object a child of the surface ------------------------------------------------------------------------

class TrunkObjectAccessible : public QAccessibleInterface, public QAccessibleActionInterface
{
public:
    TrunkObjectAccessible(TrunkSurface* s, QString id) : surface_(s), id_(std::move(id)) {}

    bool isValid() const override { return surface_ && index() >= 0; }
    QObject* object() const override { return nullptr; }
    QWindow* window() const override { return surface_ ? surface_->window()->windowHandle() : nullptr; }
    QAccessibleInterface* parent() const override { return QAccessible::queryAccessibleInterface(surface_.data()); }
    QAccessibleInterface* child(int) const override { return nullptr; }
    QAccessibleInterface* childAt(int, int) const override { return nullptr; }
    int childCount() const override { return 0; }
    int indexOfChild(const QAccessibleInterface*) const override { return -1; }
    QString text(QAccessible::Text t) const override
    {
        const int i = index();
        if (i < 0) { return {}; }
        const Object& o = surface_->objects().at(i);
        if (t == QAccessible::Name) { return surface_->nameOf(o); }
        if (t == QAccessible::Description) {
            const QString why = surface_->reasonFor(o);
            return why.isEmpty() ? QString() : TrunkSurface::tr("Not available. %1").arg(why);
        }
        return {};
    }
    void setText(QAccessible::Text, const QString&) override {}
    QRect rect() const override
    {
        const int i = index();
        if (i < 0) { return {}; }
        const QRect r = surface_->rectOf(surface_->objects().at(i)).toAlignedRect();
        return {surface_->mapToGlobal(r.topLeft()), r.size()};
    }
    QAccessible::Role role() const override { return QAccessible::Button; }
    QAccessible::State state() const override
    {
        QAccessible::State s;
        s.focusable = s.selectable = true;
        s.selected = surface_ && surface_->selectedID() == id_;
        s.focused = s.selected && surface_->hasFocus();
        s.offscreen = surface_ && !surface_->rect().intersects(QRect(surface_->mapFromGlobal(rect().topLeft()), rect().size()));
        return s;
    }
    void* interface_cast(QAccessible::InterfaceType t) override
    {
        return t == QAccessible::ActionInterface ? static_cast<QAccessibleActionInterface*>(this) : nullptr;
    }
    QStringList actionNames() const override { return {pressAction(), showMenuAction()}; }
    void doAction(const QString& name) override
    {
        if (!isValid()) { return; }
        surface_->select(id_);
        if (name == showMenuAction()) { surface_->showMenuFor(id_, rect().center()); }
    }
    QStringList keyBindingsForAction(const QString&) const override { return {}; }

    int index() const
    {
        if (!surface_) { return -1; }
        const QList<Object>& os = surface_->objects();
        const auto it = std::ranges::find(os, id_, &Object::id);
        return it == os.end() ? -1 : int(it - os.begin());
    }

private:
    QPointer<TrunkSurface> surface_;
    QString id_;
};

class TrunkSurfaceAccessible : public QAccessibleWidget
{
public:
    explicit TrunkSurfaceAccessible(TrunkSurface* s) : QAccessibleWidget(s, QAccessible::Client, TrunkSurface::tr("The Trunk")) {}
    ~TrunkSurfaceAccessible() override
    {
        for (const QAccessible::Id id : std::as_const(children_)) { QAccessible::deleteAccessibleInterface(id); }
    }
    TrunkSurface* surface() const { return static_cast<TrunkSurface*>(widget()); }
    int childCount() const override { return int(surface()->objects().size()); }
    QAccessibleInterface* child(int i) const override { return i >= 0 && i < childCount() ? object(surface()->objects().at(i).id) : nullptr; }
    int indexOfChild(const QAccessibleInterface* c) const override
    {
        const auto* o = dynamic_cast<const TrunkObjectAccessible*>(c);
        return o != nullptr ? o->index() : -1;
    }
    QAccessibleInterface* childAt(int x, int y) const override
    {
        const QString id = surface()->objectAt(surface()->mapFromGlobal(QPoint(x, y)));
        return id.isEmpty() ? nullptr : object(id);
    }
    QAccessibleInterface* focusChild() const override
    {
        const QString id = surface()->selectedID();
        return id.isEmpty() || !surface()->hasFocus() ? nullptr : object(id);
    }
    QAccessibleInterface* object(const QString& id) const
    {
        if (!children_.contains(id)) {
            children_.insert(id, QAccessible::registerAccessibleInterface(new TrunkObjectAccessible(surface(), id)));
        }
        return QAccessible::accessibleInterface(children_.value(id));
    }

private:
    mutable QHash<QString, QAccessible::Id> children_;
};

QAccessibleInterface* trunkFactory(const QString& className, QObject* object)
{
    if (className == QLatin1String("TrunkSurface") && object != nullptr && object->isWidgetType()) {
        return new TrunkSurfaceAccessible(static_cast<TrunkSurface*>(object));
    }
    return nullptr;
}

} // namespace

// Text from the box's top left, wrapped to at most `maxLines`, the last one elided. Returns its height.
double TrunkSurface::drawText(QPainter* g, const QString& text, const QFont& font, const QColor& colour, const QRectF& box, int maxLines)
{
    // What fits is a few hundred characters; a whole chapter would be shaped each frame.
    QTextLayout layout(text.left(2000).replace(u'\n', QChar::LineSeparator), font);
    layout.beginLayout();
    const QFontMetricsF fm(font);
    double y = 0;
    for (int i = 0; i < maxLines && y + fm.height() <= box.height() + 0.5; ++i) {
        QTextLine line = layout.createLine();
        if (!line.isValid()) { break; }
        line.setLineWidth(box.width());
        const bool last = i + 1 == maxLines || y + fm.height() * 2 > box.height() + 0.5;
        if (g != nullptr) {
            g->setPen(colour);
            const QPointF at = box.topLeft() + QPointF(0, y);
            if (last && line.textStart() + line.textLength() < layout.text().size()) {
                g->setFont(font);
                g->drawText(at + QPointF(0, fm.ascent()), fm.elidedText(layout.text().mid(line.textStart()).replace(QChar::LineSeparator, u' '),
                                                                        Qt::ElideRight, box.width()));
            } else {
                line.draw(g, at);
            }
        }
        y += fm.height();
    }
    layout.endLayout();
    return y;
}

QString TrunkSurface::day(const QString& iso)
{
    const QDateTime t = QDateTime::fromString(iso, Qt::ISODateWithMs);
    return t.isValid() ? QLocale().toString(t.toLocalTime().date(), QLocale::ShortFormat) : QString();
}

Object TrunkSurface::passage(const QString& id, const QString& text, const QVariantMap& from)
{
    const Object::Kind kind = entryKind(text);
    return {id, kind, from.value(QStringLiteral("workTitle")).toString(), {}, text, placeOf(from), {}, QRectF(QPointF(), passageSize(kind)), from};
}

QSizeF TrunkSurface::passageSize(Object::Kind kind) { return kind == Object::Kind::Gathering ? QSizeF(220, 260) : QSizeF(200, 130); }

TrunkSurface::TrunkSurface(QString appSupportRoot, KeepModel* keep, QWidget* parent)
    : QWidget(parent), root_(std::move(appSupportRoot)), keep_(keep), layer_(new TrunkGroundLayer(keep, this))
{
    static const bool installed = [] { QAccessible::installFactory(trunkFactory); return true; }();
    (void)installed;
    setFocusPolicy(Qt::StrongFocus);
    setAccessibleName(tr("The Trunk"));
    const QVariantMap c = keep_->preference(kCameraKey).toMap();
    if (!c.isEmpty()) {
        camera_ = {std::clamp(c.value(QStringLiteral("zoom")).toDouble(), kMinZoom, kMaxZoom), c.value(QStringLiteral("x")).toDouble(),
                   c.value(QStringLiteral("y")).toDouble()};
    }
    cameraSave_.setSingleShot(true);
    cameraSave_.setInterval(kCameraSaveMs);
    connect(&cameraSave_, &QTimer::timeout, this, &TrunkSurface::saveCamera);
    buildSearch();
    connect(keep_, &KeepModel::changed, this, &TrunkSurface::arrange);   // a work set aside or resumed, its Folio, a setting
}

void TrunkSurface::load()
{
    begin_ = true;
    readEntries();
}

void TrunkSurface::readEntries()
{
    if (loading_) { again_ = true; return; }
    loading_ = true;
    const auto finished = [this] {
        loading_ = false;
        if (again_) { again_ = false; readEntries(); }
    };
    AsyncCall::run<QVariantMap>(this, [root = root_] {
        ScriviBridge b;
        return b.trunkList(root);
    }, [this, finished](QVariantMap r) {
        if (!r.contains(QStringLiteral("entries"))) {
            emit errorRaised(tr("The Trunk could not be read: %1").arg(r.value(QStringLiteral("errorMessage")).toString()));
            finished();
            return;
        }
        entries_.clear();
        for (const QVariant& v : r.value(QStringLiteral("entries")).toList()) {
            const QVariantMap e = v.toMap(), from = e.value(QStringLiteral("provenance")).toMap();
            Object o = passage(e.value(QStringLiteral("entryID")).toString(), e.value(QStringLiteral("text")).toString(), from);
            o.date = e.value(QStringLiteral("createdAt")).toString();
            o.mode = e.value(QStringLiteral("mode")).toString();
            entries_.append(o);
        }
        loaded_ = true;
        arrange();
        if (!begin_) { readWords(); }   // a passage just retained; `begin_` reads them all itself
        emit loaded();
        finished();
    }, [this, finished] {
        emit errorRaised(tr("The Trunk could not be read in time."));
        finished();
    }, AsyncCall::kDefaultTimeoutMs);
}

void TrunkSurface::arrange()
{
    if (begin_ && loaded_ && keep_->isLoaded() && isVisible()) {   // the works are the Keep's: nothing to search before it is read
        begin_ = false;
        neededKey_.clear();
        if (!field_->text().trimmed().isEmpty()) { search(); }   // again each time: a work may have been written in meanwhile
        readWords();
    }
    QList<Object> next;
    for (const KeepModel::Work& w : keep_->setAsideWorks()) {
        next.append({w.id, Object::Kind::Folio, titleOf(w.id), w.setAsideAt, {}, {}, {}, QRectF(QPointF(), keep_->size(w)), {}});
        next.last().folder = keep_->folderOf(w);
    }
    for (Object e : std::as_const(entries_)) {
        if (e.mode == QLatin1String("retained")) {
            e.text = words_.value(e.id);
            e.kind = entryKind(e.text);
        }
        e.frame = QRectF(QPointF(), passageSize(e.kind));
        next.append(e);
    }
    std::ranges::sort(next, [](const Object& a, const Object& b) { return a.date != b.date ? a.date > b.date : a.id < b.id; });
    held_.clear();
    for (const Object& o : std::as_const(next)) { held_.append(o.id); }
    if (loaded_ && !begin_ && isVisible()) {   // hidden, it reads no work; `load` asks when it is next seen
        readProfiles();
        for (const Object& o : std::as_const(next)) {
            if (!tied_.contains(o.id)) { tied_.insert(o.id, worldObjects(o)); }
        }
    }
    resting_ = next;
    discover();
    next = isQuerying() ? foundIn(next) : ordered(next);
    double x = 0, y = 0, row = 0;
    for (Object& o : next) {
        if (x > 0 && x + o.frame.width() > kRowWidth) { x = 0; y += row + kGap; row = 0; }
        o.frame.moveTo(x, y);
        x += o.frame.width() + kGap;
        row = std::max(row, o.frame.height());
    }
    objects_ = next;
    if (!selected_.isEmpty() && find(selected_) == nullptr) { selected_.clear(); }
    updatePanel();
    showStatus();
    update();
    updateGround();
    emit arrangedAgain();
}

const Object* TrunkSurface::find(const QString& id) const
{
    const auto it = std::ranges::find(objects_, id, &Object::id);
    return it == objects_.end() ? nullptr : &*it;
}

QString TrunkSurface::reasonFor(const Object& o) const
{
    if (o.kind != Object::Kind::Folio && o.kind != Object::Kind::Found) { return {}; }
    const KeepModel::Card c = keep_->card(o.id);
    return c.state == KeepModel::CardState::Unavailable ? c.reason : QString();
}

QString TrunkSurface::nameOf(const Object& o) const
{
    if (o.kind == Object::Kind::Folio) { return tr("%1, set aside").arg(called(o.title, o.folder)); }
    if (o.kind == Object::Kind::Found) { return o.occurrences == 1 ? tr("%1, 1 passage").arg(called(o.title, o.folder)) : tr("%1, %2 passages").arg(called(o.title, o.folder)).arg(o.occurrences); }
    return passageName(o);
}

QString TrunkSurface::passageName(const Object& o)
{
    return (o.kind == Object::Kind::Gathering ? tr("A gathering from %1") : tr("A fragment from %1")).arg(o.title)
           + (o.place.isEmpty() ? QString() : QStringLiteral(", ") + o.place) + QStringLiteral(": ") + openingOf(o.text);
}

// ---- The camera ----------------------------------------------------------------------------------------------------------

// A logical point p is drawn at p × zoom + origin.
QPointF TrunkSurface::origin() const { return view().center() - QPointF(camera_.x, camera_.y) * camera_.zoom; }

QRectF TrunkSurface::rectOf(const Object& o) const
{
    return {origin() + o.frame.topLeft() * camera_.zoom, o.frame.size() * camera_.zoom};
}

TrunkSurface::Detail TrunkSurface::detailOf(const Object& o) const { return detailAt(o.frame.width() * camera_.zoom); }

TrunkSurface::Detail TrunkSurface::detailAt(double w)
{
    return w < 90 ? Detail::Mark : w < 220 ? Detail::Title : Detail::Full;
}

QString TrunkSurface::objectAt(const QPointF& p) const
{
    const auto it = std::ranges::find_if(objects_, [&](const Object& o) { return rectOf(o).contains(p); });   // they never overlap
    return it == objects_.end() ? QString() : it->id;
}

void TrunkSurface::setCamera(Camera c)
{
    c.zoom = std::clamp(c.zoom, kMinZoom, kMaxZoom);
    camera_ = c;
    cameraSave_.start();
    update();
}

void TrunkSurface::saveCamera()
{
    cameraSave_.stop();
    const Camera c = restingCamera_.value_or(camera_);   // a search's own is not one to come back to
    keep_->setPreference(kCameraKey, QVariantMap{{QStringLiteral("zoom"), c.zoom}, {QStringLiteral("x"), c.x}, {QStringLiteral("y"), c.y}});
}

void TrunkSurface::zoomBy(double factor, std::optional<QPointF> about)
{
    const QPointF centre = view().center(), from = about.value_or(centre) - centre;
    const double z = std::clamp(camera_.zoom * factor, kMinZoom, kMaxZoom);
    const QPointF at = QPointF(camera_.x, camera_.y) + from / camera_.zoom - from / z;
    setCamera({z, at.x(), at.y()});
}

void TrunkSurface::pan(QPointF pixels)
{
    setCamera({camera_.zoom, camera_.x - pixels.x() / camera_.zoom, camera_.y - pixels.y() / camera_.zoom});
}

void TrunkSurface::fitAll()
{
    if (objects_.isEmpty()) { setCamera({}); return; }
    QRectF box;
    for (const Object& o : std::as_const(objects_)) { box |= o.frame; }
    box.adjust(-40, -40, 40, 40);
    const QSizeF room = view().size();
    setCamera({std::min(room.width() / box.width(), room.height() / box.height()), box.center().x(), box.center().y()});
}

void TrunkSurface::focusSelection()
{
    const Object* o = find(selected_);
    if (o == nullptr) { return; }
    const QSizeF room = view().size();
    setCamera({0.6 * std::min(room.width() / o->frame.width(), room.height() / o->frame.height()), o->frame.center().x(), o->frame.center().y()});
}

void TrunkSurface::actualSize() { setCamera({1, camera_.x, camera_.y}); }

void TrunkSurface::select(const QString& id)
{
    setSelected(id);
    if (const Object* o = find(id)) {   // into view, moving no further than it must
        constexpr double kMargin = 16;
        const QRectF r = rectOf(*o).adjusted(-kMargin, -kMargin, kMargin, kMargin);
        const QRectF v = view();
        const auto shift = [](double lo, double hi, double from, double to) {
            if (hi - lo > to - from) { return (from + to - lo - hi) / 2; }   // larger than the view: its middle
            return lo < from ? from - lo : hi > to ? to - hi : 0.0;
        };
        const QPointF by(shift(r.left(), r.right(), v.left(), v.right()), shift(r.top(), r.bottom(), v.top(), v.bottom()));
        if (!by.isNull()) { pan(by); }
    }
    update();
    announceFocus();
}

// ---- Drawing -------------------------------------------------------------------------------------------------------------

void TrunkSurface::paintEvent(QPaintEvent*)
{
    QPainter g(this);
    g.setRenderHint(QPainter::Antialiasing);
    layer_->paint(g);   // the surface's own size, whatever the camera: it stays while the objects move (AC5)
    if (objects_.isEmpty() && loaded_) {
        QColor quiet = palette().color(QPalette::WindowText);
        quiet.setAlphaF(0.6f);
        g.setPen(quiet);
        const QString none = !isQuerying() ? (held_.isEmpty() ? tr("Nothing rests in the Trunk yet.") : tr("Nothing here is tied to all of that."))
                             : isSearching() ? QString() : tr("Nothing matches.");
        if (!isQuerying() && !held_.isEmpty() && !settled()) { return; }   // not known yet
        g.drawText(view(), Qt::AlignCenter, none);
        return;
    }
    for (const Object& o : std::as_const(objects_)) {
        const QRectF r = rectOf(o);
        if (!r.adjusted(-40, -40, 40, 40).intersects(rect())) { continue; }   // a suggestion's ghost stands a little outside
        const bool selected = o.id == selected_;
        if (o.kind == Object::Kind::Folio || o.kind == Object::Kind::Found) {
            const bool found = o.kind == Object::Kind::Found;
            KeepModel::Work w = keep_->work(o.id);
            if (found) { w.scale = 1; }   // its size says how much was found, not how large it lies on the Keep
            const double k = camera_.zoom * (found ? o.growth : 1);
            QVariantList looks = KeepSurface::folioLooks(*keep_, w, k, selected, palette());
            const auto draw = [&](QPainter& p) {
                KeepSurface::paintFolio(p, *keep_, w, r, k, selected, palette());
                paintLabel(p, o, r);
            };
            if (looks.isEmpty()) { draw(g); continue; }
            looks << int(o.kind) << o.title << o.folder << o.date << o.occurrences << (found ? placeNow(o.id) : QString()) << r.size() << font().toString();
            pictures_.paint(g, o.id, std::move(looks), KeepSurface::folioExtent(w, r, k), draw);
        } else {
            const bool unread = o.text.isEmpty() && words_.contains(o.id);
            pictures_.paint(g, o.id, passageLooks(o, r, selected, unread, font(), palette()), r.adjusted(-3, -3, 3, 3),
                            [&](QPainter& p) { paintPassage(p, o, r, selected, unread, font(), palette()); });
        }
    }
    pictures_.sweep();
}

// A Folio's name at its foot; closer, when it came — or why it cannot be read.
void TrunkSurface::paintLabel(QPainter& g, const Object& o, const QRectF& r) const
{
    const Detail d = detailOf(o);
    if (d == Detail::Mark) { return; }
    const QString why = reasonFor(o), when = day(o.date);
    const bool found = o.kind == Object::Kind::Found;
    const QString count = o.occurrences == 1 ? tr("1 passage") : tr("%1 passages").arg(o.occurrences);
    const QString second = found ? (d == Detail::Full ? count + QStringLiteral(" · ") + placeNow(o.id) : count) : d != Detail::Full ? QString() : !why.isEmpty() ? tr("Not available. %1").arg(why)
                         : when.isEmpty() ? QString() : tr("Set aside %1").arg(when);
    paintFoot(g, o.title, second.isEmpty() ? o.folder : called(o.folder, second, QStringLiteral("\n")), r, o.frame.size(), font(), palette());
}

void TrunkSurface::paintFoot(QPainter& g, const QString& name, const QString& second, const QRectF& r, const QSizeF& s, const QFont& font, const QPalette& palette)
{
    const QFont title = sized(font, 13, QFont::DemiBold), small = sized(font, 11);
    g.save();
    g.translate(r.topLeft());
    g.scale(r.width() / s.width(), r.width() / s.width());
    const double width = s.width() - 28;
    const QRectF room(0, 0, width, 1000);
    const double h1 = drawText(nullptr, name, title, {}, room, 2), h2 = second.isEmpty() ? 0 : 2 + drawText(nullptr, second, small, {}, room, 3);
    const QRectF label(6, s.height() - 6 - (h1 + h2 + 16), s.width() - 12, h1 + h2 + 16);
    QColor back = palette.color(QPalette::Window);
    back.setAlphaF(0.86f);
    g.setPen(Qt::NoPen);
    g.setBrush(back);
    g.drawRoundedRect(label, 6, 6);
    const QColor ink = palette.color(QPalette::WindowText);
    drawText(&g, name, title, ink, {label.x() + 8, label.y() + 8, width, h1 + 1}, 2);
    if (!second.isEmpty()) { drawText(&g, second, small, ink, {label.x() + 8, label.y() + 10 + h1, width, h2}, 3); }
    g.restore();
}

// A passage: where in its work, the work, and — by its size on screen — its opening, or when it came and its text.
QVariantList TrunkSurface::passageLooks(const Object& o, const QRectF& r, bool selected, bool unread, const QFont& font, const QPalette& palette, double foot)
{
    return {int(o.kind), o.title, o.date, o.text, o.place, o.mode, o.frame.size(), r.size(), selected, unread, font.toString(), palette.cacheKey(), foot};
}

void TrunkSurface::paintPassage(QPainter& g, const Object& o, const QRectF& r, bool selected, bool unread, const QFont& font, const QPalette& palette, double foot)
{
    const bool gathering = o.kind == Object::Kind::Gathering;
    g.save();
    g.translate(r.topLeft());
    g.scale(r.width() / o.frame.width(), r.width() / o.frame.width());
    const QRectF card(QPointF(), o.frame.size());
    const QColor ink = palette.color(QPalette::Text);
    QColor quiet = ink, edge = ink;
    quiet.setAlphaF(0.6f);
    edge.setAlphaF(0.45f);
    g.setPen(selected ? QPen(palette.color(QPalette::Highlight), 2.5) : QPen(edge, 1));
    g.setBrush(palette.color(QPalette::Base));
    g.drawRoundedRect(card, gathering ? 4 : 10, gathering ? 4 : 10);
    if (const Detail d = detailAt(r.width()); d != Detail::Mark) {
        QRectF box = card.adjusted(10, 10, -10, -10 - foot);
        const auto line = [&](const QString& text, const QFont& f, const QColor& c, int lines) {
            if (!text.isEmpty()) { box.setTop(box.top() + drawText(&g, text, f, c, box, lines) + 6); }
        };
        const QString work = o.title.isEmpty() ? tr("A passage") : o.title;
        line(o.place.isEmpty() ? work : o.place, sized(font, 11, QFont::DemiBold), ink, 2);
        if (!o.place.isEmpty()) { line(work, sized(font, 10), quiet, 1); }
        if (d == Detail::Full) {
            if (const QString when = day(o.date); !when.isEmpty()) {
                line((o.mode == QLatin1String("copy") ? tr("Copied %1") : o.mode == QLatin1String("retained") ? tr("Retained %1") : tr("Set aside %1")).arg(when),
                     sized(font, 10), quiet, 1);
            }
            line(unread ? tr("Its words could not be read from the work.") : o.text, sized(font, 12), unread ? quiet : ink, gathering ? 14 : 5);
        } else {
            line(openingOf(o.text), sized(font, 11), ink, 2);
        }
    }
    g.restore();
}

// ---- The Ground ------------------------------------------------------------------------------------------------------------

void TrunkSurface::updateGround()
{
    if (loaded_) { layer_->show(QStringLiteral("the Trunk"), held_); } else { layer_->refresh(); }   // what rests here, never what a search shows
}

void TrunkSurface::showEvent(QShowEvent* e)
{
    QWidget::showEvent(e);
    if (begin_) { arrange(); }
    updateGround();
}

void TrunkSurface::resizeEvent(QResizeEvent* e)
{
    QWidget::resizeEvent(e);
    placeOverlays();
}

void TrunkSurface::hideEvent(QHideEvent* e)
{
    QWidget::hideEvent(e);
    // Q4: another destination, or a project opened: what waits is dropped, and asked again when the Trunk is next seen.
    begin_ = begin_ || isSearching() || !reads_.isEmpty();
    dropSearch();
    reads_.clear();
    if (cameraSave_.isActive()) { saveCamera(); }
    updateGround();
}

// ---- Input (Q5) ------------------------------------------------------------------------------------------------------------

void TrunkSurface::mousePressEvent(QMouseEvent* e)
{
    setFocus(Qt::MouseFocusReason);
    const QString id = objectAt(e->position());
    if (id.isEmpty()) {
        if (e->button() == Qt::LeftButton) {
            pressAt_ = e->position();
            setSelected({});
            panFrom_ = camera_;
        } else {
            setSelected({});
        }
        update();
        return;
    }
    // Chosen where it lies: a click never moves the surface under the pointer.
    setSelected(id);
    update();
    announceFocus();
}

void TrunkSurface::mouseMoveEvent(QMouseEvent* e)
{
    if (!panFrom_ || !(e->buttons() & Qt::LeftButton)) { return; }
    camera_ = *panFrom_;
    pan(e->position() - pressAt_);
}

void TrunkSurface::mouseReleaseEvent(QMouseEvent*) { panFrom_.reset(); }

void TrunkSurface::mouseDoubleClickEvent(QMouseEvent* e)
{
    const Object* o = e->button() == Qt::LeftButton ? find(objectAt(e->position())) : nullptr;
    if (o == nullptr) { mousePressEvent(e); return; }
    if (o->kind != Object::Kind::Found) { look(o->id); }   // a found work's passages are already shown
}

void TrunkSurface::wheelEvent(QWheelEvent* e)
{
    e->accept();
    if (e->modifiers() & Qt::ControlModifier) {
        zoomBy(std::pow(KeepModel::kSizeStep, e->angleDelta().y() / 120.0), e->position());
        return;
    }
    QPointF by = e->pixelDelta().isNull() ? QPointF(e->angleDelta()) / 120.0 * kWheelNotch : QPointF(e->pixelDelta());
    if ((e->modifiers() & Qt::ShiftModifier) && by.x() == 0) { by = {by.y(), 0}; }
    pan(by);
}

bool TrunkSurface::event(QEvent* e)
{
    if (e->type() == QEvent::NativeGesture) {   // a pinch where Qt delivers one — never the only way
        auto* g = static_cast<QNativeGestureEvent*>(e);
        if (g->gestureType() == Qt::ZoomNativeGesture) {
            zoomBy(1 + g->value(), g->position());
            return true;
        }
    }
    return QWidget::event(e);
}

// Left and Right in reading order; Up and Down to the nearest in the row above or below.
void TrunkSurface::move(int key)
{
    if (objects_.isEmpty()) { return; }
    const Object* from = find(selected_);
    if (from == nullptr) { select(objects_.first().id); return; }
    const qsizetype i = from - objects_.constData();
    if (key == Qt::Key_Left || key == Qt::Key_Right) {
        select(objects_.at(std::clamp<qsizetype>(i + (key == Qt::Key_Right ? 1 : -1), 0, objects_.size() - 1)).id);
        return;
    }
    const Object* best = nullptr;
    const auto distance = [&](const Object& o) {   // whole rows first, then across
        return std::pair(std::abs(o.frame.top() - from->frame.top()), std::abs(o.frame.center().x() - from->frame.center().x()));
    };
    for (const Object& o : std::as_const(objects_)) {
        if (key == Qt::Key_Up ? o.frame.top() >= from->frame.top() : o.frame.top() <= from->frame.top()) { continue; }
        if (best == nullptr || distance(o) < distance(*best)) { best = &o; }
    }
    if (best != nullptr) { select(best->id); }
}

void TrunkSurface::keyPressEvent(QKeyEvent* e)
{
    const bool ctrl = e->modifiers() & Qt::ControlModifier;
    const QWidget* focus = QApplication::focusWidget();
    const bool typing = bar_->isAncestorOf(focus) || panel_->isAncestorOf(focus);
    switch (e->key()) {
    case Qt::Key_Left: case Qt::Key_Right: case Qt::Key_Up: case Qt::Key_Down:
        if (typing) { break; }   // the field's, or the passages', at their end
        move(e->key());
        return;
    case Qt::Key_Plus: case Qt::Key_Equal: if (ctrl) { zoomBy(KeepModel::kSizeStep); return; } break;
    case Qt::Key_Minus: if (ctrl) { zoomBy(1 / KeepModel::kSizeStep); return; } break;
    case Qt::Key_0: if (ctrl) { actualSize(); return; } break;
    case Qt::Key_F: if (ctrl) { focusSearch(); return; } break;
    case Qt::Key_Return: case Qt::Key_Enter:
        if (const Object* o = find(selected_); !typing && o != nullptr) {
            if (o->kind == Object::Kind::Found) { showPassages(o->id); } else { look(o->id); }
            return;
        }
        break;
    case Qt::Key_Escape:   // from the field, or the passages: neither takes it
        if (bar_->isAncestorOf(focus)) { clear(); return; }
        if (panel_->isAncestorOf(focus)) { setSelected({}); setFocus(); return; }
        break;
    case Qt::Key_F10:
        if (e->modifiers() & Qt::ShiftModifier) {   // the keyboard's menu key, as Qt's Key_Menu
            if (panel_->isAncestorOf(focus)) { emit passages_->customContextMenuRequested(QPoint(-1, -1)); return; }
            if (typing) { break; }
            QContextMenuEvent menu(QContextMenuEvent::Keyboard, QPoint(), mapToGlobal(rect().center()));
            contextMenuEvent(&menu);
            return;
        }
        break;
    default: break;
    }
    QWidget::keyPressEvent(e);
}

void TrunkSurface::focusInEvent(QFocusEvent* e)
{
    QWidget::focusInEvent(e);
    if (find(selected_) == nullptr && !objects_.isEmpty() && (e->reason() == Qt::TabFocusReason || e->reason() == Qt::BacktabFocusReason)) {
        select(objects_.first().id);
    }
    QTimer::singleShot(0, this, &TrunkSurface::announceFocus);   // after Qt's own focus event for the surface (KeepSurface says why)
}

void TrunkSurface::announceFocus()
{
    if (!hasFocus()) { return; }
    if (QAccessibleInterface* me = QAccessible::queryAccessibleInterface(this)) {
        if (QAccessibleInterface* child = me->focusChild()) {
            QAccessibleEvent ev(child, QAccessible::Focus);
            QAccessible::updateAccessibility(&ev);
        }
    }
}

// ---- Commands -------------------------------------------------------------------------------------------------------------

void TrunkSurface::contextMenuEvent(QContextMenuEvent* e)
{
    const bool mouse = e->reason() == QContextMenuEvent::Mouse;
    const QString id = mouse ? objectAt(e->pos()) : selected_;
    if (const Object* o = find(id)) {
        showMenuFor(id, mouse ? e->globalPos() : mapToGlobal(rectOf(*o).center().toPoint()));
    } else {
        emit surfaceMenuRequested(e->globalPos());
    }
}

void TrunkSurface::showMenuFor(const QString& id, const QPoint& at)
{
    QMenu menu(this);
    addCommands(&menu, id);
    menu.exec(at);
}

void TrunkSurface::addCommands(QMenu* menu, const QString& id)
{
    const Object* o = find(id);
    if (o == nullptr) { return; }
    menu->addAction(o->title.isEmpty() ? tr("A passage") : called(o->title, o->folder, QStringLiteral(" — ")))->setEnabled(false);
    const auto related = [&] { menu->addAction(tr("Discover Related Material…"), this, [this, id] { showRelated(id); }); };
    if (o->kind == Object::Kind::Found) {
        menu->addAction(tr("Show Passages"), this, [this, id] { showPassages(id); });
    } else if (o->kind == Object::Kind::Folio) {
        menu->addAction(tr("Resume Production"), this, [this, id] { resumeWork(id); });
        menu->addAction(tr("Look Back Through the Spyglass"), this, [this, id] { look(id); });
        related();
        addToMosaicMenu(menu, [this, id](const QString& mosaic) {
            const KeepModel::Work w = keep_->work(id);
            mosaics_->add({{QStringLiteral("kind"), QStringLiteral("work")}, {QStringLiteral("projectID"), w.projectID}, {QStringLiteral("version"), w.version}, {QStringLiteral("title"), titleOf(id)}}, mosaic,
                          [this](const MosaicModel::Head& h) { emit addedToMosaic(h.id, MosaicModel::nameOf(h)); });
        });
    } else {
        menu->addAction(tr("See It in the Spyglass"), this, [this, id] { look(id); });
        related();
        addToMosaicMenu(menu, [this, id](const QString& mosaic) {
            const Object* o = find(id);
            if (o == nullptr) { return; }
            const auto added = [this](const MosaicModel::Head& h) { emit addedToMosaic(h.id, MosaicModel::nameOf(h)); };
            // A retained one keeps no words of its own, and its card shows more than it: they are read again.
            if (o->mode == QLatin1String("retained")) { mosaics_->addPassage(o->from, mosaic, added); }
            else { mosaics_->add(MosaicModel::passageTile(o->text, o->from), mosaic, added); }
        });
        menu->addAction(tr("Remove from the Trunk"), this, [this, id] { removeEntry(id); });   // it waits in the Trunk World's `removed/`
    }
}

// SP-314 Q10: one version of a work in the Keep at a time.
void TrunkSurface::resumeWork(const QString& id)
{
    const KeepModel::Work w = keep_->work(id), kept = keep_->versionsOf(w.projectID).value(0);
    if (kept.id.isEmpty() || !kept.setAsideAt.isEmpty()) { keep_->resume(id); return; }
    QMessageBox box(QMessageBox::Question, tr("Another version is in the Keep"),
                    tr("Another version of this work is %1, at %2. Set it aside in the Trunk and resume “%3” in its place?")
                        .arg(keep_->shelf().contains(kept.id) ? tr("on the Shelf") : tr("in the Keep"), kept.lastPath, QFileInfo(w.lastPath).fileName()),
                    QMessageBox::Cancel, window());
    box.setObjectName(QStringLiteral("resumeQuestion"));
    QPushButton* change = box.addButton(tr("Set the Other Aside"), QMessageBox::AcceptRole);
    box.setDefaultButton(QMessageBox::Cancel);
    box.exec();
    if (box.clickedButton() == change) { keep_->resumeInstead(id); }
}

void TrunkSurface::addToMosaicMenu(QMenu* menu, const std::function<void(const QString&)>& chosen)
{
    if (mosaics_ != nullptr) { mosaics_->fillMenu(menu->addMenu(tr("Add to Mosaic")), chosen); }
}

void TrunkSurface::addDestinationCommands(QMenu* menu)
{
    menu->addAction(tr("Search Everything…"), QKeySequence(Qt::CTRL | Qt::Key_F), this, &TrunkSurface::focusSearch);
    menu->addAction(tr("Cancel the Search"), this, &TrunkSurface::cancelSearch)->setEnabled(isSearching());
    menu->addAction(tr("Clear Search"), this, &TrunkSurface::clear)->setEnabled(!clear_->isHidden());
    menu->addAction(tr("World Criteria…"), this, &TrunkSurface::showCriteria);
    QMenu* organize = menu->addMenu(tr("Organization"));
    for (const auto& [o, name] : {std::pair{Organization::Discovery, tr("Discovery")}, std::pair{Organization::Chronological, tr("Chronological")},
                                  std::pair{Organization::Origin, tr("Literary Origin")}}) {
        QAction* a = organize->addAction(name, this, [this, o = o] { setOrganization(o); });
        a->setCheckable(true);
        a->setChecked(organization_ == o);
    }
    menu->addAction(tr("Recompose…"), this, &TrunkSurface::recompose)->setEnabled(canRecompose());
    menu->addAction(tr("Show All"), this, [this] { showRelated({}); })->setEnabled(!related_.isEmpty());
    menu->addSeparator();
    menu->addAction(tr("Fit All"), this, &TrunkSurface::fitAll)->setEnabled(!objects_.isEmpty());
    menu->addAction(tr("Focus Selection"), this, &TrunkSurface::focusSelection)->setEnabled(find(selected_) != nullptr);
    menu->addAction(tr("Actual Size"), QKeySequence(Qt::CTRL | Qt::Key_0), this, &TrunkSurface::actualSize);
    menu->addAction(tr("Zoom In"), QKeySequence(Qt::CTRL | Qt::Key_Plus), this, [this] { zoomBy(KeepModel::kSizeStep); });
    menu->addAction(tr("Zoom Out"), QKeySequence(Qt::CTRL | Qt::Key_Minus), this, [this] { zoomBy(1 / KeepModel::kSizeStep); });
    auto* chosen = new QMenu(menu);
    addCommands(chosen, selected_);
    FixedMenu::add(menu, chosen, {QStringLiteral("-"), tr("Resume Production"), tr("Look Back Through the Spyglass"), tr("See It in the Spyglass"),
                                  tr("Discover Related Material…"), tr("Show Passages"), u'>' + tr("Add to Mosaic"), tr("Remove from the Trunk")});
}

void TrunkSurface::removeEntry(const QString& entryID)
{
    AsyncCall::run<QVariantMap>(this, [root = root_, entryID] {
        ScriviBridge b;
        return b.trunkRemove(root, entryID);
    }, [this](QVariantMap r) {
        if (r.contains(QStringLiteral("errorMessage"))) {
            emit errorRaised(tr("The entry could not be removed: %1").arg(r.value(QStringLiteral("errorMessage")).toString()));
        }
        readEntries();
    }, [this] { readEntries(); }, AsyncCall::kDefaultTimeoutMs);
}
