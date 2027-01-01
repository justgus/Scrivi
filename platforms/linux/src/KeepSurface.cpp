#include "KeepSurface.hpp"
#include "LastFolder.hpp"

#include "KeepArtwork.hpp"
#include "KeepArtworkMenu.hpp"
#include "KeepShelf.hpp"

#include <QAccessible>
#include <QAccessibleWidget>
#include <QActionGroup>
#include <QApplication>
#include <QContextMenuEvent>
#include <QCursor>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileInfo>
#include <QLabel>
#include <QLocale>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QPushButton>
#include <QNativeGestureEvent>
#include <QSlider>
#include <QSpinBox>
#include <QTimer>
#include <QUndoStack>
#include <QWheelEvent>
#include <QWindow>
#include <QVBoxLayout>

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <optional>

namespace {

struct Form { const char* id; const char* name; };
constexpr std::array<Form, 3> kForms{{{"shortStory", "Short Story"}, {"novella", "Novella"}, {"novel", "Novel"}}};

QString formName(const QString& id)
{
    for (const Form& f : kForms) {
        if (id == QLatin1String(f.id)) { return KeepSurface::tr(f.name); }
    }
    return {};
}

QString words(qint64 n)
{
    return n == 1 ? KeepSurface::tr("1 word") : KeepSurface::tr("%1 words").arg(QLocale().toString(n));
}

QString titleOf(const QVariantMap& s)
{
    const QString t = s.value("title").toString();
    return t.isEmpty() ? KeepSurface::tr("Untitled") : t;
}

// The first named author (Apple: `ProjectSummary.penName`) — never an unnamed one.
QString penNameOf(const QVariantMap& s)
{
    for (const QVariant& a : s.value("authors").toList()) {
        const QVariantMap m = a.toMap();
        if (!m.value("unnamed").toBool()) { return m.value("displayName").toString(); }
    }
    return {};
}

enum class Cell { Filled, Empty, Cut };

// A volume's cell (Apple: `FolioConstruction.Volume.cell`): a complete volume carries no rows — every cell is filled but
// those inside a notch, the core's 90° V (FolioConstruction.cpp inNotch), restated only to DRAW the cells it omitted.
Cell cellOf(const QVariantMap& v, int row, int col)
{
    if (!v.value("complete").toBool()) {
        const QStringList rows = v.value("rows").toStringList();
        if (row >= rows.size() || col >= rows.at(row).size()) { return Cell::Empty; }
        const QChar ch = rows.at(row).at(col);
        return ch == u'#' ? Cell::Filled : ch == u' ' ? Cell::Cut : Cell::Empty;
    }
    for (const QVariant& n : v.value("notches").toList()) {
        const int centre = n.toMap().value("centre").toInt(), depth = n.toMap().value("depth").toInt();
        if (row < depth && std::abs(2 * col + 1 - 2 * centre) < 2 * (depth - row)) { return Cell::Cut; }
    }
    return Cell::Filled;
}

// A whole volume's edge: the rectangle, with each notch's V cut into the top (Apple: `SuggestionGhost.outline`).
QPainterPath outline(int w, int h, const QVariantList& notches, double c, QPointF at)
{
    QList<QVariantMap> ns;
    for (const QVariant& n : notches) { ns.append(n.toMap()); }
    std::sort(ns.begin(), ns.end(), [](const QVariantMap& a, const QVariantMap& b) {
        return a.value("centre").toInt() < b.value("centre").toInt();
    });
    QPainterPath p(at);
    for (const QVariantMap& n : ns) {
        const int centre = n.value("centre").toInt(), depth = n.value("depth").toInt();
        p.lineTo(at + QPointF((centre - depth) * c, 0));
        p.lineTo(at + QPointF(centre * c, depth * c));
        p.lineTo(at + QPointF((centre + depth) * c, 0));
    }
    p.lineTo(at + QPointF(w * c, 0));
    p.lineTo(at + QPointF(w * c, h * c));
    p.lineTo(at + QPointF(0, h * c));
    p.closeSubpath();
    return p;
}

// One volume's cells (Apple: `FolioShape.draw`). Its notches are drawn as clean Vs: each cell the core cut is drawn with
// its row, and the true V is then cut from the whole. `faint` (the primary): the envelope's empty cells show, faintly.
void drawVolume(QPainter& g, const QVariantMap& v, QPointF o, const QColor& fill, const QColor* faint, const QColor& edge,
                double edgeWidth, int w, double c, const std::function<void(QPainter&)>& paint = {})
{
    const int rows = v.value("envelopeHeight").toInt();
    QVector<bool> rowHasFill(rows, false);
    QVector<Cell> cells(rows * w);
    for (int r = 0; r < rows; ++r) {
        for (int col = 0; col < w; ++col) {
            cells[r * w + col] = cellOf(v, r, col);
            rowHasFill[r] = rowHasFill[r] || cells[r * w + col] == Cell::Filled;
        }
    }
    const auto state = [&](int r, int col) {
        const Cell cell = cells[r * w + col];
        return cell == Cell::Cut ? (rowHasFill[r] ? Cell::Filled : Cell::Empty) : cell;
    };
    const auto drawn = [&](int r, int col) {
        if (r < 0 || r >= rows || col < 0 || col >= w) { return false; }
        return faint == nullptr ? state(r, col) == Cell::Filled : true;
    };
    QPainterPath filled, empty, edges;
    filled.setFillRule(Qt::WindingFill);   // the cells overlap by a hair: odd-even would punch a grid of holes
    empty.setFillRule(Qt::WindingFill);
    for (int r = 0; r < rows; ++r) {
        for (int col = 0; col < w; ++col) {
            if (!drawn(r, col) && state(r, col) != Cell::Empty) { continue; }
            const double x = o.x() + col * c, y = o.y() + r * c;
            const QRectF rect(x - 0.25, y - 0.25, c + 0.5, c + 0.5);   // a hair over each cell: no seams
            (state(r, col) == Cell::Filled ? filled : empty).addRect(rect);
            if (!drawn(r, col)) { continue; }
            if (!drawn(r - 1, col)) { edges.moveTo(x, y); edges.lineTo(x + c, y); }
            if (!drawn(r + 1, col)) { edges.moveTo(x, y + c); edges.lineTo(x + c, y + c); }
            if (!drawn(r, col - 1)) { edges.moveTo(x, y); edges.lineTo(x, y + c); }
            if (!drawn(r, col + 1)) { edges.moveTo(x + c, y); edges.lineTo(x + c, y + c); }
        }
    }
    QPainterPath keep, vees;
    keep.addRect(QRectF(o.x() - c, o.y() - c, (w + 2) * c, (rows + 2) * c));
    for (const QVariant& nv : v.value("notches").toList()) {
        if (rows == 0 || (faint == nullptr && !rowHasFill[0])) { continue; }
        const int centre = nv.toMap().value("centre").toInt(), depth = nv.toMap().value("depth").toInt();
        const QPointF l(o.x() + (centre - depth) * c, o.y()), rt(o.x() + (centre + depth) * c, o.y());
        const QPointF tip(o.x() + centre * c, o.y() + depth * c);
        QPainterPath tri(l);
        tri.lineTo(tip);
        tri.lineTo(rt);
        tri.closeSubpath();
        keep = keep.subtracted(tri);
        vees.moveTo(l);
        vees.lineTo(tip);
        vees.lineTo(rt);
    }
    g.save();
    g.setClipPath(keep, Qt::IntersectClip);
    g.setPen(Qt::NoPen);
    if (faint != nullptr) { g.fillPath(empty, *faint); }
    g.fillPath(filled, fill);
    if (paint) {   // SP-257: the artwork, only where the Folio has grown (K24: revealed progressively)
        g.save();
        g.setClipPath(filled, Qt::IntersectClip);
        g.translate(o);
        paint(g);
        g.restore();
    }
    g.strokePath(edges, QPen(edge, edgeWidth, Qt::SolidLine, Qt::SquareCap));   // per-cell segments that meet
    g.restore();
    g.strokePath(vees, QPen(edge, edgeWidth));
}

// Text centred in `box`, wrapped to at most `maxLines`; with `shrink`, the size steps down (to 40 %) until it fits — the
// title always inside its boundary (K24).
// SP-257 (the Mac's FolioShape.glyphSquare): the glyph's square — centred across the Folio, in the rows between any notch and
// the title's scrim at the foot (SP-250 Q7).
constexpr int kScrimRows = 11;
QRectF glyphSquare(const QVariantMap& v, int w, double c)
{
    int deepest = 0;
    const QVariantList notches = v.value("notches").toList();
    for (const QVariant& n : notches) { deepest = std::max(deepest, n.toMap().value("depth").toInt()); }
    const double top = notches.isEmpty() ? 2.0 : deepest + 1.0;
    const double side = std::max(std::min(double(w) - 4, v.value("envelopeHeight").toInt() - top - kScrimRows), 8.0) * c;
    return {(w * c - side) / 2, top * c, side, side};
}

// What fills the Folio's grown cells over its field: a design drawing itself in, a cover cut at its focus, or the committed
// glyph or design in its square (the Mac's FolioShape.painter). Coordinates from the volume's top-left.
std::function<void(QPainter&)> artPainter(const QVariantMap& v, int w, double c, const std::optional<KeepModel::Art>& art,
                                          const std::optional<KeepModel::DrawIn>& drawIn)
{
    const QRectF square = glyphSquare(v, w, c);
    if (drawIn) {
        const int count = drawIn->design.value("strokes").toList().size();
        const int shown = int(std::ceil(drawIn->progress * count));
        return [design = drawIn->design, square, shown](QPainter& g) { KeepArtwork::drawStrokes(g, design, square, shown); };
    }
    if (!art) { return {}; }
    if (art->mode == QLatin1String("cover")) {   // D3: the whole Folio, aspect-fill, the overflow cut at the focus — never stretched
        const double fw = w * c, fh = v.value("envelopeHeight").toInt() * c;
        const double iw = art->image.width(), ih = art->image.height();
        const double k = std::max(fw / iw, fh / ih), dw = iw * k, dh = ih * k;
        const QRectF rect(-(dw - fw) * art->focus.x(), -(dh - fh) * art->focus.y(), dw, dh);
        return [image = art->image, rect](QPainter& g) {
            g.setRenderHint(QPainter::SmoothPixmapTransform);
            g.drawImage(rect, image);
        };
    }
    return [image = art->image, square](QPainter& g) {
        g.setRenderHint(QPainter::SmoothPixmapTransform);
        g.drawImage(square, image);
    };
}

double drawLines(QPainter& g, const QString& text, QFont font, const QColor& colour, QRectF box, int maxLines, bool shrink,
                 bool measureOnly)
{
    const double base = font.pointSizeF();
    QRectF need;
    for (double k = 1.0; k >= 0.4; k -= 0.05) {
        font.setPointSizeF(std::max(1.0, base * k));
        const QFontMetricsF fm(font);
        need = fm.boundingRect(QRectF(0, 0, box.width(), 1e6), Qt::TextWordWrap | Qt::AlignHCenter, text);
        if (!shrink || need.height() <= fm.lineSpacing() * maxLines + 0.5) { break; }
    }
    const QFontMetricsF fm(font);
    const double h = std::min(need.height(), fm.lineSpacing() * maxLines);
    if (!measureOnly) {
        g.setFont(font);
        g.setPen(colour);
        g.save();
        g.setClipRect(QRectF(box.x(), box.y(), box.width(), h + 1));
        g.drawText(QRectF(box.x(), box.y(), box.width(), 1e6), Qt::TextWordWrap | Qt::AlignHCenter, text);
        g.restore();
    }
    return h;
}

// ---- AT-SPI: each Folio a child of the surface (L13) -------------------------------------------------------------------

class FolioAccessible : public QAccessibleInterface, public QAccessibleActionInterface
{
public:
    FolioAccessible(KeepSurface* s, QString id) : surface_(s), id_(std::move(id)) {}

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
        if (t == QAccessible::Name) { return surface_->nameOf(id_); }
        if (t == QAccessible::Description) {
            const KeepModel::Card c = surface_->model()->card(id_);
            if (c.state == KeepModel::CardState::Unavailable) { return KeepSurface::tr("Not available. %1").arg(c.reason); }
            if (c.state == KeepModel::CardState::Ready) {
                const QString pen = penNameOf(c.summary);
                const QString art = KeepArtworkMenu::describe(surface_->model(), id_);   // SP-257 Q7
                return (pen.isEmpty() ? QString() : pen + QStringLiteral(", ")) + words(c.summary.value("wordCount").toLongLong())
                     + QStringLiteral(", ") + formName(c.summary.value("form").toString())
                     + (art.isEmpty() ? QString() : QStringLiteral(", ") + art);
            }
        }
        return {};
    }
    void setText(QAccessible::Text, const QString&) override {}
    QRect rect() const override
    {
        if (!surface_) { return {}; }
        for (const KeepModel::Work& w : surface_->model()->surfaceWorks()) {
            if (w.projectID == id_) {
                const QRect r = surface_->rectOf(w).toAlignedRect();
                return QRect(surface_->mapToGlobal(r.topLeft()), r.size());
            }
        }
        return {};
    }
    QAccessible::Role role() const override { return QAccessible::Button; }
    QAccessible::State state() const override
    {
        QAccessible::State s;
        s.focusable = s.selectable = true;
        const bool selected = surface_ && surface_->model()->selectedID() == id_;
        s.selected = selected;
        s.focused = selected && surface_->hasFocus();
        s.disabled = surface_ && surface_->model()->card(id_).state == KeepModel::CardState::Unavailable;
        return s;
    }
    void* interface_cast(QAccessible::InterfaceType t) override
    {
        return t == QAccessible::ActionInterface ? static_cast<QAccessibleActionInterface*>(this) : nullptr;
    }
    QStringList actionNames() const override
    {
        return QStringList{pressAction(), showMenuAction()} + (surface_ ? surface_->commandsFor(id_) : QStringList());
    }
    void doAction(const QString& name) override
    {
        if (!surface_) { return; }
        if (name == pressAction()) {
            surface_->model()->select(id_);
            emit surface_->openRequested(id_);
        } else if (name == showMenuAction()) {
            surface_->model()->select(id_);
            surface_->showMenuFor(id_, rect().center());
        } else {
            surface_->perform(id_, name);   // SP-255 Q4: every gesture's command
        }
    }
    QStringList keyBindingsForAction(const QString&) const override { return {}; }

    int index() const
    {
        if (!surface_) { return -1; }
        const QList<KeepModel::Work> ws = surface_->model()->surfaceWorks();
        for (int i = 0; i < ws.size(); ++i) {
            if (ws.at(i).projectID == id_) { return i; }
        }
        return -1;
    }

private:
    QPointer<KeepSurface> surface_;
    QString id_;
};

class KeepSurfaceAccessible : public QAccessibleWidget
{
public:
    explicit KeepSurfaceAccessible(KeepSurface* s) : QAccessibleWidget(s, QAccessible::Client, KeepSurface::tr("The Keep")) {}
    ~KeepSurfaceAccessible() override
    {
        for (const QAccessible::Id id : std::as_const(children_)) { QAccessible::deleteAccessibleInterface(id); }
    }
    KeepSurface* surface() const { return static_cast<KeepSurface*>(widget()); }
    int childCount() const override { return int(surface()->model()->surfaceWorks().size()); }
    QAccessibleInterface* child(int i) const override
    {
        const QList<KeepModel::Work> ws = surface()->model()->surfaceWorks();
        return i >= 0 && i < ws.size() ? folio(ws.at(i).projectID) : nullptr;
    }
    int indexOfChild(const QAccessibleInterface* c) const override
    {
        const auto* f = dynamic_cast<const FolioAccessible*>(c);
        return f != nullptr ? f->index() : -1;
    }
    QAccessibleInterface* childAt(int x, int y) const override
    {
        const QString id = surface()->workAt(surface()->mapFromGlobal(QPoint(x, y)));
        return id.isEmpty() ? nullptr : folio(id);
    }
    QAccessibleInterface* focusChild() const override
    {
        const QString id = surface()->model()->selectedID();
        return id.isEmpty() || !surface()->hasFocus() ? nullptr : folio(id);
    }
    QAccessibleInterface* folio(const QString& id) const
    {
        if (!children_.contains(id)) {
            children_.insert(id, QAccessible::registerAccessibleInterface(new FolioAccessible(surface(), id)));
        }
        return QAccessible::accessibleInterface(children_.value(id));
    }

private:
    mutable QHash<QString, QAccessible::Id> children_;
};

QAccessibleInterface* keepFactory(const QString& className, QObject* object)
{
    if (className == QLatin1String("KeepSurface") && object != nullptr && object->isWidgetType()) {
        return new KeepSurfaceAccessible(static_cast<KeepSurface*>(object));
    }
    return nullptr;
}

} // namespace

KeepSurface::KeepSurface(KeepModel* model, QWidget* parent) : QWidget(parent), model_(model)
{
    static const bool installed = [] { QAccessible::installFactory(keepFactory); return true; }();
    (void)installed;
    setFocusPolicy(Qt::StrongFocus);
    setAccessibleName(tr("The Keep"));
    connect(model_, &KeepModel::changed, this, qOverload<>(&QWidget::update));
    groundTimer_.setInterval(KeepModel::kGroundFrameMs);
    connect(&groundTimer_, &QTimer::timeout, this, [this] {
        if (LastFolder::dialogUp()) { return; }
        update();
        updateGround();   // a recomposition or the Awakening ends by itself
    });
    connect(model_, &KeepModel::changed, this, &KeepSurface::updateGround);
    connect(qGuiApp, &QGuiApplication::applicationStateChanged, this, &KeepSurface::updateGround);
}

void KeepSurface::showEvent(QShowEvent* e)
{
    QWidget::showEvent(e);
    if (!watchingWindow_ && window()->windowHandle() != nullptr) {   // minimized or hidden: no frames (AC13)
        watchingWindow_ = true;
        connect(window()->windowHandle(), &QWindow::visibilityChanged, this, &KeepSurface::updateGround);
    }
    updateGround();
}

void KeepSurface::hideEvent(QHideEvent* e)
{
    QWidget::hideEvent(e);
    updateGround();
}

// SP-258 Q9: frames only when the Keep can be seen — its window shown, exposed and not minimized, the app active, the Keep
// (not another destination) showing — and something on the Ground moves.
void KeepSurface::updateGround()
{
    const QWindow* win = window()->windowHandle();
    const bool seen = isVisible() && win != nullptr && win->isExposed() && win->visibility() != QWindow::Minimized
                      && QGuiApplication::applicationState() == Qt::ApplicationActive;
    if (seen) { model_->awaken(); }   // R2-Q1: the Keep's first presentation in this launch
    const bool run = seen && model_->groundMoves();
    if (run && !groundTimer_.isActive()) { groundTimer_.start(); }
    if (!run && groundTimer_.isActive()) {
        groundTimer_.stop();
        update();   // the last state, drawn still
    }
}

double KeepSurface::scale() const
{
    return std::min(width() / KeepModel::kSurfaceWidth, height() / KeepModel::kSurfaceHeight);
}

QPointF KeepSurface::origin() const
{
    const double k = scale();
    return {(width() - KeepModel::kSurfaceWidth * k) / 2, (height() - KeepModel::kSurfaceHeight * k) / 2};
}

QRectF KeepSurface::rectOf(const KeepModel::Work& w) const
{
    const double k = scale();
    const QSizeF s = model_->size(w);
    return {origin() + QPointF(w.x, w.y) * k, s * k};
}

QString KeepSurface::workAt(const QPointF& p) const
{
    const QList<KeepModel::Work> ws = model_->surfaceWorks();
    for (auto it = ws.rbegin(); it != ws.rend(); ++it) {   // front first
        if (rectOf(*it).contains(p)) { return it->projectID; }
    }
    return {};
}

QString KeepSurface::nameOf(const QString& id) const
{
    const KeepModel::Card c = model_->card(id);
    if (c.state == KeepModel::CardState::Ready) {
        const QString folder = model_->folderOf(model_->work(id));
        return folder.isEmpty() ? titleOf(c.summary) : titleOf(c.summary) + QStringLiteral(", ") + folder;
    }
    for (const KeepModel::Work& w : model_->surfaceWorks()) {
        if (w.projectID == id) { return QFileInfo(w.lastPath).completeBaseName(); }
    }
    return {};
}

const QVariantList& KeepSurface::weaveBase(const QVariantMap& weave, int slot)
{
    WeaveBase& b = weaveBase_[slot];
    if (!b.weave.isSharedWith(weave) || b.size != size()) {
        b = {weave, size(), KeepWeave::restCrossings(weaveBridge_, weave, size())};
    }
    return b.crossings;
}

void KeepSurface::paintBackdrop(QPainter& g, const QRect& rect, bool dark)
{
    // The Landing's warm grey with a little depth (user, 2026-11-02: GNOME draws no shadow for Qt's frame on Wayland, so a
    // window in the system colour could not be told from a project window). The Ground replaces it in S5.
    QLinearGradient bg(0, 0, 0, rect.height());
    bg.setColorAt(0, backdropAt(0, dark));
    bg.setColorAt(1, backdropAt(1, dark));
    g.fillRect(rect, bg);
}

QColor KeepSurface::backdropAt(double f, bool dark)
{
    const QColor a(dark ? 0x45403b : 0xece7e0), b(dark ? 0x2e2a27 : 0xd8d1c7);
    const auto mid = [f](int from, int to) { return int(std::lround(from + (to - from) * std::clamp(f, 0.0, 1.0))); };
    return {mid(a.red(), b.red()), mid(a.green(), b.green()), mid(a.blue(), b.blue())};
}

void KeepSurface::paintEvent(QPaintEvent*)
{
    QPainter g(this);
    g.setRenderHint(QPainter::Antialiasing);
    const bool dark = palette().color(QPalette::Window).lightness() < 128;
    paintBackdrop(g, rect(), dark);

    // SP-258 (T-0758, T-0759): the Ground over the backdrop, under the Folios; never taking input (VIS-04).
    if (const QVariantMap ground = model_->ground(); !ground.isEmpty()) {
        const KeepGround::Style style = model_->groundStyle(dark);
        const double t = KeepGround::clockNow();
        if (const std::optional<double> ms = model_->awakeningMs()) {
            KeepGround::draw(g, ground, t, style, size(), std::min(1.0, *ms / KeepModel::kGroundDrawMs));
        } else if (const std::optional<double> p = model_->groundChange()) {
            KeepGround::drawChange(g, model_->previousGround(), ground, *p, t, style, size());
        } else {
            KeepGround::draw(g, ground, t, style, size());
        }
        // SP-259 (T-0763): the Weave above the Ground and under the Folios (VIS-03), never taking input; still only when both are.
        if (const QVariantMap weave = model_->weave(); !weave.isEmpty()) {
            const double activity = model_->weaveActivity();
            if (const std::optional<double> ms = model_->awakeningMs()) {
                // R2-Q2: the threads trace after the Ground has begun; the nodes bloom last.
                const double drawn = std::clamp((*ms - KeepModel::kWeaveDrawStartMs) / double(KeepModel::kGroundDrawMs - KeepModel::kWeaveDrawStartMs), 0.0, 1.0);
                const double bloom = std::clamp((*ms - KeepModel::kGroundDrawMs) / double(KeepModel::kAwakeningMs - KeepModel::kGroundDrawMs), 0.0, 1.0);
                KeepWeave::draw(g, weaveBridge_, weave, weaveBase(weave, 0), t, activity, dark, size(), 1, drawn, bloom);
            } else if (const std::optional<double> p = model_->groundChange()) {
                const double q = *p * *p * (3 - 2 * *p);   // SP-253 Q5: the old Weave fades as the new one comes
                if (const QVariantMap old = model_->previousWeave(); !old.isEmpty()) {
                    KeepWeave::draw(g, weaveBridge_, old, weaveBase(old, 1), t, activity, dark, size(), 1 - q);
                }
                KeepWeave::draw(g, weaveBridge_, weave, weaveBase(weave, 0), t, activity, dark, size(), q);
            } else {
                const double k = scale();
                QList<KeepWeave::Touch> touches = model_->weaveTouches();
                for (KeepWeave::Touch& touch : touches) { touch.at = origin() + touch.at * k; }
                KeepWeave::draw(g, weaveBridge_, weave, weaveBase(weave, 0), t, activity, dark, size(), 1, 1, 1, touches,
                                KeepModel::kCardWidth * k);   // a disturbance spreads about a Folio's width
            }
        }
    }

    const QString floating = floating_ != nullptr && floating_->isVisible() ? dragged_ : QString();
    for (const KeepModel::Work& w : model_->surfaceWorks()) {
        if (w.projectID == floating || w.projectID == withheld_) { continue; }   // a Folio in hand is drawn above the Shelf instead
        const double a = model_->arrival(w.projectID);
        if (a >= 1) {
            const double k = scale();
            QVariantList looks = folioLooks(*model_, w, k, model_->selectedID() == w.projectID, palette());
            if (looks.isEmpty()) {
                paintWork(g, w, {});
            } else {
                looks << font().toString();
                pictures_.paint(g, w.projectID, std::move(looks), folioExtent(w, rectOf(w), k), [&](QPainter& p) { paintWork(p, w, {}); });
            }
            continue;
        }
        // R2-Q2: arriving with the Awakening — faded up, settling from slightly smaller.
        const QPointF c = rectOf(w).center();
        g.save();
        g.setOpacity(a);
        g.translate(c);
        g.scale(0.92 + 0.08 * a, 0.92 + 0.08 * a);
        g.translate(-c);
        paintWork(g, w, {});
        g.restore();
    }
    pictures_.sweep();
}

QVariantList KeepSurface::folioLooks(const KeepModel& model, const KeepModel::Work& w, double k, bool selected, const QPalette& palette)
{
    if (model.drawingIn(w.id)) { return {}; }
    const KeepModel::Card card = model.card(w.id);
    QVariantList looks{model.folio(w.id), model.ghost(w.id), card.summary, int(card.state), card.reason, w.lastPath, model.folderOf(w), w.scale * k, selected,
                       palette.cacheKey()};
    if (const std::optional<KeepModel::Art> art = model.art(w.id)) {
        looks << art->entryID << art->image.cacheKey() << art->mode << art->focus << art->field << art->fieldDark << art->ink;
    }
    return looks;
}

QRectF KeepSurface::folioExtent(const KeepModel::Work& w, const QRectF& r, double k)
{
    const double lift = KeepModel::kBehindStep * KeepModel::kCardWidth * w.scale * k / KeepModel::kGridWidth;
    return r.adjusted(-lift - 3, -lift - 3, 3, 2 * k * w.scale + 3);
}

// SP-304: the Folio alone, in `r`.
void KeepSurface::paintFolio(QPainter& g, const KeepModel& model, const KeepModel::Work& w, const QRectF& r, double k, bool selected,
                             const QPalette& palette)
{
    const bool dark = palette.color(QPalette::Window).lightness() < 128;
    // SP-254 step 4 (user, 2026-12-01: "stronger contrast on both platforms" — mostly in Dark Mode): the envelope's unwritten
    // cells in a tone of their own, not the paper made faint (~9 levels from it, and in Dark Mode the paper was darker than the
    // Keep's grey), so growth shows. The same tones as the Mac's FolioShape.
    const QColor paper = dark ? QColor::fromRgbF(0.32, 0.32, 0.32) : QColor::fromRgbF(0.985, 0.972, 0.945);
    const QColor faint = dark ? QColor::fromRgbF(0.17, 0.17, 0.17, 0.6) : QColor::fromRgbF(0.86, 0.83, 0.78, 0.6);
    // SP-257 (the Mac's SP-250 Q7): with art, the field fills the grown cells and the volumes behind take it, darker.
    const std::optional<KeepModel::Art> art = model.art(w.id);
    const std::optional<KeepModel::DrawIn> drawIn = model.drawingIn(w.id);
    const QColor volumePaper = art ? art->fieldDark
                                   : dark ? QColor::fromRgbF(0.16, 0.16, 0.16) : QColor::fromRgbF(0.87, 0.84, 0.79);
    QColor secondary = palette.color(QPalette::WindowText);
    secondary.setAlphaF(0.3);
    const QColor accent = palette.color(QPalette::Highlight);

    const double c = KeepModel::kCardWidth * w.scale * k / KeepModel::kGridWidth;
    const QVariantMap f = model.folio(w.id);
    const KeepModel::Card card = model.card(w.id);
    const QColor edge = selected ? accent : secondary;
    const double edgeWidth = selected ? 2.5 : 1.0;
    const int gw = KeepModel::kGridWidth;
    const double opacity = g.opacity();   // the Awakening's, while a Folio arrives
    g.setOpacity(opacity * (card.state == KeepModel::CardState::Unavailable ? 0.55 : 1.0));

    // SP-247 Q12: the suggested form as a ghost — apart, up and to the left, behind the work.
    const QVariantMap ghost = model.ghost(w.id);
    if (!ghost.isEmpty()) {
        const double lift = KeepModel::kBehindStep * c;
        const QPainterPath p = outline(gw, ghost.value("envelopeHeight").toInt(), ghost.value("notches").toList(), c,
                                       r.topLeft() - QPointF(lift, lift));
        QColor tint = accent;
        tint.setAlphaF(0.07);
        g.fillPath(p, tint);
        tint.setAlphaF(0.55);
        QPen dash(tint, 1.2);
        dash.setDashPattern({5 / 1.2, 4 / 1.2});
        g.strokePath(p, dash);
    }

    if (f.isEmpty()) {   // not read yet: the nascent envelope
        const QRectF nascent(r.topLeft(), QSizeF(gw * c, KeepModel::kNascentHeight * c));
        g.fillRect(nascent, faint);
        g.setPen(QPen(edge, edgeWidth));
        g.drawRect(nascent);
    } else {
        const QVariantMap primary = f.value("primary").toMap();
        // A soft shadow under the primary (the Mac's `.shadow`).
        g.fillPath(outline(gw, primary.value("envelopeHeight").toInt(), primary.value("notches").toList(), c,
                           r.topLeft() + QPointF(0, 2 * k * w.scale)),
                   QColor(0, 0, 0, 30));
        // SP-247 Q13/Q15: volumes stand behind, each `behindStep` cells right and down; the hindmost grows. Back to front.
        const double stepPx = KeepModel::kBehindStep * c;
        const int retired = f.value("retiredCount").toInt();
        const bool elided = f.value("elided").toBool();
        const int hindmost = retired + (f.contains("growing") ? 1 : 0);
        if (f.contains("growing")) {
            drawVolume(g, f.value("growing").toMap(), r.topLeft() + QPointF(hindmost * stepPx, hindmost * stepPx),
                       volumePaper, nullptr, secondary, 1, gw, c);
        }
        const int gh = f.value("grid").toMap().value("height").toInt();
        for (int i = retired; i > 0; --i) {
            if (elided && i > 3 && i != hindmost) { continue; }
            const QPainterPath sheet = outline(gw, gh, primary.value("notches").toList(), c,
                                               r.topLeft() + QPointF(i * stepPx, i * stepPx));
            g.fillPath(sheet, volumePaper);
            g.strokePath(sheet, QPen(secondary, 1));
        }
        if (elided) {   // ⋱ down the stack's diagonal
            for (double t : {3.75, 4.5, 5.25}) {
                const QPointF p = r.topLeft() + QPointF(gw * c + t * stepPx, gh * c + t * stepPx);
                g.setPen(Qt::NoPen);
                g.setBrush(secondary);
                g.drawEllipse(p, 0.6 * c, 0.6 * c);
            }
        }
        QColor field = art ? art->field : paper;
        if (drawIn) { field = QColor(drawIn->design.value("colour").toMap().value("field").toString()); }
        drawVolume(g, primary, r.topLeft(), field, &faint, edge, edgeWidth, gw, c, artPainter(primary, gw, c, art, drawIn));
    }
    g.setOpacity(opacity);
}

// One work's Folio and its writing, `shift` from where the Keep puts it (a floating Folio is drawn at its own origin).
void KeepSurface::paintWork(QPainter& g, KeepModel::Work w, QPointF shift) const
{
    const double k = scale();
    const QRectF r = rectOf(w).translated(shift);
    paintFolio(g, *model_, w, r, k, model_->selectedID() == w.projectID, palette());

    const bool dark = palette().color(QPalette::Window).lightness() < 128;
    const std::optional<KeepModel::Art> art = model_->art(w.projectID);
    const double c = KeepModel::kCardWidth * w.scale * k / KeepModel::kGridWidth;
    const QVariantMap f = model_->folio(w.projectID);
    const KeepModel::Card card = model_->card(w.projectID);
    const int gw = KeepModel::kGridWidth;
    const double opacity = g.opacity();   // the Awakening's, while a Folio arrives
    g.setOpacity(opacity * (card.state == KeepModel::CardState::Unavailable ? 0.55 : 1.0));

    // The writing, in the nascent 3:2 area below any notch: inside the Folio at every stage (K24). Q4's tiers by width.
    // With art (SP-250 Q7), it sits at the Folio's foot on a scrim that HUGS it — a two-line title, no chapter/scene tier.
    const bool notched = !f.value("primary").toMap().value("notches").toList().isEmpty();
    const bool compact = art.has_value() && !f.isEmpty();
    const double top = (notched ? 7.2 : 2.4) * c;
    QRectF box(r.left() + 3 * c, r.top() + top, (gw - 6) * c, KeepModel::kNascentHeight * c - top - 2.4 * c);
    if (compact) { box = QRectF(r.left() + 3.5 * c, r.top(), (gw - 7) * c, f.value("primary").toMap().value("envelopeHeight").toInt() * c); }
    const double onScreen = KeepModel::kCardWidth * w.scale * k, pt = k * w.scale;
    const QColor ink = palette().color(QPalette::Text);
    QColor quiet = ink;
    quiet.setAlphaF(0.6);
    QColor quieter = ink;
    quieter.setAlphaF(0.4);
    struct Line { QString text; QFont font; QColor colour; int lines; bool shrink; };
    QList<Line> lines;
    QFont ui = font();
    const auto sized = [&](double size, QFont::Weight weight, bool serif = false) {
        QFont fnt = ui;
        if (serif) {
            fnt.setFamily(QStringLiteral("serif"));
            fnt.setStyleHint(QFont::Serif);
        }
        fnt.setPointSizeF(std::max(1.0, size * pt * 0.75));   // the Mac's points at 96 dpi
        fnt.setWeight(weight);
        return fnt;
    };
    if (card.state == KeepModel::CardState::Ready) {
        const QVariantMap& s = card.summary;
        lines.append({titleOf(s), sized(22, QFont::DemiBold, true), ink, compact ? 2 : 3, true});
        if (const QString folder = model_->folderOf(w); !folder.isEmpty()) { lines.append({folder, sized(13, QFont::Normal), quiet, 2, true}); }   // SP-314 Q11
        if (onScreen >= 100) {
            const QString pen = penNameOf(s);
            if (!pen.isEmpty()) { lines.append({pen, sized(14, QFont::Normal), quiet, 1, false}); }
            lines.append({words(s.value("wordCount").toLongLong()), sized(12, QFont::Normal), quiet, 1, false});
        }
        if (!compact && onScreen >= 200) {
            const int ch = s.value("chapterCount").toInt(), sc = s.value("sceneCount").toInt();
            QStringList parts{ch == 1 ? tr("1 chapter") : tr("%1 chapters").arg(ch),
                              sc == 1 ? tr("1 scene") : tr("%1 scenes").arg(sc)};
            if (f.value("volumeCount").toInt() > 1) { parts.append(tr("%1 volumes").arg(f.value("volumeCount").toInt())); }
            QString detail = parts.join(QStringLiteral(" · "));
            const QString next = formName(s.value("suggestion").toString());
            if (!next.isEmpty()) { detail += QLatin1Char('\n') + tr("could be a %1").arg(next.toLower()); }
            lines.append({detail, sized(11, QFont::Normal), quieter, 2, true});
        }
    } else if (card.state == KeepModel::CardState::Unavailable) {
        lines.append({QFileInfo(w.lastPath).fileName(), sized(18, QFont::DemiBold), ink, 2, true});
        lines.append({tr("Not available"), sized(13, QFont::Medium), ink, 1, false});
        lines.append({card.reason, sized(11, QFont::Normal), quiet, 3, true});
    } else {
        lines.append({QStringLiteral("…"), sized(18, QFont::Normal), quiet, 1, false});
    }
    const double gap = 5 * pt;
    double total = -gap;
    for (const Line& l : lines) { total += gap + drawLines(g, l.text, l.font, l.colour, box, l.lines, l.shrink, true); }
    double y = box.top() + std::max(0.0, (box.height() - total) / 2);
    if (compact) {   // the scrim stands on the Folio's foot (a cell above it) and grows upward with its writing
        const double padV = 0.8 * c;
        const double bottom = box.bottom() - c - padV;
        y = bottom - total - gap;
        box = QRectF(box.left(), y + gap - padV / 2, box.width(), total + padV);
        QColor scrim = dark ? QColor::fromRgbF(0.16, 0.16, 0.16, 0.86) : QColor::fromRgbF(0.98, 0.97, 0.95, 0.86);
        QPainterPath sp;
        sp.addRoundedRect(QRectF(r.left() + 2 * c, y + gap - padV, (gw - 4) * c, total + 2 * padV), 1.2 * c, 1.2 * c);
        g.fillPath(sp, scrim);
    }
    g.save();
    g.setClipRect(box.adjusted(-1, -1, 1, 1));
    for (const Line& l : lines) {
        y += gap + drawLines(g, l.text, l.font, l.colour, QRectF(box.left(), y, box.width(), box.bottom() - y), l.lines,
                             l.shrink, false);
    }
    g.restore();
    g.setOpacity(opacity);
}

void KeepSurface::mousePressEvent(QMouseEvent* e)
{
    setFocus(Qt::MouseFocusReason);
    model_->setShelfExpanded(false);   // SP-249 Q1: a click on the Keep closes the open Shelf
    const QString id = workAt(e->position());
    if (id.isEmpty()) {
        model_->clearSelection();
        announceFocus();
        return;
    }
    if (e->button() == Qt::LeftButton) {   // a click or a drag: which, the move decides
        pressID_ = id;
        pressAt_ = e->position();
        const KeepModel::Work w = model_->work(id);
        pressWork_ = QPointF(w.x, w.y);
        dragging_ = false;
    }
}

void KeepSurface::mouseMoveEvent(QMouseEvent* e)
{
    if (pressID_.isEmpty() || !(e->buttons() & Qt::LeftButton)) { return; }
    if (!dragging_) {
        if ((e->position() - pressAt_).manhattanLength() < QApplication::startDragDistance()) { return; }
        dragging_ = true;   // T-0717 (K22.1): a drag repositions; it brings the work forward, as a click does
        shake_ = {};
        model_->beginDrag(pressID_);
        floatFolio(pressID_);
    }
    const QPointF to = pressWork_ + (e->position() - pressAt_) / scale();
    model_->dragTo(pressID_, to.x(), to.y());
    model_->holdWeave(to + QPointF(model_->size(model_->work(pressID_)).width() / 2,
                                   model_->size(model_->work(pressID_)).height() / 2));   // SP-259 Q6: travelling with it
    floatFolio(pressID_);
    if (shelf_ != nullptr) { shelf_->dragOver(e->globalPosition().toPoint()); }   // SP-249 Q14: it opens, a gap shows
    if (shake_.feed(e->position(), e->timestamp())) { model_->rummage(pressID_); }   // SP-248 Q5: aside, never Z
}

void KeepSurface::mouseReleaseEvent(QMouseEvent* e)
{
    if (e->button() != Qt::LeftButton || pressID_.isEmpty()) { return; }
    if (dragging_) {
        model_->releaseWeave();   // relaxed smoothly, never springing back
        const std::optional<int> slot = shelf_ != nullptr ? shelf_->dragOver(e->globalPosition().toPoint()) : std::nullopt;
        if (slot) {
            model_->placeOnShelf(pressID_, *slot);   // dropped on the Shelf: there, and nothing else of the drag moves (Q2)
        } else {
            model_->endDrag();   // the drag, its bring-forward and any push: ONE write, one undo entry (SP-248 Q1)
        }
        if (shelf_ != nullptr) { shelf_->endDrag(); }
        if (floating_ != nullptr) { floating_->hide(); }
        dragged_.clear();
        update();
    } else {
        model_->select(pressID_);   // selects and brings forward (SP-246 Q6) — never an undo entry
    }
    pressID_.clear();
    dragging_ = false;
    announceFocus();
}

// SP-255 Q6 (Epic Q6): Ctrl+wheel over a Folio — each notch ×1.1; a touchpad's pixel deltas pro rata.
void KeepSurface::wheelEvent(QWheelEvent* e)
{
    const QString id = workAt(e->position());
    if (!(e->modifiers() & Qt::ControlModifier) || id.isEmpty()) {
        e->ignore();
        return;
    }
    const double notches = e->angleDelta().y() / 120.0;
    if (notches != 0) { model_->scrollScale(id, notches); }
    e->accept();
}

bool KeepSurface::event(QEvent* e)
{
    // A pinch where Qt delivers one (a touchpad on a local session) — never the only way (Epic Q6).
    if (e->type() == QEvent::NativeGesture) {
        auto* g = static_cast<QNativeGestureEvent*>(e);
        if (g->gestureType() == Qt::ZoomNativeGesture) {
            if (pinchID_.isEmpty()) { pinchID_ = workAt(g->position()); }
            if (!pinchID_.isEmpty()) { model_->scaleLocally(pinchID_, model_->work(pinchID_).scale * (1 + g->value())); }
            return true;
        }
        if (g->gestureType() == Qt::EndNativeGesture && !pinchID_.isEmpty()) {
            pinchID_.clear();
            model_->commit(tr("Change Size"));
            return true;
        }
    }
    return QWidget::event(e);
}

bool KeepSurface::Shake::feed(QPointF p, qint64 ms)
{
    const std::optional<QPointF> was = last;
    last = p;
    if (!was) { return false; }
    bool turned = false;
    const auto step = [&](double d, int& dir) {
        if (std::abs(d) < 2) { return; }   // smaller steps are jitter
        const int sign = d > 0 ? 1 : -1;
        if (dir == -sign) { turned = true; }
        dir = sign;
    };
    step(p.x() - was->x(), dx);
    step(p.y() - was->y(), dy);
    if (!turned) { return false; }
    turns.erase(std::remove_if(turns.begin(), turns.end(), [ms](qint64 t) { return ms - t > 600; }), turns.end());
    turns.append(ms);
    if (turns.size() < 3) { return false; }
    turns.clear();
    return true;
}

namespace {
// The Folio in hand, on a layer above the Shelf: it paints the surface's own drawing of it.
class FloatingFolio : public QWidget
{
public:
    FloatingFolio(const KeepSurface* s, QWidget* parent) : QWidget(parent), surface_(s)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_TranslucentBackground);
    }
    QString id;
    QPointF origin;   // its top-left in the surface
protected:
    void paintEvent(QPaintEvent*) override
    {
        const KeepModel::Work w = surface_->model()->work(id);
        if (w.projectID.isEmpty()) { return; }
        QPainter g(this);
        g.setRenderHint(QPainter::Antialiasing);
        surface_->paintWork(g, w, -origin);
    }
private:
    const KeepSurface* surface_;
};
} // namespace

void KeepSurface::floatFolio(const QString& id)
{
    if (parentWidget() == nullptr || parentWidget()->parentWidget() == nullptr) { return; }
    QWidget* layer = parentWidget()->parentWidget();   // the Keep window's page, above the stack and the Shelf
    if (floating_ == nullptr) { floating_ = new FloatingFolio(this, layer); }
    auto* f = static_cast<FloatingFolio*>(floating_);
    dragged_ = id;
    const QRectF r = rectOf(model_->work(id)).adjusted(-4, -4, 4, 8);   // room for its edge and shadow
    f->id = id;
    f->origin = r.topLeft();
    f->setGeometry(QRect(mapTo(layer, r.topLeft().toPoint()), r.size().toSize()));
    f->show();
    f->raise();
    f->update();
    update();
}

QStringList KeepSurface::commandsFor(const QString& id) const
{
    QStringList c{tr("Place on Shelf"), tr("Move Left"), tr("Move Right"), tr("Move Up"), tr("Move Down"), tr("Make Larger"), tr("Make Smaller"),
                  tr("Bring to Front"), tr("Send to Back")};
    if (KeepModel::canSetAside(id)) { c.append(tr("Set Aside…")); }   // SP-304 Q2
    c.append(tr("Remove from the Keep"));   // SP-276 live pass: any work — the project stays on disk and can be added again
    if (model_->card(id).state == KeepModel::CardState::Ready) { c.append(tr("Another Symbol")); }   // SP-257 Q3
    return c;
}

bool KeepSurface::perform(const QString& id, const QString& command)
{
    const KeepModel::Work w = model_->work(id);
    if (w.projectID.isEmpty() || !commandsFor(id).contains(command)) { return false; }
    const double n = KeepModel::kNudge;
    if (command == tr("Move Left")) { model_->moveBy(id, -n, 0); }
    else if (command == tr("Move Right")) { model_->moveBy(id, n, 0); }
    else if (command == tr("Move Up")) { model_->moveBy(id, 0, -n); }
    else if (command == tr("Move Down")) { model_->moveBy(id, 0, n); }
    else if (command == tr("Make Larger")) { model_->setScale(id, w.scale * KeepModel::kSizeStep); }
    else if (command == tr("Make Smaller")) { model_->setScale(id, w.scale / KeepModel::kSizeStep); }
    else if (command == tr("Bring to Front")) { model_->bringToFront(id); }
    else if (command == tr("Send to Back")) { model_->sendToBack(id); }
    else if (command == tr("Set Aside…")) { emit setAsideRequested(id); }
    else if (command == tr("Remove from the Keep")) { model_->remove(id); }
    else if (command == tr("Place on Shelf")) { model_->placeOnShelf(id); }
    else if (command == tr("Another Symbol")) { model_->anotherSymbol(id); }
    return true;
}

void KeepSurface::adjustSize(const QString& id)
{
    const KeepModel::Work w = model_->work(id);
    if (w.projectID.isEmpty()) { return; }
    QDialog dlg(this);
    dlg.setWindowTitle(tr("Adjust Size"));
    auto* layout = new QVBoxLayout(&dlg);
    auto* value = new QLabel(&dlg);
    auto* slider = new QSlider(Qt::Horizontal, &dlg);
    slider->setRange(int(KeepModel::kMinScale * 100), int(KeepModel::kMaxScale * 100));
    slider->setValue(int(std::lround(w.scale * 100)));
    slider->setAccessibleName(tr("Size"));
    const auto show = [value](int v) { value->setText(tr("%1 %").arg(v)); };
    show(slider->value());
    layout->addWidget(value);
    layout->addWidget(slider);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, &dlg);
    buttons->addButton(tr("Done"), QDialogButtonBox::AcceptRole)->setDefault(true);
    layout->addWidget(buttons);
    connect(slider, &QSlider::valueChanged, &dlg, [&](int v) { show(v); model_->scaleLocally(id, v / 100.0); });   // live
    connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    dlg.setMinimumWidth(320);
    // Beside the Folio, never over it: the writer watches the size change (the Mac's popover, user 2026-11-30).
    const QRectF r = rectOf(model_->work(id));
    dlg.adjustSize();
    dlg.move(mapToGlobal(QPoint(int(r.right()) + 16, int(r.top()))));
    if (dlg.exec() == QDialog::Accepted) {
        model_->commit(tr("Change Size"));
    } else {
        model_->revert(id);
    }
}

void KeepSurface::mouseDoubleClickEvent(QMouseEvent* e)
{
    const QString id = workAt(e->position());
    if (!id.isEmpty() && e->button() == Qt::LeftButton) {   // selects first, then opens — never another work
        model_->select(id);
        emit openRequested(id);
    }
}

void KeepSurface::contextMenuEvent(QContextMenuEvent* e)
{
    QString id = e->reason() == QContextMenuEvent::Mouse ? workAt(e->pos()) : model_->selectedID();
    if (id.isEmpty()) {
        emit surfaceMenuRequested(e->globalPos());
        return;
    }
    // Opening the menu never restacks (K22.3).
    QPoint at = e->globalPos();
    if (e->reason() != QContextMenuEvent::Mouse) {
        for (const KeepModel::Work& w : model_->surfaceWorks()) {
            if (w.projectID == id) { at = mapToGlobal(rectOf(w).center().toPoint()); }
        }
    }
    showMenuFor(id, at);
}

void KeepSurface::showMenuFor(const QString& id, const QPoint& globalPos)
{
    QMenu menu(this);
    const KeepModel::Card card = model_->card(id);
    if (card.state == KeepModel::CardState::Ready) {
        const QVariantMap& s = card.summary;
        const qint64 n = s.value("wordCount").toLongLong(), bar = s.value("bar").toLongLong();
        QString header = titleOf(s) + QStringLiteral(" — ") + words(n);
        if (bar > 0 && n > bar) {   // SP-247 Q14: past its bar, how many times over
            header += QStringLiteral(" — ") + tr("%1 × its bar").arg(QLocale().toString(double(n) / double(bar), 'f', 1));
        }
        menu.addAction(header)->setEnabled(false);
        menu.addAction(tr("Open Manuscript"), this, [this, id] { emit openRequested(id); });
        menu.addSeparator();
        QMenu* forms = menu.addMenu(tr("Literary Form"));
        auto* group = new QActionGroup(forms);
        for (const Form& f : kForms) {
            QAction* a = forms->addAction(tr(f.name));
            a->setCheckable(true);
            a->setChecked(s.value("form").toString() == QLatin1String(f.id));
            group->addAction(a);
            const QString form = QLatin1String(f.id);
            connect(a, &QAction::triggered, this, [this, id, form] { model_->setLiterary(id, {{"form", form}}); });
        }
        menu.addAction(tr("Change the Bar…"), this, [this, id] { changeBar(id); });
        KeepArtworkMenu::add(&menu, model_, id, this);   // SP-257 Q3, after Change the Bar… as the Mac's
        menu.addAction(tr("Tell this Story…"), this, [this, id] { emit tellRequested(id); });   // SP-276 Q5, as the Mac
        const QString next = s.value("suggestion").toString();
        if (!formName(next).isEmpty()) {   // only while there is a suggestion (K21.4–9)
            menu.addAction(tr("Make It a %1").arg(formName(next)), this,
                           [this, id, next] { model_->setLiterary(id, {{"form", next}}); });
            menu.addAction(tr("Dismiss the Suggestion"), this,
                           [this, id] { model_->setLiterary(id, {{"dismissSuggestion", true}}); });
        }
    } else {
        menu.addAction(tr("Open Manuscript"), this, [this, id] { emit openRequested(id); });
    }
    // SP-247 Q9 (the Mac's order): the Folio's place on the Keep. The menu itself never restacks (K22.3).
    menu.addSeparator();
    menu.addAction(tr("Place on Shelf"), this, [this, id] { model_->placeOnShelf(id); });   // SP-249 Q2: the front
    menu.addAction(tr("Bring to Front"), this, [this, id] { model_->bringToFront(id); });
    menu.addAction(tr("Send to Back"), this, [this, id] { model_->sendToBack(id); });
    menu.addAction(tr("Adjust Size…"), this, [this, id] { adjustSize(id); });
    menu.addAction(tr("Restore Default Size"), this, [this, id] { model_->setScale(id, 1.0); })
        ->setEnabled(model_->work(id).scale != 1.0);
    // SP-276 live pass: any work, not only a dimmed one — the project stays on disk and can be added again.
    menu.addAction(tr("Remove from the Keep"), this, [this, id] { model_->remove(id); });
    if (KeepModel::canSetAside(id)) { menu.addAction(tr("Set Aside…"), this, [this, id] { emit setAsideRequested(id); }); }   // SP-304 Q2
    menu.exec(globalPos);
}

// SP-247 Q6 (Apple: `BarSheet`): the words at which this work has grown into a full form. Its form never changes.
void KeepSurface::changeBar(const QString& id)
{
    const QVariantMap s = model_->card(id).summary;
    QDialog dlg(this);
    dlg.setWindowTitle(tr("Change the Bar"));
    auto* layout = new QVBoxLayout(&dlg);
    auto* about = new QLabel(tr("The number of words at which “%1” has grown into a full %2. It changes how its Folio grows, "
                                "never its form.").arg(titleOf(s), formName(s.value("form").toString()).toLower()), &dlg);
    about->setWordWrap(true);
    layout->addWidget(about);
    auto* count = new QSpinBox(&dlg);
    count->setRange(1, 100'000'000);
    count->setGroupSeparatorShown(true);
    count->setValue(s.value("bar").toInt());
    count->setSuffix(tr(" words"));
    count->setAccessibleName(tr("Words"));
    layout->addWidget(count);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, &dlg);
    QPushButton* useDefault = buttons->addButton(tr("Use the Default"), QDialogButtonBox::ResetRole);
    useDefault->setEnabled(!s.value("barIsDefault").toBool());
    QPushButton* change = buttons->addButton(tr("Change"), QDialogButtonBox::AcceptRole);
    change->setDefault(true);
    layout->addWidget(buttons);
    int bar = -1;
    connect(useDefault, &QPushButton::clicked, &dlg, [&] { bar = 0; dlg.accept(); });
    connect(buttons, &QDialogButtonBox::accepted, &dlg, [&] { bar = count->value(); dlg.accept(); });
    connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    dlg.setMinimumWidth(420);
    if (dlg.exec() == QDialog::Accepted && bar >= 0) { model_->setLiterary(id, {{"bar", bar}}); }
}

// Reading order (top to bottom, left to right), for Tab and the arrows.
void KeepSurface::step(int by)
{
    QList<KeepModel::Work> ws = model_->surfaceWorks();
    std::sort(ws.begin(), ws.end(), [](const KeepModel::Work& a, const KeepModel::Work& b) {
        return a.y != b.y ? a.y < b.y : a.x < b.x;
    });
    if (ws.isEmpty()) { return; }
    int i = -1;
    for (int j = 0; j < ws.size(); ++j) {
        if (ws.at(j).projectID == model_->selectedID()) { i = j; }
    }
    i = i < 0 ? (by > 0 ? 0 : int(ws.size()) - 1) : (i + by + int(ws.size())) % int(ws.size());
    model_->select(ws.at(i).projectID);
    announceFocus();
}

bool KeepSurface::focusNextPrevChild(bool next)
{
    // Tab walks the Folios; past the last (or before the first) it leaves the Keep.
    QList<KeepModel::Work> ws = model_->surfaceWorks();
    std::sort(ws.begin(), ws.end(), [](const KeepModel::Work& a, const KeepModel::Work& b) {
        return a.y != b.y ? a.y < b.y : a.x < b.x;
    });
    if (hasFocus() && !ws.isEmpty()) {
        const QString edge = next ? ws.last().projectID : ws.first().projectID;
        if (model_->selectedID() != edge) {
            step(next ? 1 : -1);
            return true;
        }
    }
    return QWidget::focusNextPrevChild(next);
}

void KeepSurface::focusInEvent(QFocusEvent* e)
{
    QWidget::focusInEvent(e);
    // Tabbing in lands on a Folio (the first, or the last going backwards), never on the bare surface.
    if (model_->selectedID().isEmpty() && (e->reason() == Qt::TabFocusReason || e->reason() == Qt::BacktabFocusReason)) {
        step(e->reason() == Qt::TabFocusReason ? 1 : -1);
    }
    // ⚠️ AFTER Qt's own focus event for the surface, which it sends once this handler returns: else Orca's focus ends on the
    // surface whenever focus comes back (its Actions list closing), and Orca+Shift+A offers only "Set the focus" (SP-255 live
    // pass, user 2026-12-01; keep_atspi.sh).
    QTimer::singleShot(0, this, &KeepSurface::announceFocus);
}

void KeepSurface::keyPressEvent(QKeyEvent* e)
{
    const QString sel = model_->selectedID();
    if (!sel.isEmpty() && (e->modifiers() & Qt::ControlModifier)) {   // SP-255 Q4: the drag's and the pinch's commands
        switch (e->key()) {
        case Qt::Key_Left: perform(sel, tr("Move Left")); return;
        case Qt::Key_Right: perform(sel, tr("Move Right")); return;
        case Qt::Key_Up: perform(sel, tr("Move Up")); return;
        case Qt::Key_Down: perform(sel, tr("Move Down")); return;
        case Qt::Key_Equal:
        case Qt::Key_Plus: perform(sel, tr("Make Larger")); return;
        case Qt::Key_Minus: perform(sel, tr("Make Smaller")); return;
        default: break;
        }
    }
    if (!sel.isEmpty() && (e->key() == Qt::Key_Delete || e->key() == Qt::Key_Backspace)) {
        perform(sel, tr("Remove from the Keep"));   // undoable (SP-255 Q3); any work since SP-276
        return;
    }
    switch (e->key()) {
    case Qt::Key_Right:
    case Qt::Key_Down: step(1); return;
    case Qt::Key_Left:
    case Qt::Key_Up: step(-1); return;
    case Qt::Key_F10:
        if (e->modifiers() & Qt::ShiftModifier) {   // the keyboard's menu key, as Qt's Key_Menu
            QContextMenuEvent menu(QContextMenuEvent::Keyboard, QPoint(), QCursor::pos());
            contextMenuEvent(&menu);
            return;
        }
        QWidget::keyPressEvent(e);
        return;
    case Qt::Key_Return:
    case Qt::Key_Enter:
        if (!model_->selectedID().isEmpty()) { emit openRequested(model_->selectedID()); }
        return;
    default: QWidget::keyPressEvent(e);
    }
}

void KeepSurface::announceFocus()
{
    if (QAccessibleInterface* me = QAccessible::queryAccessibleInterface(this)) {
        if (QAccessibleInterface* child = me->focusChild()) {
            QAccessibleEvent ev(child, QAccessible::Focus);
            QAccessible::updateAccessibility(&ev);
        }
    }
}
