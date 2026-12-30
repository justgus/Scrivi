#include "ArcadeSurface.hpp"

#include "AsyncCall.hpp"
#include "GlyphIcon.hpp"
#include "ArcadeSky.hpp"
#include "HallGround.hpp"
#include "Inscription.hpp"
#include "KeepArtwork.hpp"
#include "KeepModel.hpp"
#include "ScriviBridge.hpp"

#include <QAccessible>
#include <QAccessibleWidget>
#include <QContextMenuEvent>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileInfo>
#include <QImageReader>
#include <QMenu>
#include <QMimeData>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QScrollBar>
#include <QUrl>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>

namespace {

// The Mac's `ArchMetrics` (TU-20): the arches' measures for a spacing.
struct Metrics {
    double coverHeight = 120, gap = 32;
    static constexpr double pier = 12, inset = 10, plate = 30, coverGap = 8, subtitle = 14;
    double available = 1e9;
    Metrics(const QString& spacing, double avail) : available(avail)
    {
        if (spacing == QLatin1String("compact")) { coverHeight = 100; gap = 18; }
        else if (spacing == QLatin1String("spacious")) { coverHeight = 140; gap = 52; }
    }
    // Past this inner width the covers overlap; never wider than the surface allows (SP-269 Q5).
    [[nodiscard]] double maxInner() const
    {
        return std::max(coverHeight * 0.66, std::min(coverHeight * 3.2, available - 2 * (pier + inset)));
    }
};

constexpr double kPadding = 24, kTop = 56;   // clear of the destination menu
constexpr int kCoverPixels = 720;                          // the Mac's coverPixels: one decode for every place it is drawn

QString join(const QStringList& names)
{
    if (names.size() <= 1) { return names.value(0); }
    return QStringList(names.mid(0, names.size() - 1)).join(QStringLiteral(", ")) + ArcadeSurface::tr(" and ") + names.last();
}

// ---- AT-SPI: each cover, and each Collection's plate, a child of the surface (Q5, Q8) ------------------------------------

QList<ArcadeSurface::Occurrence> accessibleItems(const ArcadeSurface* s)
{
    QList<ArcadeSurface::Occurrence> out;
    for (const ArcadeSurface::Arch& a : s->arches()) {
        if (a.collection) { out.append({a.id, QString()}); }
        for (const QString& m : a.members) {   // SP-286 Q4: a carousel's covers behind its front are not heard; its front is
            if (!s->work(m).isEmpty() && !s->isBack({a.id, m})) { out.append({a.id, m}); }
        }
    }
    return out;
}

class ItemAccessible : public QAccessibleInterface, public QAccessibleActionInterface
{
public:
    ItemAccessible(ArcadeSurface* s, ArcadeSurface::Occurrence o) : surface_(s), o_(std::move(o)) {}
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
        if (!surface_) { return {}; }
        if (t == QAccessible::Name) { return surface_->nameOf(o_); }
        if (t == QAccessible::Value) {   // SP-286 Q4: a carousel's front says where it is in the Group
            const GroupPresenter* g = carousel();
            return g != nullptr ? ArcadeSurface::tr("%1 of %2").arg(g->frontIndex() + 1).arg(g->ids().size()) : QString();
        }
        return {};
    }
    void setText(QAccessible::Text, const QString&) override {}
    QRect rect() const override
    {
        if (!surface_) { return {}; }
        const QRect r = (o_.work.isEmpty() ? surface_->plateOf(o_.arch) : surface_->rectOf(o_)).toAlignedRect();
        return QRect(surface_->mapToGlobal(r.topLeft()), r.size());
    }
    QAccessible::Role role() const override { return QAccessible::Button; }
    QAccessible::State state() const override
    {
        QAccessible::State st;
        st.focusable = st.selectable = true;
        const bool selected = surface_ && surface_->selection().contains(o_);
        st.selected = selected;
        st.focused = selected && surface_->hasFocus() && surface_->selection().last() == o_;
        return st;
    }
    void* interface_cast(QAccessible::InterfaceType t) override
    {
        return t == QAccessible::ActionInterface ? static_cast<QAccessibleActionInterface*>(this) : nullptr;
    }
    QStringList actionNames() const override
    {
        QStringList names{pressAction(), showMenuAction()};
        if (carousel() != nullptr) { names << increaseAction() << decreaseAction(); }   // turning, as VoiceOver's adjustable
        return names;
    }
    void doAction(const QString& name) override
    {
        if (!surface_) { return; }
        if (GroupPresenter* g = carousel(); g != nullptr && (name == increaseAction() || name == decreaseAction())) {
            surface_->select({o_.arch, g->turnBy(name == increaseAction() ? 1 : -1)});
            return;
        }
        surface_->select(o_);
        if (name == showMenuAction()) { surface_->showMenuFor(o_, rect().center()); }
    }
    QStringList keyBindingsForAction(const QString&) const override { return {}; }
    int index() const { return surface_ ? int(accessibleItems(surface_).indexOf(o_)) : -1; }
    const ArcadeSurface::Occurrence& occurrence() const { return o_; }
    GroupPresenter* carousel() const   // this cover's carousel, if it is one and this is its front
    {
        GroupPresenter* g = surface_ && !o_.work.isEmpty() ? surface_->presenter(o_.arch) : nullptr;
        return g != nullptr && g->isCarousel() && g->front() == o_.work ? g : nullptr;
    }

private:
    QPointer<ArcadeSurface> surface_;
    ArcadeSurface::Occurrence o_;
};

// SP-291 Q8: the sky, one element named by the core's description ("Morning. The Sun low in the east. …").
class SkyAccessible : public QAccessibleInterface
{
public:
    explicit SkyAccessible(ArcadeSurface* s) : surface_(s) {}
    bool isValid() const override { return surface_ && !surface_->ground()->skyDescription().isEmpty(); }
    QObject* object() const override { return nullptr; }
    QWindow* window() const override { return surface_ ? surface_->window()->windowHandle() : nullptr; }
    QAccessibleInterface* parent() const override { return QAccessible::queryAccessibleInterface(surface_.data()); }
    QAccessibleInterface* child(int) const override { return nullptr; }
    QAccessibleInterface* childAt(int, int) const override { return nullptr; }
    int childCount() const override { return 0; }
    int indexOfChild(const QAccessibleInterface*) const override { return -1; }
    QString text(QAccessible::Text t) const override
    {
        return surface_ && t == QAccessible::Name ? surface_->ground()->skyDescription() : QString();
    }
    void setText(QAccessible::Text, const QString&) override {}
    QRect rect() const override { return surface_ ? QRect(surface_->mapToGlobal(QPoint()), surface_->size()) : QRect(); }
    QAccessible::Role role() const override { return QAccessible::Graphic; }
    QAccessible::State state() const override { return {}; }

private:
    QPointer<ArcadeSurface> surface_;
};

class SurfaceAccessible : public QAccessibleWidget
{
public:
    explicit SurfaceAccessible(ArcadeSurface* s) : QAccessibleWidget(s, QAccessible::Client, ArcadeSurface::tr("The Arcade")) {}
    ~SurfaceAccessible() override
    {
        for (const QAccessible::Id id : std::as_const(children_)) { QAccessible::deleteAccessibleInterface(id); }
        if (sky_ != 0) { QAccessible::deleteAccessibleInterface(sky_); }
    }
    ArcadeSurface* surface() const { return static_cast<ArcadeSurface*>(widget()); }
    // The covers and plates, then the sky last (the Mac's sky sits behind the arches).
    bool hasSky() const { return !surface()->ground()->skyDescription().isEmpty(); }
    int childCount() const override { return int(accessibleItems(surface()).size()) + (hasSky() ? 1 : 0); }
    QAccessibleInterface* child(int i) const override
    {
        const QList<ArcadeSurface::Occurrence> items = accessibleItems(surface());
        if (i == items.size() && hasSky()) {
            if (sky_ == 0) { sky_ = QAccessible::registerAccessibleInterface(new SkyAccessible(surface())); }
            return QAccessible::accessibleInterface(sky_);
        }
        return i >= 0 && i < items.size() ? item(items.at(i)) : nullptr;
    }
    int indexOfChild(const QAccessibleInterface* c) const override
    {
        if (dynamic_cast<const SkyAccessible*>(c) != nullptr) { return hasSky() ? int(accessibleItems(surface()).size()) : -1; }
        const auto* it = dynamic_cast<const ItemAccessible*>(c);
        return it != nullptr ? it->index() : -1;
    }
    QAccessibleInterface* childAt(int x, int y) const override
    {
        const ArcadeSurface::Occurrence o = surface()->occurrenceAt(surface()->mapFromGlobal(QPoint(x, y)));
        return o.arch.isEmpty() ? nullptr : item(o);
    }
    QAccessibleInterface* focusChild() const override
    {
        const auto& sel = surface()->selection();
        return sel.isEmpty() || !surface()->hasFocus() ? nullptr : item(sel.last());
    }
    QAccessibleInterface* item(const ArcadeSurface::Occurrence& o) const
    {
        const QString key = o.arch + u'/' + o.work;
        if (!children_.contains(key)) { children_.insert(key, QAccessible::registerAccessibleInterface(new ItemAccessible(surface(), o))); }
        return QAccessible::accessibleInterface(children_.value(key));
    }

private:
    mutable QHash<QString, QAccessible::Id> children_;
    mutable QAccessible::Id sky_ = 0;
};

QAccessibleInterface* arcadeFactory(const QString& className, QObject* object)
{
    if (className == QLatin1String("ArcadeSurface") && object != nullptr && object->isWidgetType()) {
        return new SurfaceAccessible(static_cast<ArcadeSurface*>(object));
    }
    return nullptr;
}

} // namespace

ArcadeSurface::ArcadeSurface(QString appSupportRoot, QWidget* parent) : QWidget(parent), appSupportRoot_(std::move(appSupportRoot))
{
    static const bool installed = [] { QAccessible::installFactory(arcadeFactory); return true; }();
    (void)installed;
    setFocusPolicy(Qt::StrongFocus);
    setAccessibleName(tr("The Arcade"));
    setAcceptDrops(true);   // Q6: files and folders dropped are added
    scroll_ = new QScrollBar(Qt::Vertical, this);
    connect(scroll_, &QScrollBar::valueChanged, this, qOverload<>(&QWidget::update));
    ground_ = new HallGround(this, HallGround::kArcadeKeys);   // the Weave seeded by the works shown, the sky beneath it (SP-291)
    buildArrangement();   // S2: its own Undo, the notice, Find…, the dialogs (ArcadeArrange.cpp)
}

void ArcadeSurface::setKeep(KeepModel* keep)
{
    keep_ = keep;
    ground_->setKeep(keep);
}

// ---- Reading ---------------------------------------------------------------------------------------------------------------

void ArcadeSurface::load()
{
    if (loading_) { again_ = true; return; }
    loading_ = true;
    const QString root = appSupportRoot_;
    const auto done = [this] {
        loading_ = false;
        if (again_) { again_ = false; load(); }
    };
    AsyncCall::run<QVariantMap>(this, [root] {
        ScriviBridge b;
        return QVariantMap{{QStringLiteral("works"), b.arcadeList(root).value(QStringLiteral("works"))},
                           {QStringLiteral("arrangement"), b.arcadeArrangement(root)}};
    }, [this, done](QVariantMap r) {
        works_.clear();
        for (const QVariant& v : r.value(QStringLiteral("works")).toList()) {
            const QVariantMap w = v.toMap();
            works_.insert(w.value(QStringLiteral("collectedID")).toString(), w);
        }
        loaded_ = true;
        applyArrangement(r.value(QStringLiteral("arrangement")).toMap());
        loadCovers();
        emit loaded();
        done();
    }, done, AsyncCall::kDefaultTimeoutMs);
}

// The arches as the core gives them (a read, or a write's result): the layout, the Weave, AT-SPI.
void ArcadeSurface::applyArrangement(const QVariantMap& arr)
{
    spacing_ = arr.value(QStringLiteral("spacing"), QStringLiteral("balanced")).toString();
    featured_.clear();   // SP-286 Q5: each carousel's front, kept
    const QVariantMap featured = arr.value(QStringLiteral("featured")).toMap();
    for (auto it = featured.cbegin(); it != featured.cend(); ++it) { featured_.insert(it.key(), it.value().toString()); }
    arches_.clear();
    QStringList shown;
    for (const QVariant& v : arr.value(QStringLiteral("arches")).toList()) {
        const QVariantMap a = v.toMap();
        Arch arch;
        if (a.contains(QStringLiteral("collectionID"))) {
            arch.id = a.value(QStringLiteral("collectionID")).toString();
            arch.collection = true;
            arch.name = a.value(QStringLiteral("name")).toString();
            arch.description = a.value(QStringLiteral("description")).toString();
            arch.members = a.value(QStringLiteral("members")).toStringList();
        } else {
            arch.id = a.value(QStringLiteral("collectedID")).toString();
            arch.members = {arch.id};
        }
        arches_.append(arch);
        for (const QString& m : std::as_const(arch.members)) {
            if (works_.contains(m) && !shown.contains(m)) { shown.append(m); }
        }
    }
    selection_.removeIf([this](const Occurrence& o) {
        const Arch* a = arch(o.arch);
        return a == nullptr || (!o.work.isEmpty() && !a->members.contains(o.work));
    });
    relayout();
    if (!selection_.isEmpty()) {   // Q8: the chosen one stays in view through a change of spacing or order
        const Occurrence& o = selection_.last();
        scrollToShow(o.work.isEmpty() ? plateOf(o.arch) : rectOf(o));
    }
    ground_->show(QStringLiteral("arcade"), shown);
    if (QAccessibleInterface* me = QAccessible::queryAccessibleInterface(this)) {
        QAccessibleEvent ev(me, QAccessible::NameChanged);   // the children changed
        QAccessible::updateAccessibility(&ev);
    }
}

// I-0411 (the Mac's loadCovers): each cover decoded ONCE, off the UI thread, and kept for the launch; a generated cover's
// design made once per seed. Painting never reads the disk.
void ArcadeSurface::loadCovers()
{
    QStringList paths, seeds;
    for (const QVariantMap& w : std::as_const(works_)) {
        const QString path = w.value(QStringLiteral("coverPath")).toString();
        const QString seed = w.value(QStringLiteral("cover")).toMap().value(QStringLiteral("seed")).toString();
        if (!path.isEmpty() && !coverArt_.contains(path) && !coverLoading_.contains(path)) { paths.append(path); }
        else if (path.isEmpty() && !seed.isEmpty() && !generated_.contains(seed) && !coverLoading_.contains(seed)) { seeds.append(seed); }
    }
    if (paths.isEmpty() && seeds.isEmpty()) { return; }
    for (const QString& k : paths + seeds) { coverLoading_.insert(k); }
    AsyncCall::run<QHash<QString, QImage>>(this, [paths, seeds] {
        QHash<QString, QImage> out;
        for (const QString& p : paths) {
            QImageReader reader(p);
            reader.setAutoTransform(true);
            QSize s = reader.size();
            if (s.isValid() && std::max(s.width(), s.height()) > kCoverPixels) {
                reader.setScaledSize(s.scaled(kCoverPixels, kCoverPixels, Qt::KeepAspectRatio));
            }
            out.insert(p, reader.read());
        }
        ScriviBridge b;
        for (const QString& seed : seeds) {
            const QVariantMap d = b.artworkGenerate({{"seed", seed}});
            out.insert(u'#' + seed, d.value(QStringLiteral("strokes")).toList().isEmpty() ? QImage() : KeepArtwork::render(d, 256));
        }
        return out;
    }, [this, paths, seeds](QHash<QString, QImage> out) {
        for (auto it = out.cbegin(); it != out.cend(); ++it) {
            if (it.key().startsWith(u'#')) { generated_.insert(it.key().mid(1), it.value()); }
            else { coverArt_.insert(it.key(), it.value()); }
        }
        for (const QString& k : paths + seeds) { coverLoading_.remove(k); }
        update();
    }, [this, paths, seeds] { for (const QString& k : paths + seeds) { coverLoading_.remove(k); } }, AsyncCall::kDefaultTimeoutMs);
}

bool ArcadeSurface::coverReady(const QString& id) const
{
    const QVariantMap w = works_.value(id);
    const QString path = w.value(QStringLiteral("coverPath")).toString();
    return path.isEmpty() ? generated_.contains(w.value(QStringLiteral("cover")).toMap().value(QStringLiteral("seed")).toString())
                          : coverArt_.contains(path);
}

double ArcadeSurface::aspect(const QVariantMap& work)
{
    const QVariantMap c = work.value(QStringLiteral("cover")).toMap();
    const double cw = c.value(QStringLiteral("width")).toDouble(), ch = c.value(QStringLiteral("height")).toDouble();
    if (cw <= 0 || ch <= 0) { return 2.0 / 3.0; }
    return std::clamp(cw / ch, 0.5, 1.6);
}

// ---- Layout (the Mac's ArchRows and ArchView) ------------------------------------------------------------------------------

void ArcadeSurface::relayout()
{
    placed_.clear();
    const double width = this->width() - scroll_->sizeHint().width();
    const Metrics m(spacing_, std::max(0.0, width - 2 * kPadding));
    QList<Placed> all;
    QSet<QString> shownArches;
    for (const Arch& a : std::as_const(arches_)) {
        QStringList ids;
        QList<double> widths;
        for (const QString& id : a.members) {
            if (works_.contains(id)) { ids.append(id); widths.append(aspect(works_.value(id)) * m.coverHeight); }
        }
        // SP-286 Q6: the presenter places them — side by side; past the widest an arch may be, overlapping evenly with the
        // first in front; past the onset a carousel (the core's geometry, as the Mac's).
        GroupPresenter* g = presenters_.value(a.id);
        if (g == nullptr) {
            g = new GroupPresenter(this);
            g->reduceMotion = [this] { return keep_ != nullptr && keep_->reduceMotion(); };
            connect(g, &GroupPresenter::changed, this, [this] { placeCovers(); update(); });
            connect(g, &GroupPresenter::featured, this, [this, id = a.id](const QString& work) {
                // Q5: a turn the writer made is kept when it settles — not on the Undo stack (SP-269 Q7, Q8).
                featured_.insert(id, work);
                findFront_.remove(id);
                write([id, work] { return QVariantList{QVariantMap{{"arrange", QVariantMap{{"op", "setFeatured"}, {"collection", id}, {"work", work}}}}}; },
                      [](bool, const QVariantList&) {});
            });
            presenters_.insert(a.id, g);
        }
        g->setGroup(ids, widths, m.coverHeight, m.coverGap, m.maxInner(), featuredOf(a.id));
        shownArches.insert(a.id);
        const double inner = ids.isEmpty() ? m.coverHeight * 0.66 : g->width();
        Placed p;
        p.arch = a.id;
        const double archWidth = inner + 2 * (Metrics::pier + Metrics::inset);
        p.rise = std::min(archWidth / 2 * 0.95, m.coverHeight * 0.55);
        const double coverTop = p.rise * 0.7;
        const double plateHeight = Metrics::plate + (a.collection ? Metrics::subtitle : 0);
        const double height = coverTop + m.coverHeight + plateHeight + 14;
        p.rect = QRectF(0, 0, archWidth, height);
        p.plate = QRectF(Metrics::pier, height - plateHeight - 6, archWidth - 2 * Metrics::pier, plateHeight);
        p.coversAt = QPointF(Metrics::pier + Metrics::inset, coverTop);
        all.append(p);
    }
    for (auto it = presenters_.begin(); it != presenters_.end();) {   // an arch gone takes its presenter with it
        if (shownArches.contains(it.key())) { ++it; continue; }
        it.value()->deleteLater();
        it = presenters_.erase(it);
    }
    // Rows that wrap to the width, each row's arches on one baseline (bottoms aligned), centred.
    const double avail = std::max(0.0, width - 2 * kPadding);
    double y = kTop + kPadding;
    for (int i = 0; i < all.size();) {
        int j = i;
        double rowWidth = 0, rowHeight = 0;
        while (j < all.size() && (j == i || rowWidth + m.gap + all.at(j).rect.width() <= avail)) {
            rowWidth += (j == i ? 0 : m.gap) + all.at(j).rect.width();
            rowHeight = std::max(rowHeight, all.at(j).rect.height());
            ++j;
        }
        double x = kPadding + std::max(0.0, (avail - rowWidth) / 2);
        for (int k = i; k < j; ++k) {
            Placed p = all.at(k);
            const QPointF at(x, y + rowHeight - p.rect.height());
            p.rect.translate(at);
            p.plate.translate(at);
            p.coversAt += at;
            placed_.append(p);
            x += p.rect.width() + m.gap;
        }
        y += rowHeight + m.gap;
        i = j;
    }
    placeCovers();
    contentHeight_ = all.isEmpty() ? 0 : y - m.gap + kPadding + footRoom();
    scroll_->setGeometry(this->width() - scroll_->sizeHint().width(), 0, scroll_->sizeHint().width(), this->height());
    scroll_->setPageStep(this->height());
    scroll_->setSingleStep(40);
    scroll_->setRange(0, std::max(0, int(std::ceil(contentHeight_ - this->height()))));
    scroll_->setVisible(scroll_->maximum() > 0);
    update();
}

// Each cover where its presenter puts it now — again on every frame of a turn or a change of mode.
void ArcadeSurface::placeCovers()
{
    for (Placed& p : placed_) {
        p.covers.clear();
        p.drawn.clear();
        if (const GroupPresenter* g = presenters_.value(p.arch)) {
            for (GroupPresenter::Cover c : g->covers()) {
                c.rect.translate(p.coversAt);
                p.covers.append({c.id, c.rect});
                p.drawn.append(c);
            }
        }
    }
}

QString ArcadeSurface::featuredOf(const QString& arch) const { return findFront_.value(arch, featured_.value(arch)); }

bool ArcadeSurface::isBack(const Occurrence& o) const
{
    for (const Placed& p : placed_) {
        if (p.arch != o.arch) { continue; }
        for (const GroupPresenter::Cover& c : p.drawn) {
            if (c.id == o.work) { return !c.front; }
        }
    }
    return false;
}

void ArcadeSurface::resizeEvent(QResizeEvent*)
{
    relayout();
    placeOverlays();
}

double ArcadeSurface::scrollY() const { return scroll_->isVisible() ? scroll_->value() : 0; }

const ArcadeSurface::Arch* ArcadeSurface::arch(const QString& id) const
{
    for (const Arch& a : arches_) {
        if (a.id == id) { return &a; }
    }
    return nullptr;
}

QList<ArcadeSurface::Occurrence> ArcadeSurface::occurrences() const
{
    QList<Occurrence> out;
    for (const Placed& p : placed_) {
        for (const auto& c : p.covers) { out.append({p.arch, c.first}); }
    }
    return out;
}

QRectF ArcadeSurface::rectOf(const Occurrence& o) const
{
    for (const Placed& p : placed_) {
        if (p.arch != o.arch) { continue; }
        for (const auto& c : p.covers) {
            if (c.first == o.work) { return c.second.translated(0, -scrollY()); }
        }
    }
    return {};
}

QRectF ArcadeSurface::plateOf(const QString& id) const
{
    for (const Placed& p : placed_) {
        if (p.arch == id) { return p.plate.translated(0, -scrollY()); }
    }
    return {};
}

ArcadeSurface::Occurrence ArcadeSurface::occurrenceAt(QPointF at) const
{
    const QPointF p = at + QPointF(0, scrollY());
    for (const Placed& pl : placed_) {
        if (!pl.rect.contains(p)) { continue; }
        if (const GroupPresenter* g = presenters_.value(pl.arch)) {   // the nearest cover there (SP-286: the first in a line)
            if (const QString id = g->coverAt(p - pl.coversAt); !id.isEmpty()) { return {pl.arch, id}; }
        }
        const Arch* a = arch(pl.arch);
        if (a != nullptr && a->collection && pl.plate.contains(p)) { return {pl.arch, QString()}; }
    }
    return {};
}

namespace {
QString readName(const QVariantMap& w)
{
    const double f = ArcadeSurface::readFraction(w);
    if (f < 0) { return {}; }
    if (ArcadeSurface::isRead(w)) { return QObject::tr(", read"); }
    return QObject::tr(", %1 % read").arg(std::max(1, int(std::lround(f * 100))));
}
} // namespace

QString ArcadeSurface::nameOf(const Occurrence& o) const
{
    const Arch* a = arch(o.arch);
    if (a == nullptr) { return {}; }
    if (o.work.isEmpty()) {   // a Collection's plate
        const int n = int(a->members.size());
        return (n == 1 ? tr("%1, a Collection of 1 work").arg(a->name) : tr("%1, a Collection of %2 works").arg(a->name, QString::number(n)))
               + (a->description.isEmpty() ? QString() : QStringLiteral(", ") + a->description);
    }
    const QVariantMap w = works_.value(o.work);
    QStringList authors;
    for (const QVariant& c : w.value(QStringLiteral("contributors")).toList()) {
        if (c.toMap().value(QStringLiteral("role")).toString() == QLatin1String("author")) { authors.append(c.toMap().value(QStringLiteral("name")).toString()); }
    }
    return w.value(QStringLiteral("title")).toString() + (authors.isEmpty() ? QString() : tr(", by %1").arg(join(authors)))
           + (a->collection ? tr(", in %1").arg(a->name) : QString())
           + readName(w)   // SP-288 Q8: the ribbon, spoken
           + (w.value(QStringLiteral("protected")).toBool() ? tr(", protected") : QString())
           + (w.value(QStringLiteral("document")).toString() == QLatin1String("missing") ? tr(", document missing") : QString());
}

// ---- Painting --------------------------------------------------------------------------------------------------------------

void ArcadeSurface::paintEvent(QPaintEvent*)
{
    QPainter g(this);
    g.setRenderHint(QPainter::Antialiasing);
    g.fillRect(rect(), palette().color(QPalette::Window));
    ground_->paint(g);   // fixed: it does not scroll (LA3)
    if (!loaded_) { return; }
    if (arches_.isEmpty()) { paintEmpty(g); return; }
    g.translate(0, -scrollY());
    const QRectF seen = QRectF(rect()).translated(0, scrollY());
    for (const Placed& p : std::as_const(placed_)) {
        if (!p.rect.adjusted(-8, -8, 8, 8).intersects(seen)) { continue; }
        if (const Arch* a = arch(p.arch)) { paintArch(g, p, *a); }
    }
    paintHint(g);
}

void ArcadeSurface::paintEmpty(QPainter& g)
{
    // The glyph, the name and the invitation over an empty Arcade (the Mac's), legible over any Ground.
    const QRectF box(width() / 2.0 - 230, height() / 2.0 - 110, 460, 200);
    QColor panel = palette().color(QPalette::Base);
    panel.setAlphaF(0.88f);
    g.setPen(Qt::NoPen);
    g.setBrush(panel);
    g.drawRoundedRect(box, 16, 16);
    const QPixmap glyph = GlyphIcon::icon(QStringLiteral("inkwyn.destination.arcade")).pixmap(64, 64);
    g.drawPixmap(QPointF(box.center().x() - 32, box.top() + 20), glyph);
    QFont title = font();
    title.setPointSizeF(title.pointSizeF() * 2.2);
    title.setWeight(QFont::DemiBold);
    g.setFont(title);
    g.setPen(palette().color(QPalette::WindowText));
    g.drawText(QRectF(box.left(), box.top() + 88, box.width(), 40), Qt::AlignCenter, tr("The Arcade"));
    g.setFont(font());
    g.setPen(palette().color(QPalette::PlaceholderText));
    g.drawText(QRectF(box.left() + 24, box.top() + 132, box.width() - 48, 56), Qt::AlignCenter | Qt::TextWordWrap,
               tr("Add the works you read and study. Each stands in its own arch until you gather them into Collections."));
}

void ArcadeSurface::paintArch(QPainter& g, const Placed& p, const Arch& a)
{
    g.save();
    if (recedes(Occurrence{a.id, QString()})) { g.setOpacity(0.35); }   // Q5: Find… — what does not match recedes
    {   // SP-291 Q4: the stone lit by the sky, its soft shadow drawn once per shape and kept
        const QPainterPath shape = ArcadeSky::archPath(QRectF(QPointF(), p.rect.size()), Metrics::pier, p.rise);
        const ArcadeSky::Light& light = ground_->light();
        QImage shadow;
        if (light.shadowOpacity > 0) {
            const qreal dpr = devicePixelRatioF();
            const QString key = QStringLiteral("%1x%2|%3|%4").arg(p.rect.width()).arg(p.rect.height()).arg(p.rise).arg(dpr);
            if (!shadows_.contains(key)) { shadows_.insert(key, ArcadeSky::silhouette(shape, dpr)); }
            shadow = shadows_.value(key);
        }
        g.save();
        g.translate(p.rect.topLeft());
        ArcadeSky::drawStone(g, shape, light, shadow);
        g.restore();
    }

    if (p.covers.isEmpty()) {   // an empty Collection
        QFont f = font();
        g.setFont(f);
        g.setPen(palette().color(QPalette::PlaceholderText));
        g.drawText(QRectF(p.rect.left() + Metrics::pier + Metrics::inset, p.rect.top() + p.rise * 0.7,
                          p.rect.width() - 2 * (Metrics::pier + Metrics::inset), Metrics(spacing_, 1e9).coverHeight),
                   Qt::AlignCenter, tr("Empty"));
    }
    QList<GroupPresenter::Cover> order = p.drawn;   // back to front (SP-286): a line's first in front, a ring's nearest
    std::stable_sort(order.begin(), order.end(), [](const auto& x, const auto& y) { return x.z < y.z; });
    const GroupPresenter* presenter = presenters_.value(a.id);
    const bool carousel = presenter != nullptr && presenter->isCarousel();
    for (const GroupPresenter::Cover& c : std::as_const(order)) {
        if (c.opacity <= 0.01) { continue; }
        const Occurrence o{a.id, c.id};
        g.save();
        g.setOpacity(g.opacity() * c.opacity * (recedes(o) ? 0.3 : 1));
        if (carousel && c.front) {   // Q3: the front marked by a deeper shadow (the Mac's .shadow(0.35, radius 6, y 4))
            g.setPen(Qt::NoPen);
            g.setBrush(QColor(0, 0, 0, 60));
            g.drawRoundedRect(c.rect.adjusted(-2, 2, 2, 6), 5, 5);
        }
        paintCover(g, c.rect, c.id, selection_.contains(o) && c.front);
        g.restore();
    }

    // The plate on the baseline: a Collection's name and the title of the work last chosen in it; a work's title.
    QColor plate = palette().color(QPalette::Base);
    plate.setAlphaF(0.88f);
    g.setPen(Qt::NoPen);
    g.setBrush(plate);
    g.drawRoundedRect(p.plate, 4, 4);
    QFont serif = font();
    serif.setFamily(QStringLiteral("serif"));
    g.setPen(palette().color(QPalette::Text));
    const QRectF text = p.plate.adjusted(6, 0, -6, 0);
    if (a.collection) {
        QFont name = serif;
        name.setWeight(QFont::DemiBold);
        g.setFont(name);
        const QRectF top(text.left(), text.top() + 2, text.width(), Metrics::plate - 6);
        g.drawText(top, Qt::AlignCenter, QFontMetrics(name).elidedText(a.name, Qt::ElideRight, int(top.width())));
        QString shown;
        if (carousel) { shown = works_.value(presenter->front()).value(QStringLiteral("title")).toString(); }   // its front, always
        for (auto it = selection_.crbegin(); !carousel && it != selection_.crend(); ++it) {
            if (it->arch == a.id && !it->work.isEmpty()) { shown = works_.value(it->work).value(QStringLiteral("title")).toString(); break; }
        }
        QFont small = serif;
        small.setPointSizeF(small.pointSizeF() * 0.8);
        g.setFont(small);
        g.setPen(palette().color(QPalette::PlaceholderText));
        const QRectF sub(text.left(), top.bottom() - 4, text.width(), Metrics::subtitle);
        g.drawText(sub, Qt::AlignCenter, QFontMetrics(small).elidedText(shown, Qt::ElideRight, int(sub.width())));
        if (selection_.contains(Occurrence{a.id, QString()})) {
            g.setPen(QPen(palette().color(QPalette::Highlight), 2));
            g.setBrush(Qt::NoBrush);
            g.drawRoundedRect(p.plate, 4, 4);
        }
    } else {
        QFont small = serif;
        small.setPointSizeF(small.pointSizeF() * 0.9);
        g.setFont(small);
        const QString title = works_.value(a.id).value(QStringLiteral("title")).toString();
        g.drawText(text, Qt::AlignCenter, QFontMetrics(small).elidedText(title, Qt::ElideRight, int(text.width())));
    }
    g.restore();
}

void ArcadeSurface::paintCover(QPainter& g, const QRectF& r, const QString& id, bool selected)
{
    const QVariantMap w = works_.value(id);
    const bool missing = w.value(QStringLiteral("document")).toString() == QLatin1String("missing");
    g.save();
    if (missing) { g.setOpacity(0.45); }   // SP-270 Q11: ghosted
    // A shadow under it (the Mac's .shadow(radius: 2, y: 1)).
    g.setPen(Qt::NoPen);
    g.setBrush(QColor(0, 0, 0, 40));
    g.drawRoundedRect(r.translated(0, 1.5), 3, 3);
    QPainterPath clip;
    clip.addRoundedRect(r, 3, 3);
    g.setClipPath(clip);
    const QString path = w.value(QStringLiteral("coverPath")).toString();
    const QImage image = path.isEmpty() ? QImage() : coverArt_.value(path);
    if (!image.isNull()) {
        // Fill the frame, then clip: the proportions are the cover's own (AC-A07), so the fill barely crops.
        const QSizeF s = QSizeF(image.size()).scaled(r.size(), Qt::KeepAspectRatioByExpanding);
        g.drawImage(QRectF(r.center() - QPointF(s.width() / 2, s.height() / 2), s), missing ? image.convertToFormat(QImage::Format_Grayscale8) : image);
    } else {
        const bool dark = palette().color(QPalette::Window).lightness() < 128;
        g.fillRect(r, dark ? QColor::fromRgbF(0.3f, 0.3f, 0.3f) : QColor::fromRgbF(0.985f, 0.972f, 0.945f));
        const QImage design = generated_.value(w.value(QStringLiteral("cover")).toMap().value(QStringLiteral("seed")).toString());
        double y = r.top();
        if (!design.isNull()) {
            g.drawImage(QRectF(r.left(), r.top(), r.width(), r.width()), design);
            y += r.width();
        }
        QFont title = font();
        title.setFamily(QStringLiteral("serif"));
        title.setWeight(QFont::DemiBold);
        title.setPointSizeF(std::max(7.0, title.pointSizeF() * r.height() / 140));
        g.setFont(title);
        g.setPen(dark ? Qt::white : Qt::black);
        const QString by = w.value(QStringLiteral("contributors")).toList().value(0).toMap().value(QStringLiteral("name")).toString();
        const QRectF text(r.left() + 6, y + 4, r.width() - 12, r.bottom() - y - 8);
        g.drawText(text, Qt::AlignHCenter | Qt::AlignVCenter | Qt::TextWordWrap,
                   w.value(QStringLiteral("title")).toString() + (by.isEmpty() ? QString() : QStringLiteral("\n") + by));
    }
    if (const QColor tint = ground_->light().cover; tint != QColor(Qt::white)) {   // SP-275 Q4: tinted ≤ 15 % by the sky
        g.setCompositionMode(QPainter::CompositionMode_Multiply);
        g.fillRect(r, tint);
        g.setCompositionMode(QPainter::CompositionMode_SourceOver);
    }
    g.setClipping(false);
    paintRibbon(g, r, w);   // SP-288 Q8
    if (w.value(QStringLiteral("protected")).toBool()) {   // a padlock at the top left
        const QRectF lock(r.left() + 5, r.top() + 8, 9, 7);
        g.setPen(QPen(QColor(80, 80, 80), 1.4));
        g.setBrush(Qt::NoBrush);
        g.drawArc(QRectF(lock.left() + 1.5, lock.top() - 5, 6, 8), 0, 180 * 16);
        g.setPen(Qt::NoPen);
        g.setBrush(QColor(80, 80, 80));
        g.drawRoundedRect(lock, 1.5, 1.5);
    }
    if (missing) {   // a question mark at the bottom right
        g.setOpacity(1);
        const QRectF q(r.right() - 16, r.bottom() - 16, 12, 12);
        g.setPen(Qt::NoPen);
        g.setBrush(QColor(110, 110, 110));
        g.drawEllipse(q);
        g.setPen(Qt::white);
        g.drawText(q, Qt::AlignCenter, QStringLiteral("?"));
    }
    if (selected) {
        g.setPen(QPen(palette().color(QPalette::Highlight), 3));
        g.setBrush(Qt::NoBrush);
        g.drawRoundedRect(r, 3, 3);
    }
    g.restore();
}

// ---- The hand and the keys (Q5) ------------------------------------------------------------------------------------------

int ArcadeSurface::footRoom() const { return Inscription::footRoom() + 8; }   // Add a Story, as the Mac's

double ArcadeSurface::horizon() const
{
    return ground_->sky().value(QStringLiteral("scene")).toMap().value(QStringLiteral("view")).toMap().value(QStringLiteral("horizon"), 0.9).toDouble();
}

void ArcadeSurface::select(const Occurrence& o, bool extend)
{
    if (extend || selecting_) {
        if (selection_.contains(o)) { selection_.removeAll(o); } else { selection_.append(o); }
    } else {
        selection_ = {o};
    }
    if (!o.work.isEmpty()) { ground_->stir(rectOf(o).center(), 0.6); }   // the Weave answers a cover chosen, as the Hall's
    scrollToShow(o.work.isEmpty() ? plateOf(o.arch) : rectOf(o));
    update();
    announceFocus();
}

void ArcadeSurface::scrollToShow(const QRectF& r)
{
    if (r.isNull() || !scroll_->isVisible()) { return; }
    if (r.top() < kTop) { scroll_->setValue(int(scroll_->value() + r.top() - kTop)); }
    else if (r.bottom() > height() - footRoom()) { scroll_->setValue(int(scroll_->value() + r.bottom() - height() + footRoom())); }
}

void ArcadeSurface::announceFocus()
{
    if (QAccessibleInterface* me = QAccessible::queryAccessibleInterface(this)) {
        if (QAccessibleInterface* child = me->focusChild()) {
            QAccessibleEvent ev(child, QAccessible::Focus);
            QAccessible::updateAccessibility(&ev);
        }
    }
}

void ArcadeSurface::wheelEvent(QWheelEvent* e)
{
    // SP-286 Q4: a sideways scroll over a carousel turns it; anything mostly vertical scrolls the page as ever.
    if (const QPoint d = e->angleDelta(); std::abs(d.x()) > std::abs(d.y())) {
        const QPointF p = e->position() + QPointF(0, scrollY());
        for (const Placed& pl : std::as_const(placed_)) {
            GroupPresenter* g = presenters_.value(pl.arch);
            if (g != nullptr && g->isCarousel() && pl.rect.contains(p)) {
                g->wheel(e->pixelDelta().isNull() ? d.x() / 4.0 : double(e->pixelDelta().x()));
                return;
            }
        }
    }
    if (!scroll_->isVisible()) { return; }
    scroll_->setValue(scroll_->value() - e->angleDelta().y() / 3);
}

// SP-288 Q8 (the Mac's ArcadeRibbon, SP-271 Q12): a thin band across the cover's top — none when unread, filled to the fraction
// read (a work just begun still shows it is begun), full with a check when read. Its measures are TU-21's.
constexpr double kRibbonHeight = 5, kRibbonTarget = 13;

void ArcadeSurface::paintRibbon(QPainter& g, const QRectF& r, const QVariantMap& w)
{
    const double f = readFraction(w);
    if (f < 0) { return; }
    const bool read = isRead(w);
    const QColor accent = palette().color(QPalette::Highlight);
    g.save();
    QPainterPath clip;
    clip.addRoundedRect(r, 3, 3);
    g.setClipPath(clip);
    const QRectF band(r.left(), r.top(), r.width(), kRibbonHeight);
    g.fillRect(band, QColor(0, 0, 0, 64));
    g.fillRect(QRectF(band.left(), band.top(), band.width() * (read ? 1.0 : std::clamp(f, 0.03, 1.0)), band.height()), accent);
    g.setClipping(false);
    if (read) {
        const QRectF dot(r.right() - 3 - 11, r.top() + kRibbonHeight + 4 - 5.5, 11, 11);
        g.setRenderHint(QPainter::Antialiasing);
        g.setPen(Qt::NoPen);
        g.setBrush(accent);
        g.drawEllipse(dot);
        g.setPen(QPen(Qt::white, 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        g.drawPolyline(QPolygonF{dot.topLeft() + QPointF(3, 5.8), dot.topLeft() + QPointF(4.8, 7.6), dot.topLeft() + QPointF(8, 3.6)});
    }
    g.restore();
}

bool ArcadeSurface::onRibbon(const Occurrence& o, QPointF p) const
{
    if (o.work.isEmpty() || isBack(o) || readFraction(works_.value(o.work)) < 0) { return false; }
    const QRectF r = rectOf(o);
    return r.contains(p) && p.y() - r.top() <= kRibbonTarget;   // a taller target than the band itself
}

void ArcadeSurface::mouseDoubleClickEvent(QMouseEvent* e)
{
    const Occurrence o = occurrenceAt(e->position());
    if (e->button() == Qt::LeftButton && !o.work.isEmpty() && !isBack(o)) { read(o.work); return; }   // Q8: double-click reads
    QWidget::mouseDoubleClickEvent(e);
}

void ArcadeSurface::mousePressEvent(QMouseEvent* e)
{
    setFocus(Qt::MouseFocusReason);
    const Occurrence o = occurrenceAt(e->position());
    if (e->button() == Qt::LeftButton) {   // SP-286 Q4: on a carousel's ring behind its front, a click turns it, a drag rotates it
        const double coverHeight = Metrics(spacing_, 1e9).coverHeight;
        for (const Placed& pl : std::as_const(placed_)) {
            const GroupPresenter* g = presenters_.value(pl.arch);
            if (g == nullptr || !g->isCarousel()) { continue; }
            const QRectF floor = QRectF(pl.coversAt, QSizeF(g->width(), coverHeight)).translated(0, -scrollY());
            const bool back = o.arch == pl.arch && !o.work.isEmpty() && isBack(o);
            if (back || (o.arch.isEmpty() && floor.contains(e->position()))) {
                ringPress_ = {pl.arch, back ? o.work : QString()};
                ringDragging_ = false;
                pressAt_ = e->position().toPoint();
                return;
            }
        }
    }
    if (e->button() == Qt::LeftButton && onRibbon(o, e->position())
        && !selecting_ && !(e->modifiers() & (Qt::ControlModifier | Qt::ShiftModifier))) {   // Q8: a click on the ribbon resumes
        select(o);
        read(o.work);
        return;
    }
    if (o.arch.isEmpty()) {
        selection_.clear();
        update();
        return;
    }
    const bool extend = selecting_ || (e->modifiers() & (Qt::ControlModifier | Qt::ShiftModifier)) != 0;
    if (e->button() == Qt::LeftButton) { pressed_ = o; pressAt_ = e->position().toPoint(); }
    if (e->button() == Qt::RightButton && selection_.contains(o)) { return; }   // the menu acts on what is chosen
    if (e->button() == Qt::LeftButton && !extend && selection_.contains(o)) { return; }   // a chosen group may be dragged
    select(o, extend && e->button() == Qt::LeftButton);
}

void ArcadeSurface::contextMenuEvent(QContextMenuEvent* e)
{
    const bool keyboard = e->reason() == QContextMenuEvent::Keyboard;
    Occurrence o = keyboard ? (selection_.isEmpty() ? Occurrence{} : selection_.last()) : occurrenceAt(e->pos());
    if (!o.arch.isEmpty() && !selection_.contains(o)) { select(o); }
    const QPoint at = keyboard && !o.arch.isEmpty()
                          ? mapToGlobal((o.work.isEmpty() ? plateOf(o.arch) : rectOf(o)).center().toPoint())
                          : e->globalPos();
    showMenuFor(o, at);
}

void ArcadeSurface::addCommands(QMenu* m, const Occurrence& o)
{
    if (!o.work.isEmpty()) {
        // SP-288 Q8 (the Mac's SP-271 Q13): Read / Resume, Open for Reference, Restart, Mark as Read / Unread, another app.
        const QVariantMap w = works_.value(o.work);
        const bool missing = w.value(QStringLiteral("document")).toString() == QLatin1String("missing"), begun = started(w);
        m->addAction(begun ? tr("Resume") : tr("Read"), this, [this, id = o.work] { read(id); })->setEnabled(!missing);
        m->addAction(tr("Open for Reference"), this, [this, id = o.work] { read(id, true); })->setEnabled(!missing);
        if (begun) { m->addAction(tr("Restart"), this, [this, id = o.work] { read(id, false, true); })->setEnabled(!missing); }
        if (isRead(w)) { m->addAction(tr("Mark as Unread"), this, [this, o] { markRead(o, false); }); }
        else { m->addAction(tr("Mark as Read"), this, [this, o] { markRead(o, true); }); }
        if (!w.value(QStringLiteral("originalPath")).toString().isEmpty()) {
            m->addAction(tr("Open in Another App"), this, [this, id = o.work] { openElsewhere(id); });
        }
        m->addSeparator();
        QAction* info = m->addAction(tr("Get Info…"), this, [this, id = o.work] { emit infoRequested(id); });
        info->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_I));
        if (works_.value(o.work).value(QStringLiteral("document")).toString() == QLatin1String("missing")) {   // SP-287 Q6
            m->addAction(tr("Associate a File…"), this, [this, id = o.work] { associate(id); });
        }
        m->addSeparator();
    }
    addArrangeCommands(m, o);   // S2 (ArcadeArrange.cpp)
    m->addAction(tr("Add a Work…"), this, [this] { emit chooseRequested(false); });
    m->addAction(tr("Add a Folder…"), this, [this] { emit chooseRequested(true); });
    // SP-287 Q4: one place, so every menu built here has them once — a plate's exports its Collection; elsewhere, the dialog asks.
    m->addSeparator();
    m->addAction(tr("Import Collection…"), this, [this] { importCollection(); });
    const Arch* a = o.work.isEmpty() ? arch(o.arch) : nullptr;
    const bool any = std::any_of(arches_.begin(), arches_.end(), [](const Arch& x) { return x.collection; });
    m->addAction(tr("Export Collection…"), this, [this, id = a != nullptr && a->collection ? a->id : QString()] { exportCollection(id); })
        ->setEnabled(any);
}

void ArcadeSurface::showMenuFor(const Occurrence& o, QPoint global)
{
    QMenu m(this);
    addCommands(&m, o);
    m.exec(global);
}

void ArcadeSurface::keyPressEvent(QKeyEvent* e)
{
    QList<Occurrence> all;   // what the keys reach: a carousel's front, never the covers behind it
    for (const Occurrence& o : occurrences()) {
        if (!isBack(o)) { all.append(o); }
    }
    const Occurrence current = selection_.isEmpty() ? Occurrence{} : selection_.last();
    const int at = current.work.isEmpty() ? -1 : int(all.indexOf(current));
    const Qt::KeyboardModifiers mods = e->modifiers() & (Qt::ControlModifier | Qt::ShiftModifier);
    if (mods == (Qt::ControlModifier | Qt::ShiftModifier) && (e->key() == Qt::Key_Left || e->key() == Qt::Key_Right)) {
        if (!current.arch.isEmpty()) { nudge(current, e->key() == Qt::Key_Left ? -1 : 1); }   // Q2: Move Earlier / Later
        return;
    }
    if ((mods & Qt::ControlModifier) && e->key() == Qt::Key_F) { showFind(); return; }
    if ((mods & Qt::ControlModifier) && e->key() == Qt::Key_G) { findStep((mods & Qt::ShiftModifier) ? -1 : 1); return; }
    switch (e->key()) {
    case Qt::Key_Right:
    case Qt::Key_Left: {
        if (all.isEmpty()) { return; }
        // SP-286 Q4: on a carousel's front, ← / → turn it; from its last cover (or its first) they go on to the next arch.
        if (GroupPresenter* g = presenters_.value(current.arch); g != nullptr && g->isCarousel() && !current.work.isEmpty()
            && !(e->modifiers() & Qt::ShiftModifier)) {
            const int f = g->frontIndex(), n = int(g->ids().size());
            if (e->key() == Qt::Key_Right ? f < n - 1 : f > 0) {
                select({current.arch, g->turnBy(e->key() == Qt::Key_Right ? 1 : -1)});
                return;
            }
        }
        const int next = at < 0 ? 0 : std::clamp(at + (e->key() == Qt::Key_Right ? 1 : -1), 0, int(all.size()) - 1);
        select(all.at(next), (e->modifiers() & Qt::ShiftModifier) != 0);
        return;
    }
    case Qt::Key_Up:
    case Qt::Key_Down: {   // the nearest cover in the row above or below
        if (all.isEmpty()) { return; }
        if (at < 0) { select(all.first()); return; }
        const QRectF from = rectOf(current);
        const bool down = e->key() == Qt::Key_Down;
        int best = -1;
        double bestScore = 1e18;
        for (int i = 0; i < all.size(); ++i) {
            const QRectF r = rectOf(all.at(i));
            const double dy = r.center().y() - from.center().y();
            if (down ? dy <= 1 : dy >= -1) { continue; }
            const double score = std::abs(dy) * 4 + std::abs(r.center().x() - from.center().x());
            if (score < bestScore) { bestScore = score; best = i; }
        }
        if (best >= 0) { select(all.at(best)); }
        return;
    }
    case Qt::Key_I:
        if ((e->modifiers() & Qt::ControlModifier) && !current.work.isEmpty()) { emit infoRequested(current.work); return; }
        break;
    case Qt::Key_Return:
    case Qt::Key_Enter:   // SP-288 Q8: Return reads the chosen work
        if (!current.work.isEmpty() && mods == Qt::NoModifier) { read(current.work); return; }
        break;
    case Qt::Key_Escape:
        if (finding_) { endFind(); return; }
        selection_.clear();
        update();
        return;
    default: break;
    }
    QWidget::keyPressEvent(e);
}

void ArcadeSurface::focusInEvent(QFocusEvent* e)
{
    QWidget::focusInEvent(e);
    announceFocus();
}

void ArcadeSurface::dragEnterEvent(QDragEnterEvent* e)
{
    if (e->mimeData()->hasUrls() || e->mimeData()->hasFormat(QString::fromLatin1(kArcadeMime))) { e->acceptProposedAction(); }
}

void ArcadeSurface::dropEvent(QDropEvent* e)
{
    if (e->mimeData()->hasFormat(QString::fromLatin1(kArcadeMime))) {   // Q3: an occurrence moved within the Arcade
        const QStringList d = QString::fromUtf8(e->mimeData()->data(QString::fromLatin1(kArcadeMime))).split(u'\n');
        const Target t = targetAt({d.value(0), d.value(1)}, e->position());
        hint_ = {};
        ground_->release();
        update();
        if (drop({d.value(0), d.value(1)}, t)) { e->acceptProposedAction(); }
        return;
    }
    QStringList paths;
    for (const QUrl& u : e->mimeData()->urls()) {
        if (u.isLocalFile()) { paths.append(u.toLocalFile()); }
    }
    if (paths.isEmpty()) { return; }
    e->acceptProposedAction();
    emit addRequested(paths);
}
