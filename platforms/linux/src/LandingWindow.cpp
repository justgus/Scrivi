#include "LandingWindow.hpp"

#include "AppEnvironment.hpp"
#include "BeginStoryDialog.hpp"
#include "GlyphIcon.hpp"
#include "KeepModel.hpp"
#include "KeepSurface.hpp"
#include "ScriviWindow.hpp"

#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QStackedWidget>
#include <QToolButton>
#include <QUndoStack>
#include <QVBoxLayout>

namespace {

struct DestinationInfo { const char* key; const char* name; const char* invitation; };
// SP-246 Q3 (Apple: `Destination` in KeepModel.swift): each its glyph, its name, its invitation. Glyphs provisional (D-06).
constexpr DestinationInfo kDestinations[] = {
    {"keep", "The Keep", "Begin a Story"},
    {"hall", "The Hall", "Tell this story"},
    {"arcade", "The Arcade", "Add a Story"},
    {"trunk", "The Trunk", "Discover a Story"},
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

    // §3.7: Begin a Story, persistent, near the bottom.
    beginButton_ = new QPushButton(tr("Begin a Story"), page_);
    QFont bf = beginButton_->font();
    bf.setPointSizeF(bf.pointSizeF() * 1.2);
    beginButton_->setFont(bf);
    beginButton_->setDefault(true);
    connect(beginButton_, &QPushButton::clicked, this, &LandingWindow::beginStory);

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
    error_->setStyleSheet(QStringLiteral("color: #c0392b"));
    error_->hide();

    setDestination(Destination::Keep);
    ScriviWindow::buildMenuBar(this, nullptr, env_);

    // Exactly ONE of these per `openProjectAsync` (AsyncCall guarantees it), so each clears `openingPath_`.
    connect(&bridge_, &ScriviBridge::projectOpened, this, [this](const QVariantMap& result) {
        const QString path = openingPath_;
        const bool admit = openingAdmits_;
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
        if (admit) { keep_->admit(result.value(QStringLiteral("projectID")).toString(), path); }
        // ⚠️ SP-144 ([I-0232] AC5): the envelope goes with it, so the editor does not open the same project again.
        if (shell_ != nullptr) { shell_->openEditor(path, QFileInfo(path).completeBaseName(), result); }
    });
    connect(&bridge_, &ScriviBridge::projectOpenFailed, this, [this] {   // errorOccurred already said why
        openingPath_.clear();
        opening_->hide();
    });
    connect(&bridge_, &ScriviBridge::projectOpenTimedOut, this, [this] {
        openingPath_.clear();
        opening_->hide();
        // ⚠️ Honest wording: NOT known to be broken — never "missing" or "damaged" ([I-0115]).
        showError(tr("This project is taking longer than expected to open and was left alone. It may be on a slow or "
                     "unreachable drive."));
    });
}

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
    destinationButton_->setIcon(GlyphIcon::icon(glyphName(d)));
    destinationButton_->setText(tr(info(d).name));
    destinationButton_->setAccessibleName(tr("%1 menu").arg(tr(info(d).name)));
    destinationButton_->adjustSize();
    const bool keep = d == Destination::Keep;
    stack_->setCurrentIndex(keep ? 0 : 1);
    beginButton_->setVisible(keep);
    if (!keep) {
        skeletonGlyph_->setPixmap(GlyphIcon::icon(glyphName(d)).pixmap(64, 64));
        skeletonName_->setText(tr(info(d).name));
        skeletonInvitation_->setText(tr(info(d).invitation));
    }
    layoutOverlays();
}

// SP-246 Q8 and the Mac's finished menu (KeepView.swift): the Keep's commands, Settings, then the four destinations.
// Organize… and the Shelf join with their Sprint (S3).
void LandingWindow::buildDestinationMenu()
{
    QMenu* m = destinationMenu_;
    m->clear();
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
    }
    m->addAction(tr("Inkwyn Settings…"), this, [this] {
        if (auto* a = findChild<QAction*>(QStringLiteral("appSettingsAction"))) { a->trigger(); }
    });
    m->addSeparator();
    for (const Destination d : {Destination::Keep, Destination::Hall, Destination::Arcade, Destination::Trunk}) {
        QAction* a = m->addAction(GlyphIcon::icon(glyphName(d)), tr(info(d).name), this, [this, d] { setDestination(d); });
        a->setCheckable(true);
        a->setChecked(d == destination_);   // choosing the current one again only dismisses the menu (UX-03)
    }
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
    beginButton_->adjustSize();
    beginButton_->move((s.width() - beginButton_->width()) / 2, s.height() - beginButton_->height() - 24);
    beginButton_->raise();
    const int w = std::min(s.width() - 64, 560);
    opening_->setGeometry((s.width() - w) / 2, 64, w, opening_->sizeHint().height());
    opening_->raise();
    error_->setGeometry((s.width() - w) / 2, 64 + opening_->sizeHint().height(), w, error_->heightForWidth(w) + 8);
    error_->raise();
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
    openPath(bridge_.choosePackage(defaultProjectsFolder_), admit);
}

void LandingWindow::openPath(const QString& path, bool admit)
{
    if (path.isEmpty() || !openingPath_.isEmpty()) { return; }   // already opening: never a second read
    showError({});
    openingPath_ = path;
    openingAdmits_ = admit;
    opening_->show();
    layoutOverlays();
    bridge_.openProjectAsync(path, env_ != nullptr ? env_->appSupportRoot() : QString());
}

void LandingWindow::openWork(const QString& projectID)
{
    for (const KeepModel::Work& w : keep_->surfaceWorks()) {
        if (w.projectID == projectID) { openPath(w.lastPath, false); }
    }
}

void LandingWindow::showEvent(QShowEvent* event)
{
    QMainWindow::showEvent(event);
    keep_->load();   // each time the Keep appears: what the writer wrote while it was away grows here (SP-247 Q7)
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
    QMainWindow::closeEvent(event);
}
