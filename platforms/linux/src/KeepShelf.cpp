#include "KeepShelf.hpp"

#include "KeepArtworkMenu.hpp"

#include "KeepSurface.hpp"

#include <QAccessible>
#include <QAccessibleWidget>
#include <QActionGroup>
#include <QApplication>
#include <QContextMenuEvent>
#include <QFileInfo>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QTimer>
#include <QToolButton>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>

namespace {

QString formOf(KeepModel* m, const QString& id)
{
    const QVariantMap sp = m->spine(id);
    if (!sp.isEmpty()) { return sp.value("form").toString(); }
    return m->card(id).summary.value("form", QStringLiteral("novel")).toString();
}

int volumesOf(KeepModel* m, const QString& id)
{
    const QVariantMap sp = m->spine(id);
    if (!sp.isEmpty()) { return sp.value("volumeCount").toInt(); }
    return std::max(1, m->folio(id).value("volumeCount").toInt());
}

QString penNameOf(const QVariantMap& s)
{
    for (const QVariant& a : s.value("authors").toList()) {
        if (!a.toMap().value("unnamed").toBool()) { return a.toMap().value("displayName").toString(); }
    }
    return {};
}

// The spine's edge (the Mac's `SpineView.outline`): each notch a V cut into its head.
QPainterPath spineOutline(const QRectF& r, int notches, double depth)
{
    const double w = r.width();
    QPainterPath p(r.topLeft());
    for (int i = 0; i < notches; ++i) {
        const double c = w * (i + 1) / (notches + 1), half = std::min(depth, w / (2.0 * (notches + 1)));
        p.lineTo(r.topLeft() + QPointF(c - half, 0));
        p.lineTo(r.topLeft() + QPointF(c, depth));
        p.lineTo(r.topLeft() + QPointF(c + half, 0));
    }
    p.lineTo(r.topRight());
    p.lineTo(r.bottomRight());
    p.lineTo(r.bottomLeft());
    p.closeSubpath();
    return p;
}

// ---- AT-SPI: each spine a child of the Shelf (L13, SP-256 Q6) -------------------------------------------------------------

class SpineAccessible : public QAccessibleInterface, public QAccessibleActionInterface
{
public:
    SpineAccessible(KeepShelf* s, QString id) : shelf_(s), id_(std::move(id)) {}
    bool isValid() const override { return shelf_ && shelf_->model()->shelf().contains(id_); }
    QObject* object() const override { return nullptr; }
    QWindow* window() const override { return shelf_ ? shelf_->window()->windowHandle() : nullptr; }
    QAccessibleInterface* parent() const override { return QAccessible::queryAccessibleInterface(shelf_.data()); }
    QAccessibleInterface* child(int) const override { return nullptr; }
    QAccessibleInterface* childAt(int, int) const override { return nullptr; }
    int childCount() const override { return 0; }
    int indexOfChild(const QAccessibleInterface*) const override { return -1; }
    QString text(QAccessible::Text t) const override
    {
        if (!shelf_) { return {}; }
        if (t == QAccessible::Name) {
            const QString folder = shelf_->model()->folderOf(shelf_->model()->work(id_));
            return folder.isEmpty() ? shelf_->titleOf(id_) : shelf_->titleOf(id_) + QStringLiteral(", ") + folder;
        }
        if (t == QAccessible::Description) {
            const KeepModel::Card c = shelf_->model()->card(id_);
            if (c.state == KeepModel::CardState::Ready) {
                const qint64 n = c.summary.value("wordCount").toLongLong();
                const QString art = KeepArtworkMenu::describe(shelf_->model(), id_);   // SP-257 Q7
                return KeepShelf::tr("On the Shelf, %1 words").arg(QLocale().toString(n))
                     + (art.isEmpty() ? QString() : QStringLiteral(", ") + art);
            }
            return KeepShelf::tr("On the Shelf");
        }
        return {};
    }
    void setText(QAccessible::Text, const QString&) override {}
    QRect rect() const override
    {
        if (!shelf_) { return {}; }
        const auto r = shelf_->spineRect(id_);
        if (!r) { return {}; }
        const QRect a = r->toAlignedRect();
        return QRect(shelf_->mapToGlobal(a.topLeft()), a.size());
    }
    QAccessible::Role role() const override { return QAccessible::Button; }
    QAccessible::State state() const override
    {
        QAccessible::State s;
        s.focusable = s.selectable = true;
        s.selected = shelf_ && shelf_->selectedID() == id_;
        s.focused = s.selected && shelf_->hasFocus();
        s.invisible = !shelf_ || !shelf_->spineRect(id_);
        return s;
    }
    void* interface_cast(QAccessible::InterfaceType t) override
    {
        return t == QAccessible::ActionInterface ? static_cast<QAccessibleActionInterface*>(this) : nullptr;
    }
    QStringList actionNames() const override
    {
        return QStringList{pressAction(), showMenuAction()} + (shelf_ ? shelf_->commandsFor(id_) : QStringList());
    }
    void doAction(const QString& name) override
    {
        if (!shelf_) { return; }
        shelf_->select(id_);
        if (name == pressAction()) { emit shelf_->openRequested(id_); }
        else if (name == showMenuAction()) { shelf_->showMenuFor(id_, rect().center()); }
        else { shelf_->perform(id_, name); }
    }
    QStringList keyBindingsForAction(const QString&) const override { return {}; }
    int index() const { return shelf_ ? int(shelf_->model()->shelf().indexOf(id_)) : -1; }

private:
    QPointer<KeepShelf> shelf_;
    QString id_;
};

class ShelfAccessible : public QAccessibleWidget
{
public:
    explicit ShelfAccessible(KeepShelf* s) : QAccessibleWidget(s, QAccessible::List, KeepShelf::tr("Shelf")) {}
    ~ShelfAccessible() override
    {
        for (const QAccessible::Id id : std::as_const(children_)) { QAccessible::deleteAccessibleInterface(id); }
    }
    KeepShelf* shelf() const { return static_cast<KeepShelf*>(widget()); }
    int childCount() const override { return int(shelf()->model()->shelf().size()) + QAccessibleWidget::childCount(); }
    QAccessibleInterface* child(int i) const override
    {
        const QStringList s = shelf()->model()->shelf();
        if (i >= 0 && i < s.size()) { return spine(s.at(i)); }
        return QAccessibleWidget::child(i - int(s.size()));   // the header's own controls (search, Arrange by…, the chevron)
    }
    int indexOfChild(const QAccessibleInterface* c) const override
    {
        if (const auto* sp = dynamic_cast<const SpineAccessible*>(c)) { return sp->index(); }
        const int i = QAccessibleWidget::indexOfChild(c);
        return i < 0 ? -1 : i + int(shelf()->model()->shelf().size());
    }
    QAccessibleInterface* focusChild() const override
    {
        const QString id = shelf()->selectedID();
        return id.isEmpty() || !shelf()->hasFocus() ? QAccessibleWidget::focusChild() : spine(id);
    }
    QAccessibleInterface* spine(const QString& id) const
    {
        if (!children_.contains(id)) {
            children_.insert(id, QAccessible::registerAccessibleInterface(new SpineAccessible(shelf(), id)));
        }
        return QAccessible::accessibleInterface(children_.value(id));
    }

private:
    mutable QHash<QString, QAccessible::Id> children_;
};

QAccessibleInterface* shelfFactory(const QString& className, QObject* object)
{
    if (className == QLatin1String("KeepShelf") && object != nullptr && object->isWidgetType()) {
        return new ShelfAccessible(static_cast<KeepShelf*>(object));
    }
    return nullptr;
}

} // namespace

KeepShelf::KeepShelf(KeepModel* model, KeepSurface* surface, QWidget* parent)
    : QWidget(parent), model_(model), surface_(surface)
{
    static const bool installed = [] { QAccessible::installFactory(shelfFactory); return true; }();
    (void)installed;
    setFocusPolicy(Qt::StrongFocus);
    setAccessibleName(tr("Shelf"));

    count_ = new QLabel(this);
    count_->setEnabled(false);   // the secondary colour
    search_ = new QLineEdit(this);
    search_->setPlaceholderText(tr("Search titles"));
    search_->setAccessibleName(tr("Search titles"));
    connect(search_, &QLineEdit::textChanged, this, qOverload<>(&QWidget::update));
    connect(search_, &QLineEdit::returnPressed, search_, &QLineEdit::clear);   // SP-249 Q12: Return clears it
    arrange_ = new QToolButton(this);
    arrange_->setText(QStringLiteral("⇅"));
    arrange_->setAccessibleName(tr("Arrange the Shelf by"));
    arrange_->setPopupMode(QToolButton::InstantPopup);
    arrange_->setAutoRaise(true);
    auto* menu = new QMenu(arrange_);
    connect(menu, &QMenu::aboutToShow, this, [this, menu] {
        menu->clear();
        using O = KeepModel::ShelfOrder;
        const QList<QPair<O, QString>> orders{{O::Title, tr("Title")}, {O::LastModified, tr("Last Modified")},
                                              {O::DateShelved, tr("Date Shelved")}, {O::Extent, tr("Extent (words)")},
                                              {O::Form, tr("Form")}, {O::PenName, tr("Pen Name")}};
        for (const auto& [o, name] : orders) {
            menu->addAction(name, this, [this, o = o] { model_->arrangeShelf(o, arrangeDescending_); });
        }
        menu->addSeparator();
        QAction* d = menu->addAction(tr("Descending"));
        d->setCheckable(true);
        d->setChecked(arrangeDescending_);
        connect(d, &QAction::toggled, this, [this](bool on) { arrangeDescending_ = on; });
    });
    arrange_->setMenu(menu);
    arrange_->setStyleSheet(QStringLiteral("QToolButton::menu-indicator { image: none; }"));
    chevron_ = new QToolButton(this);
    chevron_->setAutoRaise(true);
    connect(chevron_, &QToolButton::clicked, this, [this] {
        model_->setShelfExpanded(!model_->shelfExpanded());
        if (!model_->shelfExpanded()) { search_->clear(); }
    });
    connect(model_, &KeepModel::changed, this, [this] { relayout(); update(); });
}

QSizeF KeepShelf::spineSize(double windowWidth)
{
    const double w = std::clamp(windowWidth * 0.08, 72.0, 140.0) / kCollapsedColumns;
    return {w, w * 5.5};
}

int KeepShelf::columns() const { return model_->shelfExpanded() ? kExpandedColumns : kCollapsedColumns; }

void KeepShelf::place(const QRect& area)
{
    area_ = area;
    relayout();
}

int KeepShelf::collapsedWidth() const { return int(std::ceil(kCollapsedColumns * spine_.width() + 2 * kPad)); }

void KeepShelf::relayout()
{
    if (!area_.isValid()) { return; }
    spine_ = spineSize(parentWidget() != nullptr ? parentWidget()->width() : 800);
    const int w = int(std::ceil(columns() * spine_.width() + 2 * kPad));
    const bool left = model_->shelfSide() == QLatin1String("left");
    setGeometry(left ? area_.left() : area_.right() - w + 1, area_.top(), w, area_.height());
    const bool open = model_->shelfExpanded();
    const bool toward = left == open;   // the chevron points the way the Shelf will move
    chevron_->setText(toward ? QStringLiteral("‹") : QStringLiteral("›"));
    chevron_->setAccessibleName(open ? tr("Collapse the Shelf") : tr("Expand the Shelf"));
    chevron_->setGeometry(w - int(kPad) - 22, 4, 22, int(kHeader) - 8);
    search_->setVisible(open);
    arrange_->setVisible(open);
    count_->setVisible(!open);
    if (open) {
        search_->setGeometry(int(kPad), 4, w - int(kPad) * 2 - 22 * 2 - 4, int(kHeader) - 8);
        arrange_->setGeometry(w - int(kPad) - 22 * 2 - 2, 4, 22, int(kHeader) - 8);
    } else {
        count_->setText(QString::number(model_->shelf().size()));
        count_->setAccessibleName(tr("%1 on the Shelf").arg(model_->shelf().size()));
        count_->setGeometry(int(kPad), 4, w / 2, int(kHeader) - 8);
        scroll_ = 0;
    }
    raise();
}

QList<KeepShelf::Slot> KeepShelf::layoutSlots() const
{
    const int cols = columns();
    const double rowH = spine_.height() + kPlank + kRowGap;
    const int rowsFit = std::max(1, int((height() - kHeader) / rowH));
    QStringList works = model_->shelf();
    if (!model_->shelfExpanded()) { works = works.mid(0, cols * rowsFit); }
    QList<Slot> cells;
    for (const QString& id : works) { cells.append({id, {}, false}); }
    if (dropAt_ && model_->shelfExpanded()) { cells.insert(std::min(*dropAt_, int(cells.size())), Slot{{}, {}, true}); }
    for (int i = 0; i < cells.size(); ++i) {
        const int r = i / cols, c = i % cols;
        cells[i].rect = QRectF(kPad + c * spine_.width(), kHeader + r * rowH - scroll_, spine_.width(), spine_.height());
    }
    return cells;
}

QStringList KeepShelf::visibleWorks() const
{
    QStringList out;
    for (const Slot& s : layoutSlots()) {
        if (!s.gap && s.rect.bottom() > kHeader && s.rect.top() < height()) { out.append(s.id); }
    }
    return out;
}

std::optional<QRectF> KeepShelf::spineRect(const QString& id) const
{
    for (const Slot& s : layoutSlots()) {
        if (s.id == id && s.rect.bottom() > kHeader && s.rect.top() < height()) { return s.rect; }
    }
    return std::nullopt;
}

QString KeepShelf::spineAt(const QPointF& p) const
{
    if (p.y() < kHeader) { return {}; }
    for (const Slot& s : layoutSlots()) {
        if (!s.gap && s.rect.contains(p)) { return s.id; }
    }
    return {};
}

// SP-249's `shelfSlot`: before a spine's left half, after its right; on the gap, the gap; elsewhere, the gap or the end.
std::optional<int> KeepShelf::slotAt(const QPointF& p) const
{
    if (!rect().contains(p.toPoint())) { return std::nullopt; }
    int index = 0;
    for (const Slot& s : layoutSlots()) {
        if (s.gap) {
            if (s.rect.contains(p)) { return dropAt_; }
            continue;
        }
        if (s.rect.contains(p)) { return p.x() < s.rect.center().x() ? index : index + 1; }
        ++index;
    }
    return dropAt_ ? dropAt_ : std::optional<int>(int(model_->shelf().size()));
}

std::optional<int> KeepShelf::dragOver(const QPoint& global)
{
    const QPointF p = mapFromGlobal(global);
    if (!rect().contains(p.toPoint())) {
        if (dropAt_ || expandedByDrag_) {
            dropAt_.reset();
            if (expandedByDrag_) { expandedByDrag_ = false; model_->setShelfExpanded(false); }
            update();
        }
        return std::nullopt;
    }
    if (!model_->shelfExpanded()) {   // SP-249 Q14: a drag over the collapsed Shelf opens it
        expandedByDrag_ = true;
        model_->setShelfExpanded(true);
    }
    const std::optional<int> slot = slotAt(mapFromGlobal(global));
    if (slot != dropAt_) { dropAt_ = slot; update(); }
    return dropAt_;
}

void KeepShelf::endDrag()
{
    dropAt_.reset();
    if (expandedByDrag_) { expandedByDrag_ = false; model_->setShelfExpanded(false); }
    update();
}

QString KeepShelf::titleOf(const QString& id) const
{
    const KeepModel::Card c = model_->card(id);
    if (c.state == KeepModel::CardState::Ready) {
        const QString t = c.summary.value("title").toString();
        return t.isEmpty() ? tr("Untitled") : t;
    }
    return QFileInfo(model_->work(id).lastPath).completeBaseName();
}

void KeepShelf::drawSpine(QPainter& g, const QString& id, const QRectF& r, double fade)
{
    const bool dark = palette().color(QPalette::Window).lightness() < 128;
    // The Folio's paper (SP-254 step 4's tones), as the Mac's spine is.
    const QColor paper = dark ? QColor::fromRgbF(0.32, 0.32, 0.32) : QColor::fromRgbF(0.985, 0.972, 0.945);
    QColor secondary = palette().color(QPalette::WindowText);
    secondary.setAlphaF(0.5);
    const double w = r.width(), h = r.height();
    const QString form = formOf(model_, id);
    const int notches = form == QLatin1String("shortStory") ? 2 : form == QLatin1String("novella") ? 1 : 0;
    const double depth = w * 0.22, head = w * 0.5;
    const int bands = std::clamp(volumesOf(model_, id) - 1, 0, 6);
    const double bandStep = w * 0.16, foot = bands * bandStep + w * 0.25;
    g.save();
    g.setOpacity(fade * (model_->card(id).state == KeepModel::CardState::Unavailable ? 0.55 : 1.0));
    const QPainterPath shape = spineOutline(r, notches, depth);
    const std::optional<KeepModel::Art> art = model_->art(id);
    g.fillPath(shape, art ? art->field : paper);
    if (art) {   // SP-250 Q11: the art's centre, as tall as the spine, clipped to its shape; a scrim so the title reads down it
        g.save();
        g.setClipPath(shape, Qt::IntersectClip);
        g.setRenderHint(QPainter::SmoothPixmapTransform);
        const double iw = art->image.width(), ih = art->image.height();
        const double k = std::max(h / iw, h / ih);   // scaledToFill into an h × h square centred on the spine
        g.drawImage(QRectF(r.center().x() - iw * k / 2, r.center().y() - ih * k / 2, iw * k, ih * k), art->image);
        g.restore();
        g.fillPath(shape, dark ? QColor::fromRgbF(0.16, 0.16, 0.16, 0.55) : QColor::fromRgbF(0.98, 0.97, 0.95, 0.55));
    }
    g.strokePath(shape, QPen(secondary, 0.75));
    for (int i = 0; i < bands; ++i) {   // the volumes behind, as bands at the foot
        const double y = r.bottom() - w * 0.2 - i * bandStep;
        g.fillRect(QRectF(r.left() + 1, y, w - 2, 1), secondary);
    }
    // The title down its length; the pen name at its foot when there is room.
    const double len = std::max(h - head - foot, 1.0);
    g.translate(r.left() + w / 2, r.top() + head + len / 2);
    g.rotate(90);
    QFont title = font();
    title.setFamily(QStringLiteral("serif"));
    title.setStyleHint(QFont::Serif);
    title.setWeight(QFont::DemiBold);
    title.setPixelSize(std::max(6, int(w * 0.42)));
    const QString pen = penNameOf(model_->card(id).summary);
    QFont small = font();
    small.setPixelSize(std::max(5, int(w * 0.3)));
    double penW = 0;
    if (!pen.isEmpty() && len > w * 4) { penW = std::min(QFontMetricsF(small).horizontalAdvance(pen), len * 0.4); }
    const QRectF box(-len / 2, -w / 2, len - penW - (penW > 0 ? 4 : 0), w);
    g.setFont(title);
    g.setPen(palette().color(QPalette::Text));
    g.drawText(box, Qt::AlignVCenter | Qt::AlignLeft, QFontMetricsF(title).elidedText(titleOf(id), Qt::ElideRight, box.width()));
    if (penW > 0) {
        g.setFont(small);
        g.setPen(secondary);
        g.drawText(QRectF(len / 2 - penW, -w / 2, penW, w), Qt::AlignVCenter | Qt::AlignRight,
                   QFontMetricsF(small).elidedText(pen, Qt::ElideRight, penW));
    }
    g.restore();
    if (id == selected_ && hasFocus()) {
        g.strokePath(shape, QPen(palette().color(QPalette::Highlight), 2));   // stroked only: drawPath also filled it with the Shelf's brush
    }
}

void KeepShelf::paintEvent(QPaintEvent*)
{
    QPainter g(this);
    g.setRenderHint(QPainter::Antialiasing);
    QColor bg = palette().color(QPalette::Window);
    bg.setAlphaF(0.88);   // the Mac's thin material: the Keep shows faintly through
    QColor edge = palette().color(QPalette::WindowText);
    edge.setAlphaF(0.3);
    const QRectF frame = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    g.setPen(QPen(edge, 1));
    g.setBrush(bg);
    g.drawRoundedRect(frame, 8, 8);
    g.setClipRect(QRectF(0, kHeader, width(), height() - kHeader));
    const QString q = search_->text().trimmed();
    const QList<Slot> cells = layoutSlots();
    QColor plank = palette().color(QPalette::WindowText);
    plank.setAlphaF(0.35);
    const int cols = columns();
    for (int i = 0; i < cells.size(); i += cols) {   // the planks, under each row
        g.fillRect(QRectF(kPad, cells[i].rect.bottom(), cols * spine_.width(), kPlank), plank);
    }
    for (const Slot& s : cells) {
        if (s.gap) {
            QPen dash(palette().color(QPalette::Highlight), 1.5);
            dash.setDashPattern({2, 1.5});
            g.setPen(dash);
            g.setBrush(Qt::NoBrush);
            g.drawRoundedRect(s.rect.adjusted(1, 1, -1, -1), 2, 2);
            continue;
        }
        if (dragging_ && s.id == pressID_) { continue; }   // in hand
        const bool matches = q.isEmpty() || titleOf(s.id).contains(q, Qt::CaseInsensitive);
        drawSpine(g, s.id, s.rect, matches ? 1.0 : 0.25);
    }
}

void KeepShelf::mousePressEvent(QMouseEvent* e)
{
    setFocus(Qt::MouseFocusReason);
    const QString id = spineAt(e->position());
    if (id.isEmpty()) {
        if (!model_->shelfExpanded()) { model_->setShelfExpanded(true); }
        return;
    }
    if (e->button() == Qt::LeftButton) {
        pressID_ = id;
        pressAt_ = e->position();
        dragging_ = false;
    }
    select(id);
}

void KeepShelf::mouseMoveEvent(QMouseEvent* e)
{
    if (pressID_.isEmpty() || !(e->buttons() & Qt::LeftButton)) { return; }
    if (!dragging_) {
        if ((e->position() - pressAt_).manhattanLength() < QApplication::startDragDistance()) { return; }
        dragging_ = true;
        if (!ghost_) {
            ghost_ = new QLabel(parentWidget());
            ghost_->setAttribute(Qt::WA_TransparentForMouseEvents);
        }
        QPixmap pm(spine_.toSize() * devicePixelRatioF());
        pm.setDevicePixelRatio(devicePixelRatioF());
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing);
        drawSpine(p, pressID_, QRectF(QPointF(0, 0), spine_), 0.9);
        p.end();
        ghost_->setPixmap(pm);
        ghost_->resize(spine_.toSize());
        ghost_->show();
        ghost_->raise();
    }
    const QPoint inParent = mapToParent(e->position().toPoint());
    ghost_->move(inParent - QPoint(int(spine_.width() / 2), int(spine_.height() / 2)));
    const std::optional<int> slot = rect().contains(e->position().toPoint()) ? slotAt(e->position()) : std::nullopt;
    if (slot != dropAt_) { dropAt_ = slot; update(); }
}

void KeepShelf::mouseReleaseEvent(QMouseEvent* e)
{
    if (e->button() != Qt::LeftButton || pressID_.isEmpty()) { return; }
    const QString id = pressID_;
    pressID_.clear();
    if (!dragging_) {
        if (!model_->shelfExpanded()) { model_->setShelfExpanded(true); }   // a click on the collapsed Shelf opens it
        return;
    }
    dragging_ = false;
    if (ghost_) { ghost_->hide(); }
    const std::optional<int> slot = dropAt_;
    dropAt_.reset();
    if (rect().contains(e->position().toPoint())) {   // SP-249 Q4: along the Shelf — the slot, counting without itself
        const int from = int(model_->shelf().indexOf(id));
        if (slot) { model_->reorderShelf(id, *slot > from ? *slot - 1 : *slot); }
        update();
        return;
    }
    // SP-249 Q3: out onto the Keep — there (its centre under the pointer), at its old scale.
    const QPointF onSurface = surface_->mapFromGlobal(mapToGlobal(e->position()));
    if (!surface_->rect().contains(onSurface.toPoint())) { update(); return; }
    const double k = surface_->scale();
    const QPointF logical = (onSurface - surface_->origin()) / k;
    const QSizeF size = model_->size(model_->work(id));
    model_->returnToKeep(id, logical - QPointF(size.width() / 2, size.height() / 2));
}

void KeepShelf::mouseDoubleClickEvent(QMouseEvent* e)
{
    const QString id = spineAt(e->position());
    if (!id.isEmpty() && e->button() == Qt::LeftButton) { emit openRequested(id); }   // SP-249 Q13: stays on the Shelf
}

void KeepShelf::wheelEvent(QWheelEvent* e)
{
    if (!model_->shelfExpanded()) { e->ignore(); return; }
    const double rowH = spine_.height() + kPlank + kRowGap;
    const int rows = int((model_->shelf().size() + kExpandedColumns - 1) / kExpandedColumns);
    const double most = std::max(0.0, rows * rowH - (height() - kHeader));
    scroll_ = std::clamp(scroll_ - e->angleDelta().y() / 120.0 * rowH / 2, 0.0, most);
    update();
    e->accept();
}

void KeepShelf::contextMenuEvent(QContextMenuEvent* e)
{
    const QString id = e->reason() == QContextMenuEvent::Mouse ? spineAt(e->pos()) : selected_;
    if (id.isEmpty()) { return; }
    QPoint at = e->globalPos();
    if (e->reason() != QContextMenuEvent::Mouse) {
        if (const auto r = spineRect(id)) { at = mapToGlobal(r->center().toPoint()); }
    }
    showMenuFor(id, at);
}

// SP-249 Q13: a shelved work's commands — the Keep's own (size, Z) are not here.
void KeepShelf::showMenuFor(const QString& id, const QPoint& global)
{
    QMenu menu(this);
    const KeepModel::Card card = model_->card(id);
    if (card.state == KeepModel::CardState::Ready) {
        menu.addAction(tr("%1 — %2 words").arg(titleOf(id), QLocale().toString(card.summary.value("wordCount").toLongLong())))
            ->setEnabled(false);
    }
    menu.addAction(tr("Open Manuscript"), this, [this, id] { emit openRequested(id); });
    menu.addAction(tr("Return to the Keep"), this, [this, id] { model_->returnToKeep(id); });
    // SP-276 live pass: any work leaves the Keep — the project stays on disk and can be added again.
    if (KeepModel::canSetAside(id)) { menu.addAction(tr("Set Aside…"), this, [this, id] { emit setAsideRequested(id); }); }   // SP-304 Q2
    menu.addAction(tr("Remove from the Keep"), this, [this, id] { model_->remove(id); });
    if (card.state == KeepModel::CardState::Ready) {
        menu.addSeparator();
        QMenu* forms = menu.addMenu(tr("Literary Form"));
        auto* group = new QActionGroup(forms);
        const QList<QPair<QString, QString>> all{{QStringLiteral("shortStory"), tr("Short Story")},
                                                 {QStringLiteral("novella"), tr("Novella")},
                                                 {QStringLiteral("novel"), tr("Novel")}};
        for (const auto& [f, name] : all) {
            QAction* a = forms->addAction(name);
            a->setCheckable(true);
            a->setChecked(card.summary.value("form").toString() == f);
            group->addAction(a);
            connect(a, &QAction::triggered, this, [this, id, f = f] { model_->setLiterary(id, {{"form", f}}); });
        }
        menu.addAction(tr("Change the Bar…"), this, [this, id] { surface_->changeBar(id); });
        KeepArtworkMenu::add(&menu, model_, id, this);   // SP-257 Q3: on a spine's menu too
        menu.addAction(tr("Tell this Story…"), this, [this, id] { emit tellRequested(id); });   // SP-276 Q5, as the Mac
    }
    menu.exec(global);
}

QStringList KeepShelf::commandsFor(const QString& id) const
{
    QStringList c{tr("Open Manuscript"), tr("Return to the Keep"), tr("Move Up"), tr("Move Down")};
    if (KeepModel::canSetAside(id)) { c.append(tr("Set Aside…")); }   // SP-304 Q2
    if (model_->card(id).state == KeepModel::CardState::Ready) { c.append(tr("Another Symbol")); }   // SP-257 Q3
    return c;
}

bool KeepShelf::perform(const QString& id, const QString& command)
{
    const int i = int(model_->shelf().indexOf(id));
    if (i < 0) { return false; }
    if (command == tr("Open Manuscript")) { emit openRequested(id); }
    else if (command == tr("Return to the Keep")) { model_->returnToKeep(id); }
    else if (command == tr("Move Up")) { model_->reorderShelf(id, i - 1); }
    else if (command == tr("Move Down")) { model_->reorderShelf(id, i + 1); }
    else if (command == tr("Another Symbol")) { model_->anotherSymbol(id); }
    else if (command == tr("Set Aside…") && KeepModel::canSetAside(id)) { emit setAsideRequested(id); }
    else { return false; }
    return true;
}

void KeepShelf::select(const QString& id)
{
    selected_ = id;
    update();
    announceFocus();
}

void KeepShelf::focusShelf()
{
    model_->setShelfExpanded(true);
    if ((selected_.isEmpty() || !model_->shelf().contains(selected_)) && !model_->shelf().isEmpty()) {
        selected_ = model_->shelf().first();
    }
    setFocus(Qt::ShortcutFocusReason);
    update();
}

void KeepShelf::focusInEvent(QFocusEvent* e)
{
    QWidget::focusInEvent(e);
    if (selected_.isEmpty() && !model_->shelf().isEmpty()) { selected_ = model_->shelf().first(); }
    QTimer::singleShot(0, this, &KeepShelf::announceFocus);   // after Qt's own (SP-255's lesson: Orca keeps the last)
}

void KeepShelf::keyPressEvent(QKeyEvent* e)
{
    const QStringList s = model_->shelf();
    const int i = int(s.indexOf(selected_));
    const bool ctrl = e->modifiers() & Qt::ControlModifier;
    switch (e->key()) {
    case Qt::Key_Escape:   // back to the Keep
        model_->setShelfExpanded(false);
        search_->clear();
        surface_->setFocus(Qt::OtherFocusReason);
        return;
    case Qt::Key_Up:
    case Qt::Key_Left:
        if (i < 0) { break; }
        if (ctrl) { perform(selected_, tr("Move Up")); } else if (i > 0) { select(s.at(i - 1)); }
        return;
    case Qt::Key_Down:
    case Qt::Key_Right:
        if (i < 0) { break; }
        if (ctrl) { perform(selected_, tr("Move Down")); } else if (i + 1 < s.size()) { select(s.at(i + 1)); }
        return;
    case Qt::Key_Return:
    case Qt::Key_Enter:
        if (i >= 0) { emit openRequested(selected_); }
        return;
    case Qt::Key_F10:
        if (e->modifiers() & Qt::ShiftModifier && i >= 0) {
            if (const auto r = spineRect(selected_)) { showMenuFor(selected_, mapToGlobal(r->center().toPoint())); }
            return;
        }
        break;
    default: break;
    }
    QWidget::keyPressEvent(e);
}

void KeepShelf::announceFocus()
{
    if (!hasFocus()) { return; }
    if (QAccessibleInterface* me = QAccessible::queryAccessibleInterface(this)) {
        if (QAccessibleInterface* child = me->focusChild()) {
            QAccessibleEvent ev(child, QAccessible::Focus);
            QAccessible::updateAccessibility(&ev);
        }
    }
}
