#include "TrunkPage.hpp"

#include "Inscription.hpp"
#include "MosaicSurface.hpp"
#include "Spyglass.hpp"
#include "TrunkSurface.hpp"

#include <QApplication>
#include <QButtonGroup>
#include <QEvent>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QStackedWidget>
#include <QToolButton>
#include <QWheelEvent>

#include <algorithm>

namespace {
constexpr int kLeft = 180, kTop = 8, kTabWidth = 200, kNoticeMs = 6000;   // clear of the destination menu
}

TrunkPage::TrunkPage(const QString& appSupportRoot, KeepModel* keep, QWidget* parent)
    : QWidget(parent), model_(new MosaicModel(appSupportRoot, keep, this))
{
    stack_ = new QStackedWidget(this);
    trunk_ = new TrunkSurface(appSupportRoot, keep, stack_);
    trunk_->setMosaics(model_);
    surface_ = new MosaicSurface(model_, TrunkSurface::kTabs + 10, stack_);
    surface_->setTrunkWorks([this] { return trunk_->worksHere(); });
    stack_->addWidget(trunk_);
    stack_->addWidget(surface_);
    connect(trunk_, &TrunkSurface::errorRaised, this, &TrunkPage::errorRaised);
    connect(trunk_, &TrunkSurface::surfaceMenuRequested, this, &TrunkPage::surfaceMenuRequested);
    connect(trunk_, &TrunkSurface::addedToMosaic, this, &TrunkPage::say);
    connect(surface_, &MosaicSurface::beginRequested, this, &TrunkPage::beginRequested);
    connect(surface_, &MosaicSurface::errorRaised, this, &TrunkPage::errorRaised);
    connect(surface_, &MosaicSurface::surfaceMenuRequested, this, &TrunkPage::surfaceMenuRequested);
    connect(model_, &MosaicModel::errorRaised, this, &TrunkPage::errorRaised);

    tabs_ = new QFrame(this);
    tabs_->setObjectName(QStringLiteral("trunkTabs"));
    tabs_->setAccessibleName(tr("The Trunk and its Mosaics"));
    tabs_->setAutoFillBackground(true);
    tabs_->setFrameShape(QFrame::StyledPanel);
    auto* line = new QHBoxLayout(tabs_);
    line->setContentsMargins(3, 3, 3, 3);
    line->setSpacing(2);
    group_ = new QButtonGroup(this);   // one tab stop; the arrows go from tab to tab
    trunkTab_ = tab(tr("The Trunk"), {});
    trunkTab_->setMinimumWidth(trunkTab_->sizeHint().width());   // always in view, whole
    line->addWidget(trunkTab_);
    scroll_ = new QScrollArea(tabs_);
    scroll_->setFrameShape(QFrame::NoFrame);
    scroll_->setAlignment(Qt::AlignVCenter);
    scroll_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll_->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll_->setFocusPolicy(Qt::NoFocus);
    scroll_->viewport()->installEventFilter(this);
    row_ = new QWidget(scroll_);
    auto* rl = new QHBoxLayout(row_);
    rl->setContentsMargins(0, 0, 0, 0);
    rl->setSpacing(2);
    scroll_->setWidget(row_);
    line->addWidget(scroll_, 1);

    build_ = new Inscription(tr("Build a Mosaic"), Inscription::Place::Trunk, this);
    build_->setObjectName(QStringLiteral("buildMosaic"));
    connect(build_, &Inscription::clicked, model_, &MosaicModel::create);
    connect(trunk_, &TrunkSurface::viewChanged, this, &TrunkPage::place);
    connect(surface_, &MosaicSurface::footChanged, this, &TrunkPage::footChanged);

    notice_ = new QFrame(this);
    notice_->setObjectName(QStringLiteral("mosaicNotice"));
    notice_->setAutoFillBackground(true);
    notice_->setFrameShape(QFrame::StyledPanel);
    auto* nl = new QHBoxLayout(notice_);
    nl->setContentsMargins(12, 6, 8, 6);
    noticeText_ = new QLabel(notice_);
    noticeText_->setTextFormat(Qt::PlainText);
    noticeButton_ = new QPushButton(notice_);
    noticeButton_->setAutoDefault(false);
    connect(noticeButton_, &QPushButton::clicked, this, [this] {
        if (!addedID_.isEmpty()) { model_->open(std::exchange(addedID_, {})); showOpen(); } else { model_->undoDelete(); }
    });
    noticeClose_ = new QToolButton(notice_);
    noticeClose_->setText(QStringLiteral("×"));
    noticeClose_->setAccessibleName(tr("Dismiss"));
    noticeClose_->setAutoRaise(true);
    noticeClose_->setFocusPolicy(Qt::StrongFocus);
    connect(noticeClose_, &QToolButton::clicked, model_, &MosaicModel::dismissDeleted);
    nl->addWidget(noticeText_);
    nl->addWidget(noticeButton_);
    nl->addWidget(noticeClose_);
    addedFor_.setSingleShot(true);
    addedFor_.setInterval(kNoticeMs);
    connect(&addedFor_, &QTimer::timeout, this, [this] {
        if (notice_->isAncestorOf(QApplication::focusWidget())) { addedFor_.start(); return; }   // the keyboard is on its button
        addedID_.clear();
        showOpen();
    });

    connect(model_, &MosaicModel::listChanged, this, &TrunkPage::fillTabs);
    connect(model_, &MosaicModel::changed, this, &TrunkPage::showOpen);
    Spyglass::setMosaics(this);
    fillTabs();
}

TrunkPage::~TrunkPage() { disconnect(surface_, nullptr, this, nullptr); }   // it still lays itself out as it goes

void TrunkPage::load()
{
    trunk_->load();
    model_->load();
    model_->lookAgain();   // back from a project, where a followed work may have changed
}

void TrunkPage::focusSearch()
{
    if (model_->mosaic()) { model_->close(); }
    trunk_->focusSearch();
}

QToolButton* TrunkPage::tab(const QString& name, const QString& id)
{
    auto* b = new QToolButton(tabs_);
    b->setCheckable(true);
    b->setAutoRaise(true);
    b->setFocusPolicy(Qt::StrongFocus);
    b->setText(b->fontMetrics().elidedText(name, Qt::ElideRight, kTabWidth).replace(u'&', QStringLiteral("&&")));
    b->setAccessibleName(name);
    b->setToolTip(name);
    b->setProperty("mosaicID", id);
    group_->addButton(b);
    connect(b, &QToolButton::toggled, this, [this, id](bool on) {   // not `clicked`: AT-SPI's toggle never clicks
        if (!on || id == model_->openID()) { return; }
        if (id.isEmpty()) { model_->close(); } else { model_->open(id); }
    });
    if (!id.isEmpty()) {
        b->installEventFilter(this);
        b->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(b, &QWidget::customContextMenuRequested, this, [this, b, id](const QPoint& at) {
            QMenu menu(this);
            menu.addAction(tr("Rename…"), this, [this, id] { ask(id, &MosaicSurface::askRename); });
            menu.addAction(tr("Delete…"), this, [this, id] { ask(id, &MosaicSurface::askDelete); });
            menu.exec(b->mapToGlobal(at));
        });
    }
    return b;
}

void TrunkPage::ask(const QString& id, void (MosaicSurface::*what)())
{
    model_->open(id, [this, what] { (surface_->*what)(); });
}

void TrunkPage::fillTabs()
{
    QString shows;
    for (const MosaicModel::Head& h : model_->all()) { shows += h.id + u' ' + MosaicModel::nameOf(h) + u'\n'; }
    if (shows != shows_) {
        shows_ = shows;
        const QWidget* focus = QApplication::focusWidget();
        const QString had = focus != nullptr && row_->isAncestorOf(focus) ? focus->property("mosaicID").toString() : QString();
        while (QLayoutItem* i = row_->layout()->takeAt(0)) {
            group_->removeButton(static_cast<QToolButton*>(i->widget()));
            i->widget()->hide();
            i->widget()->deleteLater();   // it may be the one just pressed
            delete i;
        }
        for (const MosaicModel::Head& h : model_->all()) {
            QToolButton* b = tab(MosaicModel::nameOf(h), h.id);
            row_->layout()->addWidget(b);
            b->show();   // now: a hidden one has no width in the row
            if (h.id == had) { b->setFocus(); }
        }
    }
    showOpen();
}

void TrunkPage::showOpen()
{
    const QString open = model_->openID();
    const bool trunk = stack_->currentWidget() == trunk_;
    if (trunk != open.isEmpty()) {   // Q8: one tab's Ground gives way to the other's
        TrunkGroundLayer *from = trunk ? trunk_->groundLayer() : surface_->ground(), *to = trunk ? surface_->ground() : trunk_->groundLayer();
        const QPixmap was = isVisible() ? from->picture() : QPixmap();
        stack_->setCurrentWidget(open.isEmpty() ? static_cast<QWidget*>(trunk_) : surface_);
        to->fadeFrom(was);
    }
    build_->setVisible(open.isEmpty());
    place();
    for (QAbstractButton* b : group_->buttons()) {
        if (b->property("mosaicID").toString() != open) { continue; }
        b->setChecked(true);
        if (b != trunkTab_) { scroll_->ensureWidgetVisible(b, 24, 0); }
    }
    const bool reading = model_->isReading(), added = !reading && !addedID_.isEmpty();
    const bool deleted = !reading && !added && model_->sayingDeleted() && model_->deleted();
    if (reading) {
        noticeText_->setText(tr("Reading the passage from its work…"));
    } else if (added || deleted) {
        noticeText_->setText(added ? tr("Added to %1").arg(addedName_) : tr("Deleted “%1”").arg(MosaicModel::nameOf(*model_->deleted())));
        noticeButton_->setText(added ? tr("Open") : tr("Undo"));
    }
    noticeButton_->setVisible(added || deleted);
    noticeClose_->setVisible(deleted);
    notice_->setVisible(open.isEmpty() && (reading || added || deleted));
    place();
}

void TrunkPage::say(const QString& mosaicID, const QString& name)
{
    addedID_ = mosaicID;
    addedName_ = name;
    addedFor_.start();
    showOpen();
}

void TrunkPage::place()
{
    stack_->setGeometry(rect());
    row_->layout()->activate();
    row_->adjustSize();
    scroll_->setVisible(!model_->all().isEmpty());
    const int most = std::max(120, width() - kLeft - 16), trunk = trunkTab_->sizeHint().width() + 8 + tabs_->frameWidth() * 2;
    const int w = std::min(most, trunk + (model_->all().isEmpty() ? 0 : row_->sizeHint().width() + 2));
    tabs_->setGeometry(std::max(kLeft, (width() - w) / 2), kTop, w, TrunkSurface::kTabs - 4);
    scroll_->setMinimumHeight(row_->sizeHint().height());
    tabs_->raise();
    build_->stand(QRect(0, 0, int(trunk_->view().right()), height()));
    build_->raise();
    notice_->layout()->activate();
    notice_->adjustSize();
    notice_->move(build_->words().center().x() - notice_->width() / 2, build_->words().top() - notice_->height() - 4);
    notice_->raise();
    emit footChanged();
}

QList<QRect> TrunkPage::atFoot() const
{
    if (stack_->currentWidget() != trunk_) { return surface_->atFoot(); }
    QList<QRect> out{build_->words()};
    if (!notice_->isHidden()) { out.append(notice_->geometry()); }
    return out;
}

void TrunkPage::resizeEvent(QResizeEvent* e)
{
    QWidget::resizeEvent(e);
    showOpen();
}

bool TrunkPage::eventFilter(QObject* watched, QEvent* e)
{
    if (watched == scroll_->viewport() && e->type() == QEvent::Wheel) {   // it scrolls sideways only
        const QPoint d = static_cast<QWheelEvent*>(e)->angleDelta();
        scroll_->horizontalScrollBar()->setValue(scroll_->horizontalScrollBar()->value() - (d.x() != 0 ? d.x() : d.y()));
        return true;
    }
    if (e->type() == QEvent::FocusIn && row_->isAncestorOf(qobject_cast<QWidget*>(watched))) { scroll_->ensureWidgetVisible(static_cast<QWidget*>(watched), 24, 0); }
    if (e->type() == QEvent::MouseButtonDblClick) { ask(watched->property("mosaicID").toString(), &MosaicSurface::askRename); return true; }
    return QWidget::eventFilter(watched, e);
}

void TrunkPage::addDestinationCommands(QMenu* menu)
{
    if (const UndoCommands u = undoCommands(); model_->mosaic() || u.undo) {
        menu->addAction(u.undo ? tr("Undo %1").arg(u.undoText) : tr("Undo"), this, [u] { u.undo(); })->setEnabled(bool(u.undo));
        if (model_->mosaic()) { menu->addAction(u.redo ? tr("Redo %1").arg(u.redoText) : tr("Redo"), this, [u] { u.redo(); })->setEnabled(bool(u.redo)); }
        menu->addSeparator();
    }
    menu->addAction(tr("Build a Mosaic"), model_, &MosaicModel::create);
    menu->addSeparator();
    if (model_->mosaic()) { surface_->addDestinationCommands(menu); } else { trunk_->addDestinationCommands(menu); }
}

UndoCommands TrunkPage::undoCommands() const
{
    UndoCommands c;
    if (!model_->editingNote().isEmpty()) {
        QPlainTextEdit* words = surface_->editor();
        c.undoText = c.redoText = tr("Typing");
        if (words->document()->isUndoAvailable()) { c.undo = [words] { words->undo(); }; }
        if (words->document()->isRedoAvailable()) { c.redo = [words] { words->redo(); }; }
        return c;
    }
    c.undoText = model_->undoTitle();
    c.redoText = model_->redoTitle();
    if (!c.undoText.isEmpty()) { c.undo = [m = model_] { m->undo(); }; }
    if (!c.redoText.isEmpty()) { c.redo = [m = model_] { m->redo(); }; }
    return c;
}

void TrunkPage::showMosaic(const QString& mosaicID)
{
    model_->open(mosaicID);
    emit shownRequested();
}
