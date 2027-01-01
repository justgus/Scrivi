// hall_smoke — EP-068 S1 (SP-276, T-0836–T-0839): the Hall on Linux, offscreen, through the real LandingWindow.
//
//   §1 the empty Hall: its placeholder (glyph, name, invitation) and Tell a Story; the Keep's Begin a Story hidden (AC2)
//   §2 Tell this story…: in the Folio's menu; the confirmation says what is preserved and the tab it joins; Cancel writes
//      nothing; Tell makes one edition, quietly; a second Tell of the unchanged work makes none (AC3, Q5)
//   §3 the Hall shows it: a tab per pen name, a cover per edition, each named to AT-SPI (AC2, Q2, Q3, Q8)
//   §4 Read this Work: Return on a cover opens its own window, read-only, in the edition's typography; a second open brings
//      the same window; its place comes back after closing and reopening (AC4, Q4)
//   §5 Return to Production… only for a work the Keep knows; it asks the Keep to open it (AC5, Q6)
//   §6 the duplicates: offered when the Hall finds them; Remove leaves the earliest (AC5, Q7)
//   §7 File ▸ Tell this Story… exists, for a project window only
//   §8 SP-277 (T-0843): asked once where the Hall is kept; a folder chosen, the copy offered and made; Settings ▸ Hall says where;
//      the folder gone: the Hall says so and Tell is refused; back: the Hall again; Use This Device
//   §9 SP-278 (T-0844–T-0847): the commands where Q4 puts them; Add a Completed Work… (cancel, admit, admit again, a PDF kept);
//      the admission dialog's fields and AT-SPI names; a PDF read in the desktop's viewer as a copy; Make a Working Copy…;
//      Edition History… and Literary Information…; Export Work ▸ in each format and The Original…; Export Bibliography ▸
//   §10 SP-279 (T-0848): a NEW edition told from the Keep shows the Hall when the confirmation closes; Cancel and an unchanged
//      work stay in the Keep (the File menu's Tell, §2, still does not move)
//   §11 SP-281 (T-0851–T-0854): the Hall's own Undo, by destination; a move, the drop zones, a Group made, opened, renamed,
//      taken apart; Organize… with each work's editions grouped, the latest on top, and the spacing; Find…
//   §12 SP-282 (T-0855–T-0857): the tree drawn and its study; Settings ▸ Hall; the Hall's Ground and Weave
//   §13 SP-283 (T-0858, T-0859): the Mac's breeze, gust for gust; roots and trunk still; loose leaves fall once; stillness
//      between gusts; the frame cost by detail; pressure; Ambient Activity; a Tell's awakening; the first showing, ended by a key
//
//   argv[1] = scratch dir. $XDG_DATA_HOME drives appSupportRoot; offscreen (set by the script).

#include "LastFolder.hpp"
#include "AppEnvironment.hpp"
#include "AppSupport.hpp"
#include "HallReader.hpp"
#include "HallDialogs.hpp"
#include "HallGround.hpp"
#include "GroupPresenter.hpp"
#include "HallSurface.hpp"
#include "HallTell.hpp"
#include "HallTree.hpp"
#include "KeepModel.hpp"
#include "KeepSurface.hpp"
#include "LandingWindow.hpp"
#include "ManuscriptTypography.hpp"
#include "ScriviBridge.hpp"

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <QSettings>
#include <QAccessible>
#include <QAction>
#include <QApplication>
#include <QDateTime>
#include <QElapsedTimer>
#include <QDialogButtonBox>
#include <QGroupBox>
#include <QLineEdit>
#include <QToolButton>
#include <QLabel>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QListWidget>
#include <QMenu>
#include <QPlainTextEdit>
#include <QAbstractButton>
#include <QPushButton>
#include <QScrollBar>
#include <QSignalSpy>
#include <QStackedWidget>
#include <QTabBar>
#include <QTextBlock>
#include <QTest>
#include <QTimer>

#include <cmath>
#include <cstdio>
#include <QUndoStack>
#include <algorithm>
#include <QPainter>
#include <QFontMetrics>
#include <QCheckBox>
#include <QComboBox>
#include "KeepSettings.hpp"
#include <functional>

namespace {

int failures = 0;

void check(bool cond, const QString& what)
{
    if (!cond) {
        std::printf("FAIL: %s\n", qUtf8Printable(what));
        ++failures;
    }
}

// Polls for the next modal of type T and runs `step` on it until it returns true (a dialog driven across its states).
template <class T>
void whenModal(std::function<bool(T*)> step)
{
    auto* t = new QTimer;
    t->setInterval(50);
    QObject::connect(t, &QTimer::timeout, [t, step] {
        if (auto* d = qobject_cast<T*>(QApplication::activeModalWidget()); d != nullptr && step(d)) {
            t->stop();
            t->deleteLater();
        }
    });
    t->start();
}

QAbstractButton* button(QWidget* w, const QString& text)
{
    for (QAbstractButton* b : w->findChildren<QAbstractButton*>()) {
        if (b->text() == text) { return b; }
    }
    return nullptr;
}

// Tells `path` through the dialog: Cancel (`cancel`), or Tell then Done. Returns what the dialog said: before, then after.
QStringList tellThrough(LandingWindow& w, const QString& path, bool cancel, const std::function<void()>& start = {})
{
    QStringList said;
    int state = 0;
    whenModal<TellDialog>([&](TellDialog* d) {
        if (d->message().startsWith(QStringLiteral("This work cannot")) || d->message().startsWith(QStringLiteral("It was not told"))) {
            said.append(d->message());   // a failure: say so, never hang
            d->reject();
            return true;
        }
        if (state == 0 && d->hasSummary() && d->tellButton()->isEnabled()) {
            said.append(d->message());
            if (cancel) { d->reject(); return true; }
            d->tellButton()->click();
            state = 1;
        } else if (state == 1 && button(d, QStringLiteral("Done")) != nullptr) {
            said.append(d->message());
            button(d, QStringLiteral("Done"))->click();
            return true;
        }
        return false;
    });
    if (start) { start(); } else { w.tellProject(path); }   // SP-279: the Keep's own Tell, through its menu's signal
    return said;
}

QStringList editionIDs(ScriviBridge& b, const QString& root)
{
    QStringList out;
    for (const QVariant& e : b.bibliographyListEditions(root).value(QStringLiteral("editions")).toList()) {
        out.append(e.toMap().value(QStringLiteral("editionID")).toString());
    }
    return out;
}

// The actions of the next popup menu, read and then closed.
QStringList nextMenu(const std::function<void()>& open)
{
    QStringList names;
    QTimer::singleShot(150, [&] {
        if (auto* m = qobject_cast<QMenu*>(QApplication::activePopupWidget())) {
            for (QAction* a : m->actions()) { names.append(a->text() + (a->isEnabled() ? QString() : QStringLiteral(" (off)"))); }
            m->close();
        }
    });
    open();
    return names;
}

} // namespace

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    QApplication::setOrganizationName(QStringLiteral("CaposoftHallSmoke"));   // the reader's place: never the real app's
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    if (argc < 2) {
        std::fprintf(stderr, "usage: hall_smoke <scratchDir>\n");
        return 2;
    }
    const QString scratch = QString::fromUtf8(argv[1]);
    QDir().mkpath(scratch);
    const QString appSupport = scrivi::linux_app::appSupportRoot();
    QDir().mkpath(appSupport);
    ScriviBridge bridge;
    bridge.bootstrap(QStringLiteral("Hall Tester"), appSupport);
    const QString first = scratch + QStringLiteral("/first.inkwyn");
    const QString firstID = bridge.createProject(first, appSupport, QStringLiteral("The First Work"), QStringLiteral("first"))
                                .value(QStringLiteral("projectID")).toString();

    AppEnvironment env(appSupport);
    LandingWindow w(&env, scratch);
    env.setLandingWindow(&w);
    w.show();
    KeepModel* keep = w.keep();
    keep->admit(firstID, first);
    check(QTest::qWaitFor([&] { return keep->card(firstID).state == KeepModel::CardState::Ready; }, 15000),
          QStringLiteral("the work is in the Keep"));
    HallSurface* hall = w.hall();
    auto* stack = w.findChild<QStackedWidget*>();
    hall->confirmCollapse = [](const QString&) { return false; };   // §6 sets its own
    int askedWhere = 0;   // §8: the one-time question, answered "this device"
    hall->askFolder = [&] { ++askedWhere; hall->chooseFolder(QString()); };

    // ── §1 the empty Hall ─────────────────────────────────────────────────────────────────────────────────────────────
    w.setDestination(LandingWindow::Destination::Hall);
    check(QTest::qWaitFor([&] { return hall->isLoaded(); }, 10000) && hall->isEmpty(), QStringLiteral("§1 the Hall is read, empty"));
    check(stack->currentIndex() == 1, QStringLiteral("§1 the empty Hall shows its placeholder"));
    check(QTest::qWaitFor([&] { return hall->folder().value(QStringLiteral("asked")).toBool(); }, 10000) && askedWhere == 1,
          QStringLiteral("§8 the first Hall asks where its editions are kept, once"));
    check(button(&w, QStringLiteral("Tell a Story")) != nullptr && button(&w, QStringLiteral("Tell a Story"))->isVisible() &&
              !button(&w, QStringLiteral("Begin a Story"))->isVisible(),
          QStringLiteral("§1 Tell a Story, not Begin a Story"));

    // ── §2 Tell this story… ───────────────────────────────────────────────────────────────────────────────────────────
    w.setDestination(LandingWindow::Destination::Keep);
    auto* surface = w.findChild<KeepSurface*>();
    const QStringList folioMenu = nextMenu([&] { surface->showMenuFor(firstID, surface->mapToGlobal(QPoint(10, 10))); });
    check(folioMenu.contains(QStringLiteral("Tell this Story…")), QStringLiteral("§2 the Folio's menu offers Tell this Story… (%1)")
                                                                     .arg(folioMenu.join(QStringLiteral(", "))));
    QStringList said = tellThrough(w, first, true);
    check(said.value(0).contains(QStringLiteral("The First Work")) && said.value(0).contains(QStringLiteral("words")) &&
              said.value(0).contains(QStringLiteral("It will join: ")),
          QStringLiteral("§2 the confirmation: title, words, the tab it joins (%1)").arg(said.value(0)));
    check(editionIDs(bridge, appSupport).isEmpty(), QStringLiteral("§2 Cancel writes nothing"));
    said = tellThrough(w, first, false);
    check(said.value(1).contains(QStringLiteral("was told")), QStringLiteral("§2 told, quietly (%1)").arg(said.value(1)));
    const QStringList told = editionIDs(bridge, appSupport);
    check(told.size() == 1, QStringLiteral("§2 one edition"));
    check(w.destination() == LandingWindow::Destination::Keep, QStringLiteral("§2 no navigation after a Tell"));
    said = tellThrough(w, first, false);
    check(said.value(1).contains(QStringLiteral("has changed since it was last told")) && editionIDs(bridge, appSupport).size() == 1,
          QStringLiteral("§2 an unchanged work makes no edition (%1)").arg(said.value(1)));

    // ── §3 the Hall shows it ──────────────────────────────────────────────────────────────────────────────────────────
    w.setDestination(LandingWindow::Destination::Hall);
    check(QTest::qWaitFor([&] { return !hall->isEmpty() && stack->currentIndex() == 2; }, 10000), QStringLiteral("§3 the grid shows"));
    const QVariantList tabs = bridge.hallGet(appSupport).value(QStringLiteral("tabs")).toList();
    check(hall->tabBar()->count() == tabs.size() && hall->tabBar()->tabText(0) == tabs.value(0).toMap().value(QStringLiteral("name")).toString(),
          QStringLiteral("§3 the tabs are hall_get's, named by pen name"));
    check(hall->grid()->count() == 1, QStringLiteral("§3 one cover"));
    QAccessibleInterface* a = QAccessible::queryAccessibleInterface(hall->grid());
    QString spoken;
    for (int i = 0; a != nullptr && i < a->childCount(); ++i) {
        if (a->child(i)->text(QAccessible::Name).contains(QStringLiteral("told on"))) { spoken = a->child(i)->text(QAccessible::Name); }
    }
    check(spoken.startsWith(QStringLiteral("The First Work")), QStringLiteral("§3 the cover's AT-SPI name (%1)").arg(spoken));

    // ── §4 Read this Work ─────────────────────────────────────────────────────────────────────────────────────────────
    hall->grid()->setFocus();
    hall->grid()->setCurrentRow(0);
    QTest::keyClick(hall->grid(), Qt::Key_Return);
    check(QTest::qWaitFor([&] { return HallReader::find(told.value(0)) != nullptr; }, 10000), QStringLiteral("§4 Return reads it"));
    HallReader* reader = HallReader::find(told.value(0));
    check(reader != nullptr && reader->isWindow() && reader->view()->isReadOnly() &&
              reader->view()->toPlainText().contains(QStringLiteral("The First Work")),
          QStringLiteral("§4 its own window, read-only, the edition's text"));
    check(reader != nullptr && reader->view()->font().family() == ManuscriptTypography().bodyFont().family(),
          QStringLiteral("§4 the default typography (no typography recorded)"));
    HallReader::open(appSupport, told.value(0));
    QTest::qWait(300);
    int readers = 0;
    for (QWidget* t : QApplication::topLevelWidgets()) { readers += qobject_cast<HallReader*>(t) != nullptr && t->isVisible(); }
    check(readers == 1, QStringLiteral("§4 a second open brings the same window"));
    if (reader != nullptr) { reader->close(); }

    // A long admitted work, to have somewhere to scroll.
    const QString md = scratch + QStringLiteral("/long.md");
    {
        QFile f(md);
        check(f.open(QIODevice::WriteOnly), QStringLiteral("could not open a file (line 265)"));
        f.write("# A Long Work\n\n");
        for (int i = 0; i < 400; ++i) { f.write(QStringLiteral("Paragraph %1 of a long admitted work, *with* emphasis.\n\n").arg(i).toUtf8()); }
    }
    const QString longID = bridge.bibliographyAdmit(appSupport, md, {{"title", "A Long Work"}}).value("edition").toMap()
                               .value("editionID").toString();
    HallReader::open(appSupport, longID);
    check(QTest::qWaitFor([&] { return HallReader::find(longID) != nullptr; }, 10000), QStringLiteral("§4 the long work opens"));
    reader = HallReader::find(longID);
    int kept = 0;
    if (reader != nullptr) {
        QTest::qWait(200);
        QScrollBar* bar = reader->view()->verticalScrollBar();
        bar->setValue(bar->maximum() / 2);
        QTest::qWait(100);
        kept = reader->topPosition();
        reader->close();
    }
    check(kept > 0 && HallReader::place(longID) == kept, QStringLiteral("§4 the place is kept on close (%1)").arg(kept));
    HallReader::open(appSupport, longID);
    check(QTest::qWaitFor([&] { return HallReader::find(longID) != nullptr; }, 10000), QStringLiteral("§4 reopened"));
    reader = HallReader::find(longID);
    QTest::qWait(300);
    const int back = reader != nullptr ? reader->topPosition() : -1;
    const QTextDocument* doc = reader != nullptr ? reader->view()->document() : nullptr;
    check(doc != nullptr && doc->findBlock(back).blockNumber() == doc->findBlock(kept).blockNumber(),
          QStringLiteral("§4 the place comes back (%1, was %2)").arg(back).arg(kept));
    if (reader != nullptr) { reader->close(); }

    // ── §5 Return to Production… ──────────────────────────────────────────────────────────────────────────────────────
    hall->load();
    check(QTest::qWaitFor([&] { return !hall->edition(longID).isEmpty(); }, 10000), QStringLiteral("§5 the admitted work is in the Hall"));
    const QStringList toldMenu = nextMenu([&] { hall->showMenuFor(told.value(0), QPoint(10, 10)); });
    check(toldMenu.contains(QStringLiteral("Return to Production…")) && toldMenu.contains(QStringLiteral("Read this Work")),
          QStringLiteral("§5 a told work the Keep knows: Return to Production… (%1)").arg(toldMenu.join(QStringLiteral(", "))));
    const QStringList admittedMenu = nextMenu([&] { hall->showMenuFor(longID, QPoint(10, 10)); });
    check(!admittedMenu.isEmpty() && !admittedMenu.contains(QStringLiteral("Return to Production…")),
          QStringLiteral("§5 a work the Keep does not know: none (%1)").arg(admittedMenu.join(QStringLiteral(", "))));
    QSignalSpy returned(hall, &HallSurface::returnRequested);
    QTimer::singleShot(150, [] {
        if (auto* m = qobject_cast<QMenu*>(QApplication::activePopupWidget())) {
            for (QAction* act : m->actions()) {
                if (act->text() == QStringLiteral("Return to Production…")) { act->trigger(); }
            }
            m->close();
        }
    });
    hall->showMenuFor(told.value(0), QPoint(10, 10));
    check(returned.size() == 1 && returned.at(0).at(0).toString() == firstID, QStringLiteral("§5 it returns to the work's project"));

    // ── §6 the duplicates ─────────────────────────────────────────────────────────────────────────────────────────────
    // A second, identical telling, as an older build could leave: the edition copied under a new ID, told a minute later.
    const QString world = bridge.bibliographyListEditions(appSupport).value(QStringLiteral("worldPath")).toString();
    const QString original = told.value(0), copy = original + QStringLiteral("dup");
    QFile json(world + QStringLiteral("/editions/") + original + QStringLiteral(".json"));
    check(json.open(QIODevice::ReadOnly), QStringLiteral("could not open a file (line 320)"));
    QJsonObject e = QJsonDocument::fromJson(QString::fromUtf8(json.readAll()).replace(original, copy).toUtf8()).object();
    json.close();
    e.insert(QStringLiteral("toldAt"), QDateTime::fromString(e.value(QStringLiteral("toldAt")).toString(), Qt::ISODateWithMs)
                                           .addSecs(60).toString(Qt::ISODateWithMs));
    QFile out(world + QStringLiteral("/editions/") + copy + QStringLiteral(".json"));
    check(out.open(QIODevice::WriteOnly), QStringLiteral("could not open a file (line 326)"));
    out.write(QJsonDocument(e).toJson());
    out.close();
    QDir().mkpath(world + QStringLiteral("/editions/") + copy);
    for (const QString& f : QDir(world + QStringLiteral("/editions/") + original).entryList(QDir::Files)) {
        QFile::copy(world + QStringLiteral("/editions/") + original + QLatin1Char('/') + f,
                    world + QStringLiteral("/editions/") + copy + QLatin1Char('/') + f);
    }
    const int covers = hall->grid()->count();   // before the duplicate is read
    QString asked;
    hall->confirmCollapse = [&](const QString& message) { asked = message; return true; };
    hall->load();
    check(QTest::qWaitFor([&] { return !asked.isEmpty(); }, 10000) && asked.contains(QStringLiteral("The First Work")),
          QStringLiteral("§6 the duplicate is offered, named (%1)").arg(asked));
    check(QTest::qWaitFor([&] { return !editionIDs(bridge, appSupport).contains(copy); }, 10000) &&
              editionIDs(bridge, appSupport).contains(original),
          QStringLiteral("§6 Remove deletes the duplicate; the earliest stays"));

    // ── §7 File ▸ Tell this Story… ────────────────────────────────────────────────────────────────────────────────────
    auto* fileTell = w.findChild<QAction*>(QStringLiteral("tellThisStoryAction"));
    check(fileTell != nullptr && !fileTell->isEnabled(), QStringLiteral("§7 File ▸ Tell this Story… exists, off without a project"));

    // ── §8 the Hall's folder (SP-277) ──────────────────────────────────────────────────────────────────────────────────
    check(askedWhere == 1, QStringLiteral("§8 never asked again (%1)").arg(askedWhere));
    const QString shared = scratch + QStringLiteral("/shared");
    QDir().mkpath(shared);
    const int onDevice = static_cast<int>(editionIDs(bridge, appSupport).size());
    int offered = 0;
    hall->confirmCopy = [&](int n) { offered = n; return true; };
    hall->chooseFolder(shared);
    const QString copiedPath = shared + QStringLiteral("/Bibliography.inkwynworld/editions/") + original + QStringLiteral(".json");
    const bool landed = QTest::qWaitFor([&] { return QFile::exists(copiedPath) && hall->grid()->count() > 0; }, 15000);
    // The first edition lands before the rest: a second copy waits on the first (one lock) and finds nothing left (SP-285 CI).
    check(landed && bridge.hallFolderCopyIn(appSupport).value(QStringLiteral("copied")).toInt() == 0 && offered == onDevice &&
              editionIDs(bridge, appSupport).size() == onDevice,
          QStringLiteral("§8 a folder chosen: the copy offered (%1 of %2) and made; the Hall reads it").arg(offered).arg(onDevice));
    const int shown = covers;   // on a slow machine the grid still shows §6's duplicate here
    check(QTest::qWaitFor([&] { return hall->grid()->count() == shown; }, 10000), QStringLiteral("§8 the folder's editions are shown"));
    check(bridge.hallFolderGet(appSupport).value(QStringLiteral("folder")).toString() == shared, QStringLiteral("§8 the folder is kept"));
    QWidget* pane = hall->settingsPane(nullptr);
    auto* where = pane->findChild<QLabel*>(QStringLiteral("hallFolderPath"));
    check(QTest::qWaitFor([&] { return where != nullptr && where->text().contains(shared); }, 10000),
          QStringLiteral("§8 Settings ▸ Hall says where (%1)").arg(where != nullptr ? where->text() : QString()));
    delete pane;

    QDir().rename(shared, shared + QStringLiteral("-away"));   // unmounted
    hall->load();
    check(QTest::qWaitFor([&] { return hall->isUnavailable() && stack->currentIndex() == 2; }, 10000) &&
              hall->findChild<QWidget*>(QStringLiteral("hallUnavailable"))->isVisible(),
          QStringLiteral("§8 the folder gone: the Hall says so"));
    check(bridge.bibliographyTell(appSupport, first).value(QStringLiteral("errorDetail")).toString() == QLatin1String("hallFolderUnavailable") &&
              !QDir(shared).exists(),
          QStringLiteral("§8 Tell refused with the reason; nothing made in the folder's place"));
    QDir().rename(shared + QStringLiteral("-away"), shared);
    hall->load();
    check(QTest::qWaitFor([&] { return !hall->isUnavailable() && hall->grid()->count() == shown && hall->grid()->isVisible(); }, 10000),
          QStringLiteral("§8 back: the Hall again"));

    // SP-314 live pass, V5: a folder that answers but reads slowly — a pipe among the editions holds every read of them until it closes.
    {
        const QByteArray slow = QFile::encodeName(shared + QStringLiteral("/Bibliography.inkwynworld/editions/slow.json"));
        const int pipe = ::mkfifo(slow.constData(), 0600) == 0 ? ::open(slow.constData(), O_RDWR) : -1;
        const auto tell = hall->tell;
        QStringList told;
        hall->tell = [&told](const QString&, const QString& text) { told.append(text); };
        const QString project = firstID;
        hall->load();
        hall->setWithdrawn(project, true);
        QTest::qWait(6500);
        check(pipe >= 0 && !hall->isUnavailable() && hall->grid()->count() == shown && told.isEmpty(),
              QStringLiteral("§8 a slow folder: after 6.5 s the Hall still shows its editions, and nothing is said to have failed (%1 of %2; %3)")
                  .arg(hall->grid()->count()).arg(shown).arg(told.join(QLatin1String("; "))));
        ::unlink(slow.constData());
        ::close(pipe);
        check(QTest::qWaitFor([&] { return hall->grid()->count() < shown; }, 10000) && told.isEmpty(),
              QStringLiteral("§8 …and the change lands when the folder answers"));
        hall->setWithdrawn(project, false);
        check(QTest::qWaitFor([&] { return hall->grid()->count() == shown; }, 10000) && told.isEmpty(), QStringLiteral("§8 …and is taken back"));
        hall->tell = tell;
    }

    // L2: a file dialog opens where it was last used, else where any was, else at home; a folder that has gone is passed over.
    {
        const QString a = QStringLiteral("smokeA"), b = QStringLiteral("smokeB");
        QSettings().remove(QStringLiteral("lastFolder"));
        const bool home = LastFolder::start(a) == QDir::homePath();
        LastFolder::keepParent(a, shared + QStringLiteral("/book.epub"));
        const bool any = LastFolder::start(b) == shared && LastFolder::start(b, appSupport) == appSupport;
        LastFolder::keep(b, appSupport);
        const bool own = LastFolder::start(a) == shared && LastFolder::start(b) == appSupport;
        LastFolder::keepParent(b, QString());   // cancelled
        const bool cancelled = LastFolder::start(b) == appSupport;
        LastFolder::keep(b, shared + QStringLiteral("/gone"));
        check(home && any && own && cancelled && LastFolder::start(b) == QDir::homePath(),
              QStringLiteral("a file dialog's folder is remembered (%1%2%3%4)").arg(home).arg(any).arg(own).arg(cancelled));
        QSettings().remove(QStringLiteral("lastFolder"));
    }

    hall->chooseFolder(QString());
    check(QTest::qWaitFor([&] { return bridge.hallFolderGet(appSupport).value(QStringLiteral("folder")).toString().isEmpty(); }, 10000) &&
              QTest::qWaitFor([&] { return hall->grid()->count() == shown; }, 10000),
          QStringLiteral("§8 Use This Device: this device's Hall, as it was"));

    // ── §9 works finished elsewhere, the records, the exports (SP-278) ─────────────────────────────────────────────────
    QStringList told9;   // what the Hall told the writer: a failure here is a defect
    hall->tell = [&](const QString& title, const QString& text) { told9.append(title + QStringLiteral(": ") + text); };
    const auto edition = [&](const std::function<bool(const QVariantMap&)>& pick) {
        for (const QVariant& v : bridge.bibliographyListEditions(appSupport).value(QStringLiteral("editions")).toList()) {
            if (pick(v.toMap())) { return v.toMap(); }
        }
        return QVariantMap{};
    };
    const auto titled = [&](const QString& title) {
        return edition([&](const QVariantMap& e) { return e.value(QStringLiteral("displayName")).toString() == title; });
    };
    check(QTest::qWaitFor([&] { return hall->edition(original).value(QStringLiteral("editionID")).toString() == original; }, 10000), QStringLiteral("waited in vain (line 398)"));

    // The commands (Q4): the cover's, and the destination menu's.
    QMenu coverMenu;
    hall->addEditionCommands(&coverMenu, original);
    QStringList coverNames;
    for (QAction* a : coverMenu.actions()) { coverNames.append(a->text()); }
    check(coverNames.contains(QStringLiteral("Read this Work")) && coverNames.contains(QStringLiteral("Export Work")) &&
              coverNames.contains(QStringLiteral("Edition History…")) && coverNames.contains(QStringLiteral("Literary Information…")) &&
              !coverNames.contains(QStringLiteral("Make a Working Copy…")),
          QStringLiteral("§9 a told cover's commands (%1)").arg(coverNames.join(QStringLiteral(", "))));
    hall->grid()->setCurrentRow(0);
    auto* destinationButton = w.findChild<QToolButton*>();
    QMenu* destination = destinationButton != nullptr ? destinationButton->menu() : nullptr;
    QStringList destinationNames;
    if (destination != nullptr) {
        QMetaObject::invokeMethod(destination, "aboutToShow");
        for (QAction* a : destination->actions()) { destinationNames.append(a->text()); }
    }
    check(destinationNames.contains(QStringLiteral("Add a Completed Work…")) && destinationNames.contains(QStringLiteral("Export Bibliography")) &&
              destinationNames.contains(QStringLiteral("Edition History…")),
          QStringLiteral("§9 the destination menu: Add a Completed Work…, Export Bibliography, the chosen cover's (%1)")
              .arg(destinationNames.join(QStringLiteral(", "))));

    // Add a Completed Work… — Cancel writes nothing.
    const QString finished = scratch + QStringLiteral("/finished.md");
    {
        QFile f(finished);
        check(f.open(QIODevice::WriteOnly), QStringLiteral("could not open a file (line 426)"));
        f.write("# Finished\n\nOnce upon a time there was a story, and it was finished, and it was kept.\n");
    }
    const int before9 = static_cast<int>(editionIDs(bridge, appSupport).size());
    QVariantMap preview9;
    QString pen9;
    hall->chooseCompletedWork = [&] { return finished; };
    hall->confirmAdmission = [&](const QString&, const QVariantMap& p, const QString& pen, QVariantMap&) {
        preview9 = p;
        pen9 = pen;
        return false;
    };
    hall->addCompletedWork();
    check(QTest::qWaitFor([&] { return !preview9.isEmpty(); }, 15000) && preview9.contains(QStringLiteral("wordCount")) &&
              editionIDs(bridge, appSupport).size() == before9,
          QStringLiteral("§9 the preview read the file; Cancel admits nothing"));

    // The admission dialog: filled from the preview, the default pen name first, named to AT-SPI.
    {
        AdmitDialog dlg(QStringLiteral("finished.md"), preview9, pen9, &w);
        auto* title = dlg.findChild<QLineEdit*>(QStringLiteral("admitTitle"));
        auto* authors = dlg.findChild<QListWidget*>(QStringLiteral("admitAuthors"));
        check(title != nullptr && title->accessibleName() == QStringLiteral("Title") && !title->text().isEmpty() &&
                  authors != nullptr && authors->accessibleName() == QStringLiteral("Authors") &&
                  dlg.findChild<QCheckBox*>(QStringLiteral("admitWorkingCopy")) != nullptr &&
                  dlg.answers().value(QStringLiteral("authors")).toStringList() == (pen9.isEmpty() ? QStringList{} : QStringList{pen9}),
              QStringLiteral("§9 the admission dialog: its fields, the default pen name (%1)").arg(pen9));
    }

    // Admit, then Admit Again.
    hall->confirmAdmission = [&](const QString&, const QVariantMap& p, const QString&, QVariantMap& a) {
        preview9 = p;
        a = {{QStringLiteral("title"), QStringLiteral("The Finished Work")}, {QStringLiteral("subtitle"), QStringLiteral("A Tale")},
             {QStringLiteral("authors"), QStringList{QStringLiteral("Hall Tester"), QStringLiteral("A Coauthor")}},
             {QStringLiteral("form"), QStringLiteral("shortStory")}, {QStringLiteral("workingCopy"), false}};
        return true;
    };
    QSignalSpy admittedSpy(hall, &HallSurface::admitted);
    hall->admit(finished);
    check(QTest::qWaitFor([&] { return admittedSpy.count() == 1; }, 20000) && !titled(QStringLiteral("The Finished Work")).isEmpty(),
          QStringLiteral("§9 admitted: an edition titled as asked"));
    const QVariantMap admittedMd = titled(QStringLiteral("The Finished Work"));
    hall->admit(finished);
    check(QTest::qWaitFor([&] { return admittedSpy.count() == 2; }, 20000) && preview9.contains(QStringLiteral("alreadyAdmitted")) &&
              editionIDs(bridge, appSupport).size() == before9 + 2,
          QStringLiteral("§9 the same file again: the preview says so, Admit Again admits it"));

    // A PDF is kept, not read; Read this Work opens a COPY in the desktop's viewer.
    const QString keptPdf = scratch + QStringLiteral("/kept.pdf");
    {
        QFile f(keptPdf);
        check(f.open(QIODevice::WriteOnly), QStringLiteral("could not open a file (line 477)"));
        f.write("%PDF-1.4\n1 0 obj << /Type /Catalog >> endobj\ntrailer << /Root 1 0 R >>\n%%EOF\n");
    }
    hall->confirmAdmission = [&](const QString&, const QVariantMap& p, const QString&, QVariantMap& a) {
        preview9 = p;
        a = {{QStringLiteral("title"), QStringLiteral("The Kept Work")}, {QStringLiteral("authors"), QStringList{QStringLiteral("Hall Tester")}},
             {QStringLiteral("form"), QStringLiteral("novel")}};
        return true;
    };
    hall->admit(keptPdf);
    check(QTest::qWaitFor([&] { return admittedSpy.count() == 3; }, 20000) && !preview9.contains(QStringLiteral("wordCount")),
          QStringLiteral("§9 a PDF admitted, its words not counted (%1)").arg(told9.join(QStringLiteral(" | "))));
    const QVariantMap pdf = titled(QStringLiteral("The Kept Work"));
    const QString pdfID = pdf.value(QStringLiteral("editionID")).toString();
    check(QTest::qWaitFor([&] { return !hall->edition(pdfID).isEmpty(); }, 10000), QStringLiteral("waited in vain (line 491)"));
    QString opened;
    hall->openExternally = [&](const QString& path) { opened = path; return true; };
    hall->readEdition(pdfID);
    check(!opened.isEmpty() && QFile::exists(opened) && opened != pdf.value(QStringLiteral("originalPath")).toString() &&
              opened.endsWith(QStringLiteral(".pdf")),
          QStringLiteral("§9 a PDF reads as a copy in the desktop's viewer (%1)").arg(opened));
    QMenu pdfMenu;
    hall->addEditionCommands(&pdfMenu, pdfID);
    QStringList pdfExports;
    for (QAction* a : pdfMenu.actions()) {
        if (a->menu() != nullptr && a->text() == QStringLiteral("Export Work")) {
            for (QAction* x : a->menu()->actions()) { if (!x->isSeparator()) { pdfExports.append(x->text()); } }
        }
    }
    check(pdfExports == QStringList{QStringLiteral("The Original…")}, QStringLiteral("§9 a PDF exports only its original (%1)")
                                                                           .arg(pdfExports.join(QStringLiteral(", "))));

    // Make a Working Copy… — offered for a readable admitted work with no project here; it opens, linked to its work.
    const QString mdID = admittedMd.value(QStringLiteral("editionID")).toString();
    QMenu mdMenu;
    hall->addEditionCommands(&mdMenu, mdID);
    bool offersCopy = false;
    for (QAction* a : mdMenu.actions()) { offersCopy = offersCopy || a->text() == QStringLiteral("Make a Working Copy…"); }
    check(offersCopy, QStringLiteral("§9 an admitted readable work offers Make a Working Copy…"));
    const QString copyRoot = scratch + QStringLiteral("/finished-copy.inkwyn");
    hall->chooseWorkingCopy = [&](const QString&) { return copyRoot; };
    QSignalSpy madeSpy(hall, &HallSurface::workingCopyMade);
    hall->makeWorkingCopy(mdID);
    check(QTest::qWaitFor([&] { return madeSpy.count() == 1; }, 20000) && QDir(copyRoot).exists() &&
              !titled(QStringLiteral("The Finished Work")).value(QStringLiteral("workProjectID")).toString().isEmpty(),
          QStringLiteral("§9 the working copy made and linked to its work (%1)").arg(told9.join(QStringLiteral(" | "))));

    // Edition History… and Literary Information….
    QStringList historyRows;
    QString historyProject;
    QSignalSpy readSpy(hall, &HallSurface::readRequested);
    hall->present = [&](QDialog* d) {
        if (auto* list = d->findChild<QListWidget*>(QStringLiteral("editionHistoryList"))) {
            for (int i = 0; i < list->count(); ++i) { historyRows.append(list->item(i)->text()); }
            historyProject = d->findChild<QLabel*>(QStringLiteral("editionHistoryProject"))->text();
            emit list->itemActivated(list->item(0));
        }
    };
    hall->showHistory(original);
    check(historyRows.size() == hall->history(original).size() && historyRows.value(0).startsWith(QStringLiteral("1st Edition")) &&
              historyProject == QStringLiteral("Its project is in the Keep.") && readSpy.count() == 1,
          QStringLiteral("§9 Edition History…: the editions, oldest first; where its project is; a row reads (%1)")
              .arg(historyRows.join(QStringLiteral(" / "))));
    // I-0410: a later edition says so under its cover; the first, only its date. (An admission is its own work, so the
    // caption is checked on every cover shown, and the label on a 2nd edition's record.)
    bool captioned = hall->grid()->count() > 0;
    for (int i = 0; i < hall->grid()->count(); ++i) {
        const QVariantMap e = hall->edition(hall->grid()->item(i)->data(Qt::UserRole).toString());
        captioned = captioned && hall->grid()->item(i)->text() == HallSurface::titleOf(e) + QLatin1Char('\n') + HallSurface::editionCaption(e);
    }
    QVariantMap second = hall->edition(original);
    const QString firstCaption = HallSurface::editionCaption(second);
    second.insert(QStringLiteral("editionNumber"), 2);
    const QString laterCaption = HallSurface::editionCaption(second);
    check(captioned && laterCaption == QStringLiteral("2nd Edition · ") + HallSurface::toldDate(second) &&
              firstCaption == HallSurface::toldDate(second),
          QStringLiteral("§9 I-0410: a 2nd edition says so under its cover (%1 / %2)").arg(firstCaption, laterCaption));
    QStringList sections;
    QStringList labels;
    hall->present = [&](QDialog* d) {
        for (QGroupBox* g : d->findChildren<QGroupBox*>()) { sections.append(g->title()); }
        for (QLabel* l : d->findChildren<QLabel*>()) { labels.append(l->accessibleName()); }
    };
    hall->showInformation(pdfID);
    check(sections.contains(QStringLiteral("Authors")) && sections.contains(QStringLiteral("The Work")) &&
              sections.contains(QStringLiteral("Typography")) && labels.contains(QStringLiteral("Admitted from")) &&
              labels.contains(QStringLiteral("Format")),
          QStringLiteral("§9 Literary Information…: its sections, the admission (%1)").arg(sections.join(QStringLiteral(", "))));

    // Export Work ▸ in each format, The Original…, Export Bibliography ▸ — through the one shared path (Q2).
    const QString exports = scratch + QStringLiteral("/exports");
    QDir().mkpath(exports);
    hall->chooseSavePath = [&](const QString&, const QString& suggested, const QString&) { return exports + QLatin1Char('/') + suggested; };
    QSignalSpy exportedSpy(hall, &HallSurface::exported);
    const auto exportsTo = [&](const std::function<void()>& run) -> QString {
        const int n = static_cast<int>(exportedSpy.count());
        run();
        if (!QTest::qWaitFor([&] { return exportedSpy.count() > n; }, 30000)) { return QStringLiteral("(no answer)"); }
        const QList<QVariant> args = exportedSpy.last();
        const QString path = args.value(0).toString(), error = args.value(1).toString();
        return !error.isEmpty() ? error : QFileInfo(path).size() > 0 ? QString() : QStringLiteral("empty: ") + path;
    };
    for (const QString& format : {QStringLiteral("markdown"), QStringLiteral("html"), QStringLiteral("docx"), QStringLiteral("epub"),
                                  QStringLiteral("pdf")}) {
        const QString error = exportsTo([&] { hall->exportWork(original, format); });
        check(error.isEmpty(), QStringLiteral("§9 Export Work ▸ %1 (%2)").arg(format, error));
    }
    const QString originalError = exportsTo([&] { hall->exportWork(pdfID, QStringLiteral("original")); });
    check(originalError.isEmpty() && QFile::exists(exports + QStringLiteral("/kept.pdf")),
          QStringLiteral("§9 Export Work ▸ The Original… (%1)").arg(originalError));
    const QString allError = exportsTo([&] { hall->exportBibliography(QString(), QString(), QStringLiteral("markdown")); });
    QFile all(exports + QStringLiteral("/Bibliography.md"));
    check(all.open(QIODevice::ReadOnly), QStringLiteral("could not open a file (line 589)"));
    const QString allText = QString::fromUtf8(all.readAll());
    check(allError.isEmpty() && allText.contains(QStringLiteral("The First Work")) && allText.contains(QStringLiteral("The Finished Work")),
          QStringLiteral("§9 Export Bibliography ▸ All Pen Names (%1)").arg(allError));
    const QString penOfFirst = titled(QStringLiteral("The First Work")).value(QStringLiteral("authors")).toList().value(0).toMap()
                                   .value(QStringLiteral("penNameID")).toString();   // a pen name's tab, never "uncredited"
    const QString penError = exportsTo([&] { hall->exportBibliography(penOfFirst, QStringLiteral("Hall Tester"), QStringLiteral("pdf")); });
    check(penError.isEmpty() && QFile::exists(exports + QStringLiteral("/Bibliography — Hall Tester.pdf")),
          QStringLiteral("§9 Export Bibliography ▸ the shown pen name, as a PDF (%1)").arg(penError));
    check(told9.isEmpty() || (told9.size() == 1 && told9.first().contains(QStringLiteral("is in the Hall"))),
          QStringLiteral("§9 nothing failed (%1)").arg(told9.join(QStringLiteral(" | "))));

    // ── §10 after a Tell from the Keep, the Hall (SP-279) ─────────────────────────────────────────────────────────────
    const QString secondRoot = scratch + QStringLiteral("/second.inkwyn");
    const QString secondID = bridge.createProject(secondRoot, appSupport, QStringLiteral("The Second Work"), QStringLiteral("second"))
                                 .value(QStringLiteral("projectID")).toString();
    keep->admit(secondID, secondRoot);
    check(QTest::qWaitFor([&] { return keep->card(secondID).state == KeepModel::CardState::Ready; }, 15000), QStringLiteral("waited in vain (line 606)"));
    w.setDestination(LandingWindow::Destination::Keep);
    tellThrough(w, secondRoot, true, [&] { emit surface->tellRequested(secondID); });
    check(w.destination() == LandingWindow::Destination::Keep, QStringLiteral("§10 Cancel stays in the Keep"));
    said = tellThrough(w, secondRoot, false, [&] { emit surface->tellRequested(firstID); });
    check(said.value(1).contains(QStringLiteral("has changed since it was last told")) && w.destination() == LandingWindow::Destination::Keep,
          QStringLiteral("§10 an unchanged work stays in the Keep (%1)").arg(said.join(QStringLiteral(" / "))));
    said = tellThrough(w, secondRoot, false, [&] { emit surface->tellRequested(secondID); });
    check(said.value(1).contains(QStringLiteral("was told")) && w.destination() == LandingWindow::Destination::Hall,
          QStringLiteral("§10 a new edition from the Keep: the Hall is shown (%1)").arg(said.join(QStringLiteral(" / "))));

    // ── §11 the arrangement (SP-281) ──────────────────────────────────────────────────────────────────────────────────
    // A second edition of the second work, so Organize… has a work's editions to group (Q9).
    {
        const QVariantMap s0 = bridge.openProject(secondRoot, appSupport).value(QStringLiteral("scenes")).toList().value(0).toMap();
        bridge.saveScene(secondID, secondRoot, appSupport, s0.value(QStringLiteral("sceneID")).toString(),
                         s0.value(QStringLiteral("metadataPath")).toString(), s0.value(QStringLiteral("contentPath")).toString(),
                         QStringLiteral("The second work, changed: now it has words of its own."), 0, 0, 0);
    }
    said = tellThrough(w, secondRoot, false);
    check(said.value(1).contains(QStringLiteral("was told")), QStringLiteral("§11 a second edition (%1)").arg(said.join(QStringLiteral(" / "))));
    w.setDestination(LandingWindow::Destination::Hall);
    const auto secondEditions = [&] {
        QStringList ids;
        for (const QVariant& v : bridge.bibliographyListEditions(appSupport).value(QStringLiteral("editions")).toList()) {
            if (v.toMap().value(QStringLiteral("displayName")).toString() == QLatin1String("The Second Work")) {
                ids.append(v.toMap().value(QStringLiteral("editionID")).toString());
            }
        }
        return ids;
    };
    QStringList second2;
    check(QTest::qWaitFor([&] { second2 = secondEditions(); return second2.size() == 2; }, 10000), QStringLiteral("waited in vain (line 638)"));
    check(second2.size() == 2, QStringLiteral("§11 the second work has two editions (%1)").arg(second2.size()));
    check(QTest::qWaitFor([&] {
        for (int i = 0; i < hall->tabBar()->count(); ++i) {
            hall->tabBar()->setCurrentIndex(i);
            if (hall->indexOf(second2.value(0)) >= 0 && hall->indexOf(second2.value(1)) >= 0) { return true; }
        }
        return false;
    }, 10000), QStringLiteral("waited in vain (line 640)"));
    const auto order = [&] {
        QStringList ids;
        for (const QVariant& v : hall->shownItems()) {
            const QVariantMap m = v.toMap();
            ids.append(m.value(m.contains(QStringLiteral("groupID")) ? QStringLiteral("groupID") : QStringLiteral("editionID")).toString());
        }
        return ids;
    };
    const auto settle = [&] { return QTest::qWaitFor([&] { return hall->settled(); }, 10000); };
    settle();   // the Tell's reload has landed
    const QStringList start11 = order();
    check(start11.size() >= 3, QStringLiteral("§11 a tab of three or more (%1)").arg(start11.size()));
    check(hall->grid()->iconSize() == QSize(150, 225), QStringLiteral("§11 Q6: balanced covers are 150 × 225"));

    // Q2: a move is one entry on the HALL's stack — the Keep's is untouched; Edit ▸ Undo acts on the destination shown.
    const int keepEntries = keep->undoStack()->count();
    check(w.shownUndoStack() == hall->undoStack(), QStringLiteral("§11 Q2: in the Hall, Edit ▸ Undo is the Hall's"));
    hall->move(start11.at(0), 1);
    settle();
    check(order().value(1) == start11.at(0) && hall->undoStack()->undoText() == QLatin1String("Move"),
          QStringLiteral("§11 a move, named Move (%1)").arg(hall->undoStack()->undoText()));
    auto* undoAction = w.findChild<QAction*>(QStringLiteral("keepUndoAction"));
    if (undoAction != nullptr) { undoAction->trigger(); }
    settle();
    check(order() == start11, QStringLiteral("§11 Edit ▸ Undo puts it back"));
    check(keep->undoStack()->count() == keepEntries, QStringLiteral("§11 the Keep's stack is untouched"));
    hall->nudge(start11.at(1), -1);
    settle();
    check(order().value(0) == start11.at(1), QStringLiteral("§11 Q5: Move Earlier"));
    hall->undoStack()->undo();
    settle();

    // Q4: the drop zones — the outer quarters between, the middle onto; a Group never onto another.
    QListWidgetItem* cell1 = hall->grid()->item(1);
    const QString a11 = start11.at(0), b11 = start11.at(1);
    check(hall->zoneFor(a11, cell1, 0.1) == HallSurface::Zone::Before && hall->zoneFor(a11, cell1, 0.9) == HallSurface::Zone::After &&
              hall->zoneFor(a11, cell1, 0.5) == HallSurface::Zone::Onto && !hall->zoneFor(b11, cell1, 0.5),
          QStringLiteral("§11 Q4: before, after, onto; never onto itself"));
    // Onto: asked for a name (the target's title), one Undo named Group.
    QString suggested;
    hall->askGroupName = [&](const QString&, const QString& s) { suggested = s; return QStringLiteral("Paired"); };
    check(hall->drop(a11, cell1, HallSurface::Zone::Onto), QStringLiteral("§11 the drop is taken"));
    settle();
    const QString group = hall->groupOf(a11);
    check(!group.isEmpty() && hall->groupOf(b11) == group && hall->isGroup(group) && hall->undoStack()->undoText() == QLatin1String("Group")
              && !suggested.isEmpty(),
          QStringLiteral("§11 Q4: onto makes a Group, named (suggested %1)").arg(suggested));
    QListWidgetItem* groupCell = nullptr;
    for (int i = 0; i < hall->grid()->count(); ++i) {
        if (hall->grid()->item(i)->data(HallSurface::kCellRole).toString() == group) { groupCell = hall->grid()->item(i); }
    }
    check(groupCell != nullptr && groupCell->data(Qt::UserRole).toString().isEmpty() &&
              groupCell->data(Qt::AccessibleTextRole).toString().startsWith(QStringLiteral("Paired, a Group of 2 editions")),
          QStringLiteral("§11 Q3: one cell, named to AT-SPI (%1)").arg(groupCell != nullptr ? groupCell->data(Qt::AccessibleTextRole).toString() : QString()));
    const int closedCount = hall->grid()->count();
    hall->toggleOpen(group);
    int members = 0;
    for (int i = 0; i < hall->grid()->count(); ++i) {
        if (hall->grid()->item(i)->data(Qt::AccessibleTextRole).toString().endsWith(QStringLiteral(", in Paired"))) { ++members; }
    }
    check(hall->isOpen(group) && hall->grid()->count() == closedCount + 2 && members == 2,
          QStringLiteral("§11 Q3: opened in place, each member \"…, in Paired\" (%1)").arg(members));
    {
        hall->grid()->setCurrentRow(hall->indexOf(group));
        QMenu menu;
        hall->addHallCommands(&menu);
        QStringList live;
        for (QAction* x : menu.actions()) { if (x->isEnabled()) { live.append(x->text()); } }
        check(live.contains(QStringLiteral("Close Group")) && live.contains(QStringLiteral("Rename Group…")) && live.contains(QStringLiteral("Ungroup"))
                  && live.contains(QStringLiteral("Move Later")) && !live.contains(QStringLiteral("Read this Work")),
              QStringLiteral("§11 the destination menu, a Group chosen: its commands (%1)").arg(live.join(u',')));
    }
    QMenu groupMenu;
    hall->addArrangeCommands(&groupMenu, groupCell = hall->grid()->item(hall->indexOf(group)));
    QStringList groupNames;
    for (QAction* a : groupMenu.actions()) { groupNames.append(a->text()); }
    check(groupNames.contains(QStringLiteral("Close Group")) && groupNames.contains(QStringLiteral("Rename Group…")) &&
              groupNames.contains(QStringLiteral("Ungroup")) && groupNames.contains(QStringLiteral("Move Later")),
          QStringLiteral("§11 Q5: a Group's commands (%1)").arg(groupNames.join(QStringLiteral(", "))));
    hall->askRename = [](const QString&) { return QStringLiteral("Paired Again"); };
    hall->renameGroup(group);
    settle();
    check(hall->shownItems().value(hall->indexOf(group)).toMap().value(QStringLiteral("name")).toString() == QLatin1String("Paired Again"),
          QStringLiteral("§11 Q5: Rename Group…"));
    hall->removeFromGroup(a11);
    settle();
    check(hall->groupOf(a11).isEmpty() && hall->indexOf(a11) >= 0 && hall->undoStack()->undoText() == QLatin1String("Remove from Group"),
          QStringLiteral("§11 Q5: Remove from Group"));
    hall->undoStack()->undo();
    settle();
    check(hall->groupOf(a11) == group, QStringLiteral("§11 undone: back in the Group"));
    hall->ungroup(group);
    settle();
    check(!hall->isGroup(group) && hall->indexOf(a11) >= 0 && hall->indexOf(b11) >= 0, QStringLiteral("§11 Q5: Ungroup"));
    while (hall->undoStack()->canUndo()) { hall->undoStack()->undo(); settle(); }
    check(order() == start11, QStringLiteral("§11 undone to the start (%1)").arg(order().join(QStringLiteral(", "))));

    // Q6, Q9: Organize… — each work's editions grouped, the latest on top; the spacing; one Undo for all of it.
    hall->askOrganize = [](QVariantMap& c) {
        c.insert(QStringLiteral("spacing"), QStringLiteral("compact"));
        c.insert(QStringLiteral("groupEditions"), true);
        return true;
    };
    hall->organizeShown();
    settle();
    const QString works = hall->groupOf(second2.at(0));
    const QStringList worksMembers = hall->shownItems().value(hall->indexOf(works)).toMap().value(QStringLiteral("members")).toStringList();
    const QString newest = edition([&](const QVariantMap& e) { return e.value(QStringLiteral("editionID")).toString() == second2.at(0); })
                                   .value(QStringLiteral("editionNumber")).toInt() >
                                   edition([&](const QVariantMap& e) { return e.value(QStringLiteral("editionID")).toString() == second2.at(1); })
                                       .value(QStringLiteral("editionNumber")).toInt()
                               ? second2.at(0) : second2.at(1);
    check(!works.isEmpty() && worksMembers.size() == 2 && worksMembers.first() == newest,
          QStringLiteral("§11 Q9: the work's editions in one Group, the latest on top (%1)").arg(worksMembers.join(QStringLiteral(", "))));
    check(hall->grid()->iconSize() == QSize(130, 195) && hall->undoStack()->undoText() == QLatin1String("Organize"),
          QStringLiteral("§11 Q6: compact covers, one Undo named Organize"));
    // SP-281 Q10: Organize… opens on how the tab was organized; Q11: Manual (the start) kept the order; then by length.
    QVariantMap organizeAsked;
    const auto peek = [&] { hall->askOrganize = [&](QVariantMap& c) { organizeAsked = c; return false; }; hall->organizeShown(); };
    peek();
    check(organizeAsked.value(QStringLiteral("key")).toString() == QLatin1String("manual") && organizeAsked.value(QStringLiteral("groupEditions")).toBool(),
          QStringLiteral("§11 Q10: opens on Manual, the checkbox ticked (%1)").arg(organizeAsked.value(QStringLiteral("key")).toString()));
    hall->organize(QStringLiteral("length"), true, QStringLiteral("compact"), true);
    settle();
    peek();
    check(organizeAsked.value(QStringLiteral("key")).toString() == QLatin1String("length") && organizeAsked.value(QStringLiteral("ascending")).toBool(),
          QStringLiteral("§11 Q10: then opens on Length, shortest first"));
    hall->undoStack()->undo();
    settle();
    hall->undoStack()->undo();
    settle();
    check(order() == start11 && hall->grid()->iconSize() == QSize(150, 225), QStringLiteral("§11 Organize… undone: the order and the spacing"));

    // Q7: Find… — the matches chosen in turn; the rest recede; nothing moves; Escape ends it.
    hall->showFind();
    hall->findChild<QLineEdit*>(QStringLiteral("hallFindField"))->setText(QStringLiteral("Second"));
    check(QTest::qWaitFor([&] { return hall->matches().size() == 2; }, 10000), QStringLiteral("§11 Q7: two matches (%1)").arg(hall->matches().size()));
    int receded = 0;
    for (int i = 0; i < hall->grid()->count(); ++i) { receded += (hall->grid()->item(i)->flags() & Qt::ItemIsEnabled) ? 0 : 1; }
    check(receded == hall->grid()->count() - 2 && order() == start11, QStringLiteral("§11 Q7: the rest recede, nothing moves (%1)").arg(receded));
    const QString firstMatch = hall->grid()->currentItem()->data(Qt::UserRole).toString();
    hall->findStep(1);
    check(hall->grid()->currentItem()->data(Qt::UserRole).toString() != firstMatch && hall->matches().contains(firstMatch),
          QStringLiteral("§11 Q7: Next chooses the other"));
    hall->endFind();
    receded = 0;
    for (int i = 0; i < hall->grid()->count(); ++i) { receded += (hall->grid()->item(i)->flags() & Qt::ItemIsEnabled) ? 0 : 1; }
    check(!hall->finding() && receded == 0, QStringLiteral("§11 Q7: ended, nothing recedes"));
    // The destination menu: Undo, Organize…, Find… (Q5).
    QStringList hallMenu;
    if (destination != nullptr) {
        QMetaObject::invokeMethod(destination, "aboutToShow");
        for (QAction* a : destination->actions()) { hallMenu.append(a->text()); }
    }
    check(hallMenu.contains(QStringLiteral("Organize…")) && hallMenu.contains(QStringLiteral("Find…")) &&
              std::any_of(hallMenu.begin(), hallMenu.end(), [](const QString& t) { return t.startsWith(QStringLiteral("Redo")); }),
          QStringLiteral("§11 the destination menu: Undo, Redo, Organize…, Find… (%1)").arg(hallMenu.join(QStringLiteral(", "))));
    // Q8: the ornament on the edge — a gilt line 5 in from it (authored: straight; coauthored: two strands, so the line wanders
    // off the rule between corners). $HALL_RENDER_DIR keeps the four for the render study beside the Mac's.
    const QString renders = qEnvironmentVariable("HALL_RENDER_DIR");
    for (const bool dark : {false, true}) {
        for (const bool co : {false, true}) {
            QImage img(QSize(150, 225), QImage::Format_ARGB32);
            img.fill(dark ? QColor::fromRgbF(0.30, 0.30, 0.30) : QColor::fromRgbF(0.985, 0.972, 0.945));
            {
                QPainter g(&img);
                g.setRenderHint(QPainter::Antialiasing);
                HallSurface::paintOrnament(g, img.size(), co, dark);
            }
            const QColor bg = img.pixelColor(75, 112);
            const auto inked = [&](int x, int y) { return img.pixelColor(x, y) != bg; };
            const bool corner = inked(5, 5);                              // both meet at the corners
            const bool middleOfRule = inked(75, 5);                       // the rule's own line, at an edge's middle
            int off = 0;                                                  // ink off the rule along the top edge
            for (int x = 10; x < 140; ++x) { off += inked(x, 3) || inked(x, 7) ? 1 : 0; }
            check(corner && (co ? off > 20 : (middleOfRule && off < 20)),
                  QStringLiteral("§11 Q8: the %1 ornament (%2), corner %3, off the rule %4")
                      .arg(co ? QStringLiteral("coauthored") : QStringLiteral("authored"), dark ? QStringLiteral("dark") : QStringLiteral("light"))
                      .arg(corner).arg(off));
            if (!renders.isEmpty()) {
                img.save(renders + QStringLiteral("/linux-%1-%2.png").arg(co ? QStringLiteral("coauthored") : QStringLiteral("authored"),
                                                                           dark ? QStringLiteral("dark") : QStringLiteral("light")));
            }
        }
    }

    w.setDestination(LandingWindow::Destination::Keep);
    check(w.shownUndoStack() == keep->undoStack(), QStringLiteral("§11 Q2: in the Keep, Edit ▸ Undo is the Keep's"));

    // ── §12 Yggdrasil drawn (SP-282, T-0855) ──────────────────────────────────────────────────────────────────────────
    {
        const auto season = [&](const QString& date) {
            return HallTree::seasonFrom(bridge.hallSeason({{"date", date + QStringLiteral("T12:00")}, {"hemisphere", "northern"}}));
        };
        const auto tree = [&](const QString& pen, const QString& detail) {
            return HallTree::treeFrom(bridge.hallTree({{"penNameID", pen}, {"detail", detail}}));
        };
        const auto paper = [](bool dark) { return dark ? QColor::fromRgbF(0.12, 0.23, 0.17) : QColor::fromRgbF(0.96, 0.94, 0.89); };
        const auto render = [&](const HallTree::Tree& t, const HallTree::Season& se, bool dark, QSize size, double opacity = 0.8) {
            QImage img(size, QImage::Format_ARGB32_Premultiplied);
            img.fill(paper(dark));
            QPainter g(&img);
            HallTree::draw(g, t, se, opacity, dark, QSizeF(size));
            g.end();
            return img;
        };
        const auto inked = [&](const QImage& img, bool) {
            const QRgb bare = img.pixel(0, 0);   // the margin: always paper
            int n = 0;
            for (int y = 0; y < img.height(); y += 2) {
                for (int x = 0; x < img.width(); x += 2) { n += img.pixel(x, y) != bare ? 1 : 0; }
            }
            return n;
        };
        const HallTree::Tree briar = tree(QStringLiteral("study-pen-briar"), QStringLiteral("balanced"));
        check(!briar.isEmpty() && !briar.sites.emerge.isEmpty() && briar.maxY > briar.minY,
              QStringLiteral("§12 the tree read: %1 limbs, %2 sites").arg(briar.limbs.size()).arg(briar.sites.emerge.size()));
        const QImage summer = render(briar, season(QStringLiteral("2026-07-20")), false, QSize(260, 260));
        const QImage winter = render(briar, season(QStringLiteral("2026-02-24")), false, QSize(260, 260));
        check(inked(summer, false) > inked(winter, false) && inked(winter, false) > 200,
              QStringLiteral("§12 the season: summer in leaf (%1), winter bare wood (%2)").arg(inked(summer, false)).arg(inked(winter, false)));
        check(render(briar, season(QStringLiteral("2026-07-20")), false, QSize(260, 260)) == summer,
              QStringLiteral("§12 the same tree, season and size draw the same"));
        const auto weight = [&](const QImage& img) {   // how far from the paper, summed: more ink, less paper
            double d = 0;
            for (int y = 0; y < img.height(); y += 2) {
                for (int x = 0; x < img.width(); x += 2) { d += std::abs(img.pixelColor(x, y).lightnessF() - paper(false).lightnessF()); }
            }
            return d;
        };
        const double subtle = weight(render(briar, season(QStringLiteral("2026-07-20")), false, QSize(260, 260), 0.55));
        const double bold = weight(render(briar, season(QStringLiteral("2026-07-20")), false, QSize(260, 260), 0.95));
        check(subtle < weight(summer) && weight(summer) < bold, QStringLiteral("§12 Prominence: subtle < normal < bold"));
        const HallTree::Tree corvina = tree(QStringLiteral("study-pen-corvina"), QStringLiteral("balanced"));
        check(render(corvina, season(QStringLiteral("2026-07-20")), false, QSize(260, 260)) != summer,
              QStringLiteral("§12 another pen name, another tree"));
        check(tree(QStringLiteral("study-pen-briar"), QStringLiteral("rich")).sites.emerge.size() > briar.sites.emerge.size(),
              QStringLiteral("§12 Rich carries more leaves than Balanced"));

        // Q3: the render study, laid out as the Mac's treeStudy lays it out (ScriviInteropTests), at 2×.
        const QString renders = qEnvironmentVariable("HALL_RENDER_DIR");
        if (!renders.isEmpty()) {
            const QStringList pens{QStringLiteral("aldous"), QStringLiteral("briar"), QStringLiteral("corvina")};
            const QList<QPair<QString, QString>> points{{"late winter", "2026-02-24"},  {"spring blossom", "2026-04-12"},
                                                         {"early summer", "2026-05-28"}, {"high summer", "2026-07-20"},
                                                         {"autumn turning", "2026-10-08"}, {"late autumn", "2026-11-02"}};
            QFont font = app.font();
            font.setPixelSize(11);
            const int labelH = QFontMetrics(font).height();
            const auto sheet = [&](int cols, int rows, int cell, bool dark, const std::function<void(QPainter&, int, int, QRect)>& cellAt) {
                const int pad = 16, gap = 10;
                const QSize logical(pad * 2 + cols * cell + (cols - 1) * gap, pad * 2 + rows * (labelH + 3 + cell) + (rows - 1) * gap);
                QImage img(logical * 2, QImage::Format_ARGB32_Premultiplied);
                img.setDevicePixelRatio(2);
                img.fill(dark ? QColor::fromRgbF(0.1, 0.1, 0.1) : Qt::white);
                QPainter g(&img);
                g.setRenderHint(QPainter::Antialiasing);
                g.setFont(font);
                for (int r = 0; r < rows; ++r) {
                    for (int c = 0; c < cols; ++c) {
                        const QPoint at(pad + c * (cell + gap), pad + r * (labelH + 3 + cell + gap));
                        g.setPen(dark ? Qt::white : Qt::black);
                        cellAt(g, r, c, QRect(at, QSize(cell, labelH)));
                        const QRect box(at + QPoint(0, labelH + 3), QSize(cell, cell));
                        g.fillRect(box, paper(dark));
                        g.save();
                        g.setClipRect(box);
                        g.translate(box.topLeft());
                        cellAt(g, r, c, QRect());   // an empty rect: draw the tree
                        g.restore();
                    }
                }
                g.end();
                return img;
            };
            for (const bool dark : {false, true}) {
                QList<HallTree::Tree> trees;
                for (const QString& p : pens) { trees.append(tree(QStringLiteral("study-pen-") + p, QStringLiteral("balanced"))); }
                sheet(6, 3, 260, dark, [&](QPainter& g, int r, int c, QRect label) {
                    if (!label.isNull()) {
                        g.drawText(label, Qt::AlignLeft | Qt::AlignVCenter, pens[r] + QStringLiteral(", ") + points[c].first);
                    } else {
                        HallTree::draw(g, trees[r], season(points[c].second), 0.8, dark, QSizeF(260, 260));
                    }
                }).save(renders + QStringLiteral("/linux-tree-year-%1.png").arg(dark ? QStringLiteral("dark") : QStringLiteral("light")));
            }
            const QStringList details{QStringLiteral("simple"), QStringLiteral("balanced"), QStringLiteral("rich")};
            QList<HallTree::Tree> trees;
            for (const QString& d : details) { trees.append(tree(QStringLiteral("study-pen-aldous"), d)); }
            const int dayOf[] = {1, 3};
            sheet(3, 2, 420, false, [&](QPainter& g, int r, int c, QRect label) {
                if (!label.isNull()) {
                    g.drawText(label, Qt::AlignLeft | Qt::AlignVCenter,
                               QStringLiteral("%1, %2 — %3 leaves").arg(details[c], points[dayOf[r]].first).arg(trees[c].sites.emerge.size()));
                } else {
                    HallTree::draw(g, trees[c], season(points[dayOf[r]].second), 0.8, false, QSizeF(420, 420));
                }
            }).save(renders + QStringLiteral("/linux-tree-detail.png"));
        }
    }

    // ── §12 Settings ▸ Hall (SP-282, T-0857; Q7, Q8) ──────────────────────────────────────────────────────────────────
    {
        QWidget* pane = hall->settingsPane(nullptr);
        auto* treeBox = pane->findChild<QGroupBox*>(QStringLiteral("hallTreeSettings"));
        auto* weaveBox = pane->findChild<QGroupBox*>(QStringLiteral("hallWeaveSettings"));
        const QList<QComboBox*> treeCombos = treeBox != nullptr ? treeBox->findChildren<QComboBox*>() : QList<QComboBox*>{};
        const QList<QComboBox*> weaveCombos = weaveBox != nullptr ? weaveBox->findChildren<QComboBox*>() : QList<QComboBox*>{};
        check(treeCombos.size() == 4 && weaveCombos.size() == 3 && pane->findChild<QLabel*>(QStringLiteral("hallFolderPath")) != nullptr,
              QStringLiteral("§12 Settings ▸ Hall: the folder, Tree (4, with SP-283's Ambient Activity), Weave (3)"));
        check(treeCombos.size() == 4 && treeCombos[0]->currentData().toString() == QLatin1String("normal") &&
                  treeCombos[1]->currentData().toString() == QLatin1String("balanced") &&
                  treeCombos[2]->currentData().toString() == QLatin1String("northern") &&
                  treeCombos[3]->currentData().toString() == QLatin1String("calm"),
              QStringLiteral("§12 the defaults: Normal, Balanced, Northern, Calm"));
        if (treeCombos.size() == 4) {
            treeCombos[3]->setCurrentIndex(treeCombos[3]->findData(QStringLiteral("lively")));
            treeCombos[0]->setCurrentIndex(treeCombos[0]->findData(QStringLiteral("bold")));
            treeCombos[2]->setCurrentIndex(treeCombos[2]->findData(QStringLiteral("southern")));
        }
        check(keep->preference(QString::fromLatin1(KeepSettings::kHallTreeActivity)).toString() == QLatin1String("lively"),
              QStringLiteral("§13 Q7: Ambient Activity kept, under the Mac's key"));
        check(keep->preference(QString::fromLatin1(KeepSettings::kHallProminence)).toString() == QLatin1String("bold") &&
                  keep->preference(QString::fromLatin1(KeepSettings::kHallHemisphere)).toString() == QLatin1String("southern"),
              QStringLiteral("§12 a choice is kept at once, under the Mac's key"));
        QCheckBox* reduce = nullptr;
        for (auto* b : pane->findChildren<QCheckBox*>()) { if (b->text() == QLatin1String("Reduce Motion")) { reduce = b; } }
        if (reduce != nullptr) { reduce->setChecked(true); }
        check(reduce != nullptr && keep->preference(QStringLiteral("reduceMotion")).toBool(),
              QStringLiteral("§12 Q8: Reduce Motion here is the Keep's"));
        const QString folderBefore = bridge.hallFolderGet(appSupport).value(QStringLiteral("folder")).toString();
        auto* restore = pane->findChild<QPushButton*>(QStringLiteral("restoreHallDefaults"));
        if (restore != nullptr) { restore->click(); }
        check(restore != nullptr && !keep->preference(QString::fromLatin1(KeepSettings::kHallProminence)).isValid() &&
                  !keep->preference(QString::fromLatin1(KeepSettings::kHallHemisphere)).isValid() &&
                  !keep->preference(QString::fromLatin1(KeepSettings::kHallTreeActivity)).isValid() &&
                  treeCombos.size() == 4 && treeCombos[0]->currentData().toString() == QLatin1String("normal") &&
                  treeCombos[3]->currentData().toString() == QLatin1String("calm"),
              QStringLiteral("§12 Restore Hall Defaults resets the Hall's settings (Ambient Activity too), and the pane shows it"));
        check(keep->preference(QStringLiteral("reduceMotion")).toBool() &&
                  bridge.hallFolderGet(appSupport).value(QStringLiteral("folder")).toString() == folderBefore,
              QStringLiteral("§12 … not Reduce Motion, not the folder"));
        keep->setPreference(QStringLiteral("reduceMotion"), {});
        delete pane;
    }

    // ── §12 the Hall's Ground (SP-282, T-0856; Q1, Q4–Q6, Q8) ───────────────────────────────────────────────────────────
    {
        w.setDestination(LandingWindow::Destination::Hall);
        HallGround* ground = hall->ground();
        const auto settle = [&] { return QTest::qWaitFor([&] { return hall->settled() && ground->settled(); }, 10000); };
        check(QTest::qWaitFor([&] {
            for (int i = 0; i < hall->tabBar()->count(); ++i) {
                if (hall->tabBar()->tabData(i).toString() != QLatin1String("uncredited")) { hall->tabBar()->setCurrentIndex(i); return true; }
            }
            return false;
        }, 10000), QStringLiteral("waited in vain (line 988)"));
        const QString pen = hall->shownTab();
        check(settle() && QTest::qWaitFor([&] { return ground->hasTree() && ground->treePenName() == pen; }, 10000),
              QStringLiteral("§12 the shown pen name's tree (%1)").arg(pen));
        check(ground->weave().contains(QStringLiteral("paths")), QStringLiteral("§12 the Weave, seeded by the tab's editions"));
        const auto inked = [&] {   // what the Ground alone paints, at the viewport's size
            QImage img(hall->grid()->viewport()->size(), QImage::Format_ARGB32_Premultiplied);
            img.fill(Qt::transparent);
            QPainter g(&img);
            ground->paint(g);
            g.end();
            int n = 0;
            for (int y = 0; y < img.height(); y += 4) {
                for (int x = 0; x < img.width(); x += 4) { n += qAlpha(img.pixel(x, y)) > 8; }
            }
            return n;
        };
        const int withTree = inked();
        check(withTree > 200, QStringLiteral("§12 the Ground paints the tree (%1)").arg(withTree));
        check(ground->seen() && ground->framing(), QStringLiteral("§12 seen, the Weave's Calm motion runs the frames"));
        keep->setPreference(QString::fromLatin1(KeepSettings::kHallRest), true);
        check(QTest::qWaitFor([&] { return !ground->framing(); }, 3000),   // once a tab's recomposition has ended
              QStringLiteral("§12 Rest: nothing moves, no frames"));
        ground->stir(QPointF(100, 100));
        check(ground->framing(), QStringLiteral("§12 at Rest, the hand still stirs the Weave"));
        check(QTest::qWaitFor([&] { return !ground->framing(); }, 4000), QStringLiteral("§12 … and the frames stop once it settles"));

        ground->show(QStringLiteral("uncredited"), {});
        check(settle() && !ground->hasTree() && ground->fading(), QStringLiteral("§12 Uncredited: no tree, the old one fading (Q4, Q5)"));
        check(QTest::qWaitFor([&] { return !ground->fading(); }, 2000), QStringLiteral("waited in vain (line 1022)"));
        check(inked() < withTree, QStringLiteral("§12 … less drawn without it, once faded"));
        ground->show(pen, {});
        check(settle() && ground->hasTree(), QStringLiteral("§12 the tree again, from the cache"));
        if (const QString dir = qEnvironmentVariable("HALL_RENDER_DIR"); !dir.isEmpty()) {   // the grid as drawn: covers over the Ground
            w.resize(1280, 860);
            check(QTest::qWaitFor([&] { return !ground->fading(); }, 2000), QStringLiteral("waited in vain (line 1028)"));
            QTest::qWait(100);
            w.grab().save(dir + QStringLiteral("/linux-hall-ground.png"));
        }

        const HallTree::Season north = ground->season();
        inked();   // drawn, so a change has something to glide from
        keep->setPreference(QString::fromLatin1(KeepSettings::kHallHemisphere), QStringLiteral("southern"));
        const bool settledSouth = settle();
        const HallTree::Season south = ground->season();   // the same date; the botanical year half a turn on
        check(settledSouth && std::abs(south.leafOut - north.leafOut) + std::abs(south.bud - north.bud) + std::abs(south.turn - north.turn)
                                  + std::abs(south.fall - north.fall) > 0.1 && ground->fading(),
              QStringLiteral("§12 the southern hemisphere: another season, glided to (Q5)"));
        keep->setPreference(QStringLiteral("reduceMotion"), true);
        check(!ground->fading(), QStringLiteral("§12 Reduce Motion: no glide"));
        ground->show(QStringLiteral("uncredited"), {});
        check(settle() && !ground->fading(), QStringLiteral("§12 Reduce Motion: a tab change is a cut"));

        w.setDestination(LandingWindow::Destination::Keep);
        keep->setPreference(QStringLiteral("reduceMotion"), {});
        keep->setPreference(QString::fromLatin1(KeepSettings::kHallRest), {});
        QTest::qWait(50);
        check(!ground->seen() && !ground->framing(), QStringLiteral("§12 the Hall not shown: no frames"));
        keep->setPreference(QString::fromLatin1(KeepSettings::kHallHemisphere), {});
    }

    // ── §13 Yggdrasil in motion (SP-283, T-0858, T-0859) ──────────────────────────────────────────────────────────────────
    {
        // Q9: the same breeze as the Mac's. Each row is the Mac's `Breeze.gust(in:)`, run on the Mac (HallTree.swift).
        struct Row { const char* kind; long long n; bool any; double start, duration, strength, direction; };
        static const Row macGusts[] = {
            {"calm", 0, true, 56.883871002616019, 3.4645626097088096, 0.619928786223229, -1},
            {"calm", 1, true, 87.795170578764768, 8.2624202996318594, 0.76143769200194056, 1},
            {"calm", 7, true, 614.644655591027, 8.5647059592119383, 0.72107773793253394, 1},
            {"calm", 42, true, 3404.9405231332366, 4.6760785941754097, 0.79825453712672312, 1},
            {"calm", 9999999, true, 799999938.46073282, 3.4008760815123411, 0.78925696498467346, 1},
            {"calm", 12345678, true, 987654248.755445, 7.7243140806796227, 0.90629350444611101, 1},
            {"lively", 0, true, 19.477713456214236, 3.4645626097088096, 0.83690386140135919, -1},
            {"lively", 1, true, 32.323921687693527, 8.2624202996318594, 1.0279408842026199, 1},
            {"lively", 7, true, 226.12740100714797, 8.5647059592119383, 0.97345494620892092, 1},
            {"lively", 42, true, 1274.9096705069146, 4.6760785941754097, 1.0776436251210764, 1},
            {"lively", 9999999, true, 299999976.33133376, 3.4008760815123411, 1.0654969027293093, 1},
            {"lively", 12345678, true, 370370342.65627307, 7.7243140806796227, 1.2234962310022499, 1},
            {"bare", 0, false, 0, 0, 0, 0},
            {"bare", 1, true, 124.14979794600632, 1.5313099733857096, 0.7656582313768332, -1},
            {"bare", 7, true, 598.03742408486482, 2.3244141100130964, 0.92668515589600564, -1},
            {"bare", 42, false, 0, 0, 0, 0},
            {"bare", 9999999, false, 0, 0, 0, 0},
            {"bare", 12345678, true, 987654304.67223704, 1.5463801267052435, 0.7657024149803644, 1},
            {"often", 0, true, 3.0190041357974544, 3.4645626097088096, 0.619928786223229, -1},
            {"often", 1, true, 8, 8.2624202996318594, 0.76143769200194056, 1},
            {"often", 7, true, 56, 8.5647059592119383, 0.72107773793253394, 1},
            {"often", 42, true, 337.6960953513327, 4.6760785941754097, 0.79825453712672312, 1},
            {"often", 9999999, true, 79999992.994398192, 3.4008760815123411, 0.78925696498467346, 1},
            {"often", 12345678, true, 98765424, 7.7243140806796227, 0.90629350444611101, 1},
        };
        const auto breezeOf = [](const QString& kind) {
            return HallTree::Breeze{kind == QLatin1String("lively") ? 2.5 : 1, kind == QLatin1String("bare"), kind == QLatin1String("often")};
        };
        QStringList differ;
        for (const Row& r : macGusts) {
            const auto g = breezeOf(QString::fromLatin1(r.kind)).gust(r.n);
            const auto near = [](double a, double b) { return std::abs(a - b) <= 1e-9 * std::max(1.0, std::abs(b)); };
            if (g.has_value() != r.any || (g && !(near(g->start, r.start) && near(g->duration, r.duration) &&
                                                  near(g->strength, r.strength) && g->direction == r.direction))) {
                differ.append(QStringLiteral("%1 %2").arg(QString::fromLatin1(r.kind)).arg(r.n));
            }
        }
        check(differ.isEmpty() && std::abs(HallTree::Breeze::envelope(0.2) - 0.74074074074074081) < 1e-12 &&
                  std::abs(HallTree::Breeze::envelope(0.65) - 0.49999999999999978) < 1e-12,
              QStringLiteral("§13 Q9: the Mac's breeze, gust for gust (%1)").arg(differ.join(QStringLiteral(", "))));
        check(!HallTree::Breeze{0, false, true}.next(1000), QStringLiteral("§13 Q8: Still (or Rest, Reduce Motion): no gust"));

        // A tree in motion, drawn as the Ground draws it: autumn, so there are loose leaves, and a gust every eight seconds.
        const auto seasonAt = [&](const QString& date) {
            return HallTree::seasonFrom(bridge.hallSeason({{"date", date}, {"hemisphere", QStringLiteral("northern")}}));
        };
        const HallTree::Tree tree = HallTree::treeFrom(bridge.hallTree({{"penNameID", QStringLiteral("study-pen-aldous")}, {"detail", QStringLiteral("balanced")}}));
        const HallTree::Season today = seasonAt(QStringLiteral("2026-10-28T12:00:00")), tomorrow = seasonAt(QStringLiteral("2026-10-29T12:00:00"));
        HallTree::Motion m(tree);
        m.breeze = HallTree::Breeze{1, false, true};
        m.today = today;
        m.tomorrow = tomorrow;
        const auto gust = m.breeze.next(1000).value();
        const double mid = gust.start + HallTree::Breeze::crossing + gust.duration * 0.3;
        bool stillWood = true, swaying = false;
        for (int i = 0; i < tree.limbs.size(); ++i) {
            const double a = m.sway(i, mid, gust, std::nullopt);
            if (tree.limbs[i].root || tree.limbs[i].parent < 0) { stillWood = stillWood && a == 0; } else { swaying = swaying || a != 0; }
        }
        check(stillWood && swaying, QStringLiteral("§13 Q2: in a gust the branches sway; the roots and trunk never move"));
        {   // Calm's gusts come a minute or two apart: a moment between them
            HallTree::Motion calm(tree);
            calm.breeze = HallTree::Breeze{1, false, false};
            const auto g = calm.breeze.next(5000).value();
            double t = g.start - 1;
            while (calm.breeze.gustAt(t)) { t -= 1; }
            check(calm.busyUntil(t) == t, QStringLiteral("§13 between gusts: nothing moves, nothing redrawn"));
        }
        QImage frame(640, 640, QImage::Format_ARGB32_Premultiplied);
        for (double t = gust.start; t < gust.end() + 6; t += 1.0 / 30) {
            frame.fill(Qt::transparent);
            QPainter g(&frame);
            HallTree::draw(g, tree, today, 0.8, false, frame.size(), &m, t);
            g.end();
        }
        const int fallen = int(m.fallen().size());
        bool once = true;
        for (const int i : m.fallen()) { once = once && !m.lets(i, int(tree.sites.limb[i]), gust.start + gust.duration * 0.9, gust, std::nullopt); }
        check(fallen > 0 && once,
              QStringLiteral("§13 Q4: loose leaves let go in the gust (%1), each once").arg(fallen));
        m.breeze.activity = 0;   // no next gust: only what fell could keep it moving
        const double after = gust.end() + 6 + 5.1;   // the frames ran to gust.end() + 6; a leaf falls for 4.2 s, a petal 5
        check(m.busyUntil(after) == after, QStringLiteral("§13 … and all is still once they have fallen"));

        // Q4: the frame cost, by detail, at the window's size: recorded in SP-283.
        QStringList costs;
        for (const QString& d : {QStringLiteral("simple"), QStringLiteral("balanced"), QStringLiteral("rich")}) {
            const HallTree::Tree t = HallTree::treeFrom(bridge.hallTree({{"penNameID", QStringLiteral("study-pen-aldous")}, {"detail", d}}));
            HallTree::Motion mm(t);
            mm.breeze = HallTree::Breeze{1, false, true};
            mm.today = today;
            mm.tomorrow = tomorrow;
            QImage big(1280, 860, QImage::Format_ARGB32_Premultiplied);
            for (int k = 0; k < 20; ++k) {
                big.fill(Qt::transparent);
                QPainter g(&big);
                QElapsedTimer c;
                c.start();
                HallTree::draw(g, t, today, 0.8, false, big.size(), &mm, gust.start + 2 + k / 30.0);
                mm.record(c.nsecsElapsed() / 1e9);
            }
            costs.append(QStringLiteral("%1 %2 ms").arg(d).arg(mm.lastMeanMs, 0, 'f', 1));
        }
        std::printf("§13 frame cost at 1280x860: %s\n", qPrintable(costs.join(QStringLiteral(", "))));
        int pressed = 0;
        m.onPressure = [&] { ++pressed; };
        for (int k = 0; k < 30; ++k) { m.record(0.05); }
        check(pressed == 1, QStringLiteral("§13 Q4: ten slow frames are pressure, once"));

        // The Ground: frames at 30 fps while the tree moves (Q2); a Tell's awakening (Q5); the first showing (Q6).
        HallGround* ground = hall->ground();
        const auto settle = [&] { return QTest::qWaitFor([&] { return hall->settled() && ground->settled(); }, 10000); };
        w.setDestination(LandingWindow::Destination::Keep);
        {
            const QVariantMap s0 = bridge.openProject(secondRoot, appSupport).value(QStringLiteral("scenes")).toList().value(0).toMap();
            bridge.saveScene(secondID, secondRoot, appSupport, s0.value(QStringLiteral("sceneID")).toString(),
                             s0.value(QStringLiteral("metadataPath")).toString(), s0.value(QStringLiteral("contentPath")).toString(),
                             QStringLiteral("The second work, changed again, for its tree to awaken."), 0, 0, 0);
        }
        const QStringList before = editionIDs(bridge, appSupport);
        const QStringList said13 = tellThrough(w, secondRoot, false);
        QString made;
        for (const QString& id : editionIDs(bridge, appSupport)) { if (!before.contains(id)) { made = id; } }
        check(said13.value(1).contains(QStringLiteral("was told")) && !made.isEmpty() && ground->awaiting() == made,
              QStringLiteral("§13 Q5: a new edition waits to awaken its tree (%1)").arg(said13.join(QStringLiteral(" / "))));
        w.setDestination(LandingWindow::Destination::Hall);
        const auto holds = [&](const QString& id) { return hall->indexOf(id) >= 0 || !hall->groupOf(id).isEmpty(); };
        check(QTest::qWaitFor([&] {
            for (int i = 0; i < hall->tabBar()->count(); ++i) {
                hall->tabBar()->setCurrentIndex(i);
                if (holds(made)) { return true; }
            }
            return false;
        }, 10000), QStringLiteral("waited in vain (line 1186)"));
        check(holds(made) && settle() && QTest::qWaitFor([&] { return ground->awaiting().isEmpty(); }, 5000) &&
                  (!ground->hasTree() || (ground->motion() != nullptr && ground->motion()->awakenedAt.has_value())),
              QStringLiteral("§13 Q5: its tab (%1) seen, it awakens, once").arg(hall->shownTab()));

        // On a pen name's tab: a Tell's awakening and the first showing in a launch play as one (Q5, Q6).
        w.setDestination(LandingWindow::Destination::Keep);
        QString penEdition;
        for (int i = 0; i < hall->tabBar()->count() && penEdition.isEmpty(); ++i) {
            if (hall->tabBar()->tabData(i).toString() == QLatin1String("uncredited")) { continue; }
            hall->tabBar()->setCurrentIndex(i);
            for (int j = 0; j < hall->grid()->count() && penEdition.isEmpty(); ++j) { penEdition = hall->grid()->item(j)->data(Qt::UserRole).toString(); }
        }
        ground->awaken(penEdition);
        HallGround::forgetArrival();   // and this is the launch's first showing again
        w.setDestination(LandingWindow::Destination::Hall);
        check(!penEdition.isEmpty() && settle() && QTest::qWaitFor([&] { return ground->awaiting().isEmpty(); }, 5000) &&
                  ground->hasTree() && ground->motion() != nullptr && ground->motion()->awakenedAt.has_value(),
              QStringLiteral("§13 Q5: a pen name's tree awakens"));
        check(ground->arriving() && ground->framing() && ground->frameInterval() == 33,
              QStringLiteral("§13 Q6: the first showing plays with it, at 30 fps (%1 ms)").arg(ground->frameInterval()));
        QTest::keyClick(&w, Qt::Key_Shift);
        check(QTest::qWaitFor([&] { return !ground->arriving(); }, 1000), QStringLiteral("§13 Q6: a key ends the first showing there"));
        w.setDestination(LandingWindow::Destination::Keep);
        w.setDestination(LandingWindow::Destination::Hall);
        QTest::qWait(300);
        check(!ground->arriving(), QStringLiteral("§13 Q6: once a launch"));

        keep->setPreference(QStringLiteral("reduceMotion"), true);
        HallGround::forgetArrival();
        ground->awaken(penEdition);
        w.setDestination(LandingWindow::Destination::Keep);
        w.setDestination(LandingWindow::Destination::Hall);
        check(settle() && QTest::qWaitFor([&] { return ground->awaiting().isEmpty(); }, 5000) && !ground->arriving() &&
                  ground->motion() != nullptr && !ground->motion()->awakenedAt && !ground->treeMoving(),
              QStringLiteral("§13 Q8: Reduce Motion: no awakening, no first showing, the tree still"));
        keep->setPreference(QStringLiteral("reduceMotion"), {});

        qputenv("SCRIVI_HALL_BREEZE", "often");
        keep->setPreference(QString::fromLatin1(KeepSettings::kHallTreeActivity), QStringLiteral("lively"));
        check(QTest::qWaitFor([&] { return ground->treeMoving() && ground->frameInterval() == 33; }, 12000),
              QStringLiteral("§13 Q2: a gust comes, the tree moves at 30 fps"));
        keep->setPreference(QString::fromLatin1(KeepSettings::kHallRest), true);
        check(QTest::qWaitFor([&] { return !ground->treeMoving(); }, 15000) && ground->motion() != nullptr &&
                  !ground->motion()->breeze.next(HallGround::now()),
              QStringLiteral("§13 Q8: Rest: no more gusts"));
        w.setDestination(LandingWindow::Destination::Keep);
        QTest::qWait(50);
        check(!ground->framing(), QStringLiteral("§13 hidden: no frames"));
        keep->setPreference(QString::fromLatin1(KeepSettings::kHallRest), {});
        keep->setPreference(QString::fromLatin1(KeepSettings::kHallTreeActivity), {});
        qunsetenv("SCRIVI_HALL_BREEZE");
    }

    // ── §14 the band (SP-286, T-0870; Q4, Q5, Q7) ───────────────────────────────────────────────────────────────────────
    {
        w.setDestination(LandingWindow::Destination::Hall);
        settle();
        QStringList singles;   // two editions standing alone, grouped and opened
        for (const QVariant& v : hall->shownItems()) {
            if (!v.toMap().contains(QStringLiteral("groupID"))) { singles.append(v.toMap().value(QStringLiteral("editionID")).toString()); }
        }
        check(singles.size() >= 2, QStringLiteral("§14 two editions to group (%1)").arg(singles.size()));
        const int start14 = hall->undoStack()->index();
        hall->askGroupName = [](const QString&, const QString&) { return QStringLiteral("Banded"); };
        hall->drop(singles.value(0), hall->grid()->item(hall->indexOf(singles.value(1))), HallSurface::Zone::Onto);
        settle();
        const QString g = hall->groupOf(singles.value(0));
        hall->toggleOpen(g);
        check(hall->band(g) == nullptr, QStringLiteral("§14 Q7: two members in a wide grid stay as cells"));
        const QSize wide = w.size();
        w.resize(300, wide.height());   // one cell across: two members need more than a row
        check(QTest::qWaitFor([&] { return hall->band(g) != nullptr && hall->bandItem(g) != nullptr; }, 5000) && hall->columns() == 1,
              QStringLiteral("§14 Q7: more than a row: one band (%1 across)").arg(hall->columns()));
        GroupPresenter* ring = hall->band(g);
        QListWidgetItem* bandCell = hall->bandItem(g);
        check(QTest::qWaitFor([&] { return !ring->isTurning(); }, 3000), QStringLiteral("waited in vain (line 1268)"));
        // Overlapping, short of the carousel's onset: the band stands for the cover chosen on it; → chooses the next.
        check(!ring->isCarousel() && bandCell->sizeHint().width() >= hall->grid()->viewport()->width() - 8 &&
                  bandCell->data(Qt::UserRole).toString() == ring->ids().value(0),
              QStringLiteral("§14 the band is the grid's width; overlapping, its first chosen (%1 wide)").arg(bandCell->sizeHint().width()));
        hall->grid()->setFocus();
        hall->grid()->setCurrentItem(bandCell);
        QTest::keyClick(hall->grid(), Qt::Key_Right);
        check(hall->bandItem(g)->data(Qt::UserRole).toString() == ring->ids().value(1) &&
                  hall->bandItem(g)->data(Qt::AccessibleTextRole).toString().endsWith(QStringLiteral(", in Banded")),
              QStringLiteral("§14 → chooses the next cover on an overlapping band: ") + hall->bandItem(g)->data(Qt::AccessibleTextRole).toString());
        w.resize(200, wide.height());   // narrower still: past the core's onset, a carousel
        check(QTest::qWaitFor([&] { return hall->band(g) != nullptr && hall->band(g)->isCarousel() && !hall->band(g)->isTurning(); }, 5000),
              QStringLiteral("§14 Q3: past the onset, the band is a carousel"));
        ring = hall->band(g);
        bandCell = hall->bandItem(g);
        const QStringList members = ring->ids();
        const QString front = ring->front();
        check(bandCell->data(Qt::UserRole).toString() == front &&
                  bandCell->data(Qt::AccessibleTextRole).toString().endsWith(QStringLiteral(", in Banded, %1 of 2").arg(members.indexOf(front) + 1)),
              QStringLiteral("§14 the band stands for its front; heard with where it is: ") + bandCell->data(Qt::AccessibleTextRole).toString());
        const int entries = hall->undoStack()->index();
        hall->grid()->setFocus();
        hall->grid()->setCurrentItem(bandCell);
        QTest::keyClick(hall->grid(), members.indexOf(front) == 0 ? Qt::Key_Right : Qt::Key_Left);
        const QString other = members.value(1 - members.indexOf(front));
        check(QTest::qWaitFor([&] { return !ring->isTurning() && ring->front() == other; }, 3000) && hall->bandItem(g)->data(Qt::UserRole).toString() == other,
              QStringLiteral("§14 Q4: an arrow turns it; the band stands for the new front"));
        check(QTest::qWaitFor([&] { return settle() && hall->featuredOf(g) == other; }, 5000) && hall->undoStack()->index() == entries,
              QStringLiteral("§14 Q5: the turn is kept, not on the Undo stack"));
        // Find… turns it to its match, for the Find only.
        hall->showFind();
        hall->findChild<QLineEdit*>(QStringLiteral("hallFindField"))->setText(HallSurface::titleOf(hall->edition(front)));
        check(QTest::qWaitFor([&] { return !ring->isTurning() && ring->front() == front; }, 5000), QStringLiteral("§14 Find… turns the band to its match"));
        hall->endFind();
        check(QTest::qWaitFor([&] { return !ring->isTurning() && ring->front() == other && hall->featuredOf(g) == other; }, 3000),
              QStringLiteral("§14 and back to the front kept when Find ends"));
        w.resize(wide);
        check(QTest::qWaitFor([&] { return hall->band(g) == nullptr; }, 5000), QStringLiteral("§14 wide again: the members are cells again"));
        hall->toggleOpen(g);
        while (hall->undoStack()->index() > start14) { hall->undoStack()->undo(); settle(); }
    }

    if (failures != 0) { return 1; }
    std::puts("hall-ok");
    return 0;
}
