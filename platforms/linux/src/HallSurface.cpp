#include "FixedMenu.hpp"
#include "LastFolder.hpp"
#include "HallSurface.hpp"

#include "AsyncCall.hpp"
#include "DocumentExport.hpp"
#include "GroupPresenter.hpp"
#include "HallDialogs.hpp"
#include "HallGround.hpp"
#include "ImportNotes.hpp"
#include "Inscription.hpp"
#include "KeepSettings.hpp"
#include "ScriviBridge.hpp"

#include <QContextMenuEvent>
#include <QDrag>
#include <QDragMoveEvent>
#include <QKeyEvent>
#include <QMimeData>
#include <QPainterPath>
#include <QUndoStack>
#include <QFileDialog>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QInputDialog>
#include <QUrl>
#include <QUuid>
#include <QImage>
#include <QLocale>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QTabBar>
#include <QTextOption>
#include <QVBoxLayout>
#include <cmath>
#include <QTimer>
#include <QScrollBar>
#include <QApplication>
#include <QWheelEvent>

namespace {

constexpr int kArtW = 180, kArtH = 270;   // covers are read at the largest spacing's size (SP-281 Q6), drawn smaller

QString cellOf(const QListWidgetItem* item)
{
    const QString c = item->data(HallSurface::kCellRole).toString();
    return c.isEmpty() ? item->data(Qt::UserRole).toString() : c;
}

// Q8: the menu key (Shift+F10) opens the current cover's menu where it is, as a right-click opens the one under the pointer.
// SP-281 Q4: drag between covers, onto one, or out of an open Group — the drop's place drawn as a line or a frame; only the
// drop changes anything, so Escape or a drop outside the grid changes nothing. Q5: Ctrl+Shift+Left / Right move the chosen cell.
class HallGrid : public QListWidget
{
public:
    explicit HallGrid(HallSurface* hall) : QListWidget(hall), hall_(hall) {}
    void dragFront() { startDrag(Qt::MoveAction); }   // SP-286 Q7: the band's front drags out as a member's cell does

protected:
    void contextMenuEvent(QContextMenuEvent* e) override
    {
        const bool mouse = e->reason() == QContextMenuEvent::Mouse;
        QListWidgetItem* item = mouse ? itemAt(e->pos()) : currentItem();   // a mouse event's pos is the viewport's
        if (item == nullptr) { return; }
        setCurrentItem(item);
        const QPoint at = mouse ? e->globalPos() : viewport()->mapToGlobal(visualItemRect(item).center());
        const QString edition = item->data(Qt::UserRole).toString();
        if (!edition.isEmpty()) { hall_->showMenuFor(edition, at); return; }
        QMenu menu(this);   // a Group's cell
        menu.addAction(item->text().section(QLatin1Char('\n'), 0, 0))->setEnabled(false);
        hall_->addArrangeCommands(&menu, item);
        menu.exec(at);
    }

    void keyPressEvent(QKeyEvent* e) override
    {
        if (e->modifiers() == (Qt::ControlModifier | Qt::ShiftModifier) && (e->key() == Qt::Key_Left || e->key() == Qt::Key_Right)
            && currentItem() != nullptr) {
            hall_->nudge(currentItem()->data(HallSurface::kCellRole).toString(), e->key() == Qt::Key_Left ? -1 : 1);
            return;
        }
        // SP-286 Q4, Q7: on a band, ← / → turn its carousel; from its last cover (or its first) they go on to the next cell.
        if (e->modifiers() == Qt::NoModifier && (e->key() == Qt::Key_Left || e->key() == Qt::Key_Right) && currentItem() != nullptr) {
            const QString group = currentItem()->data(HallSurface::kBandRole).toString();
            if (GroupPresenter* g = hall_->band(group)) {
                const bool right = e->key() == Qt::Key_Right;
                const int n = int(g->ids().size());
                const int f = g->isCarousel() ? g->frontIndex() : int(g->ids().indexOf(currentItem()->data(Qt::UserRole).toString()));
                if (right ? f < n - 1 : f > 0) {
                    if (g->isCarousel()) { g->turnBy(right ? 1 : -1); }
                    else { hall_->chooseInBand(group, g->ids().value(f + (right ? 1 : -1))); viewport()->update(); }
                    return;
                }
            }
        }
        QListWidget::keyPressEvent(e);
    }

    void startDrag(Qt::DropActions) override
    {
        QListWidgetItem* item = currentItem();
        if (item == nullptr) { return; }
        dragged_ = cellOf(item);
        auto* drag = new QDrag(this);
        drag->setMimeData(model()->mimeData(selectedIndexes()));
        drag->setPixmap(item->icon().pixmap(iconSize() / 2));
        drag->exec(Qt::MoveAction);   // the grid is rebuilt from the core: nothing is taken out here
        dragged_.clear();
        hint_.reset();
        hall_->ground()->release();   // the drag's disturbance relaxes where it is, also when it is cancelled
        viewport()->update();
    }

    // The Ground lies under Tell a Story too; the last row scrolls clear of it.
    void updateGeometries() override
    {
        QScrollBar* bar = verticalScrollBar();
        const int at = bar->value();
        {   // the grid's own range first, unsaid: said, a bar that is needed only for this room would come and go for ever
            const QSignalBlocker quiet(bar);
            QListWidget::updateGeometries();
        }
        bar->setRange(0, count() == 0 ? 0 : std::max(0, contentsSize().height() + Inscription::footRoom() - viewport()->height()));
        bar->setValue(at);
    }

    void scrollTo(const QModelIndex& index, ScrollHint hint) override
    {
        QListWidget::scrollTo(index, hint);
        const QRect r = visualRect(index);
        const int behind = r.bottom() - (viewport()->height() - Inscription::footRoom());
        if (behind > 0) { verticalScrollBar()->setValue(verticalScrollBar()->value() + std::min(behind, std::max(0, r.top()))); }
    }

    void resizeEvent(QResizeEvent* e) override
    {
        QListWidget::resizeEvent(e);
        hall_->gridResized();
    }

    // Scrolling moves the covers, never the Ground: no blit of what was painted.
    void scrollContentsBy(int dx, int dy) override
    {
        QListWidget::scrollContentsBy(dx, dy);
        viewport()->update();
    }

    void dragEnterEvent(QDragEnterEvent* e) override
    {
        if (e->source() == this) { e->acceptProposedAction(); } else { e->ignore(); }
    }

    void dragMoveEvent(QDragMoveEvent* e) override
    {
        QListWidgetItem* over = itemAt(e->position().toPoint());
        std::optional<HallSurface::Zone> zone;
        if (over != nullptr && e->source() == this) {
            const QRect r = visualItemRect(over);
            zone = hall_->zoneFor(dragged_, over, (e->position().x() - r.left()) / std::max(1, r.width()));
        }
        hint_ = zone ? std::optional(std::pair{row(over), *zone}) : std::nullopt;
        // SP-266 Q9: the drag's disturbance, held under the cover it is over, moving from cover to cover.
        if (over != nullptr) { hall_->ground()->hold(QRectF(visualItemRect(over)).center()); } else { hall_->ground()->release(); }
        viewport()->update();
        if (zone) { e->acceptProposedAction(); } else { e->ignore(); }
    }

    void dragLeaveEvent(QDragLeaveEvent* e) override
    {
        hint_.reset();
        hall_->ground()->release();
        viewport()->update();
        QListWidget::dragLeaveEvent(e);
    }

    void dropEvent(QDropEvent* e) override
    {
        const auto hint = hint_;
        hint_.reset();
        viewport()->update();
        if (!hint || e->source() != this) { e->ignore(); return; }
        e->setDropAction(Qt::MoveAction);
        e->accept();
        const QString dragged = dragged_;
        const int at = hint->first;
        const HallSurface::Zone zone = hint->second;
        // After the drag has ended: a naming dialog must not run inside the drag's own event loop.
        QTimer::singleShot(0, hall_, [hall = hall_, grid = this, dragged, at, zone] {
            if (QListWidgetItem* cell = grid->item(at)) { hall->drop(dragged, cell, zone); }
        });
    }

    void paintEvent(QPaintEvent* e) override
    {
        {   // SP-282 (T-0856): the Ground under the covers — the viewport's, so it stays put while they scroll
            QPainter g(viewport());
            hall_->ground()->paint(g);
        }
        QListWidget::paintEvent(e);
        if (!hint_) { return; }
        QListWidgetItem* cell = item(hint_->first);
        if (cell == nullptr) { return; }
        const QRect r = visualItemRect(cell);
        QPainter p(viewport());
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QPen(palette().color(QPalette::Highlight), 3));
        p.setBrush(Qt::NoBrush);
        switch (hint_->second) {
        case HallSurface::Zone::Before: p.drawLine(r.left() + 1, r.top() + 4, r.left() + 1, r.bottom() - 4); break;
        case HallSurface::Zone::After: p.drawLine(r.right() - 1, r.top() + 4, r.right() - 1, r.bottom() - 4); break;
        case HallSurface::Zone::Onto: p.drawRoundedRect(QRectF(r).adjusted(2, 2, -2, -2), 6, 6); break;
        }
    }

private:
    HallSurface* hall_;
    QString dragged_;
    std::optional<std::pair<int, HallSurface::Zone>> hint_;
};

// EP-069 S3 (SP-286 Q7, T-0870) — the Mac's Hall band (`HallView.swift` `band`): a large open Group's members through the
// shared presenter, on a faint band the grid's width. Its item stands for the front cover; a click on a cover behind turns
// the carousel to it, a drag across the ring turns it, and the front reads, drags out and has a member's menu.
class HallBand : public QWidget
{
public:
    static constexpr double kPad = 8, kLift = 0.10;
    HallBand(HallSurface* hall, HallGrid* grid, QListWidgetItem* item, GroupPresenter* presenter, QHash<QString, QPixmap> covers)
        : QWidget(grid->viewport()), hall_(hall), grid_(grid), item_(item), presenter_(presenter), covers_(std::move(covers))
    {
        setAttribute(Qt::WA_TranslucentBackground);
        connect(presenter, &GroupPresenter::changed, this, qOverload<>(&QWidget::update));
    }
    [[nodiscard]] QPointF origin() const { return {(width() - presenter_->width()) / 2, kPad + kLift * presenter_->coverHeight()}; }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter g(this);
        g.setRenderHint(QPainter::Antialiasing);
        g.setRenderHint(QPainter::SmoothPixmapTransform);
        QColor band = palette().color(QPalette::Highlight);
        band.setAlphaF(0.07);
        g.setPen(Qt::NoPen);
        g.setBrush(band);
        g.drawRoundedRect(QRectF(rect()), 8, 8);
        const bool chosen = grid_->currentItem() == item_ && grid_->hasFocus();
        for (GroupPresenter::Cover c : presenter_->drawOrder()) {
            if (c.opacity <= 0.01) { continue; }
            c.rect.translate(origin());
            g.setOpacity(c.opacity * ((item_->flags() & Qt::ItemIsEnabled) ? 1.0 : 0.35));   // Find…: a band without a match recedes
            g.drawPixmap(c.rect.toRect(), covers_.value(c.id));
            const bool marked = presenter_->isCarousel() ? c.front : c.id == item_->data(Qt::UserRole).toString();
            if (marked && (chosen || grid_->currentItem() == item_)) {
                g.setOpacity(1);
                g.setPen(QPen(palette().color(QPalette::Highlight), 3));
                g.setBrush(Qt::NoBrush);
                g.drawRoundedRect(c.rect.adjusted(-1, -1, 1, 1), 4, 4);
                g.setPen(Qt::NoPen);
            }
        }
    }

    void mousePressEvent(QMouseEvent* e) override
    {
        grid_->setFocus(Qt::MouseFocusReason);
        grid_->setCurrentItem(item_);
        pressAt_ = e->position();
        pressed_ = presenter_->coverAt(e->position() - origin());
        dragging_ = false;
        if (!presenter_->isCarousel() && !pressed_.isEmpty()) { hall_->chooseInBand(item_->data(HallSurface::kBandRole).toString(), pressed_); }
        if (pressed_ == presenter_->front() || !presenter_->isCarousel()) { emit grid_->itemClicked(item_); }
        update();
    }

    void mouseMoveEvent(QMouseEvent* e) override
    {
        if (!(e->buttons() & Qt::LeftButton)) { return; }
        const double dx = e->position().x() - pressAt_.x();
        const bool front = !pressed_.isEmpty() && (pressed_ == presenter_->front() || !presenter_->isCarousel());
        if (front && !dragging_ && (e->position() - pressAt_).manhattanLength() >= QApplication::startDragDistance()) {
            pressed_.clear();
            grid_->dragFront();   // the band's item: its edition is the front's
            return;
        }
        if (!front && presenter_->isCarousel()) {   // across the ring: it turns
            if (!dragging_ && std::abs(dx) >= 6) { presenter_->beginDrag(); dragging_ = true; }
            if (dragging_) { presenter_->dragBy(dx); }
        }
    }

    void mouseReleaseEvent(QMouseEvent*) override
    {
        if (dragging_) { presenter_->endDrag(); }
        else if (!pressed_.isEmpty() && pressed_ != presenter_->front() && presenter_->isCarousel()) { presenter_->turnTo(pressed_); }
        dragging_ = false;
        pressed_.clear();
    }

    void mouseDoubleClickEvent(QMouseEvent* e) override
    {
        if (presenter_->coverAt(e->position() - origin()) == item_->data(Qt::UserRole).toString()) { emit grid_->itemActivated(item_); }
    }

    void contextMenuEvent(QContextMenuEvent* e) override
    {
        grid_->setCurrentItem(item_);
        QContextMenuEvent forwarded(QContextMenuEvent::Keyboard, grid_->viewport()->mapFromGlobal(e->globalPos()), e->globalPos());
        if (presenter_->coverAt(QPointF(e->pos()) - origin()) == item_->data(Qt::UserRole).toString()) {
            QApplication::sendEvent(grid_->viewport(), &forwarded);   // the front's menu, as a member's
        }
    }

    void wheelEvent(QWheelEvent* e) override
    {
        const QPoint d = e->angleDelta();
        if (presenter_->isCarousel() && std::abs(d.x()) > std::abs(d.y())) {   // sideways turns it; up and down scroll the grid
            presenter_->wheel(e->pixelDelta().isNull() ? d.x() / 4.0 : double(e->pixelDelta().x()));
            return;
        }
        e->ignore();
    }

private:
    HallSurface* hall_;
    HallGrid* grid_;
    QListWidgetItem* item_;
    GroupPresenter* presenter_;
    QHash<QString, QPixmap> covers_;
    QPointF pressAt_;
    QString pressed_;
    bool dragging_ = false;
};

// SP-281 Q8 — the Mac's `EditionOrnament` (`HallView.swift`), its constants named alike: on the cover's edge, the art untouched.
// Authored (one credited name or none): a rule with a small diamond at each corner. Coauthored: two strands crossing along each
// edge and meeting at the corners — the same for two authors or nine, for a short story or a novel. One gilt tone.
} // namespace

void HallSurface::paintOrnament(QPainter& g, const QSizeF& size, bool coauthored, bool dark)
{
    constexpr double inset = 5, amplitude = 2, wave = 24, diamond = 2.5;
    const QRectF r = QRectF(QPointF(0, 0), size).adjusted(inset, inset, -inset, -inset);
    if (r.width() <= 0 || r.height() <= 0) { return; }
    QPainterPath p;
    const QPointF corners[] = {r.topLeft(), r.topRight(), r.bottomRight(), r.bottomLeft()};
    if (!coauthored) {
        p.addRect(r);
        for (const QPointF& c : corners) {
            p.moveTo(c.x(), c.y() - diamond);
            p.lineTo(c.x() + diamond, c.y());
            p.lineTo(c.x(), c.y() + diamond);
            p.lineTo(c.x() - diamond, c.y());
            p.closeSubpath();
        }
    } else {
        for (const double sign : {1.0, -1.0}) {   // the two strands, mirrored about the edge
            for (int i = 0; i < 4; ++i) {
                const QPointF a = corners[i], b = corners[(i + 1) % 4];
                const double len = std::hypot(b.x() - a.x(), b.y() - a.y());
                const double k = std::max(1.0, std::round(len / wave));   // an integer: every edge's strands meet at its corners
                const QPointF n(-(b.y() - a.y()) / len, (b.x() - a.x()) / len);
                const int steps = std::max(8, static_cast<int>(len / 2));
                for (int j = 0; j <= steps; ++j) {
                    const double s = len * j / steps;
                    const double off = sign * amplitude * std::sin(M_PI * k * s / len);
                    const QPointF q(a.x() + (b.x() - a.x()) * s / len + n.x() * off, a.y() + (b.y() - a.y()) * s / len + n.y() * off);
                    if (j == 0) { p.moveTo(q); } else { p.lineTo(q); }
                }
            }
        }
    }
    const QColor gilt = dark ? QColor::fromRgbF(0.88, 0.75, 0.45) : QColor::fromRgbF(0.66, 0.50, 0.20);   // lighter in the dark
    g.setPen(QPen(gilt, 1));
    g.setBrush(Qt::NoBrush);
    g.drawPath(p);
}

namespace {

// Q3: the edition's artwork (read and scaled off the UI thread by `load`), cut to the cover; else a title card.
QPixmap cover(const QVariantMap& e, const QPalette& palette, const QImage& s, QSize size)
{
    QPixmap px(size);
    const bool dark = palette.color(QPalette::Window).lightness() < 128;
    px.fill(dark ? QColor::fromRgbF(0.30, 0.30, 0.30) : QColor::fromRgbF(0.985, 0.972, 0.945));
    QPainter g(&px);
    g.setRenderHint(QPainter::Antialiasing);
    g.setRenderHint(QPainter::SmoothPixmapTransform);
    if (!s.isNull()) {   // read at kArtW × kArtH, filling it: cut to the cover's proportion, then drawn to its size
        const double k = std::min(s.width() / double(size.width()), s.height() / double(size.height()));
        const QSizeF cut(size.width() * k, size.height() * k);
        g.drawImage(QRectF(QPointF(0, 0), size), s, QRectF(QPointF((s.width() - cut.width()) / 2, (s.height() - cut.height()) / 2), cut));
    } else {
        g.save();
        g.scale(size.width() / 120.0, size.height() / 180.0);   // the title card laid out at S1's 120 × 180
        constexpr int kCoverW = 120;
        g.setPen(palette.color(QPalette::WindowText));
        QFont f = g.font();
        f.setPointSizeF(f.pointSizeF() * 1.15);
        f.setWeight(QFont::DemiBold);
        g.setFont(f);
        QTextOption centred(Qt::AlignHCenter | Qt::AlignTop);
        centred.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
        g.drawText(QRectF(10, 22, kCoverW - 20, 80), HallSurface::titleOf(e), centred);
        f.setWeight(QFont::Normal);
        f.setPointSizeF(f.pointSizeF() / 1.3);
        f.setItalic(true);
        g.setFont(f);
        g.drawText(QRectF(10, 100, kCoverW - 20, 34), e.value(QStringLiteral("subtitle")).toString(), centred);
        f.setItalic(false);
        g.setFont(f);
        const QStringList by = HallSurface::authorNames(e);
        if (!by.isEmpty()) { g.drawText(QRectF(10, 136, kCoverW - 20, 36), HallSurface::joinNames(by), centred); }
        g.restore();
    }
    QColor edge = palette.color(QPalette::WindowText);
    edge.setAlphaF(0.35);
    g.setPen(QPen(edge, 1));
    g.setBrush(Qt::NoBrush);
    g.drawRect(QRectF(0.5, 0.5, size.width() - 1, size.height() - 1));
    HallSurface::paintOrnament(g, size, HallSurface::authorNames(e).size() > 1, dark);
    return px;
}

// SP-281 Q3 (SP-264 Q5): a Group's cell — up to three of its covers, overlapping, each offset so its edge shows.
QPixmap groupCover(const QList<QPixmap>& covers, QSize size)
{
    QPixmap px(size);
    px.fill(Qt::transparent);
    QPainter g(&px);
    g.setRenderHint(QPainter::SmoothPixmapTransform);
    const int n = std::min<int>(3, covers.size());
    const int step = std::max(6, size.width() / 12);
    const QSize each(size.width() - step * (n - 1), size.height() - step * (n - 1));
    for (int i = n - 1; i >= 0; --i) {   // the first on top
        g.drawPixmap(QRect(QPoint(step * i, step * (n - 1 - i)), each), covers.at(i));
    }
    return px;
}

} // namespace

HallSurface::HallSurface(QString appSupportRoot, QWidget* parent) : QWidget(parent), root_(std::move(appSupportRoot))
{
    // SP-277 live pass step 8: the folder may have gone while the app was away — asked again when it comes forward.
    connect(qGuiApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
        if (state == Qt::ApplicationActive) { recheckFolder(); }
    });
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(16, 64, 16, 0);   // clear of the destination menu above; the grid leaves Tell a Story its room
    tabBar_ = new QTabBar(this);
    tabBar_->setObjectName(QStringLiteral("hallTabs"));
    tabBar_->setAccessibleName(tr("Pen names"));
    tabBar_->setExpanding(false);
    tabBar_->setDocumentMode(true);
    layout->addWidget(tabBar_, 0, Qt::AlignHCenter);
    grid_ = new HallGrid(this);
    grid_->setObjectName(QStringLiteral("hallGrid"));
    grid_->setAccessibleName(tr("Editions"));
    grid_->setViewMode(QListView::IconMode);
    grid_->setResizeMode(QListView::Adjust);
    grid_->setMovement(QListView::Static);   // SP-281 Q1: the core keeps the order; a drop asks it (HallGrid)
    grid_->setDragEnabled(true);
    grid_->setAcceptDrops(true);
    grid_->viewport()->setAcceptDrops(true);
    grid_->setDragDropMode(QAbstractItemView::DragDrop);
    grid_->setDropIndicatorShown(false);   // HallGrid draws its own: a line between, a frame onto
    grid_->setWordWrap(true);   // SP-286 Q7: cells sized by their items (a band is the grid's width), not one grid size
    grid_->setSelectionMode(QAbstractItemView::SingleSelection);
    grid_->setFrameShape(QFrame::NoFrame);
    layout->addWidget(grid_, 1);
    ground_ = new HallGround(grid_->viewport());
    ground_->coverAt = [this](const QString& editionID) -> std::optional<QPointF> {   // a Tell's pulse at its new cover
        const QString group = groupOf(editionID);   // or, in a closed Group, at the Group's cell
        QListWidgetItem* cell = nullptr;
        for (int i = 0; i < grid_->count(); ++i) {
            QListWidgetItem* it = grid_->item(i);
            if (it->data(Qt::UserRole).toString() == editionID) { cell = it; break; }
            if (!group.isEmpty() && cell == nullptr && it->data(kCellRole).toString() == group) { cell = it; }
        }
        return cell != nullptr ? std::optional(QRectF(grid_->visualItemRect(cell)).center()) : std::nullopt;
    };
    connect(grid_, &QListWidget::itemClicked, this, [this](QListWidgetItem* item) {   // SP-266 Q9: a cover chosen stirs the Weave
        ground_->stir(QRectF(grid_->visualItemRect(item)).center());
    });
    // SP-277 R7: the chosen folder is not there — the Hall says so, and where it looks.
    unavailable_ = new QWidget(this);
    unavailable_->setObjectName(QStringLiteral("hallUnavailable"));
    auto* u = new QVBoxLayout(unavailable_);
    auto* title = new QLabel(tr("The Hall's folder is not available"), unavailable_);
    QFont big = title->font();
    big.setPointSizeF(big.pointSizeF() * 1.4);
    big.setBold(true);
    title->setFont(big);
    unavailablePath_ = new QLabel(unavailable_);
    unavailablePath_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    auto* why = new QLabel(tr("Connect the drive or share it is on, or choose another folder in Settings ▸ Hall. Nothing is told "
                              "or changed until it is back."), unavailable_);
    why->setWordWrap(true);
    auto* again = new QPushButton(tr("Try Again"), unavailable_);
    connect(again, &QPushButton::clicked, this, &HallSurface::load);
    u->addStretch();
    for (QWidget* x : {static_cast<QWidget*>(title), static_cast<QWidget*>(unavailablePath_), static_cast<QWidget*>(why)}) {
        u->addWidget(x, 0, Qt::AlignHCenter);
    }
    u->addWidget(again, 0, Qt::AlignHCenter);
    u->addStretch();
    unavailable_->hide();
    layout->addWidget(unavailable_, 1);
    askFolder = [this] { askWhere(); };
    confirmCopy = [this](int n) {
        QMessageBox box(QMessageBox::Question, tr("Copy Your Editions?"), QString(), QMessageBox::NoButton, this);
        box.setText(n == 1 ? tr("This device has an edition the folder does not. Copy it in?")
                           : tr("This device has %1 editions the folder does not. Copy them in?").arg(n));
        box.setInformativeText(tr("They stay on this device too."));
        box.addButton(tr("Not Now"), QMessageBox::RejectRole);
        QPushButton* copy = box.addButton(tr("Copy"), QMessageBox::AcceptRole);
        box.setDefaultButton(copy);
        box.exec();
        return box.clickedButton() == copy;
    };

    connect(tabBar_, &QTabBar::currentChanged, this, [this](int i) {
        if (rebuilding_ || i < 0) { return; }
        shownTab_ = tabBar_->tabData(i).toString();
        rebuildGrid();
        // The tab last shown is the arrangement's (hall.json, this device): written off the UI thread, nothing waits on it.
        AsyncCall::run<int>(this, [root = root_, tab = shownTab_] {
            ScriviBridge b;
            b.hallApply(root, {{QStringLiteral("op"), QStringLiteral("showTab")}, {QStringLiteral("tab"), tab}});
            return 0;
        }, {}, {}, 0);
    });
    connect(grid_, &QListWidget::itemActivated, this, [this](QListWidgetItem* item) {   // double-click or Return
        const QString edition = item->data(Qt::UserRole).toString();
        if (edition.isEmpty()) { toggleOpen(item->data(kGroupRole).toString()); return; }   // SP-281 Q3: a Group opens in place
        readEdition(edition);
    });
    buildArrangement();
    applySpacing();
    confirmCollapse = [this](const QString& message) {
        QMessageBox box(QMessageBox::Question, tr("Remove Duplicate Editions"), QString(), QMessageBox::Cancel, this);
        box.setText(duplicates_.size() == 1 ? tr("Remove a duplicate edition?")
                                            : tr("Remove %1 duplicate editions?").arg(duplicates_.size()));
        box.setInformativeText(message);
        box.addButton(tr("Remove"), QMessageBox::DestructiveRole);
        box.setDefaultButton(QMessageBox::Cancel);
        box.exec();
        return box.buttonRole(box.clickedButton()) == QMessageBox::DestructiveRole;
    };

    // ===== SP-278: the dialogs S2 opens (tests replace them) =====
    chooseCompletedWork = [this]() -> QString {   // Q1: as Import ▸ Scrivener Project… asks (SP-220 Q6)
        QMessageBox which(QMessageBox::Question, tr("Add a Completed Work"),
                          tr("Choose a Markdown, plain-text or Word file, a PDF or an ePub, or a Scrivener project’s folder."),
                          QMessageBox::NoButton, this);
        QPushButton* file = which.addButton(tr("A File…"), QMessageBox::AcceptRole);
        QPushButton* folder = which.addButton(tr("A Scrivener Project Folder…"), QMessageBox::AcceptRole);
        which.addButton(QMessageBox::Cancel);
        which.setDefaultButton(file);
        which.exec();
        if (which.clickedButton() == file) {
            return LastFolder::openFile(this, QStringLiteral("completedWork"), tr("Add a Completed Work"),
                                        tr("Completed works (*.md *.markdown *.txt *.text *.docx *.pdf *.epub *.zip);;All files (*)"));
        }
        if (which.clickedButton() == folder) {
            return LastFolder::openFolder(this, QStringLiteral("completedWork"), tr("Add a Completed Work"));
        }
        return {};
    };
    confirmAdmission = [this](const QString& fileName, const QVariantMap& preview, const QString& pen, QVariantMap& answers) {
        AdmitDialog dlg(fileName, preview, pen, this);
        if (dlg.exec() != QDialog::Accepted) { return false; }
        answers = dlg.answers();
        return true;
    };
    chooseSavePath = [this](const QString& title, const QString& suggested, const QString& filter) {
        return LastFolder::saveFile(this, QStringLiteral("hallExport"), title, suggested, filter);
    };
    chooseWorkingCopy = [this](const QString& stem) -> QString {   // as Import ▸ Manuscript…: the name, then the folder (SP-218)
        bool ok = false;
        QString name = QInputDialog::getText(this, tr("Make a Working Copy of “%1”").arg(stem),
                                             tr("Name the project, then choose the folder to put it in."),
                                             QLineEdit::Normal, stem, &ok).trimmed();
        if (!ok || name.isEmpty()) { return {}; }
        const QString folder = LastFolder::placeIn(this, QStringLiteral("newProject"), tr("Choose the folder to put “%1” in").arg(name));
        if (folder.isEmpty()) { return {}; }
        if (!name.endsWith(QStringLiteral(".inkwyn"))) { name += QStringLiteral(".inkwyn"); }
        return QDir(folder).filePath(name);
    };
    confirmSetAside = [this](const QString& name) {
        QMessageBox box(QMessageBox::Question, tr("Set Aside “%1”?").arg(name),
                        tr("It leaves every tab and Find on this device. The edition itself never changes; Undo brings it back."),
                        QMessageBox::Cancel, this);
        QPushButton* yes = box.addButton(tr("Set Aside"), QMessageBox::AcceptRole);
        box.exec();
        return box.clickedButton() == yes;
    };
    present = [](QDialog* d) { d->exec(); };
    tell = [this](const QString& title, const QString& text) { QMessageBox::information(this, title, text); };
    openExternally = [](const QString& path) { return QDesktopServices::openUrl(QUrl::fromLocalFile(path)); };
}

void HallSurface::load()
{
    if (loading_) { again_ = true; return; }   // one read at a time; a request meanwhile reads once more after
    loading_ = true;
    // V5: only whether the folder answers is timed, as the Mac's. A share that answers slowly is not one that has gone.
    AsyncCall::run<QVariantMap>(this, [root = root_] { return ScriviBridge().hallFolderGet(root); },
        [this](const QVariantMap& f) {
            if (folder_.isEmpty()) { folder_ = f; }   // so `recheckFolder` can tell, during the first read, that the folder went
            readHall();
        },
        [this] { loading_ = false; folderGone(); }, AsyncCall::kDefaultTimeoutMs);
}

void HallSurface::readHall()
{
    const int writesBefore = writesLanded_;
    // The Mac's `HallModel.load`: the editions, the duplicates and the arrangement, together, off the UI thread.
    AsyncCall::run<QVariantMap>(this, [root = root_] {
        ScriviBridge b;
        QVariantMap r;
        r.insert(QStringLiteral("folder"), b.hallFolderGet(root));   // SP-277: where the Hall is kept, first
        r.insert(QStringLiteral("editions"), b.bibliographyListEditions(root).value(QStringLiteral("editions")));
        const bool listFailed = b.lastCallFailed();
        r.insert(QStringLiteral("duplicates"), b.bibliographyFindDuplicateEditions(root).value(QStringLiteral("duplicates")));
        const QVariantMap hall = b.hallGet(root);
        r.insert(QStringLiteral("hall"), hall);
        r.insert(QStringLiteral("failed"), listFailed || b.lastCallFailed());
        r.insert(QStringLiteral("unavailable"), hall.value(QStringLiteral("errorDetail")).toString() == QLatin1String("hallFolderUnavailable"));
        // SP-277 live pass step 8: the covers too — on a shared folder that stops answering, a read waits here, not in the window.
        QVariantMap art;
        for (const QVariant& v : r.value(QStringLiteral("editions")).toList()) {
            const QVariantMap e = v.toMap();
            const QString path = e.value(QStringLiteral("artworkPath")).toString();
            const QImage image = path.isEmpty() ? QImage() : QImage(path);
            if (!image.isNull()) {
                art.insert(e.value(QStringLiteral("editionID")).toString(),
                           image.scaled(QSize(kArtW, kArtH), Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation));
            }
        }
        r.insert(QStringLiteral("art"), art);
        return r;
    }, [this, writesBefore](QVariantMap r) {
        loading_ = false;
        if (writesLanded_ != writesBefore || writing_) {   // SP-281: read before an arrangement landed — it would put it back
            load();
            return;
        }
        folder_ = r.value(QStringLiteral("folder")).toMap();
        if (r.value(QStringLiteral("unavailable")).toBool()) {   // R7: shown as where it is, not as an error
            folder_.insert(QStringLiteral("available"), false);
            r.insert(QStringLiteral("editions"), QVariantList{});
            r.insert(QStringLiteral("duplicates"), QVariantList{});
            r.insert(QStringLiteral("hall"), QVariantMap{});
            apply(r);
        } else if (!r.value(QStringLiteral("failed")).toBool()) {
            apply(r);
        }
        if (again_) { again_ = false; load(); }
        // R2, Q7: every device, once.
        if (!folder_.isEmpty() && !folder_.value(QStringLiteral("asked")).toBool() && !asking_ && askFolder) {
            asking_ = true;
            askFolder();
            asking_ = false;
        }
    }, {}, 0);
}

void HallSurface::apply(const QVariantMap& r)
{
    editions_.clear();
    for (const QVariant& v : r.value(QStringLiteral("editions")).toList()) {
        const QVariantMap e = v.toMap();
        editions_.insert(e.value(QStringLiteral("editionID")).toString(), e);
    }
    duplicates_ = r.value(QStringLiteral("duplicates")).toList();
    art_ = r.value(QStringLiteral("art")).toMap();
    const QVariantMap hall = r.value(QStringLiteral("hall")).toMap();
    tabs_ = hall.value(QStringLiteral("tabs")).toList();
    if (shownTab_.isEmpty()) { shownTab_ = hall.value(QStringLiteral("shownTab")).toString(); }
    if (const QString sp = hall.value(QStringLiteral("spacing")).toString(); !sp.isEmpty() && sp != spacing_) { spacing_ = sp; applySpacing(); }

    rebuilding_ = true;
    while (tabBar_->count() > 0) { tabBar_->removeTab(0); }
    int current = 0;
    for (const QVariant& v : tabs_) {
        const QVariantMap t = v.toMap();
        const int i = tabBar_->addTab(t.value(QStringLiteral("name")).toString());   // its pen name: the tab's AT-SPI name
        tabBar_->setTabData(i, t.value(QStringLiteral("id")));
        if (t.value(QStringLiteral("id")).toString() == shownTab_) { current = i; }
    }
    if (tabBar_->count() > 0) {
        tabBar_->setCurrentIndex(current);
        shownTab_ = tabBar_->tabData(current).toString();
    }
    rebuilding_ = false;
    unavailablePath_->setText(folder_.value(QStringLiteral("folder")).toString());
    unavailable_->setVisible(isUnavailable());
    grid_->setVisible(!isUnavailable());
    tabBar_->setVisible(!editions_.isEmpty());
    rebuildGrid();
    loaded_ = true;
    emit loaded();
    offerDuplicates();
}

QColor HallSurface::paper() const
{
    return grid_->isVisible() ? grid_->viewport()->palette().color(grid_->viewport()->backgroundRole()) : palette().color(QPalette::Window);
}

void HallSurface::rebuildGrid()
{
    const QString selected = grid_->currentItem() != nullptr ? cellOf(grid_->currentItem()) : QString();
    const int top = grid_->verticalScrollBar() != nullptr ? grid_->verticalScrollBar()->value() : 0;
    grid_->clear();
    const QSize size = coverSize(spacing_);
    const int gap = gapFor(spacing_);
    const QSize cell(size.width() + gap, size.height() + 64);
    bandedColumns_ = columns();
    QSet<QString> banded;
    const auto coverOf = [&](const QString& id) { return cover(editions_.value(id), palette(), art_.value(id).value<QImage>(), size); };
    const auto add = [&](const QString& id, const QString& group, const QString& groupName) {
        const QVariantMap e = editions_.value(id);
        if (e.isEmpty()) { return; }
        auto* it = new QListWidgetItem(QIcon(coverOf(id)), titleOf(e) + QLatin1Char('\n') + editionCaption(e), grid_);
        it->setSizeHint(cell);
        it->setData(Qt::UserRole, id);
        it->setData(kCellRole, group.isEmpty() ? id : QString());
        it->setData(kGroupRole, group);
        // SP-264 Q8: a member reads "…, in <Group>"; it stands on the Group's faint band (Q3).
        const QString spoken = spokenLabel(e) + (group.isEmpty() ? QString() : tr(", in %1").arg(groupName));
        it->setData(Qt::AccessibleTextRole, spoken);
        it->setToolTip(spoken);
        if (!group.isEmpty()) {
            QColor band = palette().color(QPalette::Highlight);
            band.setAlphaF(0.12);
            it->setBackground(band);
        }
    };
    for (const QVariant& iv : shownItems()) {
        const QVariantMap item = iv.toMap();
        if (!item.contains(QStringLiteral("groupID"))) { add(item.value(QStringLiteral("editionID")).toString(), {}, {}); continue; }
        // SP-281 Q3: one cell — up to three covers overlapping, its name and "n editions"; opened, its members follow it.
        const QString g = item.value(QStringLiteral("groupID")).toString(), name = item.value(QStringLiteral("name")).toString();
        const QStringList members = item.value(QStringLiteral("members")).toStringList();
        QList<QPixmap> covers;
        for (const QString& m : members.mid(0, 3)) { covers.append(coverOf(m)); }
        const QString count = members.size() == 1 ? tr("1 edition") : tr("%1 editions").arg(members.size());
        auto* it = new QListWidgetItem(QIcon(groupCover(covers, size)), name + QLatin1Char('\n') + count, grid_);
        it->setSizeHint(cell);
        it->setData(Qt::UserRole, QString());
        it->setData(kCellRole, g);
        it->setData(kGroupRole, g);
        const QString spoken = tr("%1, a Group of %2").arg(name, count) + (isOpen(g) ? tr(", open") : QString());
        it->setData(Qt::AccessibleTextRole, spoken);
        it->setToolTip(spoken);
        if (isOpen(g) && members.size() > bandedColumns_) {   // SP-286 Q7: more than a row — one band through the presenter
            QStringList ids;
            QHash<QString, QPixmap> art;
            for (const QString& m : members) {
                if (editions_.contains(m)) { ids.append(m); art.insert(m, coverOf(m)); }
            }
            const int width = std::max(grid_->viewport()->width() - 4, cell.width());
            auto* band = new QListWidgetItem(grid_);
            band->setSizeHint(QSize(width, int(size.height() * (1 + HallBand::kLift) + 2 * HallBand::kPad)));
            band->setData(kBandRole, g);
            band->setData(kGroupRole, g);
            band->setData(kCellRole, QString());
            GroupPresenter* p = bands_.value(g);
            if (p == nullptr) {
                p = new GroupPresenter(this);
                p->reduceMotion = [this] { return keep_ != nullptr && keep_->reduceMotion(); };
                connect(p, &GroupPresenter::changed, this, [this, g] { bandTurned(g); });
                connect(p, &GroupPresenter::featured, this, [this, g](const QString& edition) {   // Q5: kept, not on the Undo stack
                    findFront_.remove(g);
                    write([tab = shownTab_, g, edition] {
                        return QVariantMap{{"op", "setFeatured"}, {"tab", tab}, {"group", g}, {"edition", edition}};
                    }, [](bool, const QVariantMap&) {});
                });
                bands_.insert(g, p);
            }
            p->setGroup(ids, QList<double>(ids.size(), double(size.width())), size.height(), gap / 2.0, width - 2 * HallBand::kPad - 8,
                        featuredOf(g));
            band->setData(Qt::UserRole, p->isCarousel() ? p->front() : ids.value(0));
            grid_->setItemWidget(band, new HallBand(this, static_cast<HallGrid*>(grid_), band, p, art));
            banded.insert(g);
            bandTurned(g);
        } else if (isOpen(g)) {
            for (const QString& m : members) { add(m, g, name); }
        }
    }
    for (auto it = bands_.begin(); it != bands_.end();) {   // a Group no longer banded takes its presenter with it
        if (banded.contains(it.key())) { ++it; continue; }
        it.value()->deleteLater();
        it = bands_.erase(it);
    }
    for (int i = 0; i < grid_->count(); ++i) {
        if (cellOf(grid_->item(i)) == selected) { grid_->setCurrentRow(i); break; }
    }
    if (grid_->currentItem() == nullptr && grid_->count() > 0) { grid_->setCurrentRow(0); }
    if (grid_->verticalScrollBar() != nullptr) { grid_->verticalScrollBar()->setValue(top); }   // a change does not scroll the grid
    if (finding_) { runFind(); }
    QStringList shown;   // the tab's editions, Groups' members included (the Weave's membership, Q6)
    for (const QVariant& iv : shownItems()) {
        const QVariantMap item = iv.toMap();
        if (item.contains(QStringLiteral("groupID"))) { shown += item.value(QStringLiteral("members")).toStringList(); }
        else { shown.append(item.value(QStringLiteral("editionID")).toString()); }
    }
    ground_->show(editions_.isEmpty() ? QString() : shownTab_, shown);
}

// ---- The band (SP-286 Q7, T-0870) ---------------------------------------------------------------------------------------

QListWidgetItem* HallSurface::bandItem(const QString& group) const
{
    for (int i = 0; i < grid_->count(); ++i) {
        if (grid_->item(i)->data(kBandRole).toString() == group) { return grid_->item(i); }
    }
    return nullptr;
}

QString HallSurface::featuredOf(const QString& group) const
{
    if (findFront_.contains(group)) { return findFront_.value(group); }
    for (const QVariant& iv : shownItems()) {
        const QVariantMap item = iv.toMap();
        if (item.value(QStringLiteral("groupID")).toString() == group) { return item.value(QStringLiteral("featured")).toString(); }
    }
    return {};
}

int HallSurface::columns() const
{
    const QSize c = coverSize(spacing_);
    return std::max(1, grid_->viewport()->width() / (c.width() + gapFor(spacing_)));
}

void HallSurface::gridResized()
{
    if (resizePending_ || (bands_.isEmpty() && open_.isEmpty())) { return; }
    resizePending_ = true;
    QTimer::singleShot(120, this, [this] {   // once the width has settled: the bands follow it, and a Group may band or not
        resizePending_ = false;
        if (!bands_.isEmpty() || columns() != bandedColumns_) { rebuildGrid(); }
    });
}

void HallSurface::chooseInBand(const QString& group, const QString& edition)
{
    if (QListWidgetItem* it = bandItem(group); it != nullptr && it->data(Qt::UserRole).toString() != edition) {
        it->setData(Qt::UserRole, edition);
        bandTurned(group);
    }
}

void HallSurface::bandTurned(const QString& group)
{
    QListWidgetItem* it = bandItem(group);
    const GroupPresenter* p = bands_.value(group);
    if (it == nullptr || p == nullptr) { return; }
    if (p->isCarousel() && !p->front().isEmpty() && it->data(Qt::UserRole).toString() != p->front()) {
        it->setData(Qt::UserRole, p->front());
    }
    const QString edition = it->data(Qt::UserRole).toString();
    QString name;
    for (const QVariant& iv : shownItems()) {
        if (iv.toMap().value(QStringLiteral("groupID")).toString() == group) { name = iv.toMap().value(QStringLiteral("name")).toString(); }
    }
    // What screen readers hear: the cover the band stands for, its Group, and — a carousel — where it is (Q4).
    QString spoken = spokenLabel(editions_.value(edition)) + tr(", in %1").arg(name);
    if (p->isCarousel()) { spoken += tr(", %1 of %2").arg(p->frontIndex() + 1).arg(p->ids().size()); }
    if (it->data(Qt::AccessibleTextRole).toString() != spoken) {
        it->setData(Qt::AccessibleTextRole, spoken);
        it->setToolTip(spoken);
    }
}

void HallSurface::setKeep(KeepModel* keep)
{
    keep_ = keep;
    ground_->setKeep(keep);
}

void HallSurface::showMenuFor(const QString& editionID, const QPoint& globalPos)
{
    const QVariantMap e = editions_.value(editionID);
    if (e.isEmpty()) { return; }
    QMenu menu(this);
    menu.addAction(titleOf(e))->setEnabled(false);
    addEditionCommands(&menu, editionID);
    if (QListWidgetItem* cell = grid_->currentItem(); cell != nullptr && cell->data(Qt::UserRole).toString() == editionID) {
        menu.addSeparator();   // SP-281 Q5
        addArrangeCommands(&menu, cell);
    }
    if (!duplicates_.isEmpty()) {
        menu.addSeparator();
        menu.addAction(tr("Remove Duplicate Editions…"), this, [this] { declined_.clear(); offerDuplicates(); });
    }
    menu.exec(globalPos);
}

// Q7 (T-0777): when the load finds duplicates, offer to remove them — once per set the writer has not already kept.
// ===== SP-277 (T-0843): the Hall's folder =====================================================================

// Live pass step 8: reads the Hall again only when the folder's answer changed. Off the UI thread: a hung share waits there.
void HallSurface::recheckFolder()
{
    if (folder_.value(QStringLiteral("folder")).toString().isEmpty()) { return; }
    AsyncCall::run<QVariantMap>(this, [root = root_] { return ScriviBridge().hallFolderGet(root); }, [this](QVariantMap f) {
        if (f.contains(QStringLiteral("available")) && f.value(QStringLiteral("available")).toBool() == isUnavailable()) { load(); }
    }, [this] { folderGone(); }, AsyncCall::kDefaultTimeoutMs);
}

// Live pass step 8: a share whose server has gone does not fail, it waits — 5 s without an answer is "not available" (R7).
// The 5 s is AsyncCall's kDefaultTimeoutMs, the same deadline the Mac gives the folder (HallModel.folderDeadline).
// shortcut: the waiting call keeps its pool thread until the kernel gives up; enough of them and later calls queue (and time
// out here too) — move file work to its own threads if a hung share must leave the rest of the app untouched.
void HallSurface::folderGone()
{
    if (folder_.value(QStringLiteral("folder")).toString().isEmpty() || isUnavailable()) { return; }
    folder_.insert(QStringLiteral("available"), false);
    apply(QVariantMap{});
}

void HallSurface::askWhere()
{
    for (;;) {
        QMessageBox box(QMessageBox::Question, tr("The Hall"), QString(), QMessageBox::NoButton, this);
        box.setText(tr("Where should the Hall keep your editions?"));
        box.setInformativeText(tr("On this device, or in a folder you choose. Point Inkwyn on your other computers and devices at "
                                  "the same shared folder, and they share one Hall. You can change this later in Settings ▸ Hall."));
        QPushButton* device = box.addButton(tr("Keep Editions on This Device"), QMessageBox::RejectRole);
        QPushButton* choose = box.addButton(tr("Choose a Folder…"), QMessageBox::AcceptRole);
        box.setDefaultButton(choose);
        box.setEscapeButton(device);
        box.exec();
        if (box.clickedButton() != choose) { chooseFolder(QString()); return; }
        const QString dir = LastFolder::placeIn(this, QStringLiteral("hall"), tr("Choose a Folder for the Hall"));
        if (!dir.isEmpty()) { chooseFolder(dir); return; }
    }
}

void HallSurface::whenAsked(const std::function<void()>& then)
{
    if (folder_.value(QStringLiteral("asked")).toBool()) { then(); return; }
    AsyncCall::run<QVariantMap>(this, [root = root_] { return ScriviBridge().hallFolderGet(root); }, [this, then](QVariantMap f) {
        folder_ = f;
        if (!f.value(QStringLiteral("asked")).toBool() && askFolder) { askFolder(); }
        then();
    }, [then] { then(); }, AsyncCall::kDefaultTimeoutMs);
}

void HallSurface::chooseFolder(const QString& path)
{
    AsyncCall::run<QVariantMap>(this, [root = root_, path] { return ScriviBridge().hallFolderSet(root, path); }, [this](QVariantMap r) {
        if (r.contains(QStringLiteral("errorMessage"))) {
            QMessageBox::warning(this, tr("The Hall"), tr("That folder cannot be used: %1").arg(r.value(QStringLiteral("errorMessage")).toString()));
            return;
        }
        folder_ = r;
        shownTab_.clear();
        emit folderChanged();
        const int n = r.value(QStringLiteral("editionsToCopy")).toInt();
        if (n > 0 && confirmCopy && confirmCopy(n)) {
            // R4, Q6: a long copy is waited for — it is the writer's own request, and nothing is removed if it stops.
            AsyncCall::run<int>(this, [root = root_] { ScriviBridge().hallFolderCopyIn(root); return 0; },
                                [this](int) { load(); }, [this] { load(); }, AsyncCall::kProjectOpenTimeoutMs);
            return;
        }
        load();
    }, [this] {
        QMessageBox::warning(this, tr("The Hall"), tr("That folder did not answer. Nothing was changed."));
    }, AsyncCall::kDefaultTimeoutMs);
}

QWidget* HallSurface::settingsPane(QWidget* parent)
{
    auto* pane = new QWidget(parent);
    auto* layout = new QVBoxLayout(pane);
    auto* heading = new QLabel(tr("Editions folder"), pane);
    QFont bold = heading->font();
    bold.setBold(true);
    heading->setFont(bold);
    auto* where = new QLabel(pane);
    where->setObjectName(QStringLiteral("hallFolderPath"));
    where->setTextInteractionFlags(Qt::TextSelectableByMouse);
    where->setWordWrap(true);
    auto* change = new QPushButton(tr("Change…"), pane);
    auto* device = new QPushButton(tr("Use This Device"), pane);
    auto* row = new QHBoxLayout;
    row->addWidget(change);
    row->addWidget(device);
    row->addStretch();
    auto* note = new QLabel(tr("Point Inkwyn on each of your computers and devices at one shared folder to share one Hall. If two "
                               "of them change the pen names or the arrangement at the same moment, the last change is kept."), pane);
    note->setWordWrap(true);
    layout->addWidget(heading);
    layout->addWidget(where);
    layout->addLayout(row);
    layout->addWidget(note);
    KeepSettings::addHallSettings(layout, keep_, pane);   // SP-282 T-0857
    layout->addStretch();
    const auto show = [this, where, device] {
        const QString f = folder_.value(QStringLiteral("folder")).toString();
        where->setText((f.isEmpty() ? tr("Kept on this device") : tr("Kept in %1").arg(f)) +
                       (isUnavailable() ? tr(" — not available") : QString()));
        device->setEnabled(!f.isEmpty());
    };
    show();
    connect(this, &HallSurface::loaded, where, show);
    connect(this, &HallSurface::folderChanged, where, show);
    connect(change, &QPushButton::clicked, pane, [this, pane] {
        const QString dir = LastFolder::placeIn(pane, QStringLiteral("hall"), tr("Choose a Folder for the Hall"));
        if (!dir.isEmpty()) { chooseFolder(dir); }
    });
    connect(device, &QPushButton::clicked, pane, [this] { chooseFolder(QString()); });
    load();   // the folder as it is now
    return pane;
}

void HallSurface::offerDuplicates()
{
    QStringList ids;
    for (const QVariant& d : duplicates_) { ids.append(d.toMap().value(QStringLiteral("editionID")).toString()); }
    if (ids.isEmpty() || QSet<QString>(ids.begin(), ids.end()).subtract(declined_).isEmpty()) { return; }
    if (confirmCollapse && confirmCollapse(collapseMessage(duplicates_, editions_))) {
        collapse(ids);
    } else {
        for (const QString& id : ids) { declined_.insert(id); }
    }
}

void HallSurface::collapse(const QStringList& ids)
{
    AsyncCall::run<int>(this, [root = root_, ids] {
        ScriviBridge b;
        b.bibliographyCollapseDuplicateEditions(root, ids);   // the core removes only what is still a duplicate
        return 0;
    }, [this](int) { load(); }, {}, 0);
}

QString HallSurface::projectOf(const QVariantMap& e)
{
    const QString linked = e.value(QStringLiteral("workProjectID")).toString();
    return linked.isEmpty() ? e.value(QStringLiteral("source")).toMap().value(QStringLiteral("projectID")).toString() : linked;
}

QString HallSurface::titleOf(const QVariantMap& e)
{
    const QString t = e.value(QStringLiteral("displayName")).toString().trimmed();
    return t.isEmpty() ? tr("Untitled") : t;
}

QString HallSurface::toldDate(const QVariantMap& e)
{
    const QDateTime d = QDateTime::fromString(e.value(QStringLiteral("toldAt")).toString(), Qt::ISODateWithMs);
    return d.isValid() ? QLocale().toString(d.toLocalTime().date(), QStringLiteral("d MMM yyyy"))
                       : e.value(QStringLiteral("toldAt")).toString();
}

QString HallSurface::joinNames(const QStringList& n)
{
    if (n.size() <= 1) { return n.value(0); }
    return QStringList(n.mid(0, n.size() - 1)).join(QStringLiteral(", ")) + tr(" and ") + n.last();
}

QStringList HallSurface::authorNames(const QVariantMap& e)
{
    QStringList out;
    for (const QVariant& a : e.value(QStringLiteral("authors")).toList()) {
        const QString n = a.toMap().value(QStringLiteral("displayName")).toString().trimmed();
        if (!n.isEmpty()) { out.append(n); }
    }
    return out;
}

QString HallSurface::spokenLabel(const QVariantMap& e)
{
    QString s = titleOf(e);
    if (e.value(QStringLiteral("editionNumber")).toInt() > 1) { s += QStringLiteral(", ") + ordinalEdition(e); }   // T-0776: from the second on
    const QStringList by = authorNames(e);
    if (!by.isEmpty()) { s += tr(", by %1").arg(joinNames(by)); }
    const bool admitted = e.value(QStringLiteral("workID")).toString().startsWith(QLatin1String("admission_"));
    return s + (admitted ? tr(", admitted on %1") : tr(", told on %1")).arg(toldDate(e));
}

QString HallSurface::collapseMessage(const QVariantList& duplicates, const QHash<QString, QVariantMap>& editions)
{
    QStringList lines;
    for (const QVariant& v : duplicates) {
        const QVariantMap d = v.toMap();
        const QVariantMap e = editions.value(d.value(QStringLiteral("editionID")).toString());
        if (e.isEmpty()) { continue; }
        const QVariantMap original = editions.value(d.value(QStringLiteral("sameAs")).toString());
        lines.append(tr("“%1”, told %2").arg(titleOf(e), toldDate(e)) +
                     (original.isEmpty() ? QString() : tr(" — the same as the one told %1").arg(toldDate(original))));
    }
    return lines.join(QLatin1Char('\n')) + tr("\n\nEach is the same as an earlier edition, which stays. This cannot be undone.");
}

// ===== EP-068 S2 (SP-278): works finished elsewhere, the records, the exports ===================================

namespace {

const QList<std::pair<QString, QString>>& exportFormats()   // File ▸ Export ▸ Manuscript's items and order (SP-263 Q8)
{
    static const QList<std::pair<QString, QString>> all{{QStringLiteral("markdown"), HallText::tr("Markdown…")},
                                                        {QStringLiteral("html"), HallText::tr("HTML…")},
                                                        {QStringLiteral("docx"), HallText::tr("Word Document…")},
                                                        {QStringLiteral("epub"), HallText::tr("ePub…")},
                                                        {QStringLiteral("pdf"), HallText::tr("PDF…")}};
    return all;
}

QString fileSafe(QString name)
{
    name.replace(QLatin1Char('/'), QLatin1Char('-'));
    name.replace(QLatin1Char(':'), QLatin1Char('-'));
    return name;
}

// The admitted original's name as it was admitted, else the title with the original's extension.
QString originalName(const QVariantMap& e)
{
    const QString from = e.value(QStringLiteral("source")).toMap().value(QStringLiteral("admittedFrom")).toString();
    if (!from.isEmpty()) { return QFileInfo(from).fileName(); }
    return fileSafe(HallSurface::titleOf(e)) + QLatin1Char('.') + QFileInfo(e.value(QStringLiteral("originalPath")).toString()).suffix();
}

QString failureOf(const QVariantMap& r)
{
    return HallText::reason(r.value(QStringLiteral("errorDetail")).toString(), r.value(QStringLiteral("errorMessage")).toString());
}

} // namespace

// I-0410 (the Mac's `editionLabel` · `toldDate`, T-0776): "2nd Edition · <date>" from the second edition on; the first, its date.
QString HallSurface::editionCaption(const QVariantMap& e)
{
    const QString date = toldDate(e);
    return e.value(QStringLiteral("editionNumber")).toInt() > 1 ? ordinalEdition(e) + QStringLiteral(" · ") + date : date;
}

QString HallSurface::ordinalEdition(const QVariantMap& e)
{
    const int n = std::max(1, e.value(QStringLiteral("editionNumber")).toInt());
    const char* suffix = (n % 100 >= 11 && n % 100 <= 13) ? "th" : n % 10 == 1 ? "st" : n % 10 == 2 ? "nd" : n % 10 == 3 ? "rd" : "th";
    return tr("%1%2 Edition").arg(n).arg(QLatin1String(suffix));
}

QList<QVariantMap> HallSurface::history(const QString& editionID) const
{
    const QString work = editions_.value(editionID).value(QStringLiteral("workID")).toString();
    QList<QVariantMap> out;
    for (const QVariantMap& e : editions_) {
        if (e.value(QStringLiteral("workID")).toString() == work) { out.append(e); }
    }
    std::sort(out.begin(), out.end(), [](const QVariantMap& a, const QVariantMap& b) {
        const auto key = [](const QVariantMap& e) {
            return std::pair{e.value(QStringLiteral("toldAt")).toString(), e.value(QStringLiteral("editionID")).toString()};
        };
        return key(a) < key(b);
    });
    return out;
}

void HallSurface::addEditionCommands(QMenu* menu, const QString& editionID)
{
    const QVariantMap e = editions_.value(editionID);
    if (e.isEmpty()) { return; }
    const bool read = HallText::isRead(e), original = e.contains(QStringLiteral("originalPath"));
    menu->addAction(tr("Read this Work"), this, [this, editionID] { readEdition(editionID); })->setEnabled(read || original);
    const QString project = projectOf(e);
    if (canReturn && !project.isEmpty() && canReturn(project)) {   // SP-276 Q6: only when the Keep knows the work
        menu->addAction(tr("Return to Production…"), this, [this, project] { emit returnRequested(project); });
    } else if (read && original) {   // SP-263 Q7: a readable admitted work with no project here
        menu->addAction(tr("Make a Working Copy…"), this, [this, editionID] { makeWorkingCopy(editionID); });
    }
    QMenu* exportMenu = menu->addMenu(tr("Export Work"));   // an admitted work adds its original; a PDF or ePub has only that
    if (read) {
        for (const auto& [format, label] : exportFormats()) {
            exportMenu->addAction(label, this, [this, editionID, format = format] { exportWork(editionID, format); });
        }
    }
    if (original) {
        if (read) { exportMenu->addSeparator(); }
        exportMenu->addAction(tr("The Original…"), this, [this, editionID] { exportWork(editionID, QStringLiteral("original")); });
    }
    menu->addSeparator();
    menu->addAction(tr("Edition History…"), this, [this, editionID] { showHistory(editionID); });
    menu->addAction(tr("Literary Information…"), this, [this, editionID] { showInformation(editionID); });
    menu->addSeparator();
    menu->addAction(tr("Set Aside…"), this, [this, editionID] { setAsideEdition(editionID); });   // SP-304 Q2: this edition only
}

void HallSurface::addHallCommands(QMenu* menu)
{
    menu->addAction(tr("Add a Completed Work…"), this, &HallSurface::addCompletedWork);
    QMenu* bibliography = menu->addMenu(tr("Export Bibliography"));   // SP-263 Q9: the shown pen name's, or every pen name's
    bibliography->setEnabled(!editions_.isEmpty());
    for (const QVariant& v : tabs_) {
        const QVariantMap t = v.toMap();
        if (t.value(QStringLiteral("id")).toString() != shownTab_ || shownTab_ == QLatin1String("uncredited")) { continue; }
        const QString name = t.value(QStringLiteral("name")).toString();
        bibliography->addSection(name);
        for (const auto& [format, label] : exportFormats()) {
            bibliography->addAction(label, this, [this, format = format, name] { exportBibliography(shownTab_, name, format); });
        }
    }
    bibliography->addSection(tr("All Pen Names"));
    for (const auto& [format, label] : exportFormats()) {
        bibliography->addAction(label, this, [this, format = format] { exportBibliography(QString(), QString(), format); });
    }
    menu->addAction(tr("Remove Duplicate Editions…"), this, [this] { declined_.clear(); offerDuplicates(); })->setEnabled(!duplicates_.isEmpty());
    const bool any = !shownItems().isEmpty() && !isUnavailable();
    menu->addAction(tr("Organize…"), this, &HallSurface::organizeShown)->setEnabled(any);
    menu->addAction(tr("Find…"), this, &HallSurface::showFind)->setEnabled(any);
    // The chosen cover's, member's or Group's (Q4; SP-281 Q5).
    auto* chosen = new QMenu(menu);
    if (QListWidgetItem* cell = grid_->currentItem(); cell != nullptr && !isUnavailable()) {
        addEditionCommands(chosen, cell->data(Qt::UserRole).toString());
        addArrangeCommands(chosen, cell);
    }
    FixedMenu::add(menu, chosen, {QStringLiteral("-"), tr("Read this Work"), tr("Return to Production…"), tr("Make a Working Copy…"),
                                  u'>' + tr("Export Work"), QStringLiteral("-"), tr("Edition History…"), tr("Literary Information…"),
                                  QStringLiteral("-"), tr("Set Aside…"), QStringLiteral("-"), tr("Group with…"),
                                  tr("Open Group") + u'|' + tr("Close Group"), tr("Rename Group…"), tr("Ungroup"), tr("Remove from Group"),
                                  tr("Move Earlier"), tr("Move Later")});
}

void HallSurface::readEdition(const QString& editionID)
{
    const QVariantMap e = editions_.value(editionID);
    if (HallText::isRead(e)) { emit readRequested(editionID); }
    else if (e.contains(QStringLiteral("originalPath"))) { readOriginal(editionID); }
}

// Q5 (the Mac's `readOriginal`): a COPY in a temporary folder, in the desktop's viewer — the World's original is never handed out.
void HallSurface::readOriginal(const QString& editionID)
{
    const QVariantMap e = editions_.value(editionID);
    const QString original = e.value(QStringLiteral("originalPath")).toString();
    if (original.isEmpty()) { return; }
    const QString folder = QDir::temp().filePath(QStringLiteral("inkwyn-") + QUuid::createUuid().toString(QUuid::WithoutBraces));
    const QString copy = QDir(folder).filePath(originalName(e));
    if (!QDir().mkpath(folder) || !QFile::copy(original, copy)) {
        return tell(tr("“%1” could not be opened").arg(titleOf(e)), tr("Its original could not be copied out to be read."));
    }
    if (!openExternally(copy)) {
        tell(tr("“%1” could not be opened").arg(titleOf(e)),
             tr("No application on this computer opens a %1.").arg(HallText::formatName(
                 e.value(QStringLiteral("source")).toMap().value(QStringLiteral("format")).toString())));
    }
}

void HallSurface::addCompletedWork()
{
    whenAsked([this] {   // SP-277 Q7: a first admission asks where the Hall is kept, as a first Tell does
        if (const QString path = chooseCompletedWork(); !path.isEmpty()) { admit(path); }
    });
}

void HallSurface::admit(const QString& sourcePath)
{
    const auto shown = progressAfterDelay(this, tr("Reading the file…"));   // Q3
    AsyncCall::run<QVariantMap>(this, [root = root_, sourcePath] {
        ScriviBridge b;
        QVariantMap r = b.bibliographyAdmit(root, sourcePath, {{QStringLiteral("preview"), true}});
        r.insert(QStringLiteral("defaultPenName"), b.getPenNames(root).value(QStringLiteral("default")));
        return r;
    }, [this, sourcePath, shown](QVariantMap preview) {
        shown();
        const QString name = QFileInfo(sourcePath).fileName();
        if (preview.contains(QStringLiteral("errorMessage"))) {
            return tell(tr("This file cannot be admitted"), failureOf(preview));
        }
        QVariantMap answers;
        if (!confirmAdmission(name, preview, preview.value(QStringLiteral("defaultPenName")).toString(), answers)) { return; }   // nothing written
        QVariantMap options = answers;
        options.remove(QStringLiteral("workingCopy"));
        if (preview.contains(QStringLiteral("alreadyAdmitted"))) { options.insert(QStringLiteral("force"), true); }   // Admit Again
        const bool workingCopy = answers.value(QStringLiteral("workingCopy")).toBool();
        const auto busy = progressAfterDelay(this, tr("Admitting “%1”…").arg(name));
        AsyncCall::run<QVariantMap>(this, [root = root_, sourcePath, options] {
            return ScriviBridge().bibliographyAdmit(root, sourcePath, options);
        }, [this, busy, workingCopy](QVariantMap r) {
            busy();
            if (r.contains(QStringLiteral("errorMessage"))) { return tell(tr("It was not admitted"), failureOf(r)); }
            const QVariantMap e = r.value(QStringLiteral("edition")).toMap();
            load();   // its cover, and a new author's tab
            emit admitted(e.value(QStringLiteral("editionID")).toString());
            QVariantList report = r.value(QStringLiteral("report")).toList();
            if (report.isEmpty()) { report = e.value(QStringLiteral("source")).toMap().value(QStringLiteral("report")).toList(); }
            if (!report.isEmpty()) {
                tell(tr("“%1” is in the Hall").arg(titleOf(e)),
                     tr("Reading it kept some things only as text, or left them out:") + QStringLiteral("\n\n") + importNotes(report));
            }
            if (workingCopy) { makeWorkingCopyOf(e); }
        }, [busy] { busy(); }, 0);   // it writes: never abandoned
    }, [this, shown] { shown(); tell(tr("This file cannot be admitted"), tr("Reading it did not finish.")); },
       AsyncCall::kProjectOpenTimeoutMs);
}

void HallSurface::makeWorkingCopy(const QString& editionID) { makeWorkingCopyOf(edition(editionID)); }

void HallSurface::makeWorkingCopyOf(const QVariantMap& e)
{
    if (e.isEmpty()) { return; }
    const QString project = chooseWorkingCopy(fileSafe(titleOf(e)));
    if (project.isEmpty()) { return; }
    ScriviBridge identity;   // resolved here, on the UI thread (idempotent, as Import ▸ Manuscript…)
    identity.bootstrap(QStringLiteral("Scrivi"), root_);
    const QVariantMap options{{QStringLiteral("projectRootPath"), project}, {QStringLiteral("identityID"), identity.identityID()},
                              {QStringLiteral("personaID"), identity.personaID()}};
    const QString id = e.value(QStringLiteral("editionID")).toString();
    const auto busy = progressAfterDelay(this, tr("Making a working copy…"));
    AsyncCall::run<QVariantMap>(this, [root = root_, id, options] {
        return ScriviBridge().bibliographyMakeWorkingCopy(root, id, options);
    }, [this, busy, project](QVariantMap r) {
        busy();
        if (r.contains(QStringLiteral("errorMessage"))) {
            return tell(tr("The working copy could not be made"),
                        r.value(QStringLiteral("errorDetail")).toString() == QLatin1String("exists")
                            ? tr("“%1” already exists. Choose another name for the working copy.").arg(QFileInfo(project).fileName())
                            : failureOf(r));
        }
        load();   // the cover now offers Return to Production…
        emit workingCopyMade(r.value(QStringLiteral("projectRoot"), project).toString());
    }, [busy] { busy(); }, 0);
}

void HallSurface::showHistory(const QString& editionID)
{
    const QList<QVariantMap> editions = history(editionID);
    if (editions.isEmpty()) { return; }
    const QString project = projectOf(editions.first());   // one work, one project
    EditionHistoryDialog dlg(editions, titleOf(edition(editionID)), canReturn && !project.isEmpty() && canReturn(project),
                             [this](const QString& id) { readEdition(id); }, this);
    present(&dlg);
}

void HallSurface::showInformation(const QString& editionID)
{
    QHash<QString, QString> penNames;   // the tabs are the pen names now, by ID
    for (const QVariant& v : tabs_) { penNames.insert(v.toMap().value(QStringLiteral("id")).toString(), v.toMap().value(QStringLiteral("name")).toString()); }
    LiteraryInformationDialog dlg(edition(editionID), penNames, this);
    present(&dlg);
}

void HallSurface::exportWork(const QString& editionID, const QString& format)
{
    const QVariantMap e = edition(editionID);
    if (e.isEmpty()) { return; }
    if (format == QLatin1String("original")) {   // SP-263 Q8: the admitted file as it was admitted (a .scriv folder whole)
        const QString name = originalName(e);
        const QString path = chooseSavePath(tr("Export the Original"), name, tr("The original (*.%1);;All files (*)").arg(QFileInfo(name).suffix()));
        if (path.isEmpty()) { return; }
        const auto busy = progressAfterDelay(this, tr("Exporting…"));
        AsyncCall::run<QVariantMap>(this, [root = root_, editionID, path] {
            return ScriviBridge().bibliographyExportEdition(root, editionID, {{QStringLiteral("original"), true}, {QStringLiteral("destPath"), path}});
        }, [this, busy, path](QVariantMap r) {
            busy();
            exportDone(path, r.contains(QStringLiteral("errorMessage")) ? failureOf(r) : QString(), tr("The original could not be exported"));
        }, [busy] { busy(); }, 0);
        return;
    }
    const QString path = chooseSavePath(tr("Export Work"), fileSafe(titleOf(e)) + QLatin1Char('.') + exportExtension(format), exportFilter(format));
    if (path.isEmpty()) { return; }
    const auto busy = progressAfterDelay(this, tr("Exporting…"));
    exportDocument(this, {format, path, true, [root = root_, editionID](const QVariantMap& options) {
        return ScriviBridge().bibliographyExportEdition(root, editionID, options);
    }}, [this, busy, path](const QString& error) { busy(); exportDone(path, error, tr("The work could not be exported")); });
}

void HallSurface::exportBibliography(const QString& penNameID, const QString& penName, const QString& format)
{
    const QString name = penName.isEmpty() ? tr("Bibliography") : tr("Bibliography — %1").arg(penName);
    const QString path = chooseSavePath(tr("Export Bibliography"), fileSafe(name) + QLatin1Char('.') + exportExtension(format), exportFilter(format));
    if (path.isEmpty()) { return; }
    const auto busy = progressAfterDelay(this, tr("Exporting…"));
    exportDocument(this, {format, path, true, [root = root_, penNameID](const QVariantMap& base) {
        QVariantMap options = base;
        if (!penNameID.isEmpty()) { options.insert(QStringLiteral("penNameID"), penNameID); }
        return ScriviBridge().bibliographyExport(root, options);
    }}, [this, busy, path](const QString& error) { busy(); exportDone(path, error, tr("The bibliography could not be exported")); });
}

void HallSurface::exportDone(const QString& path, const QString& error, const QString& failure)
{
    if (!error.isEmpty()) { tell(failure, error); }
    emit exported(path, error);
}
