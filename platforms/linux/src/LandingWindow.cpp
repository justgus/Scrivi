#include "LastFolder.hpp"
#include "LandingWindow.hpp"

#include "AppEnvironment.hpp"
#include "AsyncCall.hpp"
#include "BeginStoryDialog.hpp"
#include "DiagnosticLog.hpp"
#include "GlyphIcon.hpp"
#include "HallReader.hpp"
#include "HallGround.hpp"
#include "ArcadeAdd.hpp"
#include "ArcadeInfo.hpp"
#include "ArcadeReader.hpp"
#include "EditorShell.hpp"
#include "ArcadeSky.hpp"
#include "ArcadeSurface.hpp"
#include "HallSurface.hpp"
#include "HallTell.hpp"
#include "Inscription.hpp"
#include "InspectorLayoutStore.hpp"
#include "KeepModel.hpp"
#include "KeepShelf.hpp"
#include "KeepSurface.hpp"
#include "MosaicSurface.hpp"
#include "ObjectKindScope.hpp"
#include "SceneInspector.hpp"
#include "ScriviWindow.hpp"
#include "Spyglass.hpp"
#include "TrunkPage.hpp"
#include "TrunkSurface.hpp"

#include <QPointer>
#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QElapsedTimer>
#include <QFormLayout>
#include <QKeyEvent>
#include <QPainter>
#include <QPainterPath>
#include <QRadioButton>
#include <QShortcut>
#include <QVariantAnimation>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <functional>
#include <utility>
#include <QMessageBox>
#include <QActionGroup>
#include <QProgressBar>
#include <QPushButton>
#include <QStackedWidget>
#include <QTimer>
#include <QToolButton>
#include <QUndoStack>
#include <QVBoxLayout>

#include <algorithm>

namespace {

struct DestinationInfo { const char* key; const char* name; const char* invitation; };
// SP-246 Q3 (Apple: `Destination` in KeepModel.swift): each its glyph, its name, its invitation. Glyphs provisional (D-06).
constexpr DestinationInfo kDestinations[] = {
    {"keep", "The Keep", "Begin a Story"},
    {"hall", "The Hall", "Tell a Story"},
    {"arcade", "The Arcade", "Add a Story"},
    {"trunk", "The Trunk", "Build a Mosaic"},
};

const DestinationInfo& info(LandingWindow::Destination d) { return kDestinations[static_cast<int>(d)]; }
QString glyphName(LandingWindow::Destination d) { return QStringLiteral("inkwyn.destination.") + QLatin1String(info(d).key); }

} // namespace

LandingWindow::LandingWindow(AppEnvironment* env, QString defaultProjectsFolder)
    : env_(env), defaultProjectsFolder_(std::move(defaultProjectsFolder))
{
    setWindowTitle(QStringLiteral("Inkwyn"));
    resize(820, 560);
    const QString appSupport = env_ != nullptr ? env_->appSupportRoot() : QString();

    // The launch bootstrap (Landing.qml did this): the local identity, once, before the writer acts.
    bridge_.bootstrap(QApplication::applicationName(), appSupport);
    connect(&bridge_, &ScriviBridge::errorOccurred, this,
            [this](int code, const QString& message) { showError(tr("Error %1: %2").arg(code).arg(message)); });

    keep_ = new KeepModel(appSupport, this);
    connect(keep_, &KeepModel::errorRaised, this, &LandingWindow::showError);

    // ✅ SP-290 Q7 (T-0883): the Reader's Link to… reaches every readable project on the Keep (its works and its Shelf), by
    // title; a mark's link followed opens its project (this page hides, the Reader stays) at the scene or object.
    QPointer<LandingWindow> self(this);
    ArcadeReader::keepProjects() = [self] {
        QList<ArcadeReader::LinkProject> out;
        if (self.isNull()) { return out; }
        QStringList ids;
        for (const KeepModel::Work& w : self->keep_->surfaceWorks()) { ids.append(w.projectID); }
        ids += self->keep_->shelf();
        for (const QString& id : std::as_const(ids)) {
            const KeepModel::Work w = self->keep_->work(id);
            const KeepModel::Card card = self->keep_->card(id);
            if (card.state != KeepModel::CardState::Ready || w.lastPath.isEmpty()) { continue; }
            const QString title = card.summary.value(QStringLiteral("title")).toString().trimmed();
            out.append({id, title.isEmpty() ? tr("Untitled") : title, w.lastPath});
        }
        std::sort(out.begin(), out.end(), [](const auto& a, const auto& b) { return a.title.localeAwareCompare(b.title) < 0; });
        return out;
    };
    ArcadeReader::openLinked() = [self](const QVariantMap& link) {
        if (self.isNull() || !self->openingPath_.isEmpty()) { return; }   // one open at a time
        self->pendingLink_ = link;
        self->openPath(link.value(QStringLiteral("projectPath")).toString(), false);
    };

    page_ = new QWidget(this);
    page_->installEventFilter(this);
    setCentralWidget(page_);
    stack_ = new QStackedWidget(page_);
    surface_ = new KeepSurface(keep_, stack_);
    connect(surface_, &KeepSurface::openRequested, this, &LandingWindow::openWork);
    connect(surface_, &KeepSurface::surfaceMenuRequested, this, [this](const QPoint& at) {
        buildDestinationMenu();
        destinationMenu_->exec(at);
    });
    stack_->addWidget(surface_);
    // SP-256 Q1 (SP-249 Q9): the Shelf over the Keep's edge, never hidden.
    shelf_ = new KeepShelf(keep_, surface_, page_);
    surface_->setShelf(shelf_);
    connect(shelf_, &KeepShelf::openRequested, this, &LandingWindow::openWork);
    connect(surface_, &KeepSurface::tellRequested, this, &LandingWindow::tellWork);   // SP-276 Q5
    connect(shelf_, &KeepShelf::tellRequested, this, &LandingWindow::tellWork);
    // SP-304 (T-0940): Set Aside…, and the Hall's editions following the Keep's Set Aside, Resume and their undo.
    connect(surface_, &KeepSurface::setAsideRequested, this, &LandingWindow::setAsideWork);
    connect(shelf_, &KeepShelf::setAsideRequested, this, &LandingWindow::setAsideWork);
    askSetAside = [this](const QString& title, bool told) -> std::optional<bool> {
        QMessageBox box(QMessageBox::Question, tr("Set Aside “%1”?").arg(title),
                        told ? tr("It leaves the Keep and rests in the Trunk. Its edition in the Hall can stay shown or be withdrawn; the "
                                  "edition itself never changes.")
                             : tr("It leaves the Keep and rests in the Trunk. Nothing in the work changes; Resume Production brings it back."),
                        QMessageBox::Cancel, this);
        QPushButton* keepShown = box.addButton(told ? tr("Set Aside, Keep in the Hall") : tr("Set Aside"), QMessageBox::AcceptRole);
        QPushButton* withdraw = told ? box.addButton(tr("Set Aside and Withdraw from the Hall"), QMessageBox::AcceptRole) : nullptr;
        box.exec();
        if (withdraw != nullptr && box.clickedButton() == withdraw) { return true; }
        return box.clickedButton() == keepShown ? std::optional(false) : std::nullopt;
    };
    connect(keep_, &KeepModel::shelfTransfer, this, &LandingWindow::morph);
    connect(keep_, &KeepModel::changed, this, [this, side = keep_->shelfSide()]() mutable {   // the words stand beside it
        if (side != keep_->shelfSide()) { side = keep_->shelfSide(); layoutOverlays(); }
    });
    // SP-256 Q6: Ctrl+Shift+S opens the Shelf and takes the keyboard there; Escape gives it back to the Keep.
    auto* toShelf = new QShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_S), this);
    connect(toShelf, &QShortcut::activated, this, [this] { if (destination_ == Destination::Keep) { shelf_->focusShelf(); } });

    // SP-246 Q3: a destination not built yet — its glyph, its name, its invitation, an empty surface. No buttons.
    auto* skeleton = new QWidget(stack_);
    auto* sl = new QVBoxLayout(skeleton);
    sl->addStretch();
    skeletonGlyph_ = new QLabel(skeleton);
    skeletonName_ = new QLabel(skeleton);
    skeletonInvitation_ = new QLabel(skeleton);
    QFont big = skeletonName_->font();
    big.setPointSizeF(big.pointSizeF() * 2.2);
    big.setWeight(QFont::DemiBold);
    skeletonName_->setFont(big);
    QFont mid = skeletonInvitation_->font();
    mid.setPointSizeF(mid.pointSizeF() * 1.3);
    skeletonInvitation_->setFont(mid);
    skeletonInvitation_->setEnabled(false);   // the secondary colour
    for (QLabel* l : {skeletonGlyph_, skeletonName_, skeletonInvitation_}) {
        l->setAlignment(Qt::AlignCenter);
        sl->addWidget(l);
    }
    sl->addStretch();
    stack_->addWidget(skeleton);

    // EP-068 S1 (SP-276): the Hall — page 2; the skeleton (page 1) stands for it while it is empty (its glyph, name, invitation).
    hall_ = new HallSurface(appSupport, stack_);
    hall_->setKeep(keep_);
    hall_->canReturn = [this](const QString& projectID) { return !keep_->work(projectID).lastPath.isEmpty(); };   // Q6
    connect(hall_, &HallSurface::readRequested, this,
            [appSupport](const QString& editionID) { HallReader::open(appSupport, editionID); });
    connect(hall_, &HallSurface::returnRequested, this, &LandingWindow::openWork);   // the Keep's open: an open one comes forward
    connect(hall_, &HallSurface::loaded, this, &LandingWindow::showDestinationPage);
    // SP-278 (SP-263 Q7): a working copy opens, admitted to the Keep and linked to its work.
    connect(hall_, &HallSurface::workingCopyMade, this, [this](const QString& path) { openPath(path, true); });
    connect(keep_, &KeepModel::withdrawalChanged, hall_, &HallSurface::setWithdrawn);
    stack_->addWidget(hall_);

    // EP-069 S1 (SP-284): the Arcade — page 3. Before its first read the skeleton stands for it; empty, it paints its invitation.
    arcade_ = new ArcadeSurface(appSupport, stack_);
    arcade_->setKeep(keep_);
    connect(arcade_, &ArcadeSurface::loaded, this, &LandingWindow::showDestinationPage);
    connect(arcade_->ground(), &HallGround::skyChanged, this, &LandingWindow::tintDestination);
    connect(arcade_, &ArcadeSurface::addRequested, this, &LandingWindow::addToArcade);
    connect(arcade_, &ArcadeSurface::chooseRequested, this, [this](bool folder) { addToArcade(ArcadeAdd::choose(this, folder)); });
    connect(arcade_, &ArcadeSurface::infoRequested, this, &LandingWindow::arcadeInfo);
    stack_->addWidget(arcade_);

    // EP-070 S1 (SP-304): the Trunk — page 4; empty, it says so itself.
    trunkPage_ = new TrunkPage(appSupport, keep_, stack_);
    trunk_ = trunkPage_->trunk();
    connect(trunk_, &TrunkSurface::loaded, this, &LandingWindow::showDestinationPage);
    connect(trunkPage_, &TrunkPage::errorRaised, this, &LandingWindow::showError);
    connect(trunkPage_, &TrunkPage::beginRequested, this, &LandingWindow::beginFromMosaic);
    SceneInspector::lookAtOrigin() = [self](const QVariantMap& origin, QObject* context, std::function<void(bool)> done) {   // SP-311 Q8
        if (self.isNull()) { done(false); return; }
        self->keep_->findHolding(context, origin, [=](const KeepModel::Work& w) {   // SP-314 Q12
            if (w.lastPath.isEmpty()) { done(false); return; }
            AsyncCall::run<bool>(context, [path = w.lastPath] { return QFileInfo::exists(QDir(path).filePath(QStringLiteral("project.json"))); }, [=](bool there) {
                if (there && !self.isNull()) { TrunkSurface::lookThrough(*self->keep_, w, spyglassTargetOf(origin)); }
                done(there);
            }, [done] { done(false); });
        });
    };
    connect(trunkPage_, &TrunkPage::shownRequested, this, [this] {
        setDestination(Destination::Trunk);
        raiseToFront();
    });
    connect(trunkPage_, &TrunkPage::surfaceMenuRequested, this, [this](const QPoint& at) {
        buildDestinationMenu();
        destinationMenu_->exec(at);
    });
    stack_->addWidget(trunkPage_);

    // SP-246 Q2/Q12: the current destination's glyph IS the menu — top-left, 32 px, its name beside it.
    destinationButton_ = new QToolButton(page_);
    destinationButton_->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    destinationButton_->setIconSize(QSize(32, 32));
    destinationButton_->setAutoRaise(true);
    destinationButton_->setPopupMode(QToolButton::InstantPopup);
    destinationButton_->setStyleSheet(QStringLiteral("QToolButton::menu-indicator { image: none; }"));
    QFont title = destinationButton_->font();
    title.setPointSizeF(title.pointSizeF() * 1.35);
    title.setWeight(QFont::DemiBold);
    destinationButton_->setFont(title);
    destinationMenu_ = new QMenu(destinationButton_);
    destinationButton_->setMenu(destinationMenu_);
    connect(destinationMenu_, &QMenu::aboutToShow, this, &LandingWindow::buildDestinationMenu);

    // §3.7: each place's invitation, persistent, cut into its Ground at the foot (SP-313).
    begin_ = new Inscription(tr("Begin a Story"), Inscription::Place::Keep, page_);
    connect(begin_, &Inscription::clicked, this, &LandingWindow::beginStory);
    tell_ = new Inscription(tr("Tell a Story"), Inscription::Place::Hall, page_);
    connect(tell_, &Inscription::clicked, this, &LandingWindow::tellAStory);
    tell_->cutInto = [this](double) { return Inscription::Cut{hall_->paper(), hall_->paper().lightness() < 128}; };
    addWork_ = new Inscription(tr("Add a Story"), Inscription::Place::Arcade, page_);
    connect(addWork_, &Inscription::clicked, this, [this] { addToArcade(ArcadeAdd::choose(this, false)); });
    addWork_->cutInto = [this](double) {   // on the sky's earth, dark by day too (SP-303 Q7)
        const HallGround* g = arcade_->ground();
        const QColor plain = palette().color(QPalette::Window);
        return arcade_->isLoaded() && !g->sky().isEmpty() ? Inscription::Cut{ArcadeSky::earth(g->skyLight()), true} : Inscription::Cut{plain, plain.lightness() < 128};
    };
    connect(trunkPage_, &TrunkPage::footChanged, this, &LandingWindow::placeStory);

    // ⚠️ SP-144 / [I-0232] — the HONEST WAIT, indeterminate on purpose: no scene count exists until the open returns.
    opening_ = new QWidget(page_);
    auto* ol = new QHBoxLayout(opening_);
    ol->addWidget(new QLabel(tr("Opening this project…"), opening_));
    auto* bar = new QProgressBar(opening_);
    bar->setRange(0, 0);
    ol->addWidget(bar, 1);
    opening_->hide();

    error_ = new QLabel(page_);
    error_->setWordWrap(true);
    error_->setAlignment(Qt::AlignCenter);
    // [SP-293] on the window's own colour, not bare red over the weave (unreadable — the user, 2026-12-17).
    error_->setAutoFillBackground(true);
    error_->setStyleSheet(QStringLiteral("QLabel { color: #c0392b; background: palette(window); border-radius: 6px; padding: 4px 8px; }"));
    error_->hide();

    // [I-0450] The story being made: how far it has come, on every destination; then where it is, or why not.
    story_ = new QFrame(page_);
    story_->setObjectName(QStringLiteral("storyPanel"));
    story_->setAutoFillBackground(true);
    story_->setFrameShape(QFrame::StyledPanel);
    auto* stl = new QVBoxLayout(story_);
    auto* top = new QHBoxLayout;
    storyText_ = new QLabel(story_);
    storyText_->setObjectName(QStringLiteral("storyText"));
    storyText_->setWordWrap(true);
    top->addWidget(storyText_, 1);
    storyClose_ = new QToolButton(story_);
    storyClose_->setText(QStringLiteral("×"));
    storyClose_->setAutoRaise(true);
    storyClose_->setAccessibleName(tr("Dismiss"));
    storyClose_->setToolTip(tr("Dismiss"));
    connect(storyClose_, &QToolButton::clicked, this, [this] { sayStory({}); });
    top->addWidget(storyClose_, 0, Qt::AlignTop);
    stl->addLayout(top);
    storyBar_ = new QProgressBar(story_);
    storyBar_->setTextVisible(false);
    stl->addWidget(storyBar_);
    auto* does = new QHBoxLayout;
    storyShow_ = new QPushButton(tr("Show in the Keep"), story_);
    connect(storyShow_, &QPushButton::clicked, this, [this] { sayStory({}); playBegun(storyID_, false); });
    storySkipped_ = new QPushButton(tr("What Was Not Linked…"), story_);
    connect(storySkipped_, &QPushButton::clicked, this, [this] { BeginStoryDialog::showSkipped(this, storyNew_.value(QStringLiteral("title")).toString(), storyMissing_); });
    does->addWidget(storyShow_);
    does->addWidget(storySkipped_);
    does->addStretch();
    stl->addLayout(does);
    story_->hide();
    storyAsks_.setInterval(150);
    connect(&storyAsks_, &QTimer::timeout, this, [this] {
        const QVariantMap p = bridge_.mosaicBeginProgress(storyNew_.value(QStringLiteral("projectRootPath")).toString());
        const bool known = p.contains(QStringLiteral("fraction")) && !p.contains(QStringLiteral("reading"));   // how much there is to read is not
        storyBar_->setRange(0, known ? 1000 : 0);
        if (known) { storyBar_->setValue(int(p.value(QStringLiteral("fraction")).toDouble() * 1000)); }
    });

    // SP-258 Q8 (the Mac's StartupBehavior): Resume and Return to previous destination open where the writer left off;
    // Always begin in the Keep, the Keep.
    Destination start = Destination::Keep;
    if (keep_->startupBehavior() != QLatin1String("keep")) {
        const QString saved = keep_->preference(QStringLiteral("destination")).toString();
        for (int i = 0; i < 4; ++i) {
            if (saved == QLatin1String(kDestinations[i].key)) { start = static_cast<Destination>(i); }
        }
    }
    setDestination(start);
    ScriviWindow::buildMenuBar(this, nullptr, env_);

    // Exactly ONE of these per `openProjectAsync` (AsyncCall guarantees it), so each clears `openingPath_`.
    connect(&bridge_, &ScriviBridge::projectOpened, this, [this](const QVariantMap& result) {
        const QString path = openingPath_;
        const bool admit = openingAdmits_, replaces = std::exchange(openingReplaces_, false);
        openingPath_.clear();
        opening_->hide();
        if (result.isEmpty() || !result.contains(QStringLiteral("mode"))) { return; }
        if (result.value(QStringLiteral("mode")).toString() == QLatin1String("repairRequired")) {
            // Surface and block — repairing projects is a later Epic (SP-060).
            QStringList issues;
            for (const QVariant& v : result.value(QStringLiteral("repairIssues")).toList()) {
                const QString t = v.toMap().value(QStringLiteral("title")).toString();
                issues.append(QStringLiteral("• ") + (t.isEmpty() ? tr("Unknown issue") : t));
            }
            QMessageBox box(QMessageBox::Warning, tr("This project needs repair"),
                            tr("Inkwyn can't open this project yet — the following need attention. Repairing projects "
                               "arrives in a later update."),
                            QMessageBox::Ok, this);
            box.setInformativeText(issues.join(QLatin1Char('\n')));
            box.exec();
            return;
        }
        if (replaces) { keep_->admitInstead(result.value(QStringLiteral("projectID")).toString(), path); }
        else if (admit) { keep_->admit(result.value(QStringLiteral("projectID")).toString(), path); }
        // ⚠️ SP-144 ([I-0232] AC5): the envelope goes with it, so the editor does not open the same project again.
        if (shell_ != nullptr) { shell_->openEditor(path, QFileInfo(path).completeBaseName(), result); }
        // SP-290 Q7: a mark's link followed — its scene or object, once the window has the project.
        const QVariantMap link = std::exchange(pendingLink_, {});
        ScriviWindow* window = env_ != nullptr ? env_->existingWindowFor(result.value(QStringLiteral("projectID")).toString()) : nullptr;
        if (!link.isEmpty() && window != nullptr && window->editorShell() != nullptr) {
            window->editorShell()->showLinked(link.value(QStringLiteral("otherID")).toString(), link.value(QStringLiteral("otherKind")).toString(),
                                              link.value(QStringLiteral("otherWorldID")).toString(), link.value(QStringLiteral("otherDisplayName")).toString());
        }
    });
    connect(&bridge_, &ScriviBridge::projectOpenFailed, this, [this] {   // errorOccurred already said why
        openingPath_.clear();
        pendingLink_.clear();
        opening_->hide();
    });
    connect(&bridge_, &ScriviBridge::projectOpenTimedOut, this, [this] {
        openingPath_.clear();
        pendingLink_.clear();
        opening_->hide();
        // ⚠️ Honest wording: NOT known to be broken — never "missing" or "damaged" ([I-0115]).
        showError(tr("This project is taking longer than expected to open and was left alone. It may be on a slow or "
                     "unreachable drive."));
    });
}

LandingWindow::~LandingWindow() { disconnect(trunkPage_, nullptr, this, nullptr); }   // it still lays itself out as it goes

void LandingWindow::setShell(ShellController* shell)
{
    shell_ = shell;
    connect(shell_, &ShellController::newProjectRequested, this, &LandingWindow::beginStory);   // SP-246 Q10: it admits
    connect(shell_, &ShellController::openProjectRequested, this, [this] { openExisting(false); });   // Q3: it does not
    // An import's new project ([SP-206], [SP-221]): it admits (SP-246 Q10).
    connect(shell_, &ShellController::openPathRequested, this, [this](const QString& path) { openPath(path, true); });
}

void LandingWindow::setDestination(Destination d)
{
    destination_ = d;
    keep_->setPreference(QStringLiteral("destination"), QString::fromLatin1(info(d).key));   // SP-258 Q8: remembered
    destinationButton_->setIcon(GlyphIcon::icon(glyphName(d)));
    destinationButton_->setText(tr(info(d).name));
    destinationButton_->setAccessibleName(tr("%1 menu").arg(tr(info(d).name)));
    destinationButton_->adjustSize();
    tintDestination();
    const bool keep = d == Destination::Keep;
    if (d != Destination::Hall) { hall_->endFind(); }   // SP-281 Q7: Find… is the shown Hall's, never saved
    if (d != Destination::Arcade) { arcade_->endFind(); }   // SP-285 Q5: and the shown Arcade's
    begin_->setVisible(keep);
    tell_->setVisible(d == Destination::Hall);
    addWork_->setVisible(d == Destination::Arcade);
    if (shelf_ != nullptr) { shelf_->setVisible(keep); }
    if (!keep) {
        skeletonGlyph_->setPixmap(GlyphIcon::icon(glyphName(d)).pixmap(64, 64));
        skeletonName_->setText(tr(info(d).name));
        skeletonInvitation_->setText(tr(info(d).invitation));
    }
    showDestinationPage();
    if (d == Destination::Hall) { hall_->load(); }   // read again each time it is shown (AC2)
    if (d == Destination::Arcade) { arcade_->load(); }
    // As the Mac's `.task`: a work moved or returned meanwhile shows it. Before the window is up, showEvent does this.
    if (isVisible() && (keep || d == Destination::Trunk)) { keep_->load(); }
    if (d == Destination::Trunk) { trunkPage_->load(); }
    layoutOverlays();
}

QUndoStack* LandingWindow::shownUndoStack() const
{
    if (destination_ == Destination::Keep) { return keep_->undoStack(); }
    if (destination_ == Destination::Hall) { return hall_->undoStack(); }
    if (destination_ == Destination::Arcade) { return arcade_->undoStack(); }   // SP-285 Q1: the Arcade's own
    return nullptr;   // a Mosaic's Undo is its own History's: `undoCommands`
}

UndoCommands LandingWindow::undoCommands() const
{
    if (destination_ == Destination::Trunk) { return trunkPage_->undoCommands(); }
    UndoCommands c;
    QUndoStack* s = shownUndoStack();
    c.undoText = s->undoText();
    c.redoText = s->redoText();
    if (s->canUndo()) { c.undo = [s] { s->undo(); }; }
    if (s->canRedo()) { c.redo = [s] { s->redo(); }; }
    return c;
}

void LandingWindow::showDestinationPage()
{
    const bool hall = destination_ == Destination::Hall && hall_->isLoaded() && (!hall_->isEmpty() || hall_->isUnavailable());
    const bool arcade = destination_ == Destination::Arcade && arcade_->isLoaded();
    stack_->setCurrentIndex(destination_ == Destination::Keep ? 0 : hall ? 2 : arcade ? 3
                              : destination_ == Destination::Trunk && trunk_->isLoaded() ? 4 : 1);
}

// The Mac's menu (KeepView.swift): the four destinations first (SP-314, T-0980), the place's own commands, Settings.
// Organize… and the Shelf join with their Sprint (S3).
void LandingWindow::buildDestinationMenu()
{
    QMenu* m = destinationMenu_;
    m->clear();
    for (const Destination d : {Destination::Keep, Destination::Hall, Destination::Arcade, Destination::Trunk}) {
        QAction* a = m->addAction(GlyphIcon::icon(glyphName(d)), tr(info(d).name), this, [this, d] { setDestination(d); });
        a->setCheckable(true);
        a->setChecked(d == destination_);   // choosing the current one again only dismisses the menu (UX-03)
    }
    m->addSeparator();
    if (destination_ == Destination::Keep) {
        // SP-255 Q5 (the Mac's SP-248 Q4): the Keep's own Undo / Redo, named as the Edit menu names them.
        QUndoStack* u = keep_->undoStack();
        m->addAction(u->canUndo() ? tr("Undo %1").arg(u->undoText()) : tr("Undo"), u, &QUndoStack::undo)->setEnabled(u->canUndo());
        m->addAction(u->canRedo() ? tr("Redo %1").arg(u->redoText()) : tr("Redo"), u, &QUndoStack::redo)->setEnabled(u->canRedo());
        m->addSeparator();
        m->addAction(tr("Begin a Story…"), this, &LandingWindow::beginStory);
        QMenu* add = m->addMenu(tr("Add a Work"));
        add->addAction(tr("Inkwyn Project…"), this, [this] { openExisting(true); });
        add->addAction(tr("External Document…"), this, [this] { if (shell_ != nullptr) { shell_->importNewManuscript(false); } });
        add->addAction(tr("Scrivener Project…"), this, [this] { if (shell_ != nullptr) { shell_->importNewManuscript(true); } });
        add->addAction(tr("Archive…"), this, [this] { if (shell_ != nullptr) { shell_->importArchive(QString()); } });
        m->addAction(tr("Organize…"), this, &LandingWindow::organize);   // SP-249 Q7: its options; one undo entry
        QMenu* shelf = m->addMenu(tr("Shelf"));   // SP-249 Q5: never hidden — expanded or collapsed, left or right
        shelf->addAction(keep_->shelfExpanded() ? tr("Collapse") : tr("Expand"), this,
                         [this] { keep_->setShelfExpanded(!keep_->shelfExpanded()); });
        shelf->addSeparator();
        auto* sides = new QActionGroup(shelf);
        for (const auto& [side, name] : {std::pair{QStringLiteral("left"), tr("On the Left")},
                                         std::pair{QStringLiteral("right"), tr("On the Right")}}) {
            QAction* a = shelf->addAction(name, this, [this, side = side] { keep_->setShelfSide(side); });
            a->setCheckable(true);
            a->setChecked(keep_->shelfSide() == side);
            sides->addAction(a);
        }
        m->addSeparator();
    }
    if (destination_ == Destination::Hall) {
        hall_->addDestinationArrangeCommands(m);   // SP-281: the Hall's Undo / Redo, Organize…, Find…
        m->addSeparator();
        m->addAction(tr("Tell a Story…"), this, &LandingWindow::tellAStory);   // Q8: every action in a menu
        hall_->addHallCommands(m);   // SP-278 Q4: Add a Completed Work…, Export Bibliography ▸, the chosen cover's
        m->addSeparator();
    }
    if (destination_ == Destination::Arcade) {   // SP-284 Q6, Q7: every action in a menu
        arcade_->addDestinationArrangeCommands(m);   // SP-285 Q2: Undo / Redo, New Collection…, Organize…, Find…
        m->addSeparator();
        const QList<ArcadeSurface::Occurrence>& sel = arcade_->selection();
        arcade_->addCommands(m, sel.isEmpty() ? ArcadeSurface::Occurrence{} : sel.last());
        m->addSeparator();
    }
    if (destination_ == Destination::Trunk) {   // SP-304 Q5
        trunkPage_->addDestinationCommands(m);
        m->addSeparator();
    }
    m->addAction(tr("Inkwyn Settings…"), this, [this] {
        if (auto* a = findChild<QAction*>(QStringLiteral("appSettingsAction"))) { a->trigger(); }
    });
    // This menu outlives its showing: a shortcut here would stay live beside the window's own (Edit ▸ Find ▸ Find…'s Ctrl+F), and
    // two live for one key fire NEITHER (SP-285 live pass). Its shortcuts are labels: the keys are the menu bar's and the surfaces'.
    // Its items, not its children: an action QMenu::addAction makes is not the menu's child on Qt 6.10 (found by the smoke).
    const std::function<void(QMenu*)> labelsOnly = [&](QMenu* menu) {
        for (QAction* a : menu->actions()) {
            a->setShortcutContext(Qt::WidgetShortcut);
            if (a->menu() != nullptr) { labelsOnly(a->menu()); }
        }
    };
    labelsOnly(m);
}

bool LandingWindow::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == page_ && event->type() == QEvent::Resize) { layoutOverlays(); }
    return QMainWindow::eventFilter(watched, event);
}

void LandingWindow::layoutOverlays()
{
    if (page_ == nullptr) { return; }
    const QSize s = page_->size();
    stack_->setGeometry(page_->rect());
    destinationButton_->move(16, 16);
    destinationButton_->raise();
    if (shelf_ != nullptr) { shelf_->place(QRect(0, 64, s.width(), s.height() - 64)); }   // clear of the destination menu
    for (Inscription* i : {begin_, tell_, addWork_}) {
        i->stand(page_->rect());
        i->raise();
    }
    const int shelf = shelf_->collapsedWidth();
    if (begin_->words().right() > s.width() - shelf) {   // a narrow window: beside the Shelf, not under it
        const bool left = keep_->shelfSide() == QLatin1String("left");
        begin_->stand(page_->rect().adjusted(left ? shelf : 0, 0, left ? 0 : -shelf, 0));
    }
    addWork_->stand(page_->rect(), int((s.height() * (1 - arcade_->horizon()) - addWork_->wordsHeight()) / 2));   // on the earth, never over the sky
    const int w = std::min(s.width() - 64, 560);
    opening_->setGeometry((s.width() - w) / 2, 64, w, opening_->sizeHint().height());
    opening_->raise();
    error_->setGeometry((s.width() - w) / 2, 64 + opening_->sizeHint().height(), w, error_->heightForWidth(w) + 8);
    error_->raise();
    placeStory();
}

void LandingWindow::placeStory()
{
    if (story_->isHidden()) { return; }
    const int w = std::min(page_->width() - 32, 290), h = story_->layout()->totalHeightForWidth(w);
    QList<QRect> there = destination_ == Destination::Trunk ? trunkPage_->atFoot() : QList<QRect>{};
    for (const Inscription* i : {begin_, tell_, addWork_}) { if (!i->isHidden()) { there.append(i->words()); } }
    std::ranges::sort(there, std::greater{}, &QRect::bottom);   // from the foot up: above one, it may meet the next
    QRect r(16, page_->height() - h - 16, w, h);
    for (const QRect& t : std::as_const(there)) { if (r.adjusted(-8, -8, 8, 8).intersects(t)) { r.moveBottom(t.top() - 9); } }
    story_->setGeometry(r);
    story_->raise();
}

// SP-249 Q7 (the Mac's OrganizeSheet): order, direction, group, spacing — one undo entry; the choices remembered (SP-256 Q5).
void LandingWindow::organize()
{
    KeepModel::OrganizeOptions o = keep_->organizeOptions();
    QDialog dlg(this);
    dlg.setWindowTitle(tr("Organize"));
    auto* form = new QFormLayout(&dlg);
    const auto combo = [&](const QList<QPair<QString, QString>>& items, const QString& current) {
        auto* c = new QComboBox(&dlg);
        for (const auto& [value, name] : items) { c->addItem(name, value); }
        c->setCurrentIndex(std::max(0, c->findData(current)));
        return c;
    };
    QComboBox* order = combo({{"none", tr("None")}, {"title", tr("Title")}, {"lastModified", tr("Last Modified")},
                              {"created", tr("Created")}, {"extent", tr("Extent (words)")}}, o.order);
    auto* ascending = new QRadioButton(tr("Ascending"), &dlg);
    auto* descending = new QRadioButton(tr("Descending"), &dlg);
    (o.descending ? descending : ascending)->setChecked(true);
    auto* direction = new QWidget(&dlg);
    auto* dl = new QHBoxLayout(direction);
    dl->setContentsMargins(0, 0, 0, 0);
    dl->addWidget(ascending);
    dl->addWidget(descending);
    QComboBox* group = combo({{"none", tr("None")}, {"form", tr("Form")}, {"penName", tr("Pen Name")}}, o.group);
    QComboBox* spacing = combo({{"compact", tr("Compact")}, {"balanced", tr("Balanced")}, {"spacious", tr("Spacious")}}, o.spacing);
    form->addRow(tr("Order:"), order);
    form->addRow(tr("Direction:"), direction);
    form->addRow(tr("Group:"), group);
    form->addRow(tr("Spacing:"), spacing);
    const auto directionFollows = [&] { direction->setEnabled(order->currentData().toString() != QLatin1String("none")); };
    connect(order, &QComboBox::currentIndexChanged, &dlg, directionFollows);
    directionFollows();
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, &dlg);
    buttons->addButton(tr("Organize"), QDialogButtonBox::AcceptRole)->setDefault(true);
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    if (dlg.exec() != QDialog::Accepted) { return; }
    o.order = order->currentData().toString();
    o.descending = descending->isChecked();
    o.group = group->currentData().toString();
    o.spacing = spacing->currentData().toString();
    keep_->organize(o);
}

namespace {
// SP-256 Q3: the Folio ↔ spine travel — the shape moves between the two rects, its proportions turning from one to the other,
// 0.25 s ease out (the glide's curve). Not under Reduce Motion (SP-258 Q6).
class Morph : public QWidget
{
public:
    Morph(QWidget* parent, QRectF from, QRectF to) : QWidget(parent), from_(from), to_(to)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setGeometry(parent->rect());
        auto* a = new QVariantAnimation(this);
        a->setDuration(KeepModel::kGlideMs);
        a->setStartValue(0.0);
        a->setEndValue(1.0);
        a->setEasingCurve(QEasingCurve::OutCubic);
        connect(a, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) { t_ = v.toDouble(); update(); });
        connect(a, &QVariantAnimation::finished, this, &QObject::deleteLater);
        show();
        raise();
        a->start();
    }
protected:
    void paintEvent(QPaintEvent*) override
    {
        const auto mix = [this](double a, double b) { return a + (b - a) * t_; };
        const QRectF r(mix(from_.x(), to_.x()), mix(from_.y(), to_.y()), mix(from_.width(), to_.width()),
                       mix(from_.height(), to_.height()));
        const bool dark = palette().color(QPalette::Window).lightness() < 128;
        QPainter g(this);
        g.setRenderHint(QPainter::Antialiasing);
        QColor edge = palette().color(QPalette::WindowText);
        edge.setAlphaF(0.5);
        g.setPen(QPen(edge, 1));
        g.setBrush(dark ? QColor::fromRgbF(0.32, 0.32, 0.32) : QColor::fromRgbF(0.985, 0.972, 0.945));
        g.drawRoundedRect(r, 2, 2);
    }
private:
    QRectF from_, to_;
    double t_ = 0;
};
} // namespace

void LandingWindow::morph(const QString& id, bool toShelf)
{
    const KeepModel::Work w = keep_->work(id);
    if (w.projectID.isEmpty() || shelf_ == nullptr || keep_->reduceMotion()) { return; }   // SP-258 Q6: it simply arrives
    // Where it comes from, now — before the model moves it.
    QRectF from;
    if (toShelf) {
        from = QRectF(surface_->mapTo(page_, surface_->rectOf(w).topLeft().toPoint()), surface_->rectOf(w).size());
    } else {
        const auto r = shelf_->spineRect(id);
        from = r ? QRectF(shelf_->mapTo(page_, r->topLeft().toPoint()), r->size()) : QRectF(shelf_->geometry().topLeft(), QSizeF(8, 40));
    }
    // Where it goes, once the Keep and the Shelf have taken the change.
    QTimer::singleShot(0, this, [this, id, toShelf, from] {
        QRectF to;
        if (toShelf) {
            const auto r = shelf_->spineRect(id);
            to = r ? QRectF(shelf_->mapTo(page_, r->topLeft().toPoint()), r->size()) : QRectF(shelf_->geometry().topLeft(), QSizeF(8, 40));
        } else {
            const QRectF r = surface_->rectOf(keep_->work(id));
            to = QRectF(surface_->mapTo(page_, r.topLeft().toPoint()), r.size());
        }
        new Morph(page_, from, to);
    });
}

namespace {
// SP-311 (T-0969; the Mac's BeginCeremony.swift): the Mosaic comes apart, the Keep comes into view, the ordered passages gather at the new
// Folio's place, and the real Folio takes theirs. It starts only once the work is made. It covers the page and draws pictures of it, so
// both Grounds stand still and nothing under it is painted. A click or a key ends it at the finished Keep.
class BeginCeremony : public QWidget
{
public:
    static constexpr int kPart = 800, kGather = 1600, kDissolve = 600, kEach = 900, kFade = 300, kPatience = 5000;   // ms

    BeginCeremony(QWidget* window, QWidget* page, MosaicSurface* from, KeepSurface* keep, const QString& id, std::function<void()> toKeep)
        : QWidget(window), page_(page), keep_(keep), id_(id), toKeep_(std::move(toKeep)), parts_(from->parts()), pieces_(from->pieces())
    {
        setObjectName(QStringLiteral("beginCeremony"));
        setAttribute(Qt::WA_OpaquePaintEvent);
        setGeometry(QRect(page->mapTo(window, QPoint()), page->size()));
        from->setBare(true);
        before_ = page->grab();
        from->setBare(false);
        for (MosaicSurface::Piece& p : pieces_) { p.from = from->mapTo(page, p.from.toPoint()); }
        for (MosaicSurface::Part& p : parts_) { p.at += QPointF(from->mapTo(page, QPoint())); }
        connect(&frames_, &QTimer::timeout, this, &BeginCeremony::step);
        frames_.setTimerType(Qt::PreciseTimer);
        qApp->installEventFilter(this);
        show();
        raise();
        clock_.start();
        frames_.start(16);
    }

    void end()
    {
        if (stage_ == Stage::Over) { return; }
        if (stage_ == Stage::Part) { toKeep_(); }
        stage_ = Stage::Over;
        frames_.stop();
        qApp->removeEventFilter(this);
        keep_->withhold({});
        keep_->update();
        DiagnosticLog::note(QStringLiteral("ceremony: %1 pieces, %2 frames, the longest %3 ms, its drawing %4 ms").arg(pieces_.size()).arg(drawn_).arg(longest_).arg(drawing_));
        hide();
        deleteLater();
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QElapsedTimer cost;
        cost.start();
        const double ms = double(clock_.elapsed());
        QPainter g(this);
        g.setRenderHint(QPainter::Antialiasing);
        if (stage_ == Stage::Part) {
            const double t = std::min(ms / kPart, 1.0), k = t * t;   // ease in
            g.drawPixmap(0, 0, before_);
            g.setOpacity(1 - k);
            for (const MosaicSurface::Part& p : std::as_const(parts_)) { g.drawPixmap(p.at + p.drift * k, p.drawn); }
        } else {
            const double e = stage_ == Stage::Gather ? ms : kGather, q = stage_ == Stage::Dissolve ? std::min(ms / kDissolve, 1.0) : 0;
            g.drawPixmap(0, 0, without_);
            if (e < kFade) {
                g.setOpacity(1 - e / kFade);
                g.drawPixmap(0, 0, before_);
            }
            if (q > 0) {
                g.setOpacity(q);
                g.drawPixmap(0, 0, with_);
            }
            g.setOpacity(std::min(e / kFade, 1.0) * (1 - q));
            gather(g, e);
        }
        if (last_.isValid()) { longest_ = std::max(longest_, last_.elapsed()); }
        last_.start();
        drawing_ = std::max(drawing_, cost.elapsed());
        ++drawn_;
    }

    bool eventFilter(QObject* watched, QEvent* event) override
    {
        const QEvent::Type t = event->type();
        if ((watched == page_ && t == QEvent::Resize) || (watched == window() && t == QEvent::Hide)) { end(); return false; }
        if (!watched->isWidgetType() || static_cast<QWidget*>(watched)->window() != window()) { return false; }
        if (t == QEvent::MouseButtonPress) { end(); return watched == this; }
        if (t != QEvent::KeyPress && t != QEvent::ShortcutOverride) { return false; }
        const int key = static_cast<QKeyEvent*>(event)->key();
        if (key == Qt::Key_Control || key == Qt::Key_Shift || key == Qt::Key_Alt || key == Qt::Key_AltGr || key == Qt::Key_Meta || key == Qt::Key_CapsLock) { return false; }
        event->accept();   // the key ends it and does nothing else: Return would open the new work
        if (t == QEvent::KeyPress) { end(); }
        return true;
    }

private:
    enum class Stage { Part, Gather, Dissolve, Over };

    void step()
    {
        const qint64 ms = clock_.elapsed();
        if (stage_ == Stage::Part && ms >= kPart) {
            if (keep_->model()->work(id_).projectID.isEmpty()) {   // its place in the Keep is still being written
                if (ms > kPatience) { end(); }
                return;
            }
            toKeep_();
            keep_->withhold(id_);
            without_ = page_->grab();
            next(Stage::Gather);
        } else if (stage_ == Stage::Gather && ms >= kGather) {
            keep_->withhold({});
            with_ = page_->grab();
            next(Stage::Dissolve);
        } else if (stage_ == Stage::Dissolve && ms >= kDissolve) {
            end();
            return;
        }
        update();
    }

    void next(Stage s)   // nothing moves while its picture is made: the time that took is not the animation's
    {
        stage_ = s;
        clock_.start();
        last_.invalidate();
    }

    // One after another, in their order, all there by kGather: each a strip of the page, as tall as its share of the words.
    void gather(QPainter& g, double ms) const
    {
        const QRectF folio = keep_->rectOf(keep_->model()->work(id_)), page(keep_->mapTo(page_, folio.topLeft().toPoint()), folio.size());
        double total = 0, y = page.top();
        for (const MosaicSurface::Piece& p : pieces_) { total += std::max(p.weight, 1.0); }
        const bool dark = palette().color(QPalette::Window).lightness() < 128;
        QColor edge = palette().color(QPalette::WindowText);
        edge.setAlphaF(0.5f);
        g.setBrush(dark ? QColor::fromRgbF(0.32f, 0.32f, 0.32f) : QColor::fromRgbF(0.985f, 0.972f, 0.945f));
        for (qsizetype i = 0; i < pieces_.size(); ++i) {
            const double h = page.height() * std::max(pieces_[i].weight, 1.0) / total;
            const double start = pieces_.size() > 1 ? double(kGather - kEach) * double(i) / double(pieces_.size() - 1) : 0;
            const double t = std::clamp((ms - start) / kEach, 0.0, 1.0), k = t * t * (3 - 2 * t);
            const QRectF a(pieces_[i].from - QPointF(45, 30), QSizeF(90, 60)), b(page.left(), y, page.width(), h * 0.9);
            const QRectF r(a.topLeft() + (b.topLeft() - a.topLeft()) * k, a.size() + (b.size() - a.size()) * k);
            g.setPen(QPen(edge, std::min(1.0, r.height() / 4)));
            g.drawRoundedRect(r, 2, 2);
            y += h;
        }
    }

    QWidget*                    page_;
    KeepSurface*                keep_;
    QString                     id_;
    std::function<void()>       toKeep_;
    QList<MosaicSurface::Part>  parts_;
    QList<MosaicSurface::Piece> pieces_;
    QPixmap                     before_, without_, with_;   // the Mosaic's page without its tiles; the Keep's without the new Folio, and with it
    Stage                       stage_ = Stage::Part;
    QTimer                      frames_;
    QElapsedTimer               clock_, last_;
    qint64                      longest_ = 0, drawing_ = 0;
    int                         drawn_ = 0;
};
} // namespace

void LandingWindow::beginFromMosaic()
{
    MosaicModel* mosaics = trunkPage_->mosaics();
    if (!mosaics->canBegin()) { return; }
    showError({});
    BeginStoryDialog dlg(&bridge_, env_ != nullptr ? env_->appSupportRoot() : QString(), defaultProjectsFolder_, this, mosaics);
    if (dlg.exec() != QDialog::Accepted || !mosaics->canBegin()) { return; }
    storyNew_ = dlg.newProject();
    storyID_.clear();
    storyMissing_.clear();
    storyMosaic_ = mosaics->openID();
    storyState_ = mosaics->mosaic()->eventID;
    making_ = true;
    storyBar_->setRange(0, 0);
    storyAsks_.start();
    sayStory(tr("Making “%1”…").arg(storyNew_.value(QStringLiteral("title")).toString()));
    mosaics->begin(storyNew_, this, [this](const QVariantMap& r) { storyMade(r); });
}

void LandingWindow::storyMade(const QVariantMap& r)
{
    making_ = false;
    storyAsks_.stop();
    const QString title = storyNew_.value(QStringLiteral("title")).toString(), path = storyNew_.value(QStringLiteral("projectRootPath")).toString();
    storyID_ = r.value(QStringLiteral("projectID")).toString();
    if (storyID_.isEmpty()) {
        sayStory(tr("“%1” could not be begun: %2").arg(title, r.value(QStringLiteral("errorMessage")).toString()));
    } else {
        bridge_.rememberPenName(env_ != nullptr ? env_->appSupportRoot() : QString(), storyNew_.value(QStringLiteral("displayName")).toString());
        // What came with the scenes is shown: without its card a character linked to a scene is nowhere to be seen.
        const QStringList linked = r.value(QStringLiteral("linkedKinds")).toStringList();
        QStringList cards;
        for (const auto& k : ObjectKindScope::kinds(&bridge_)) { if (linked.contains(k.kind)) { cards.append(QStringLiteral("objects.") + k.subdir); } }
        if (!cards.isEmpty()) { InspectorLayoutStore().startWith(&bridge_, path, cards); }
        keep_->admit(storyID_, path);
        storyMissing_ = r.value(QStringLiteral("skipped")).toList();
        // The ceremony is for a writer still looking at the Mosaic as she left it. One who has gone on is told, and stays where she is.
        const MosaicModel* m = trunkPage_->mosaics();
        const bool waiting = isVisible() && !isMinimized() && trunkPage_->surface()->isVisible() && m->openID() == storyMosaic_ && m->mosaic()
                             && m->mosaic()->eventID == storyState_ && m->settled() && m->editingNote().isEmpty() && QApplication::activeModalWidget() == nullptr
                             && QApplication::activePopupWidget() == nullptr && QApplication::mouseButtons() == Qt::NoButton
                             && (QApplication::activeWindow() == nullptr || QApplication::activeWindow() == this);
        const QString missing = storyMissing_.isEmpty() ? QString() : u' ' + tr("Not everything could be linked.");
        if (waiting) { sayStory({}); playBegun(storyID_, true); }
        if (!waiting || !missing.isEmpty()) { sayStory(tr("“%1” has begun. It is in the Keep.").arg(title) + missing); }
    }
    if (storyThen_.isEmpty()) { return; }
    const auto then = [this] { for (const auto& t : std::exchange(storyThen_, {})) { t(); } };
    if (storyID_.isEmpty()) { then(); return; }
    whenInKeep(storyID_, then);   // quitting: not before the Keep has it
    connect(keep_, &KeepModel::errorRaised, this, then, Qt::SingleShotConnection);   // or never will
}

void LandingWindow::whenInKeep(const QString& id, std::function<void()> then)
{
    if (!keep_->work(id).projectID.isEmpty()) { then(); return; }
    auto* until = new QObject(this);
    connect(keep_, &KeepModel::changed, until, [this, id, until, then = std::move(then)] {
        if (keep_->work(id).projectID.isEmpty()) { return; }
        keep_->disconnect(until);
        until->deleteLater();
        then();
    });
}

void LandingWindow::sayStory(const QString& text)
{
    storyText_->setText(text);
    storyBar_->setVisible(making_);
    storyBar_->setAccessibleName(text);
    storyClose_->setVisible(!making_);
    storyShow_->setVisible(!storyID_.isEmpty());
    storySkipped_->setVisible(!storyMissing_.isEmpty());
    story_->setVisible(!text.isEmpty());
    layoutOverlays();
}

void LandingWindow::whenStoryMade(std::function<void()> then)
{
    if (making_) { storyThen_.append(std::move(then)); } else { then(); }
}

void LandingWindow::playBegun(const QString& id, bool ceremony)
{
    keep_->setShelfExpanded(false);
    const auto toKeep = [this, id] {
        setDestination(Destination::Keep);
        keep_->awaken();   // its first sight in this launch: not on top of this
        keep_->endAwakening();
        whenInKeep(id, [this, id] { keep_->select(id); });
        surface_->setFocus();
    };
    if (!ceremony || keep_->reduceMotion()) { toKeep(); return; }
    new BeginCeremony(this, page_, trunkPage_->surface(), surface_, id, toKeep);
}

void LandingWindow::showError(const QString& message)
{
    error_->setText(message);
    error_->setVisible(!message.isEmpty());
    layoutOverlays();
}

void LandingWindow::beginStory()
{
    showError({});
    raiseToFront();
    BeginStoryDialog dlg(&bridge_, env_ != nullptr ? env_->appSupportRoot() : QString(), defaultProjectsFolder_, this);
    if (dlg.exec() != QDialog::Accepted) { return; }   // cancelling changes nothing
    keep_->admit(dlg.projectID(), dlg.projectPath());
    // ⚠️ NO envelope, deliberately: the project was just CREATED; the editor performs the one and only open.
    if (shell_ != nullptr) { shell_->openEditor(dlg.projectPath(), dlg.title()); }
}

void LandingWindow::openExisting(bool admit)
{
    showError({});
    openPath(LastFolder::keepParent(QStringLiteral("project"), bridge_.choosePackage(LastFolder::start(QStringLiteral("project"), defaultProjectsFolder_))),
             admit);
}

void LandingWindow::openPath(const QString& path, bool admit)
{
    if (path.isEmpty() || !openingPath_.isEmpty()) { return; }   // already opening: never a second read
    showError({});
    openingPath_ = path;
    opening_->show();   // before anything is read ([I-0432])
    layoutOverlays();
    // [SP-293] T-0897: a Finder copy of a work in the Keep — ask BEFORE it opens; it may be the wrong copy.
    keep_->findKeptCopy(path, {}, [this, path, admit](const QString& kept) {
        openingAdmits_ = admit && kept.isEmpty();
        openingReplaces_ = false;
        if (!kept.isEmpty()) {
            opening_->hide();
            // Short: a long title ran off the dialog (the user, 2026-12-17). SP-314 Q9, Q13: one version in the Keep, its Shelf counted.
            const QList<KeepModel::Work> works = keep_->works();
            const QString where = std::ranges::any_of(works, [&](const KeepModel::Work& w) { return w.lastPath == kept && keep_->shelf().contains(w.id); }) ? tr("on the Shelf") : tr("in the Keep");
            QMessageBox box(QMessageBox::Question, tr("Another version is in the Keep"),
                            (admit ? tr("Another version of this work is %1, at %2. Set it aside in the Trunk and put “%3” in its place?")
                                   : tr("Another version of this work is %1, at %2. Inkwyn can open “%3” without adding it to the Keep."))
                                .arg(where, kept, QFileInfo(path).fileName()),
                            QMessageBox::NoButton, this);
            box.setObjectName(QStringLiteral("copyQuestion"));
            QPushButton* replace = admit ? box.addButton(tr("Set the Other Aside"), QMessageBox::YesRole) : nullptr;
            QPushButton* open = box.addButton(tr("Open the Copy"), QMessageBox::AcceptRole);
            box.setDefaultButton(box.addButton(QMessageBox::Cancel));
            box.exec();
            openingReplaces_ = replace != nullptr && box.clickedButton() == replace;
            if (box.clickedButton() != open && !openingReplaces_) {
                openingPath_.clear();
                pendingLink_.clear();
                return;
            }
            opening_->show();
            layoutOverlays();
        }
        bridge_.openProjectAsync(path, env_ != nullptr ? env_->appSupportRoot() : QString());
    });
}

void LandingWindow::openWork(const QString& projectID)
{
    const KeepModel::Work w = keep_->work(projectID);   // on the Keep or on the Shelf (it stays there — SP-249 Q13)
    if (!w.projectID.isEmpty()) { openPath(w.lastPath, false); }
}

void LandingWindow::tellWork(const QString& projectID)
{
    const KeepModel::Work w = keep_->work(projectID);
    // SP-279 (T-0848): a new edition told from the Keep shows the Hall once the confirmation closes; unchanged, Cancel, a failure stay.
    if (!w.projectID.isEmpty()) {
        tellProject(w.lastPath, nullptr, [this] { if (destination_ == Destination::Keep) { setDestination(Destination::Hall); } });
    }
}

// Asked once it is known whether the work was told: its editions are read off the UI thread.
void LandingWindow::setAsideWork(const QString& projectID)
{
    const KeepModel::Card card = keep_->card(projectID);
    QString title = card.state == KeepModel::CardState::Ready ? card.summary.value(QStringLiteral("title")).toString()
                                                              : QFileInfo(keep_->work(projectID).lastPath).completeBaseName();
    if (title.isEmpty()) { title = tr("Untitled"); }
    const auto ask = [this, projectID, title](bool told) {
        if (const std::optional<bool> withdraw = askSetAside(title, told)) { keep_->setAside(projectID, *withdraw); }
    };
    AsyncCall::run<bool>(this, [root = arcade_->appSupportRoot(), projectID] {
        ScriviBridge b;
        const QVariantList editions = b.bibliographyListEditions(root).value(QStringLiteral("editions")).toList();
        return std::ranges::any_of(editions, [&](const QVariant& e) {
            return e.toMap().value(QStringLiteral("source")).toMap().value(QStringLiteral("projectID")) == projectID;
        });
    }, ask, [ask] { ask(false); }, AsyncCall::kDefaultTimeoutMs);   // the Hall cannot be read: it is left alone
}

void LandingWindow::tellAStory()
{
    KeepWorkChooser chooser(keep_, this);
    if (chooser.exec() == QDialog::Accepted && !chooser.chosenPath().isEmpty()) { tellProject(chooser.chosenPath()); }
}

void LandingWindow::tellProject(const QString& path, QWidget* dialogParent, std::function<void()> afterNewEdition)
{
    if (path.isEmpty()) { return; }
    QPointer<QWidget> parent = dialogParent != nullptr ? dialogParent : this;
    hall_->whenAsked([this, path, parent, afterNewEdition] {   // SP-277 Q7: a first Tell asks where the Hall is kept
        if (parent.isNull()) { return; }
        TellDialog dlg(&bridge_, env_ != nullptr ? env_->appSupportRoot() : QString(), path, parent);
        bool made = false;
        connect(&dlg, &TellDialog::told, this, [this, &made](bool unchanged, const QString& editionID) {
            made = !unchanged;
            if (made) { hall_->ground()->awaken(editionID); }   // SP-283 Q5: its tree awakens when its tab is next seen
            hall_->load();
        });
        dlg.exec();
        if (made && afterNewEdition) { afterNewEdition(); }   // SP-279: only the Keep's Tell passes one
    });
}

void LandingWindow::showEvent(QShowEvent* event)
{
    QMainWindow::showEvent(event);
    keep_->load();   // each time the Keep appears: what the writer wrote while it was away grows here (SP-247 Q7)
    if (destination_ == Destination::Hall) { hall_->load(); }
    if (destination_ == Destination::Trunk) { trunkPage_->load(); }
}

void LandingWindow::showRestored()
{
    if (env_ != nullptr) {
        const QRect frame = env_->sessionStore().landingFrame();
        if (frame.isValid()) {
            setGeometry(AppEnvironment::clampedOnscreen(frame));
        }
        if (env_->sessionStore().landingMaximized()) {
            showMaximized();
            return;
        }
    }
    show();
}

void LandingWindow::recordGeometry()
{
    if (env_ == nullptr) {
        return;
    }
    const bool maximized = isMaximized();
    const QRect frame = AppEnvironment::recordableFrame(
        maximized ? normalGeometry() : geometry(),
        env_->sessionStore().landingFrame(),
        AppEnvironment::platformReportsWindowPosition());
    env_->sessionStore().recordLanding(frame, maximized);
}

void LandingWindow::raiseToFront()
{
    // ⚠️ THREE CALLS, ALL NEEDED — `show()` restores a hidden or minimised window, `raise()` stacks it, `activateWindow()`
    // gives it focus.
    show();
    raise();
    activateWindow();
}

void LandingWindow::closeEvent(QCloseEvent* event)
{
    // ⚠️ [I-0265] — record FIRST, on every path: a hide (projects still open), a real close, a quit.
    recordGeometry();

    // ⛔ Closing the Keep must NOT quit the app while projects are open ([R-Q3]).
    if (env_ != nullptr && !env_->isQuitting() && !env_->windows().isEmpty()) {
        hide();
        event->ignore();
        return;
    }
    if (making_) {   // [I-0450] the last window: quitting waits for the story, or it would be made and never reach the Keep
        event->ignore();
        if (env_ != nullptr && !env_->isQuitting()) { env_->quitApplication(); }
        return;
    }
    QMainWindow::closeEvent(event);
}

// SP-284 Q6: files or a folder, chosen or dropped — one file previewed in its own dialog, more in one dialog for them all.
void LandingWindow::addToArcade(const QStringList& paths)
{
    if (paths.isEmpty()) { return; }
    QVariantList collections;
    for (const ArcadeSurface::Arch& a : arcade_->arches()) {
        if (a.collection) { collections.append(QVariantMap{{"collectionID", a.id}, {"name", a.name}, {"members", a.members}}); }
    }
    ArcadeAdd::add(this, arcade_->appSupportRoot(), paths, collections, [this](const QString&) { arcade_->load(); },
                   [this](const QVariantMap& inverse, const QString& name) { arcade_->recorded(inverse, name); });   // SP-285 Q1
}

// SP-284 Q7: Get Info… — every field, the cover, the file, the History.
void LandingWindow::arcadeInfo(const QString& collectedID)
{
    const QVariantMap w = arcade_->work(collectedID);
    if (w.isEmpty()) { return; }
    ArcadeInfoDialog d(arcade_->appSupportRoot(), w, this);
    connect(&d, &ArcadeInfoDialog::changed, arcade_, &ArcadeSurface::load);
    d.exec();
}

// I-0421: over the Arcade's sky the destination's name takes the sky's palette (as its Weave does), never the desktop's —
// dark text on a night sky could not be read.
void LandingWindow::tintDestination()
{
    const HallGround* ground = arcade_->ground();
    QColor tint;   // none: the desktop's
    if (destination_ == Destination::Arcade && ground != nullptr && !ground->sky().isEmpty()) {
        tint = ground->light().skyDark ? QColor(Qt::white) : QColor(Qt::black);
    }
    if (tint == destinationTint_ && destinationTinted_) { return; }   // the sky changes every frame of its rise
    destinationTint_ = tint;
    destinationTinted_ = true;
    QPalette p = palette();
    if (tint.isValid()) {
        p.setColor(QPalette::ButtonText, tint);
        p.setColor(QPalette::WindowText, tint);
    }
    destinationButton_->setPalette(p);
    destinationButton_->setIcon(GlyphIcon::icon(glyphName(destination_), GlyphIcon::Drawing::BySize, tint));
}
