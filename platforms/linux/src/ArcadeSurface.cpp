#include "ArcadeSurface.hpp"

#include "AsyncCall.hpp"
#include "GlyphIcon.hpp"
#include "HallGround.hpp"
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

constexpr double kPadding = 24, kTop = 56, kBottom = 72;   // clear of the destination menu, and of Add a Story
constexpr int kCoverPixels = 720;                          // the Mac's coverPixels: one decode for every place it is drawn
const QColor kStone = QColor::fromRgbF(0.80f, 0.77f, 0.70f);   // ArcadeLighting.stone: the unlit stone (Q4)

// The study's arch (the Mac's `ArchShape`): two piers on plinths, a round head with a keystone; `rise` above the spring line.
QPainterPath archPath(const QRectF& r, double pier, double rise)
{
    constexpr double k = 0.5523;   // a quarter ellipse as one cubic
    const double spring = r.top() + rise;
    QPainterPath p;
    const auto head = [&](double x0, double x1, double ry, bool reverse) {
        const double rx = (x1 - x0) / 2, cx = x0 + rx, top = spring - ry;
        if (!reverse) {
            p.cubicTo(QPointF(x0, spring - ry * k), QPointF(cx - rx * k, top), QPointF(cx, top));
            p.cubicTo(QPointF(cx + rx * k, top), QPointF(x1, spring - ry * k), QPointF(x1, spring));
        } else {
            p.cubicTo(QPointF(x1, spring - ry * k), QPointF(cx + rx * k, top), QPointF(cx, top));
            p.cubicTo(QPointF(cx - rx * k, top), QPointF(x0, spring - ry * k), QPointF(x0, spring));
        }
    };
    p.moveTo(r.left(), r.bottom());
    p.lineTo(r.left(), spring);
    head(r.left(), r.right(), rise, false);
    p.lineTo(r.right(), r.bottom());
    p.lineTo(r.right() - pier, r.bottom());
    p.lineTo(r.right() - pier, spring);
    head(r.left() + pier, r.right() - pier, std::max(rise - pier, 4.0), true);
    p.lineTo(r.left() + pier, r.bottom());
    p.closeSubpath();
    p.addRect(QRectF(r.left() - 3, r.bottom() - 6, pier + 6, 6));   // plinths
    p.addRect(QRectF(r.right() - pier - 3, r.bottom() - 6, pier + 6, 6));
    const double ks = std::min(14.0, r.width() * 0.12), kh = std::min(rise * 0.4, 16.0);   // the keystone
    p.moveTo(r.center().x() - ks, r.top() + 1);
    p.lineTo(r.center().x() + ks, r.top() + 1);
    p.lineTo(r.center().x() + ks * 0.7, r.top() + kh);
    p.lineTo(r.center().x() - ks * 0.7, r.top() + kh);
    p.closeSubpath();
    return p;
}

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
        for (const QString& m : a.members) {
            if (!s->work(m).isEmpty()) { out.append({a.id, m}); }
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
    QString text(QAccessible::Text t) const override { return surface_ && t == QAccessible::Name ? surface_->nameOf(o_) : QString(); }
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
    QStringList actionNames() const override { return {pressAction(), showMenuAction()}; }
    void doAction(const QString& name) override
    {
        if (!surface_) { return; }
        surface_->select(o_);
        if (name == showMenuAction()) { surface_->showMenuFor(o_, rect().center()); }
    }
    QStringList keyBindingsForAction(const QString&) const override { return {}; }
    int index() const { return surface_ ? int(accessibleItems(surface_).indexOf(o_)) : -1; }
    const ArcadeSurface::Occurrence& occurrence() const { return o_; }

private:
    QPointer<ArcadeSurface> surface_;
    ArcadeSurface::Occurrence o_;
};

class SurfaceAccessible : public QAccessibleWidget
{
public:
    explicit SurfaceAccessible(ArcadeSurface* s) : QAccessibleWidget(s, QAccessible::Client, ArcadeSurface::tr("The Arcade")) {}
    ~SurfaceAccessible() override
    {
        for (const QAccessible::Id id : std::as_const(children_)) { QAccessible::deleteAccessibleInterface(id); }
    }
    ArcadeSurface* surface() const { return static_cast<ArcadeSurface*>(widget()); }
    int childCount() const override { return int(accessibleItems(surface()).size()); }
    QAccessibleInterface* child(int i) const override
    {
        const QList<ArcadeSurface::Occurrence> items = accessibleItems(surface());
        return i >= 0 && i < items.size() ? item(items.at(i)) : nullptr;
    }
    int indexOfChild(const QAccessibleInterface* c) const override
    {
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
    ground_ = new HallGround(this, HallGround::kArcadeKeys);   // Q4: the Weave seeded by the works shown; no tree, no sky yet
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
    for (const Arch& a : std::as_const(arches_)) {
        QStringList ids;
        QList<double> widths;
        for (const QString& id : a.members) {
            if (works_.contains(id)) { ids.append(id); widths.append(aspect(works_.value(id)) * m.coverHeight); }
        }
        // Q3: side by side; past the widest an arch may be, overlapping evenly — the front cover whole at the right.
        double natural = 0;
        for (double w : widths) { natural += w; }
        natural += m.coverGap * std::max<qsizetype>(0, widths.size() - 1);
        const double inner = ids.isEmpty() ? m.coverHeight * 0.66 : std::min(natural, m.maxInner());
        const double step = widths.size() > 1 && natural > inner ? (inner - widths.last()) / double(widths.size() - 1) : 0;
        Placed p;
        p.arch = a.id;
        const double archWidth = inner + 2 * (Metrics::pier + Metrics::inset);
        p.rise = std::min(archWidth / 2 * 0.95, m.coverHeight * 0.55);
        const double coverTop = p.rise * 0.7;
        const double plateHeight = Metrics::plate + (a.collection ? Metrics::subtitle : 0);
        const double height = coverTop + m.coverHeight + plateHeight + 14;
        p.rect = QRectF(0, 0, archWidth, height);
        p.plate = QRectF(Metrics::pier, height - plateHeight - 6, archWidth - 2 * Metrics::pier, plateHeight);
        double x = Metrics::pier + Metrics::inset;
        for (int i = 0; i < ids.size(); ++i) {
            p.covers.append({ids.at(i), QRectF(x, coverTop, widths.at(i), m.coverHeight)});
            x += step > 0 ? step : widths.at(i) + m.coverGap;
        }
        all.append(p);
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
            for (auto& c : p.covers) { c.second.translate(at); }
            placed_.append(p);
            x += p.rect.width() + m.gap;
        }
        y += rowHeight + m.gap;
        i = j;
    }
    contentHeight_ = all.isEmpty() ? 0 : y - m.gap + kPadding + kBottom;
    scroll_->setGeometry(this->width() - scroll_->sizeHint().width(), 0, scroll_->sizeHint().width(), this->height());
    scroll_->setPageStep(this->height());
    scroll_->setSingleStep(40);
    scroll_->setRange(0, std::max(0, int(std::ceil(contentHeight_ - this->height()))));
    scroll_->setVisible(scroll_->maximum() > 0);
    update();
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
        for (auto it = pl.covers.crbegin(); it != pl.covers.crend(); ++it) {   // the later cover lies over the earlier
            if (it->second.contains(p)) { return {pl.arch, it->first}; }
        }
        const Arch* a = arch(pl.arch);
        if (a != nullptr && a->collection && pl.plate.contains(p)) { return {pl.arch, QString()}; }
    }
    return {};
}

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
    const QPainterPath path = archPath(p.rect, Metrics::pier, p.rise);
    g.save();
    if (recedes(Occurrence{a.id, QString()})) { g.setOpacity(0.35); }   // Q5: Find… — what does not match recedes
    g.setPen(Qt::NoPen);
    g.setBrush(kStone);
    g.drawPath(path);
    QColor edge = kStone;
    edge.setRgbF(kStone.redF() * 0.7f, kStone.greenF() * 0.7f, kStone.blueF() * 0.7f);
    g.setPen(QPen(edge, 0.8));
    g.setBrush(Qt::NoBrush);
    g.drawPath(path);

    if (p.covers.isEmpty()) {   // an empty Collection
        QFont f = font();
        g.setFont(f);
        g.setPen(palette().color(QPalette::PlaceholderText));
        g.drawText(QRectF(p.rect.left() + Metrics::pier + Metrics::inset, p.rect.top() + p.rise * 0.7,
                          p.rect.width() - 2 * (Metrics::pier + Metrics::inset), Metrics(spacing_, 1e9).coverHeight),
                   Qt::AlignCenter, tr("Empty"));
    }
    const Occurrence match = finding_ && matchAt_ >= 0 ? matches_.value(matchAt_) : Occurrence{};
    for (const auto& c : p.covers) {
        const Occurrence o{a.id, c.first};
        if (o == match) { continue; }
        g.save();
        if (recedes(o)) { g.setOpacity(g.opacity() * 0.3); }
        paintCover(g, c.second, c.first, selection_.contains(o));
        g.restore();
    }
    for (const auto& c : p.covers) {   // Q5: the match on top of its neighbours, until S3's carousel turns to it
        if (Occurrence{a.id, c.first} == match) { paintCover(g, c.second, c.first, selection_.contains(match)); }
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
        for (auto it = selection_.crbegin(); it != selection_.crend(); ++it) {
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
    g.setClipping(false);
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

void ArcadeSurface::select(const Occurrence& o, bool extend)
{
    if (extend) {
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
    else if (r.bottom() > height() - kBottom) { scroll_->setValue(int(scroll_->value() + r.bottom() - height() + kBottom)); }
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
    if (!scroll_->isVisible()) { return; }
    scroll_->setValue(scroll_->value() - e->angleDelta().y() / 3);
}

void ArcadeSurface::mousePressEvent(QMouseEvent* e)
{
    setFocus(Qt::MouseFocusReason);
    const Occurrence o = occurrenceAt(e->position());
    if (o.arch.isEmpty()) {
        selection_.clear();
        update();
        return;
    }
    const bool extend = (e->modifiers() & (Qt::ControlModifier | Qt::ShiftModifier)) != 0;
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
        QAction* info = m->addAction(tr("Get Info…"), this, [this, id = o.work] { emit infoRequested(id); });
        info->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_I));
        m->addSeparator();
    }
    addArrangeCommands(m, o);   // S2 (ArcadeArrange.cpp)
    m->addAction(tr("Add a Work…"), this, [this] { emit chooseRequested(false); });
    m->addAction(tr("Add a Folder…"), this, [this] { emit chooseRequested(true); });
}

void ArcadeSurface::showMenuFor(const Occurrence& o, QPoint global)
{
    QMenu m(this);
    addCommands(&m, o);
    m.exec(global);
}

void ArcadeSurface::keyPressEvent(QKeyEvent* e)
{
    const QList<Occurrence> all = occurrences();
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
