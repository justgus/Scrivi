#include "MosaicSurface.hpp"

#include "FlowLayout.hpp"
#include "GlyphIcon.hpp"
#include "Inscription.hpp"
#include "KeepSurface.hpp"
#include "ObjectKindScope.hpp"
#include "ScriviBridge.hpp"
#include "Spyglass.hpp"

#include <QAccessible>
#include <QAccessibleWidget>
#include <QApplication>
#include <QComboBox>
#include <QContextMenuEvent>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QLocale>
#include <QMenu>
#include <QMessageBox>
#include <QMouseEvent>
#include <QNativeGestureEvent>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPointer>
#include <QPushButton>
#include <QRegularExpression>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWindow>

#include <algorithm>
#include <cmath>

using Tile = MosaicModel::Tile;
using Link = MosaicModel::Link;
using Camera = TrunkSurface::Camera;
using Detail = TrunkSurface::Detail;

namespace {

constexpr int kMenuWidth = 180, kPanelWidth = 300, kBar = 72, kCameraSaveMs = 500;   // clear of the destination menu, as the search
constexpr double kStep = 80, kWheelNotch = 60;

bool is(const Tile& t, const char* kind) { return t.kind == QLatin1String(kind); }

// As the Inspector's cards: `inkwyn.<kind>`, else `inkwyn.<subdir>`, from the core's kinds and never a list of them here.
QIcon kindGlyph(const QString& kind)
{
    static QHash<QString, QIcon> known;
    if (const auto it = known.constFind(kind); it != known.cend()) { return *it; }
    ScriviBridge b;
    QStringList names{QStringLiteral("inkwyn.") + kind};
    for (const auto& k : ObjectKindScope::kinds(&b)) { if (k.kind == kind) { names.append(QStringLiteral("inkwyn.") + k.subdir); } }
    const auto n = std::ranges::find_if(names, GlyphIcon::exists);
    return *known.insert(kind, n == names.end() ? QIcon() : GlyphIcon::icon(*n));
}

// Where the line from `r`'s centre to `other`'s leaves `r`.
QPointF edgeOf(const QRectF& r, const QRectF& other)
{
    const QPointF d = other.center() - r.center();
    if (d.isNull()) { return r.center(); }
    const double k = std::min({d.x() == 0 ? HUGE_VAL : r.width() / 2 / std::abs(d.x()), d.y() == 0 ? HUGE_VAL : r.height() / 2 / std::abs(d.y()), 1.0});
    return r.center() + d * k;
}

void arrow(QPainterPath& p, const QPointF& tip, const QPointF& from)
{
    const double turn = std::atan2(tip.y() - from.y(), tip.x() - from.x());
    for (const double side : {-0.5, 0.5}) {
        p.moveTo(tip);
        p.lineTo(tip - 11 * QPointF(std::cos(turn + side), std::sin(turn + side)));
    }
}

// ---- AT-SPI: each tile and connection a child of the surface, after them its bars -------------------------------------------------

QStringList itemsOf(const MosaicSurface* s, const MosaicModel* m)
{
    QStringList out;
    for (const MosaicSurface::Placed& p : s->placed()) { out.append(p.id); }
    if (m->mosaic()) { for (const Link& l : m->mosaic()->links) { out.append(l.id); } }
    return out;
}

class ItemAccessible : public QAccessibleInterface, public QAccessibleActionInterface
{
public:
    ItemAccessible(MosaicSurface* s, const MosaicModel* m, QString id) : surface_(s), model_(m), id_(std::move(id)) {}
    bool isValid() const override { return surface_ && model_ && itemsOf(surface_, model_).contains(id_); }
    QObject* object() const override { return nullptr; }
    QWindow* window() const override { return surface_ ? surface_->window()->windowHandle() : nullptr; }
    QAccessibleInterface* parent() const override { return QAccessible::queryAccessibleInterface(surface_.data()); }
    QAccessibleInterface* child(int) const override { return nullptr; }
    QAccessibleInterface* childAt(int, int) const override { return nullptr; }
    int childCount() const override { return 0; }
    int indexOfChild(const QAccessibleInterface*) const override { return -1; }
    QString text(QAccessible::Text t) const override
    {
        return !isValid() ? QString() : t == QAccessible::Name ? surface_->nameOf(id_) : t == QAccessible::Description ? surface_->stateOf(id_) : QString();
    }
    void setText(QAccessible::Text, const QString&) override {}
    QRect rect() const override
    {
        if (!isValid()) { return {}; }
        const QRect r = surface_->rectOf(id_).toAlignedRect();
        return {surface_->mapToGlobal(r.topLeft()), r.size()};
    }
    QAccessible::Role role() const override { return QAccessible::Button; }
    QAccessible::State state() const override
    {
        QAccessible::State s;
        s.focusable = s.selectable = true;
        s.selected = surface_ && surface_->selection().contains(id_);
        s.focused = surface_ && surface_->hasFocus() && surface_->current() == id_;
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
        if (name == showMenuAction()) { surface_->showMenuFor(id_, rect().center()); return; }
        if (model_->tile(id_) == nullptr) { surface_->open(id_); } else { surface_->select({id_}); }
    }
    QStringList keyBindingsForAction(const QString&) const override { return {}; }
    [[nodiscard]] QString id() const { return id_; }

private:
    QPointer<MosaicSurface>     surface_;
    QPointer<const MosaicModel> model_;
    QString                     id_;
};

class SurfaceAccessible : public QAccessibleWidget
{
public:
    SurfaceAccessible(MosaicSurface* s, const MosaicModel* m) : QAccessibleWidget(s, QAccessible::Client), model_(m) {}
    ~SurfaceAccessible() override { for (const QAccessible::Id id : std::as_const(children_)) { QAccessible::deleteAccessibleInterface(id); } }
    [[nodiscard]] MosaicSurface* surface() const { return static_cast<MosaicSurface*>(widget()); }
    [[nodiscard]] QStringList items() const { return model_ ? itemsOf(surface(), model_) : QStringList(); }
    int childCount() const override { return int(items().size()) + QAccessibleWidget::childCount(); }
    QAccessibleInterface* child(int i) const override
    {
        const QStringList ids = items();
        return i < 0 ? nullptr : i < ids.size() ? item(ids.at(i)) : QAccessibleWidget::child(i - int(ids.size()));
    }
    int indexOfChild(const QAccessibleInterface* c) const override
    {
        const QStringList ids = items();
        if (const auto* o = dynamic_cast<const ItemAccessible*>(c)) { return int(ids.indexOf(o->id())); }
        const int i = QAccessibleWidget::indexOfChild(c);
        return i < 0 ? i : i + int(ids.size());
    }
    QAccessibleInterface* childAt(int x, int y) const override
    {
        if (QAccessibleInterface* w = QAccessibleWidget::childAt(x, y)) { return w; }
        const QPointF p = surface()->mapFromGlobal(QPoint(x, y));
        const QString link = surface()->linkAt(p), id = link.isEmpty() ? surface()->tileAt(p) : link;
        return id.isEmpty() ? nullptr : item(id);
    }
    QAccessibleInterface* focusChild() const override
    {
        if (!surface()->hasFocus()) { return QAccessibleWidget::focusChild(); }
        return surface()->current().isEmpty() ? nullptr : item(surface()->current());
    }

private:
    QAccessibleInterface* item(const QString& id) const
    {
        if (!children_.contains(id)) { children_.insert(id, QAccessible::registerAccessibleInterface(new ItemAccessible(surface(), model_, id))); }
        return QAccessible::accessibleInterface(children_.value(id));
    }
    QPointer<const MosaicModel> model_;
    mutable QHash<QString, QAccessible::Id> children_;
};

QAccessibleInterface* factory(const QString& className, QObject* object)
{
    if (className != QLatin1String("MosaicSurface") || object == nullptr || !object->isWidgetType()) { return nullptr; }
    return new SurfaceAccessible(static_cast<MosaicSurface*>(object), object->property("mosaics").value<MosaicModel*>());
}

} // namespace

MosaicSurface::MosaicSurface(MosaicModel* model, int top, QWidget* parent)
    : QWidget(parent), model_(model), top_(top), ground_(new TrunkGroundLayer(model->keep(), this))
{
    static const bool installed = [] { QAccessible::installFactory(factory); return true; }();
    (void)installed;
    setProperty("mosaics", QVariant::fromValue(model));
    setFocusPolicy(Qt::StrongFocus);
    cameraSave_.setSingleShot(true);
    cameraSave_.setInterval(kCameraSaveMs);
    connect(&cameraSave_, &QTimer::timeout, this, &MosaicSurface::saveCamera);
    buildBars();
    buildStates();
    connect(model_, &MosaicModel::changed, this, &MosaicSurface::modelChanged);
    lookingSoon_.setSingleShot(true);
    lookingSoon_.setInterval(400);   // a look that is over at once says nothing
    connect(&lookingSoon_, &QTimer::timeout, this, &MosaicSurface::placeOverlays);
    connect(qApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState s) {
        if (s == Qt::ApplicationActive && isVisible()) { model_->lookAgain(); }   // the works may have moved on meanwhile (SP-310 Q3)
    });
    connect(model_->keep(), &KeepModel::changed, this, [this] { place(); ground_->refresh(); update(); });   // a work's card, a setting
    modelChanged();
}

// ---- The bars ---------------------------------------------------------------------------------------------------------------------

namespace {
QFrame* overlay(QWidget* on, const char* name)
{
    auto* w = new QFrame(on);
    w->setObjectName(QString::fromLatin1(name));
    w->setAutoFillBackground(true);
    w->setFrameShape(QFrame::StyledPanel);
    w->setAttribute(Qt::WA_NoMousePropagation);   // a click or a wheel on it is not the surface's
    return w;
}

// A row of buttons that wraps where it must, in an overlay with a margin.
QWidget* flowIn(QFrame* w)
{
    auto* rows = new QVBoxLayout(w);
    rows->setContentsMargins(8, 6, 8, 6);
    auto* flow = new QWidget(w);
    new FlowLayout(flow);
    rows->addWidget(flow);
    return flow;
}

int oneRow(const QWidget* flow)
{
    int w = 0;
    for (int i = 0; i < flow->layout()->count(); ++i) { w += flow->layout()->itemAt(i)->sizeHint().width() + 6; }
    return w + 18;
}
} // namespace

void MosaicSurface::buildBars()
{
    const auto button = [](QWidget* on, const QString& text) {
        auto* b = new QToolButton(on);
        b->setText(text);
        b->setFocusPolicy(Qt::StrongFocus);
        on->layout()->addWidget(b);
        return b;
    };
    auto* bar = overlay(this, "mosaicBar");
    bar_ = bar;
    QWidget* row = flowIn(bar);
    connect(button(row, tr("Add Note")), &QToolButton::clicked, this, &MosaicSurface::addNote);
    connect(button(row, tr("Add World Object…")), &QToolButton::clicked, this, &MosaicSurface::addObject);
    undo_ = button(row, tr("Undo"));
    connect(undo_, &QToolButton::clicked, model_, &MosaicModel::undo);
    redo_ = button(row, tr("Redo"));
    connect(redo_, &QToolButton::clicked, model_, &MosaicModel::redo);
    statesButton_ = button(row, tr("Earlier States…"));
    statesButton_->setCheckable(true);
    connect(statesButton_, &QToolButton::toggled, this, &MosaicSurface::showStates);
    free_ = button(row, tr("Free"));
    inOrder_ = button(row, tr("In Order"));
    for (QToolButton* b : {free_, inOrder_}) {
        b->setCheckable(true);
        connect(b, &QToolButton::toggled, this, [this, b](bool on) {   // not `clicked`: AT-SPI's toggle never clicks
            const bool order = b == inOrder_;
            if (on && order != ordered_) { setInOrder(order); }
            if (!on && order == ordered_) { b->setChecked(true); }   // one of the two always is
        });
    }
    severalButton_ = button(row, tr("Select Several"));
    severalButton_->setCheckable(true);
    connect(severalButton_, &QToolButton::toggled, this, [this](bool on) {
        several_ = on;
        if (!on && selection_.size() > 1) { select({}); }
    });
    QToolButton* more = button(row, tr("More"));
    more->setPopupMode(QToolButton::InstantPopup);
    auto* menu = new QMenu(more);
    more->setMenu(menu);
    menu->addAction(tr("Fit All"), this, &MosaicSurface::fitAll);
    menu->addAction(tr("Actual Size"), this, &MosaicSurface::actualSize);
    menu->addSeparator();
    menu->addAction(tr("Rename…"), this, &MosaicSurface::askRename);
    menu->addAction(tr("Delete…"), this, &MosaicSurface::askDelete);

    auto* foot = overlay(this, "mosaicSelection");
    foot_ = foot;
    row = flowIn(foot);
    count_ = new QLabel(row);
    row->layout()->addWidget(count_);
    connect_ = button(row, tr("Connect"));
    connect_->setToolTip(tr("Select two tiles to connect them"));
    connect(connect_, &QToolButton::clicked, this, &MosaicSurface::connectSelection);
    toOrder_ = button(row, tr("Add to the Order"));
    connect(toOrder_, &QToolButton::clicked, this, &MosaicSurface::addSelectionToOrder);
    follow_ = button(row, tr("Follow Its Work"));
    connect(follow_, &QToolButton::clicked, this, [this] {
        const QStringList off = passagesOf(chosen(), false);
        model_->follow(off.isEmpty() ? chosen() : off, !off.isEmpty());
    });
    const auto forOne = [this](void (MosaicSurface::*what)(const QString&)) { return [this, what] { if (selection_.size() == 1) { (this->*what)(*selection_.cbegin()); } }; };
    review_ = button(row, tr("Review…"));
    connect(review_, &QToolButton::clicked, this, forOne(&MosaicSurface::review));
    annotate_ = button(row, tr("Tags and To Dos…"));
    connect(annotate_, &QToolButton::clicked, this, forOne(&MosaicSurface::annotate));
    lookAt_ = button(row, tr("Look"));
    connect(lookAt_, &QToolButton::clicked, this, forOne(&MosaicSurface::lookAtObject));
    connect(button(row, tr("Remove")), &QToolButton::clicked, this, &MosaicSurface::removeSelection);
    foot_->hide();

    begin_ = new Inscription(tr("Begin a Story"), Inscription::Place::Trunk, this);
    begin_->setObjectName(QStringLiteral("mosaicBegin"));
    connect(begin_, &Inscription::clicked, this, &MosaicSurface::beginRequested);

    looking_ = new QLabel(tr("Looking for newer words…"), this);
    looking_->setObjectName(QStringLiteral("mosaicLooking"));
    looking_->setAutoFillBackground(true);
    looking_->setFrameShape(QFrame::StyledPanel);
    looking_->setMargin(5);
    looking_->hide();

    auto* note = overlay(this, "mosaicNote");
    note_ = note;
    auto* rows = new QVBoxLayout(note);
    rows->setContentsMargins(4, 4, 4, 4);
    words_ = new QPlainTextEdit(note);
    words_->setObjectName(QStringLiteral("mosaicNoteText"));
    words_->setAccessibleName(tr("Note"));
    words_->setTabChangesFocus(true);
    words_->setFrameShape(QFrame::NoFrame);
    words_->installEventFilter(this);
    connect(words_, &QPlainTextEdit::textChanged, this, [this] { model_->type(words_->toPlainText()); });
    auto* done = new QPushButton(tr("Done"), note);
    done->setAutoDefault(false);
    connect(done, &QPushButton::clicked, model_, &MosaicModel::endNote);
    rows->addWidget(words_, 1);
    rows->addWidget(done, 0, Qt::AlignRight);
    note_->hide();
}

void MosaicSurface::placeOverlays()
{
    footRoom_ = Inscription::footRoom(true);
    const int room = std::max(200, width() - kMenuWidth - 16);
    const auto size = [](QWidget* w, int most) {
        const int wide = std::min(most, oneRow(w->layout()->itemAt(0)->widget()));
        w->layout()->invalidate();
        w->layout()->activate();
        return QSize(wide, w->layout()->totalHeightForWidth(wide));
    };
    const QSize bar = size(bar_, room);
    bar_->setGeometry(QRect(QPoint(std::max(kMenuWidth, (width() - bar.width()) / 2), top_), bar));
    const int below = bar_->geometry().bottom() + 6;
    panel_->setGeometry(width() - kPanelWidth, below, kPanelWidth, std::max(1, height() - below));
    const QSize foot = size(foot_, std::max(200, int(view().width()) - 16));
    begin_->stand(QRect(0, 0, int(view().right()), height()));
    foot_->setGeometry(QRect(QPoint(int(view().center().x()) - foot.width() / 2, begin_->words().top() - foot.height() - 4), foot));
    looking_->setVisible(model_->isLooking() && !lookingSoon_.isActive());
    looking_->adjustSize();
    const auto clear = [this](const QWidget* w) { return w->isHidden() || w->x() > looking_->width() + 18; };
    looking_->move(12, (!clear(foot_) ? foot_->y() - 6 : !clear(begin_) ? begin_->words().top() - 6 : height() - 12) - looking_->height());
    if (!note_->isHidden()) {
        const QRectF r = rectOf(model_->editingNote());
        const QSize s = QSizeF(std::max(r.width(), 240.0), std::max(r.height(), 170.0)).toSize();
        const int x = int(r.center().x()) - s.width() / 2, y = int(r.center().y()) - s.height() / 2;
        note_->setGeometry(std::clamp(x, 0, std::max(0, int(view().right()) - s.width())), std::clamp(y, below, std::max(below, height() - s.height())), s.width(), s.height());
        note_->raise();
    }
    emit footChanged();
}

QList<QRect> MosaicSurface::atFoot() const
{
    QList<QRect> out{begin_->words()};
    for (const QWidget* w : {static_cast<const QWidget*>(foot_), static_cast<const QWidget*>(looking_)}) { if (!w->isHidden()) { out.append(w->geometry()); } }
    return out;
}

QRectF MosaicSurface::view() const
{
    const double top = bar_->geometry().bottom() + 6, right = panel_->isHidden() ? 0 : kPanelWidth;
    return {0, top, std::max(1.0, width() - right), std::max(1.0, height() - top - footRoom_)};
}

// ---- What the model holds, laid out --------------------------------------------------------------------------------------------------

void MosaicSurface::modelChanged()
{
    const QString id = model_->openID();
    if (id != shown_) {
        if (cameraSave_.isActive()) { saveCamera(); }
        stop();
        shown_ = id;
        const MosaicModel::Kept k = MosaicModel::kept(id);
        ordered_ = k.ordered;
        const std::optional<Camera> c = ordered_ ? k.inOrder : k.free;
        looked_ = c.has_value();
        camera_ = c.value_or(Camera{});
        selection_.clear();
        current_.clear();
        statesOf_.clear();
        states_->clear();
        severalButton_->setChecked(false);
        if (!panel_->isHidden()) { showStates(false); }
    }
    if (const QString name = model_->openName(); !name.isEmpty() && name != accessibleName()) { setAccessibleName(name); }   // known only once it is read; and after Rename
    if (!model_->isLooking()) { lookingSoon_.stop(); } else if (looking_->isHidden() && !lookingSoon_.isActive()) { lookingSoon_.start(); }
    place();
    if (!looked_) { firstLook(); }
    const QString note = model_->editingNote();
    if (note.isEmpty() && !note_->isHidden()) {
        const bool had = note_->isAncestorOf(QApplication::focusWidget());
        note_->hide();
        if (had) { setFocus(); }
    } else if (!note.isEmpty() && note_->isHidden()) {
        words_->setPlainText(model_->tile(note)->text);
        words_->moveCursor(QTextCursor::End);
        note_->show();
        placeOverlays();   // over its tile
        words_->setFocus();
    }
    if (model_->mosaic()) {
        QStringList holding;
        for (const Tile& t : model_->mosaic()->tiles) { holding.append(t.id); }
        ground_->show(id, holding);
    }
    const QString u = model_->undoTitle(), r = model_->redoTitle();
    undo_->setEnabled(!u.isEmpty());
    undo_->setToolTip(u.isEmpty() ? tr("Undo") : tr("Undo %1").arg(u));
    redo_->setEnabled(!r.isEmpty());
    redo_->setToolTip(r.isEmpty() ? tr("Redo") : tr("Redo %1").arg(r));
    begin_->setReason(model_->whyNotBegin());
    placeOverlays();   // what stands on it moves with the reason
    if (!panel_->isHidden()) { readStates(); }
    update();
}

QList<MosaicSurface::Part> MosaicSurface::parts() const
{
    QList<Part> out;
    if (!model_->mosaic()) { return out; }
    const qreal dpr = devicePixelRatioF();
    for (const Placed& p : placed_) {
        const QRectF r = rectOf(p.id), all = r.adjusted(-4, -4, 4, 4);   // the edge of a chosen one
        if (!all.intersects(rect())) { continue; }
        Part part{QPixmap((all.size() * dpr).toSize().expandedTo({1, 1})), all.topLeft(), (r.center() - QRectF(rect()).center()) * 0.35};
        part.drawn.setDevicePixelRatio(dpr);
        part.drawn.fill(Qt::transparent);
        QPainter g(&part.drawn);
        g.setRenderHint(QPainter::Antialiasing);
        paintTile(g, model_->mosaic()->tiles.at(p.tile), p, r.translated(-all.topLeft()));
        out.append(part);
    }
    return out;
}

QList<MosaicSurface::Piece> MosaicSurface::pieces() const
{
    QList<Piece> out;
    if (!model_->mosaic()) { return out; }
    const QPointF middle = QRectF(rect()).center();
    for (const QString& id : model_->mosaic()->order) {
        const Tile* t = model_->tile(id);
        if (t == nullptr || is(*t, "note")) { continue; }   // a note's scene is empty: it builds nothing
        const QPointF at = middle + (rectOf(id).center() - middle) * 1.35;
        out.append({{std::clamp(at.x(), width() * 0.06, width() * 0.94), std::clamp(at.y(), height() * 0.06, height() * 0.94)}, is(*t, "work") ? double(model_->keep()->card(model_->workOf(*t).id).summary.value("wordCount").toLongLong()) * 6   // a word is about 6 bytes
                                                                                                           : double(t->text.toUtf8().size())});
    }
    return out;
}

double MosaicSurface::orderWidth() const { return std::clamp(double(width()), 480.0, TrunkSurface::kRowWidth); }

// In Order: the ordered ones in rows, the rest in rows below them. Neither arrangement moves the other.
void MosaicSurface::place()
{
    placed_.clear();
    if (const auto& m = model_->mosaic()) {
        QHash<QString, int> number;
        for (int i = 0; i < m->order.size(); ++i) { number.insert(m->order.at(i), i + 1); }
        for (qsizetype i = 0; i < m->tiles.size(); ++i) {
            const Tile& t = m->tiles.at(i);
            placed_.append({t.id, QRectF(t.at, model_->sizeOf(t)), number.value(t.id), i});
        }
        if (ordered_) {
            std::ranges::stable_sort(placed_, {}, [](const Placed& p) { return p.number == 0 ? INT_MAX : p.number; });
            double x = 0, y = 0, row = 0, bottom = 0;
            for (qsizetype i = 0; i < placed_.size(); ++i) {
                Placed& p = placed_[i];
                if (i > 0 && p.number == 0 && placed_.at(i - 1).number != 0) { x = 0; y = bottom + 120; row = 0; }
                if (x > 0 && x + p.frame.width() > orderWidth()) { x = 0; y += row + MosaicModel::kOrderGap; row = 0; }
                p.frame.moveTo(x, y);
                x += p.frame.width() + MosaicModel::kOrderGap;
                row = std::max(row, p.frame.height());
                bottom = std::max(bottom, p.frame.bottom());
            }
        }
    }
    selection_.removeIf([this](const QString& id) { return model_->tile(id) == nullptr; });
    if (!current_.isEmpty() && model_->tile(current_) == nullptr) { current_.clear(); }
    free_->setChecked(!ordered_);
    inOrder_->setChecked(ordered_);
    count_->setText(selection_.size() == 1 ? tr("1 selected") : tr("%1 selected").arg(selection_.size()));
    connect_->setEnabled(selection_.size() == 2);
    toOrder_->setEnabled(std::ranges::any_of(placed_, [this](const Placed& p) {
        return selection_.contains(p.id) && p.number == 0 && !is(model_->mosaic()->tiles.at(p.tile), "object");
    }));
    const QStringList some = chosen(), off = passagesOf(some, false);
    follow_->setVisible(!off.isEmpty() || !passagesOf(some, true).isEmpty());
    follow_->setText(off.isEmpty() ? tr("Stop Following") : tr("Follow Its Work"));
    const Tile* one = some.size() == 1 ? model_->tile(some.first()) : nullptr;
    review_->setVisible(one != nullptr && !model_->newer(*one).isEmpty());
    annotate_->setVisible(one != nullptr && (is(*one, "passage") || is(*one, "note")));
    lookAt_->setVisible(one != nullptr && is(*one, "object"));
    const bool had = foot_->isAncestorOf(QApplication::focusWidget());
    foot_->setVisible(!selection_.isEmpty() && model_->editingNote().isEmpty());
    if (had && foot_->isHidden()) { setFocus(); }
    placeOverlays();
}

QRectF MosaicSurface::rectOf(const QString& id) const
{
    if (const auto p = std::ranges::find(placed_, id, &Placed::id); p != placed_.end()) {
        return onScreen(p->frame).translated(moving_.contains(id) ? now_ - pressAt_ : QPointF());
    }
    if (!model_->mosaic()) { return {}; }
    const auto l = std::ranges::find(model_->mosaic()->links, id, &Link::id);
    if (l == model_->mosaic()->links.end()) { return {}; }
    const QFontMetricsF fm(font());
    const QSizeF s = l->name.isEmpty() ? QSizeF(20, 20) : QSizeF(std::min(160.0, fm.horizontalAdvance(l->name)) + 14, fm.height() + 8);
    const QPointF at = (rectOf(l->from).center() + rectOf(l->to).center()) / 2;
    return {at - QPointF(s.width(), s.height()) / 2, s};
}

QString MosaicSurface::tileAt(const QPointF& p) const
{
    for (auto it = placed_.crbegin(); it != placed_.crend(); ++it) { if (onScreen(it->frame).contains(p)) { return it->id; } }
    return {};
}

QString MosaicSurface::linkAt(const QPointF& p) const
{
    if (!model_->mosaic()) { return {}; }
    for (const Link& l : model_->mosaic()->links) { if (rectOf(l.id).adjusted(-6, -6, 6, 6).contains(p)) { return l.id; } }
    return {};
}

QRectF MosaicSurface::handle() const
{
    if (selection_.size() != 1 || doing_ == Doing::Moving) { return {}; }
    const QRectF r = rectOf(*selection_.cbegin());
    return {r.right() - 7, r.center().y() - 7, 14, 14};
}

bool MosaicSurface::available(const Tile& t) const
{
    const KeepModel* k = model_->keep();
    const QString id = model_->workOf(t).id;
    return !id.isEmpty() && k->card(id).state != KeepModel::CardState::Unavailable;
}

QString MosaicSurface::nameOf(const QString& id) const
{
    if (const Tile* t = model_->tile(id)) {
        if (is(*t, "note")) { return tr("Your note: %1").arg(t->text.isEmpty() ? tr("empty") : t->text.left(500)); }
        if (is(*t, "work")) {
            const KeepModel::Work w = model_->workOf(*t);
            return tr("The work %1").arg(available(*t) ? TrunkSurface::called(TrunkSurface::titleOf(*model_->keep(), w.id), model_->keep()->folderOf(w)) : t->title);
        }
        return is(*t, "passage") ? TrunkSurface::passageName(t->card) : tr("The %1 %2").arg(t->objectKind, model_->objectName(*t));
    }
    if (!model_->mosaic()) { return {}; }
    const auto l = std::ranges::find(model_->mosaic()->links, id, &Link::id);
    if (l == model_->mosaic()->links.end()) { return {}; }
    const QString a = nameOf(l->from).left(120), b = nameOf(l->to).left(120);
    return l->name.isEmpty() ? tr("Connection between %1 and %2").arg(a, b) : tr("Connection, %1, between %2 and %3").arg(l->name, a, b);
}

QString MosaicSurface::stateOf(const QString& id) const
{
    QStringList s;
    if (const auto p = std::ranges::find(placed_, id, &Placed::id); p != placed_.end() && p->number > 0) { s.append(tr("Number %1 in the order").arg(p->number)); }
    if (const Tile* t = model_->tile(id)) {
        if (model_->objectAway(*t) || (is(*t, "work") && !available(*t))) { s.append(tr("Not available")); }
        if (t->follows) { s.append(model_->mark(*t)); }
        if (!t->tags.isEmpty()) { s.append(tr("Tags: %1").arg(t->tags.join(QStringLiteral(", ")))); }
        if (!t->todo.isEmpty()) { s.append(MosaicModel::todoSays(*t)); }
    }
    if (model_->mosaic()) {
        const auto l = std::ranges::find(model_->mosaic()->links, id, &Link::id);
        if (l != model_->mosaic()->links.end() && !l->note.isEmpty()) { s.append(l->note); }
    }
    return s.join(QStringLiteral(", "));
}

// At a tile's foot, in one row or two: its tags and To Dos, and what it says of its work. Its words end above it (SP-310 Q8).
MosaicSurface::Foot MosaicSurface::footOf(const Tile& t, const QSizeF& size) const
{
    Foot f;
    f.markSays = model_->mark(t);
    f.newer = !model_->newer(t).isEmpty();
    QString tags = t.tags.join(QStringLiteral(", "));
    const QString todo = MosaicModel::todoSays(t);
    if (f.markSays.isEmpty() && tags.isEmpty() && todo.isEmpty()) { return f; }
    QFont small = font();
    small.setPixelSize(11);
    QFont strong = small;
    strong.setBold(f.newer);
    const QFontMetricsF fm(small), bold(strong);
    constexpr double pad = 7, gap = 4;
    const double room = size.width() - 12, high = fm.height() + 5, mark = f.markSays.isEmpty() ? 0 : std::min(room, bold.horizontalAdvance(f.markSays) + 2 * pad + 1);
    const auto both = [&] { return QStringList{tags, todo}.filter(QRegularExpression(QStringLiteral("."))).join(QStringLiteral(" · ")); };
    double notes = both().isEmpty() ? 0 : fm.horizontalAdvance(both()) + 2 * pad + 1;
    const bool two = mark > 0 && notes > 0 && mark + gap + (tags.isEmpty() ? notes : std::min(notes, fm.horizontalAdvance(todo) + 80)) > room;
    if (const double most = two || mark == 0 ? room : room - mark - gap; notes > most) {   // the tags give way, never what is to do
        tags = fm.elidedText(tags, Qt::ElideRight, most - 2 * pad - 1 - (todo.isEmpty() ? 0 : fm.horizontalAdvance(QStringLiteral(" · ") + todo)));
        notes = most;
    }
    const double y = size.height() - 6 - high;
    f.notesSay = both();
    f.markSays = bold.elidedText(f.markSays, Qt::ElideRight, room - 2 * pad);
    if (notes > 0) { f.notes = QRectF(6, y, notes, high); }
    if (mark > 0) { f.mark = QRectF(size.width() - 6 - mark, two ? y - gap - high : y, mark, high); }
    f.height = high + (two ? high + gap : 0) + 2;
    return f;
}

QRectF MosaicSurface::newerMark(const QString& id) const
{
    const Tile* t = model_->tile(id);
    const auto p = std::ranges::find(placed_, id, &Placed::id);
    if (t == nullptr || p == placed_.end() || model_->newer(*t).isEmpty()) { return {}; }
    const QRectF r = rectOf(id), m = footOf(*t, p->frame.size()).mark;
    return TrunkSurface::detailAt(r.width() * 1.1) == Detail::Mark ? QRectF() : QRectF(r.topLeft() + m.topLeft() * camera_.zoom, m.size() * camera_.zoom);
}

// ---- Choosing ----------------------------------------------------------------------------------------------------------------------

void MosaicSurface::select(const QSet<QString>& ids)
{
    selection_ = ids;
    if (ids.size() == 1) { current_ = *ids.cbegin(); }
    place();
    update();
    announceFocus();
}

QStringList MosaicSurface::chosen() const
{
    QStringList out;
    if (model_->mosaic()) { for (const Tile& t : model_->mosaic()->tiles) { if (selection_.contains(t.id)) { out.append(t.id); } } }
    return out;
}

// The nearest tile that way: along it first, across it counting double.
void MosaicSurface::step(int key, Qt::KeyboardModifiers m)
{
    if (placed_.isEmpty()) { return; }
    const auto from = std::ranges::find(placed_, current_, &Placed::id);
    QString to;
    if (from == placed_.end()) {
        to = placed_.first().id;
    } else {
        const bool across = key == Qt::Key_Left || key == Qt::Key_Right;
        const double way = key == Qt::Key_Right || key == Qt::Key_Down ? 1 : -1;
        double least = HUGE_VAL;
        for (const Placed& p : std::as_const(placed_)) {
            const QPointF d = p.frame.center() - from->frame.center();
            const double along = way * (across ? d.x() : d.y()), off = std::abs(across ? d.y() : d.x());
            if (along > 0 && along + 2 * off < least) { least = along + 2 * off; to = p.id; }
        }
        if (to.isEmpty()) { return; }
    }
    current_ = to;
    if (m & Qt::ShiftModifier) { select(QSet<QString>(selection_) << to); }
    else if (!several_ && !(m & Qt::ControlModifier)) { select({to}); }
    intoView(to);
    update();
    announceFocus();
}

void MosaicSurface::intoView(const QString& id)
{
    const QRectF r = rectOf(id).adjusted(-16, -16, 16, 16);
    const QRectF v = view().adjusted(0, 0, 0, -kBar);
    const auto shift = [](double lo, double hi, double from, double to) {
        if (hi - lo > to - from) { return (from + to - lo - hi) / 2; }   // larger than the view: its middle
        return lo < from ? from - lo : hi > to ? to - hi : 0.0;
    };
    const QPointF by(shift(r.left(), r.right(), v.left(), v.right()), shift(r.top(), r.bottom(), v.top(), v.bottom()));
    if (!by.isNull()) { setCamera({camera_.zoom, camera_.x - by.x() / camera_.zoom, camera_.y - by.y() / camera_.zoom}); }
}

void MosaicSurface::announceFocus()
{
    if (!hasFocus() || current_.isEmpty()) { return; }
    if (QAccessibleInterface* me = QAccessible::queryAccessibleInterface(this)) {
        if (QAccessibleInterface* child = me->focusChild()) {
            QAccessibleEvent ev(child, QAccessible::Focus);
            QAccessible::updateAccessibility(&ev);
        }
    }
}

// ---- The camera: a logical point p is drawn at p × zoom + origin --------------------------------------------------------------------

QPointF MosaicSurface::origin() const { return view().center() - QPointF(camera_.x, camera_.y) * camera_.zoom; }
QRectF MosaicSurface::onScreen(const QRectF& r) const { return {origin() + r.topLeft() * camera_.zoom, r.size() * camera_.zoom}; }

void MosaicSurface::setCamera(Camera c)
{
    c.zoom = std::clamp(c.zoom, TrunkSurface::kMinZoom, TrunkSurface::kMaxZoom);
    camera_ = c;
    looked_ = true;
    cameraSave_.start();
    if (!note_->isHidden()) { placeOverlays(); }
    update();
}

void MosaicSurface::saveCamera()
{
    cameraSave_.stop();
    if (shown_.isEmpty() || !looked_) { return; }
    MosaicModel::Kept k = MosaicModel::kept(shown_);
    k.ordered = ordered_;
    (ordered_ ? k.inOrder : k.free) = camera_;
    MosaicModel::keep(shown_, k);
}

void MosaicSurface::zoomBy(double factor, std::optional<QPointF> about)
{
    const QPointF centre = view().center(), from = about.value_or(centre) - centre;
    const double z = std::clamp(camera_.zoom * factor, TrunkSurface::kMinZoom, TrunkSurface::kMaxZoom);
    const QPointF at = QPointF(camera_.x, camera_.y) + from / camera_.zoom - from / z;
    setCamera({z, at.x(), at.y()});
}

void MosaicSurface::fit(const QList<QRectF>& frames, double fill, double atMost)
{
    if (frames.isEmpty()) { return; }
    QRectF box;
    for (const QRectF& f : frames) { box |= f; }
    const QRectF v = view();
    const double high = std::max(80.0, v.height() - kBar);
    const double z = std::clamp(std::min({v.width() * fill / box.width(), high * fill / box.height(), atMost}), TrunkSurface::kMinZoom, TrunkSurface::kMaxZoom);
    setCamera({z, box.center().x(), box.center().y() + (v.height() - high) / 2 / z});
}

void MosaicSurface::fitAll()
{
    QList<QRectF> all;
    for (const Placed& p : std::as_const(placed_)) { all.append(p.frame); }
    fit(all, 0.9, 1);
}

void MosaicSurface::focusSelection()
{
    QList<QRectF> some;
    for (const Placed& p : std::as_const(placed_)) { if (selection_.contains(p.id)) { some.append(p.frame); } }
    fit(some, 0.6, TrunkSurface::kMaxZoom);
}

void MosaicSurface::actualSize() { setCamera({1, camera_.x, camera_.y}); }

// The first time an arrangement is shown: everything in Free; In Order, the full width from its first row.
void MosaicSurface::firstLook()
{
    if (looked_ || !isVisible() || placed_.isEmpty()) { return; }
    fitAll();
    const double z = std::min(view().width() * 0.9 / orderWidth(), 1.0);
    if (ordered_ && z > camera_.zoom) { setCamera({z, orderWidth() / 2, (view().height() / 2 - 16) / z}); }
}

void MosaicSurface::setInOrder(bool on)
{
    if (on != ordered_) {
        saveCamera();
        ordered_ = on;
        MosaicModel::Kept k = MosaicModel::kept(shown_);
        k.ordered = on;
        MosaicModel::keep(shown_, k);
        const std::optional<Camera> c = on ? k.inOrder : k.free;
        looked_ = c.has_value();
        camera_ = c.value_or(Camera{});
    }
    place();
    firstLook();
    update();
}

// ---- Drawing -------------------------------------------------------------------------------------------------------------------------

void MosaicSurface::paintEvent(QPaintEvent*)
{
    QPainter g(this);
    g.setRenderHint(QPainter::Antialiasing);
    ground_->paint(g);
    if (!model_->mosaic() || bare_) { return; }
    if (placed_.isEmpty()) {
        QColor quiet = palette().color(QPalette::WindowText);
        quiet.setAlphaF(0.6f);
        g.setPen(quiet);
        g.drawText(view().adjusted(40, 0, -40, 0), Qt::AlignCenter | Qt::TextWordWrap,
                   tr("An empty Mosaic. Add a note here, or choose Add to Mosaic on anything in the Trunk or the Spyglass."));
        return;
    }
    paintLines(g);
    for (const bool above : {false, true}) {   // what is dragged lies above the rest
        for (const Placed& p : std::as_const(placed_)) {
            if (moving_.contains(p.id) != above) { continue; }
            const QRectF r = rectOf(p.id);
            if (r.adjusted(-4, -4, 4, 4).intersects(rect())) { paintTile(g, model_->mosaic()->tiles.at(p.tile), p, r); }
        }
    }
    pictures_.sweep();
    const QColor ink = palette().color(QPalette::WindowText), base = palette().color(QPalette::Window), accent = palette().color(QPalette::Highlight);
    for (const Link& l : model_->mosaic()->links) {   // its name, or a dot: what is clicked to change it
        const QRectF r = rectOf(l.id);
        QColor edge = ink;
        edge.setAlphaF(0.4f);
        g.setPen(QPen(edge, 1));
        g.setBrush(base);
        g.drawRoundedRect(r, r.height() / 2, r.height() / 2);
        g.setPen(ink);
        if (!l.name.isEmpty()) {
            g.setFont(font());
            g.drawText(r, Qt::AlignCenter, QFontMetricsF(font()).elidedText(l.name, Qt::ElideRight, r.width() - 14));
        } else {
            g.setBrush(ink);
            g.drawEllipse(r.center(), 3.5, 3.5);
        }
    }
    if (doing_ == Doing::Pulling) {
        g.setPen(QPen(accent, 2, Qt::SolidLine, Qt::RoundCap));
        g.drawLine(handle().center(), now_);
    }
    if (const QRectF h = handle(); !h.isNull() && note_->isHidden()) {
        g.setPen(QPen(base, 1.5));
        g.setBrush(accent);
        g.drawEllipse(h);
    }
}

// Connections: solid, an arrowhead where they point. The order's threads, In Order only: fine and dashed.
void MosaicSurface::paintLines(QPainter& g) const
{
    QColor ink = palette().color(QPalette::WindowText);
    g.setBrush(Qt::NoBrush);
    if (ordered_) {
        ink.setAlphaF(0.6f);
        g.setPen(QPen(ink, 1, Qt::CustomDashLine));
        QPen pen(ink, 1);
        pen.setDashPattern({3, 4});
        g.setPen(pen);
        for (qsizetype i = 1; i < placed_.size() && placed_.at(i).number != 0; ++i) { g.drawLine(rectOf(placed_.at(i - 1).id).center(), rectOf(placed_.at(i).id).center()); }
    }
    ink.setAlphaF(0.7f);
    g.setPen(QPen(ink, 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    for (const Link& l : model_->mosaic()->links) {
        const QRectF a = rectOf(l.from), b = rectOf(l.to);
        const QPointF start = edgeOf(a, b), end = edgeOf(b, a);
        QPainterPath p(start);
        p.lineTo(end);
        if (l.direction != QLatin1String("none")) { arrow(p, end, start); }
        if (l.direction == QLatin1String("both")) { arrow(p, start, end); }
        g.drawPath(p);
    }
}

void MosaicSurface::paintTile(QPainter& g, const Tile& t, const Placed& p, const QRectF& r) const
{
    const bool selected = selection_.contains(t.id);
    const QPalette& pal = palette();
    const double k = camera_.zoom;
    const bool near = TrunkSurface::detailAt(r.width() * 1.1) != Detail::Mark;   // a note is narrower than a card: its words show as soon
    const Foot foot = near ? footOf(t, p.frame.size()) : Foot{};
    if (is(t, "passage")) {
        pictures_.paint(g, t.id, TrunkSurface::passageLooks(t.card, r, selected, t.text.isEmpty(), font(), pal, foot.height), r.adjusted(-3, -3, 3, 3),
                        [&](QPainter& on) { TrunkSurface::paintPassage(on, t.card, r, selected, t.text.isEmpty(), font(), pal, foot.height); });
    } else if (is(t, "work") && available(t)) {
        const KeepModel::Work w = model_->workOf(t);
        const auto draw = [&](QPainter& on) { KeepSurface::paintFolio(on, *model_->keep(), w, r, k, selected, pal); };
        if (QVariantList looks = KeepSurface::folioLooks(*model_->keep(), w, k, selected, pal); looks.isEmpty()) {
            draw(g);
        } else {
            pictures_.paint(g, t.id, std::move(looks), KeepSurface::folioExtent(w, r, k), draw);
        }
        if (TrunkSurface::detailAt(r.width()) != Detail::Mark) {
            TrunkSurface::paintFoot(g, TrunkSurface::titleOf(*model_->keep(), w.id), model_->keep()->folderOf(w), r, p.frame.size(), font(), pal);
        }
    } else if (is(t, "object")) {   // a plaque, unlike a passage's paper or a note
        const bool away = model_->objectAway(t);
        g.save();
        g.translate(r.topLeft());
        g.scale(k, k);
        const QRectF all(QPointF(), p.frame.size());
        QColor tint = pal.color(QPalette::Highlight), quiet = pal.color(QPalette::Text);
        tint.setAlphaF(0.14f);
        quiet.setAlphaF(0.65f);
        g.setPen(Qt::NoPen);
        g.setBrush(pal.color(QPalette::Base));
        g.drawRoundedRect(all, all.height() / 2, all.height() / 2);
        g.setPen(selected ? QPen(pal.color(QPalette::Highlight), 2.5) : QPen(quiet, 1));
        g.setBrush(tint);
        g.drawRoundedRect(all, all.height() / 2, all.height() / 2);
        kindGlyph(t.objectKind).paint(&g, QRect(18, int(all.height()) / 2 - 13, 26, 26));
        if (near) {
            QFont name = font(), small = font();
            name.setPixelSize(13);
            name.setWeight(QFont::DemiBold);
            small.setPixelSize(11);
            const QString says = MosaicModel::kindName(t.objectKind) + (away ? u'\n' + tr("Not available") : QString());
            const double wide = all.width() - 54 - 22, h = TrunkSurface::drawText(nullptr, model_->objectName(t), name, {}, {0, 0, wide, 100}, 2);
            const double y = (all.height() - h - (away ? 2 : 1) * QFontMetricsF(small).height() - 2) / 2;
            TrunkSurface::drawText(&g, model_->objectName(t), name, pal.color(QPalette::Text), {54, y, wide, h + 1}, 2);
            TrunkSurface::drawText(&g, says, small, quiet, {54, y + h + 2, wide, 40}, 2);
        }
        g.restore();
    } else {   // a note, or a work that is not here
        const bool note = is(t, "note");
        QColor edge = pal.color(QPalette::Text);
        edge.setAlphaF(0.45f);
        g.setPen(selected ? QPen(pal.color(QPalette::Highlight), 2.5) : QPen(edge, 1));
        g.setBrush(pal.color(QPalette::Base));
        g.drawRect(r);
        if (note) {
            g.fillRect(r, QColor(255, 204, 0, 71));
            g.fillRect(QRectF(r.topLeft(), QSizeF(r.width(), 6 * k)), QColor(255, 204, 0, 178));
        }
        if (near) {
            QFont f = font();
            f.setPixelSize(13);
            f.setItalic(note && t.text.isEmpty());
            g.save();
            g.translate(r.topLeft());
            g.scale(k, k);
            const QString says = note ? (t.text.isEmpty() ? tr("Empty note") : t.text) : is(t, "work") ? tr("%1\nNot available").arg(t.title) : t.title;
            TrunkSurface::drawText(&g, says, f, pal.color(QPalette::Text), QRectF(QPointF(), p.frame.size()).adjusted(12, 14, -12, -10 - foot.height), 20);
            g.restore();
        }
    }
    if (foot.height > 0) {
        g.save();
        g.translate(r.topLeft());
        g.scale(k, k);
        QFont small = font();
        small.setPixelSize(11);
        const auto pill = [&](const QRectF& box, const QString& says, const QColor& back, const QColor& ink) {
            if (box.isNull()) { return; }
            g.setFont(small);
            g.setPen(QPen(pal.color(QPalette::Mid), 1));
            g.setBrush(back);
            g.drawRoundedRect(box, box.height() / 2, box.height() / 2);
            g.setPen(ink);
            g.drawText(box, Qt::AlignCenter, says);
        };
        pill(foot.notes, foot.notesSay, pal.color(QPalette::Window), pal.color(QPalette::WindowText));
        small.setBold(foot.newer);
        pill(foot.mark, foot.markSays, pal.color(foot.newer ? QPalette::Highlight : QPalette::Window), pal.color(foot.newer ? QPalette::HighlightedText : QPalette::WindowText));
        g.restore();
    }
    if (p.number > 0) {
        g.save();
        g.translate(r.topRight());
        g.scale(k, k);
        QFont f = font();
        f.setPixelSize(17);
        f.setBold(true);
        g.setFont(f);
        const QString n = QString::number(p.number);
        const double w = QFontMetricsF(f).horizontalAdvance(n) + 18;
        const QRectF badge(-6 - w, 6, w, 26);
        g.setPen(QPen(pal.color(QPalette::Mid), 1));
        g.setBrush(pal.color(QPalette::Window));
        g.drawRoundedRect(badge, 13, 13);
        g.setPen(pal.color(QPalette::WindowText));
        g.drawText(badge, Qt::AlignCenter, n);
        g.restore();
    }
    if (hasFocus() && t.id == current_ && !selected) {   // Ctrl with the arrows: where the keys are
        g.setPen(QPen(pal.color(QPalette::Highlight), 1, Qt::DotLine));
        g.setBrush(Qt::NoBrush);
        g.drawRect(r.adjusted(-3, -3, 3, 3));
    }
}

// ---- The mouse -------------------------------------------------------------------------------------------------------------------------

void MosaicSurface::mousePressEvent(QMouseEvent* e)
{
    setFocus(Qt::MouseFocusReason);   // a note being typed is finished
    stop();
    pressAt_ = now_ = e->position();
    if (e->button() != Qt::LeftButton) {   // its menu may connect it to the tile chosen: the choice stays
        if (const QString id = tileAt(pressAt_); !id.isEmpty()) { current_ = id; }
        return;
    }
    if (!handle().isNull() && handle().adjusted(-8, -8, 8, 8).contains(pressAt_)) {
        doing_ = Doing::Pulling;
        ground_->hold();
        return;
    }
    if (const QString link = linkAt(pressAt_); !link.isEmpty()) { editLink(link); return; }
    pressed_ = tileAt(pressAt_);
    if (newerMark(pressed_).contains(pressAt_)) { review(std::exchange(pressed_, {})); return; }
    doing_ = Doing::Pressed;
    panFrom_ = camera_;
    if (pressed_.isEmpty()) {
        if (!several_) { select({}); }
        return;
    }
    current_ = pressed_;
    if (several_ || (e->modifiers() & (Qt::ControlModifier | Qt::ShiftModifier))) {
        QSet<QString> s = selection_;
        if (!s.remove(pressed_)) { s.insert(pressed_); }
        select(s);
    } else if (selection_.contains(pressed_)) {
        alone_ = selection_.size() > 1;
    } else {
        select({pressed_});
    }
    announceFocus();
}

void MosaicSurface::mouseMoveEvent(QMouseEvent* e)
{
    if (!(e->buttons() & Qt::LeftButton) || doing_ == Doing::Nothing) { return; }
    now_ = e->position();
    if (doing_ == Doing::Pressed) {
        if ((now_ - pressAt_).manhattanLength() < QApplication::startDragDistance()) { return; }
        alone_ = false;
        doing_ = pressed_.isEmpty() ? Doing::Panning : Doing::Moving;
        if (doing_ == Doing::Moving) { moving_ = !ordered_ && selection_.contains(pressed_) ? selection_ : QSet<QString>{pressed_}; }
        ground_->hold();
    }
    if (doing_ == Doing::Panning) {
        const QPointF by = (now_ - pressAt_) / camera_.zoom;
        setCamera({camera_.zoom, panFrom_.x - by.x(), panFrom_.y - by.y()});
    }
    update();
}

void MosaicSurface::mouseReleaseEvent(QMouseEvent* e)
{
    if (e->button() != Qt::LeftButton) { return; }
    now_ = e->position();
    const Doing was = doing_;
    const QSet<QString> moved = moving_;
    const QString id = pressed_, from = was == Doing::Pulling && selection_.size() == 1 ? *selection_.cbegin() : QString();
    if (alone_) { select({pressed_}); }
    stop();
    if (was == Doing::Moving) {
        if (ordered_) { drop(id, (now_ - origin()) / camera_.zoom); } else { model_->move(moved, (now_ - pressAt_) / camera_.zoom); }
    } else if (was == Doing::Pulling) {
        if (const QString to = tileAt(now_); !to.isEmpty()) { model_->connectTiles(from, to); }
    }
}

void MosaicSurface::stop()
{
    doing_ = Doing::Nothing;
    pressed_.clear();
    moving_.clear();
    alone_ = false;
    ground_->release();
    update();
}

// In Order: dropped before the first ordered tile that reads after that point.
void MosaicSurface::drop(const QString& id, const QPointF& at)
{
    const Tile* t = model_->tile(id);
    if (t == nullptr || is(*t, "object")) { return; }
    QList<Placed> rest;
    double bottom = 0;
    bool joined = false;
    for (const Placed& p : std::as_const(placed_)) {
        if (p.number == 0) { continue; }
        bottom = std::max(bottom, p.frame.bottom());
        if (p.id == id) { joined = true; } else { rest.append(p); }
    }
    if (!joined && at.y() > bottom + 60) { return; }   // still among the rest
    QStringList order;
    bool in = false;
    for (const Placed& p : std::as_const(rest)) {
        double row = 0;   // a row's height is its tallest tile's
        for (const Placed& q : std::as_const(rest)) { if (q.frame.top() == p.frame.top()) { row = std::max(row, q.frame.bottom()); } }
        if (!in && (at.y() < p.frame.top() || (at.y() <= row + 24 && at.x() < p.frame.center().x()))) { order.append(id); in = true; }
        order.append(p.id);
    }
    if (!in) { order.append(id); }
    model_->setOrder(order);
}

void MosaicSurface::mouseDoubleClickEvent(QMouseEvent* e)
{
    const QString id = e->button() == Qt::LeftButton ? tileAt(e->position()) : QString();
    if (id.isEmpty()) { mousePressEvent(e); } else { open(id); }
}

void MosaicSurface::wheelEvent(QWheelEvent* e)
{
    e->accept();
    if (e->modifiers() & Qt::ControlModifier) { zoomBy(std::pow(KeepModel::kSizeStep, e->angleDelta().y() / 120.0), e->position()); return; }
    QPointF by = e->pixelDelta().isNull() ? QPointF(e->angleDelta()) / 120.0 * kWheelNotch : QPointF(e->pixelDelta());
    if ((e->modifiers() & Qt::ShiftModifier) && by.x() == 0) { by = {by.y(), 0}; }
    setCamera({camera_.zoom, camera_.x - by.x() / camera_.zoom, camera_.y - by.y() / camera_.zoom});
}

bool MosaicSurface::event(QEvent* e)
{
    if (e->type() == QEvent::NativeGesture) {   // a pinch where Qt delivers one — never the only way
        auto* g = static_cast<QNativeGestureEvent*>(e);
        if (g->gestureType() == Qt::ZoomNativeGesture) { zoomBy(1 + g->value(), g->position()); return true; }
    }
    return QWidget::event(e);
}

// ---- The keyboard ------------------------------------------------------------------------------------------------------------------------

void MosaicSurface::keyPressEvent(QKeyEvent* e)
{
    const bool ctrl = e->modifiers() & Qt::ControlModifier;
    switch (e->key()) {
    case Qt::Key_Plus: case Qt::Key_Equal: if (ctrl) { zoomBy(KeepModel::kSizeStep); return; } break;
    case Qt::Key_Minus: if (ctrl) { zoomBy(1 / KeepModel::kSizeStep); return; } break;
    case Qt::Key_0: if (ctrl) { actualSize(); return; } break;
    default: break;
    }
    if (!hasFocus()) {   // a bar's button, or the list's: only Escape comes back from it
        if (e->key() == Qt::Key_Escape) { if (panel_->isAncestorOf(QApplication::focusWidget())) { showStates(false); } setFocus(); return; }
        QWidget::keyPressEvent(e);
        return;
    }
    switch (e->key()) {
    case Qt::Key_Left: case Qt::Key_Right: case Qt::Key_Up: case Qt::Key_Down: step(e->key(), e->modifiers()); return;
    case Qt::Key_Space:
        if (!current_.isEmpty()) {
            QSet<QString> s = selection_;
            if (!s.remove(current_)) { s.insert(current_); }
            select(s);
        }
        return;
    case Qt::Key_Return: case Qt::Key_Enter: if (!current_.isEmpty()) { open(current_); } return;
    case Qt::Key_Delete: removeSelection(); return;
    case Qt::Key_Escape: if (doing_ != Doing::Nothing) { stop(); } else { select({}); } return;
    case Qt::Key_F10:
        if (e->modifiers() & Qt::ShiftModifier) {   // the keyboard's menu key, as Qt's Key_Menu
            QContextMenuEvent menu(QContextMenuEvent::Keyboard, QPoint(), mapToGlobal(rect().center()));
            contextMenuEvent(&menu);
            return;
        }
        break;
    default: break;
    }
    QWidget::keyPressEvent(e);
}

bool MosaicSurface::eventFilter(QObject* watched, QEvent* e)
{
    if (watched == words_ && e->type() == QEvent::KeyPress && static_cast<QKeyEvent*>(e)->key() == Qt::Key_Escape) { model_->endNote(); return true; }
    if (watched == words_ && e->type() == QEvent::FocusOut) {   // a menu or another window: the typing goes on after it
        const Qt::FocusReason why = static_cast<QFocusEvent*>(e)->reason();
        if (why != Qt::PopupFocusReason && why != Qt::MenuBarFocusReason && why != Qt::ActiveWindowFocusReason) { QTimer::singleShot(0, model_, &MosaicModel::endNote); }
    }
    return QWidget::eventFilter(watched, e);
}

void MosaicSurface::focusInEvent(QFocusEvent* e)
{
    QWidget::focusInEvent(e);
    if (current_.isEmpty() && !placed_.isEmpty() && (e->reason() == Qt::TabFocusReason || e->reason() == Qt::BacktabFocusReason)) { select({placed_.first().id}); }
    QTimer::singleShot(0, this, &MosaicSurface::announceFocus);   // after Qt's own focus event for the surface (KeepSurface says why)
    update();
}

void MosaicSurface::showEvent(QShowEvent* e)
{
    QWidget::showEvent(e);
    placeOverlays();
    firstLook();
    ground_->refresh();
}

void MosaicSurface::hideEvent(QHideEvent* e)
{
    QWidget::hideEvent(e);
    stop();
    model_->endNote();
    if (cameraSave_.isActive()) { saveCamera(); }
    ground_->refresh();
}

void MosaicSurface::resizeEvent(QResizeEvent* e)
{
    QWidget::resizeEvent(e);
    place();   // In Order's rows are as wide as the view
    firstLook();
}

// ---- Commands -------------------------------------------------------------------------------------------------------------------------------

void MosaicSurface::addNote()
{
    addTile({{QStringLiteral("kind"), QStringLiteral("note")}, {QStringLiteral("text"), QString()}}, {200, 140}, [this](const QString& id) { model_->beginNote(id); });
}

void MosaicSurface::addTile(const QVariantMap& tile, const QSizeF& size, std::function<void(const QString&)> made)
{
    setInOrder(false);
    QList<QRectF> frames;
    for (const Placed& p : std::as_const(placed_)) { frames.append(p.frame); }
    const QRectF at(QPointF(camera_.x - size.width() / 2, camera_.y - size.height() / 2), size);
    model_->addHere(tile, at, frames, [this, made = std::move(made)](const QString& id) {
        if (model_->tile(id) == nullptr) { return; }
        select({id});
        intoView(id);
        if (made) { made(id); }
    });
}

void MosaicSurface::open(const QString& id)
{
    const Tile* t = model_->tile(id);
    if (t == nullptr) { editLink(id); return; }
    if (is(*t, "note")) { select({id}); intoView(id); model_->beginNote(id); } else if (is(*t, "object")) { lookAtObject(id); } else { look(*t); }
}

void MosaicSurface::look(const Tile& t)
{
    if (is(t, "passage")) { look(t.from); } else { look(model_->workOf(t), {}); }
}

void MosaicSurface::look(const QVariantMap& from)
{
    model_->keep()->findHolding(this, from, [this, from](const KeepModel::Work& w) { look(w, from); });
}

void MosaicSurface::look(const KeepModel::Work& w, const QVariantMap& from)
{
    if (w.lastPath.isEmpty()) { emit errorRaised(tr("Its work is not in the Keep or the Trunk, so it cannot be read.")); return; }
    TrunkSurface::lookThrough(*model_->keep(), w, spyglassTargetOf(from));
}

QStringList MosaicSurface::passagesOf(const QStringList& ids, bool following) const
{
    QStringList out;
    for (const QString& id : ids) { if (const Tile* t = model_->tile(id); t != nullptr && is(*t, "passage") && t->follows == following) { out.append(id); } }
    return out;
}

void MosaicSurface::removeSelection() { model_->removeItems(chosen()); }
void MosaicSurface::addSelectionToOrder() { model_->addToOrder(selection_); }
void MosaicSurface::connectSelection()
{
    if (const QStringList two = chosen(); two.size() == 2) { model_->connectTiles(two[0], two[1]); }
}

void MosaicSurface::askRename()
{
    if (!model_->mosaic()) { return; }
    auto* d = new QInputDialog(this);
    d->setObjectName(QStringLiteral("mosaicRename"));
    d->setAttribute(Qt::WA_DeleteOnClose);
    d->setWindowTitle(tr("Rename Mosaic"));
    d->setLabelText(tr("Name"));
    d->setTextValue(model_->mosaic()->name);
    d->setOkButtonText(tr("Rename"));
    connect(d, &QInputDialog::textValueSelected, model_, [this, id = model_->openID()](const QString& name) { if (model_->openID() == id) { model_->rename(name.trimmed()); } });
    d->open();
}

void MosaicSurface::askDelete()
{
    if (!model_->mosaic()) { return; }
    auto* box = new QMessageBox(QMessageBox::Question, tr("Delete Mosaic"), tr("Delete “%1”?").arg(model_->openName()), QMessageBox::Cancel, this);
    box->setInformativeText(tr("Its passages and works stay where they came from. Undo brings the Mosaic back."));
    box->setObjectName(QStringLiteral("mosaicDelete"));
    box->setAttribute(Qt::WA_DeleteOnClose);
    QPushButton* yes = box->addButton(tr("Delete"), QMessageBox::DestructiveRole);
    connect(yes, &QPushButton::clicked, model_, [this, id = model_->openID()] { if (model_->openID() == id) { model_->remove(); } });
    box->open();
}

// Q9 of the Mac's: a connection's direction, name and note; one act.
void MosaicSurface::editLink(const QString& id)
{
    if (!model_->mosaic()) { return; }
    const auto it = std::ranges::find(model_->mosaic()->links, id, &Link::id);
    if (it == model_->mosaic()->links.end()) { return; }
    const Link was = *it;
    auto* d = new QDialog(this);
    d->setObjectName(QStringLiteral("mosaicLink"));
    d->setAttribute(Qt::WA_DeleteOnClose);
    d->setWindowTitle(tr("Connection"));
    auto* form = new QFormLayout(d);
    auto* ends = new QLabel(d);
    ends->setTextFormat(Qt::PlainText);
    ends->setWordWrap(true);
    auto* way = new QComboBox(d);
    way->addItem(tr("None"), QStringLiteral("none"));
    way->addItem(tr("One Way"), QStringLiteral("forward"));
    way->addItem(tr("Both"), QStringLiteral("both"));
    way->setCurrentIndex(std::max(0, way->findData(was.direction)));
    auto* turn = new QPushButton(tr("Reverse"), d);
    turn->setCheckable(true);
    turn->setAutoDefault(false);
    auto* name = new QLineEdit(was.name, d);
    name->setPlaceholderText(tr("Optional"));
    auto* note = new QPlainTextEdit(was.note, d);
    note->setTabChangesFocus(true);
    note->setMaximumHeight(90);
    form->addRow(ends);
    form->addRow(tr("Direction:"), way);
    form->addRow(QString(), turn);
    form->addRow(tr("Name:"), name);
    form->addRow(tr("Note:"), note);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, d);
    QPushButton* remove = buttons->addButton(tr("Remove"), QDialogButtonBox::DestructiveRole);
    buttons->addButton(tr("Done"), QDialogButtonBox::AcceptRole)->setDefault(true);
    form->addRow(buttons);
    const auto say = [=, a = nameOf(was.from).left(120), b = nameOf(was.to).left(120)] {
        const QString w = way->currentData().toString();
        turn->setEnabled(w == QLatin1String("forward"));
        const QString mark = w == QLatin1String("none") ? QStringLiteral("—") : w == QLatin1String("both") ? QStringLiteral("↕") : QStringLiteral("↓");
        ends->setText((turn->isChecked() ? QStringList{b, mark, a} : QStringList{a, mark, b}).join(u'\n'));
    };
    say();
    connect(way, &QComboBox::currentIndexChanged, d, say);
    connect(turn, &QPushButton::toggled, d, say);
    connect(remove, &QPushButton::clicked, d, [this, d, id] { d->reject(); model_->removeItems({id}); });
    connect(buttons, &QDialogButtonBox::rejected, d, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, d, [this, d, was, way, turn, name, note] {
        d->accept();
        Link l = was;
        l.direction = way->currentData().toString();
        l.name = name->text().trimmed();
        l.note = note->toPlainText().trimmed();
        const bool reverse = turn->isChecked() && l.direction == QLatin1String("forward");
        if (reverse || l.direction != was.direction || l.name != was.name || l.note != was.note) { model_->editLink(l, reverse); }
    });
    d->open();
    name->setFocus();
}

void MosaicSurface::contextMenuEvent(QContextMenuEvent* e)
{
    const bool mouse = e->reason() == QContextMenuEvent::Mouse;
    QString id = current_;
    if (mouse) { id = linkAt(e->pos()).isEmpty() ? tileAt(e->pos()) : linkAt(e->pos()); }
    if (id.isEmpty()) { emit surfaceMenuRequested(e->globalPos()); return; }
    showMenuFor(id, mouse ? e->globalPos() : mapToGlobal(rectOf(id).center().toPoint()));
}

void MosaicSurface::showMenuFor(const QString& id, const QPoint& at)
{
    QMenu menu(this);
    addCommands(&menu, id);
    if (!menu.isEmpty()) { menu.exec(at); }
}

void MosaicSurface::addCommands(QMenu* menu, const QString& id)
{
    if (!model_->mosaic()) { return; }
    const Tile* t = model_->tile(id);
    if (t == nullptr) {
        menu->addAction(tr("Edit Connection…"), this, [this, id] { editLink(id); });
        menu->addAction(tr("Remove the Connection"), this, [this, id] { model_->removeItems({id}); });
        return;
    }
    const auto& m = *model_->mosaic();
    const QStringList ids = selection_.contains(id) ? chosen() : QStringList{id};   // on one of several chosen: them all
    if (is(*t, "note")) { menu->addAction(tr("Edit Note"), this, [this, id] { open(id); }); }
    if (is(*t, "passage")) { menu->addAction(tr("See It in the Spyglass"), this, [this, id] { open(id); }); }
    if (is(*t, "work")) { menu->addAction(tr("Look Back Through the Spyglass"), this, [this, id] { open(id); }); }
    if (is(*t, "object")) { menu->addAction(tr("Look"), this, [this, id] { open(id); }); }
    if (!model_->newer(*t).isEmpty()) { menu->addAction(tr("Review…"), this, [this, id] { review(id); }); }
    if (const QStringList off = passagesOf(ids, false); !off.isEmpty()) { menu->addAction(tr("Follow Its Work"), this, [this, off] { model_->follow(off, true); }); }
    if (const QStringList on = passagesOf(ids, true); !on.isEmpty()) { menu->addAction(tr("Stop Following"), this, [this, on] { model_->follow(on, false); }); }
    if (is(*t, "passage") || is(*t, "note")) { menu->addAction(tr("Tags and To Dos…"), this, [this, id] { annotate(id); }); }
    menu->addSeparator();
    if (!is(*t, "object")) {
        const qsizetype i = m.order.indexOf(id);
        if (i >= 0) {
            menu->addAction(tr("Move Earlier"), this, [this, id] { model_->shift(id, -1); })->setEnabled(i > 0);
            menu->addAction(tr("Move Later"), this, [this, id] { model_->shift(id, 1); })->setEnabled(i + 1 < m.order.size());
            menu->addAction(tr("Remove from the Order"), this, [this, ids] {
                QStringList o = model_->mosaic() ? model_->mosaic()->order : QStringList();
                o.removeIf([&](const QString& one) { return ids.contains(one); });
                model_->setOrder(o);
            });
        }
        if (std::ranges::any_of(ids, [&](const QString& one) { return !m.order.contains(one) && !is(*model_->tile(one), "object"); })) {
            menu->addAction(tr("Add to the Order"), this, [this, ids] { model_->addToOrder(QSet<QString>(ids.begin(), ids.end())); });
        }
    }
    if (!ordered_) {   // everything a drag does, without one
        QMenu* move = menu->addMenu(tr("Move"));
        for (const auto& [name, by] : {std::pair{tr("Left"), QPointF(-kStep, 0)}, std::pair{tr("Right"), QPointF(kStep, 0)},
                                       std::pair{tr("Up"), QPointF(0, -kStep)}, std::pair{tr("Down"), QPointF(0, kStep)}}) {
            move->addAction(name, this, [this, ids, by = by] { model_->move(QSet<QString>(ids.begin(), ids.end()), by); });
        }
    }
    if (selection_.size() == 1 && !selection_.contains(id)) {
        menu->addAction(tr("Connect to the Selected Tile"), this, [this, other = *selection_.cbegin(), id] { model_->connectTiles(other, id); });
    }
    QMenu* links = nullptr;
    for (const Link& l : m.links) {   // the dot or name on the line, for the keyboard
        if (l.from != id && l.to != id) { continue; }
        if (links == nullptr) { links = menu->addMenu(tr("Edit Connection")); }
        QString says = nameOf(l.from == id ? l.to : l.from).simplified().left(60);
        if (!l.name.isEmpty()) { says.prepend(l.name + QStringLiteral(" · ")); }
        links->addAction(says.replace(u'&', QStringLiteral("&&")), this, [this, l = l.id] { editLink(l); });
    }
    menu->addAction(selection_.contains(id) ? tr("Deselect") : tr("Select with the Others"), this, [this, id] {
        QSet<QString> s = selection_;
        if (!s.remove(id)) { s.insert(id); }
        select(s);
    });
    menu->addSeparator();
    menu->addAction(tr("Remove from the Mosaic"), this, [this, ids] { model_->removeItems(ids); });
}

void MosaicSurface::addDestinationCommands(QMenu* menu)
{
    menu->addAction(tr("Add Note"), this, &MosaicSurface::addNote);
    menu->addAction(tr("Add World Object…"), this, &MosaicSurface::addObject);
    menu->addAction(tr("Connect"), this, &MosaicSurface::connectSelection)->setEnabled(selection_.size() == 2);
    menu->addAction(tr("Add to the Order"), this, &MosaicSurface::addSelectionToOrder)->setEnabled(!selection_.isEmpty() && toOrder_->isEnabled());
    menu->addAction(tr("Remove"), QKeySequence(Qt::Key_Delete), this, &MosaicSurface::removeSelection)->setEnabled(!selection_.isEmpty());
    for (const bool on : {false, true}) {
        QAction* a = menu->addAction(on ? tr("In Order") : tr("Free"), this, [this, on] { setInOrder(on); });
        a->setCheckable(true);
        a->setChecked(ordered_ == on);
    }
    QAction* several = menu->addAction(tr("Select Several"), severalButton_, &QToolButton::toggle);
    several->setCheckable(true);
    several->setChecked(several_);
    menu->addAction(tr("Earlier States…"), this, [this] { showStates(true); });
    menu->addSeparator();
    const QString why = model_->whyNotBegin();
    menu->addAction(why.isEmpty() ? tr("Begin a Story…") : tr("Begin a Story… (%1)").arg(why.left(1).toLower() + why.mid(1)), this, &MosaicSurface::beginRequested)
        ->setEnabled(model_->canBegin());
    menu->addSeparator();
    menu->addAction(tr("Rename…"), this, &MosaicSurface::askRename);
    menu->addAction(tr("Delete…"), this, &MosaicSurface::askDelete);
    menu->addSeparator();
    menu->addAction(tr("Fit All"), this, &MosaicSurface::fitAll)->setEnabled(!placed_.isEmpty());
    menu->addAction(tr("Focus Selection"), this, &MosaicSurface::focusSelection)->setEnabled(!selection_.isEmpty());
    menu->addAction(tr("Actual Size"), QKeySequence(Qt::CTRL | Qt::Key_0), this, &MosaicSurface::actualSize);
    menu->addAction(tr("Zoom In"), QKeySequence(Qt::CTRL | Qt::Key_Plus), this, [this] { zoomBy(KeepModel::kSizeStep); });
    menu->addAction(tr("Zoom Out"), QKeySequence(Qt::CTRL | Qt::Key_Minus), this, [this] { zoomBy(1 / KeepModel::kSizeStep); });
    menu->addSeparator();
    QMenu* chosen = menu->addMenu(selection_.size() > 1 && selection_.contains(current_) ? tr("The Chosen Tiles") : tr("The Chosen Tile"));
    if (!current_.isEmpty()) { addCommands(chosen, current_); }
    chosen->setEnabled(!chosen->isEmpty());
}

// ---- Earlier States (T-0963, Q8): at the right, open while she steps through them ------------------------------------------------------------

void MosaicSurface::buildStates()
{
    auto* panel = overlay(this, "mosaicStates");
    panel_ = panel;
    auto* rows = new QVBoxLayout(panel);
    auto* title = new QLabel(tr("Earlier States"), panel);
    QFont bold = title->font();
    bold.setBold(true);
    title->setFont(bold);
    auto* says = new QLabel(tr("Choose one to see it. Nothing later is lost."), panel);
    says->setWordWrap(true);
    states_ = new QListWidget(panel);
    states_->setObjectName(QStringLiteral("mosaicStatesList"));
    states_->setAccessibleName(tr("Earlier States"));
    states_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    states_->setWordWrap(true);
    connect(states_, &QListWidget::currentItemChanged, this, [this](QListWidgetItem* i) {
        if (i != nullptr) { model_->goTo(i->data(Qt::UserRole).toString()); }
    });
    auto* done = new QPushButton(tr("Done"), panel);
    done->setAutoDefault(false);
    connect(done, &QPushButton::clicked, this, [this] { showStates(false); });
    rows->addWidget(title);
    rows->addWidget(says);
    rows->addWidget(states_, 1);
    rows->addWidget(done, 0, Qt::AlignRight);
    panel_->hide();
}

void MosaicSurface::showStates(bool on)
{
    statesButton_->setChecked(on);
    if (on != panel_->isHidden()) { if (on) { states_->setFocus(); } return; }
    if (on) { model_->endNote(); }
    const bool had = panel_->isAncestorOf(QApplication::focusWidget());
    const QPointF was = origin();
    panel_->setVisible(on);
    const QPointF at = (view().center() - was) / camera_.zoom;   // what is seen stays where it is on the screen
    camera_.x = at.x();
    camera_.y = at.y();
    statesOf_.clear();
    placeOverlays();
    if (on) { readStates(); states_->setFocus(); } else if (had) { setFocus(); }
    update();
}

void MosaicSurface::readStates()
{
    if (!model_->mosaic() || statesOf_ == model_->mosaic()->eventID) { return; }
    statesOf_ = model_->mosaic()->eventID;
    model_->states([this](const QVariantList& all) {
        if (panel_->isHidden()) { return; }
        if (!model_->settled()) { statesOf_.clear(); return; }   // she has stepped on: read again when that is answered
        const QSignalBlocker quiet(states_);
        QStringList ids, had;
        for (const QVariant& v : all) { ids.append(v.toMap().value(QStringLiteral("eventID")).toString()); }
        for (int i = 0; i < states_->count(); ++i) { had.append(states_->item(i)->data(Qt::UserRole).toString()); }
        if (ids != had) { states_->clear(); }
        for (int i = 0; i < all.size(); ++i) {
            const QVariantMap s = all.at(i).toMap();
            const QDateTime t = QDateTime::fromString(s.value(QStringLiteral("at")).toString(), Qt::ISODate);
            QString line = MosaicModel::titleOf(s.value(QStringLiteral("act")).toString()) + u'\n' + QLocale().toString(t.toLocalTime(), QLocale::ShortFormat);
            if (s.value(QStringLiteral("otherBranch")).toBool()) { line += tr(" · another branch"); }
            QListWidgetItem* item = ids == had ? states_->item(i) : new QListWidgetItem(states_);
            item->setText(line);
            item->setData(Qt::UserRole, ids.at(i));
            if (s.value(QStringLiteral("current")).toBool()) { states_->setCurrentItem(item); }
        }
    });
}
