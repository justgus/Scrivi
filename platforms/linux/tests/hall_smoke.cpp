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
//
//   argv[1] = scratch dir. $XDG_DATA_HOME drives appSupportRoot; offscreen (set by the script).

#include "AppEnvironment.hpp"
#include "AppSupport.hpp"
#include "HallReader.hpp"
#include "HallDialogs.hpp"
#include "HallSurface.hpp"
#include "HallTell.hpp"
#include "KeepModel.hpp"
#include "KeepSurface.hpp"
#include "LandingWindow.hpp"
#include "ManuscriptTypography.hpp"
#include "ScriviBridge.hpp"

#include <QAccessible>
#include <QAction>
#include <QApplication>
#include <QDateTime>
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
#include <QPushButton>
#include <QScrollBar>
#include <QSignalSpy>
#include <QStackedWidget>
#include <QTabBar>
#include <QTextBlock>
#include <QTest>
#include <QTimer>

#include <cstdio>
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

QPushButton* button(QWidget* w, const QString& text)
{
    for (QPushButton* b : w->findChildren<QPushButton*>()) {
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
        f.open(QIODevice::WriteOnly);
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
    json.open(QIODevice::ReadOnly);
    QJsonObject e = QJsonDocument::fromJson(QString::fromUtf8(json.readAll()).replace(original, copy).toUtf8()).object();
    json.close();
    e.insert(QStringLiteral("toldAt"), QDateTime::fromString(e.value(QStringLiteral("toldAt")).toString(), Qt::ISODateWithMs)
                                           .addSecs(60).toString(Qt::ISODateWithMs));
    QFile out(world + QStringLiteral("/editions/") + copy + QStringLiteral(".json"));
    out.open(QIODevice::WriteOnly);
    out.write(QJsonDocument(e).toJson());
    out.close();
    QDir().mkpath(world + QStringLiteral("/editions/") + copy);
    for (const QString& f : QDir(world + QStringLiteral("/editions/") + original).entryList(QDir::Files)) {
        QFile::copy(world + QStringLiteral("/editions/") + original + QLatin1Char('/') + f,
                    world + QStringLiteral("/editions/") + copy + QLatin1Char('/') + f);
    }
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
    check(QTest::qWaitFor([&] { return QFile::exists(copiedPath) && hall->grid()->count() > 0; }, 15000) && offered == onDevice &&
              editionIDs(bridge, appSupport).size() == onDevice,
          QStringLiteral("§8 a folder chosen: the copy offered (%1 of %2) and made; the Hall reads it").arg(offered).arg(onDevice));
    const int shown = hall->grid()->count();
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
    QTest::qWaitFor([&] { return hall->edition(original).value(QStringLiteral("editionID")).toString() == original; }, 10000);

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
        f.open(QIODevice::WriteOnly);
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
        f.open(QIODevice::WriteOnly);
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
    QTest::qWaitFor([&] { return !hall->edition(pdfID).isEmpty(); }, 10000);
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
    all.open(QIODevice::ReadOnly);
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
    QTest::qWaitFor([&] { return keep->card(secondID).state == KeepModel::CardState::Ready; }, 15000);
    w.setDestination(LandingWindow::Destination::Keep);
    tellThrough(w, secondRoot, true, [&] { emit surface->tellRequested(secondID); });
    check(w.destination() == LandingWindow::Destination::Keep, QStringLiteral("§10 Cancel stays in the Keep"));
    said = tellThrough(w, secondRoot, false, [&] { emit surface->tellRequested(firstID); });
    check(said.value(1).contains(QStringLiteral("has changed since it was last told")) && w.destination() == LandingWindow::Destination::Keep,
          QStringLiteral("§10 an unchanged work stays in the Keep (%1)").arg(said.join(QStringLiteral(" / "))));
    said = tellThrough(w, secondRoot, false, [&] { emit surface->tellRequested(secondID); });
    check(said.value(1).contains(QStringLiteral("was told")) && w.destination() == LandingWindow::Destination::Hall,
          QStringLiteral("§10 a new edition from the Keep: the Hall is shown (%1)").arg(said.join(QStringLiteral(" / "))));

    if (failures != 0) { return 1; }
    std::puts("hall-ok");
    return 0;
}
