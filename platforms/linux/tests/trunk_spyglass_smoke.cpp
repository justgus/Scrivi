// trunk_spyglass_smoke — EP-070 S4 (SP-308, T-0956–T-0958): the Spyglass, offscreen, from the real Trunk on real works with real histories.
//
//   §1 a passage opens at it, marked; the revision it is at; Find in what is drawn
//   §2 Earlier and Later to each end; the lists; another branch, along which Earlier and Later stay; Return to the Start
//   §3 a comparison at the same scene, and closing it
//   §4 the ways in: double-click, Return, the menus, a search's passage; one window a work
//   §5 the place kept over a restart of the window, and one whose revision is gone; the bar folded
//   §6 a work that is gone says so and nothing is made there; opened during a search; every file of the work as it was
// ⚠️ NOT covered (live pass only): a large history, Orca, how it looks.
//
//   argv[1] = scratch dir. $XDG_DATA_HOME drives appSupportRoot; offscreen (set by the script).

#include "AppEnvironment.hpp"
#include "AppSupport.hpp"
#include "KeepModel.hpp"
#include "LandingWindow.hpp"
#include "ScriviBridge.hpp"
#include "Spyglass.hpp"
#include "TrunkSurface.hpp"

#include <QApplication>
#include <QCryptographicHash>
#include <QDialog>
#include <QDir>
#include <QDirIterator>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QSettings>
#include <QTest>
#include <QToolButton>

#include <cstdio>
#include <cstdlib>
#include <memory>

namespace {

int failures = 0;

void check(bool cond, const QString& what)
{
    if (!cond) {
        std::printf("FAIL: %s\n", qUtf8Printable(what));
        ++failures;
    }
}

template <class F> bool soon(F f, int ms = 10000) { return QTest::qWaitFor(f, ms); }

// Every file of a package but its derived cache, with its contents.
QMap<QString, QByteArray> filesOf(const QString& package)
{
    QMap<QString, QByteArray> out;
    for (QDirIterator it(package, QDir::Files | QDir::Hidden, QDirIterator::Subdirectories); it.hasNext();) {
        const QString path = it.next();
        QFile f(path);
        if (path.contains(QStringLiteral(".scrivi-cache")) || !f.open(QIODevice::ReadOnly)) { continue; }
        out.insert(path, QCryptographicHash::hash(f.readAll(), QCryptographicHash::Sha256));
    }
    return out;
}

} // namespace

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    QApplication::setOrganizationName(QStringLiteral("CaposoftTrunkSpyglassSmoke"));
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    if (argc < 2) { std::fprintf(stderr, "usage: trunk_spyglass_smoke <scratchDir>\n"); return 2; }
    const QString scratch = QString::fromUtf8(argv[1]);
    QDir().mkpath(scratch);
    const QString root = scrivi::linux_app::appSupportRoot();
    QDir().mkpath(root);
    ScriviBridge b;
    b.bootstrap(QStringLiteral("Spyglass Tester"), root);

    // ── A work of one long scene, written over four sessions; the last one's first try left on another branch ───────────
    const QString path = scratch + QStringLiteral("/one.inkwyn"), other = scratch + QStringLiteral("/two.inkwyn");
    const QString id = b.createProject(path, root, QStringLiteral("Zephyr"), QStringLiteral("one")).value(QStringLiteral("projectID")).toString();
    const QString otherID = b.createProject(other, root, QStringLiteral("Mistral"), QStringLiteral("two")).value(QStringLiteral("projectID")).toString();
    const QVariantMap scene = b.openProject(path, root).value(QStringLiteral("scenes")).toList().value(0).toMap();
    const QString sceneID = scene.value(QStringLiteral("sceneID")).toString();
    // A second scene after it, its words written in the second session.
    const QString second = b.createScene(path, root, id, scene.value(QStringLiteral("chapterID")).toString(), sceneID).value(QStringLiteral("sceneID")).toString();
    const QString secondText = QStringLiteral("Élan\\, and the ferry left\\.");
    check(!second.isEmpty(), QStringLiteral("fixture: a second scene"));
    QString filler;
    for (int i = 1; i <= 120; ++i) { filler += QStringLiteral("Café number %1 was shut\\.\n\n").arg(i); }
    const QString lost = QStringLiteral("A *marigold* lay on the step\\."), end = QStringLiteral("\n\nThe road ended\\.");
    const QStringList drafts{filler, filler + lost + end, filler + QStringLiteral("Nothing lay on the step\\.") + end};
    const QString branch = filler + QStringLiteral("A juniper burned\\.") + end;
    qint64 clock = 0;
    QString was;
    const auto write = [&](const QString& t) {
        ScriviBridge::captureNoteEdit(path, sceneID, t, int(t.size()), was, clock += 1000);
        ScriviBridge::captureFlush(path, QStringLiteral("test"));
        was = t;
    };
    const auto save = [&] {
        b.saveScene(id, path, root, sceneID, scene.value(QStringLiteral("metadataPath")).toString(), scene.value(QStringLiteral("contentPath")).toString(), was, 0, 0, 0);
        ScriviBridge::historyNoteScenePersisted(path, sceneID, was);
        ScriviBridge::historyClose(path);
    };
    for (const QString& d : drafts) {
        ScriviBridge::historyOpen(path);
        ScriviBridge::historyValidateScene(path, sceneID, was);
        if (d == drafts.at(1)) {
            ScriviBridge::historyValidateScene(path, second, QString());
            ScriviBridge::captureNoteEdit(path, second, secondText, int(secondText.size()), QString(), clock += 1000);
            ScriviBridge::captureFlush(path, QStringLiteral("test"));
        }
        if (d == drafts.at(1)) {   // live pass 2: written, made italic and deleted in one sitting
            write(filler + QStringLiteral("The saffron lantern went out\\."));
            write(filler + QStringLiteral("The *saffron* lantern went out\\."));
        }
        write(d);
        save();
        QTest::qWait(1100);   // the core's dates are to the second: each its own
    }
    ScriviBridge::historyOpen(path);   // the third draft undone and another written: it stays on its own branch
    ScriviBridge::historyValidateScene(path, sceneID, was);
    ScriviBridge::captureUndo(path);
    was = drafts.at(1);
    ScriviBridge::captureNoteApplied(path, sceneID, was);
    write(branch);
    save();
    b.closeProject(path);

    const QVariantMap rev = b.trunkRevisions(path, {});
    const QVariantList sessions = rev.value(QStringLiteral("sessions")).toList(), branches = rev.value(QStringLiteral("branches")).toList();
    check(sessions.size() == 3 && branches.size() == 2, QStringLiteral("fixture: three sessions on the work's own branch, two branches (%1, %2)").arg(sessions.size()).arg(branches.size()));
    if (sessions.size() != 3 || branches.size() != 2) { return 1; }
    const auto event = [&](int i) { return sessions.at(i).toMap().value(QStringLiteral("lastEventID")).toString(); };
    QString away;   // the other branch's tip
    for (const QVariant& v : branches) { if (!v.toMap().value(QStringLiteral("current")).toBool()) { away = v.toMap().value(QStringLiteral("tipEventID")).toString(); } }

    const int at = int(drafts.at(1).indexOf(lost));
    const QVariantMap entry = b.trunkAdmit(root, {{"mode", "copy"}, {"projectID", id}, {"workTitle", "Zephyr"}, {"eventID", event(1)}, {"sceneID", sceneID},
                                                  {"offsetUtf8", int(filler.toUtf8().size())}, {"length", int(lost.toUtf8().size())}, {"text", lost}})
                                  .value(QStringLiteral("entry")).toMap();
    const QString entryID = entry.value(QStringLiteral("entryID")).toString();
    AppEnvironment env(root);
    LandingWindow w(&env, scratch);
    env.setLandingWindow(&w);
    w.resize(1100, 750);
    w.show();
    KeepModel* keep = w.keep();
    TrunkSurface* trunk = w.trunk();
    keep->admit(id, path);
    keep->admit(otherID, other);
    check(soon([&] { return keep->card(id).state == KeepModel::CardState::Ready && keep->card(otherID).state == KeepModel::CardState::Ready; }, 15000),
          QStringLiteral("two works in the Keep"));
    keep->setAside(id);
    w.setDestination(LandingWindow::Destination::Trunk);
    check(soon([&] { return trunk->isLoaded() && trunk->objects().size() == 2 && trunk->settled(); }, 20000), QStringLiteral("a work and a passage rest"));
    const QString folio = keep->setAsideWorks().value(0).id;   // SP-314: its own name in the Trunk
    const auto files = filesOf(path);   // now: the Keep has given it its artwork

    Spyglass* s = nullptr;
    const auto ready = [&](const QString& e) {
        return soon([&] { s = Spyglass::find(id); return s != nullptr && !s->page()->isLoading() && s->page()->eventID() == e && s->page()->failure().isEmpty(); }, 15000)
               && (QTest::qWait(50), true);
    };
    const auto button = [&](const QString& name) {
        for (auto* p : s->findChildren<QPushButton*>()) { if (p->text() == name) { return p; } }
        return static_cast<QPushButton*>(nullptr);
    };
    const auto text = [&](const SpyglassPage* p) { return p->view()->toPlainText(); };
    const auto inView = [&](const SpyglassPage* p, const QString& words) {
        const int i = int(text(p).indexOf(words));
        QTextCursor c(p->view()->document());
        c.setPosition(std::max(i, 0));
        return i >= 0 && p->view()->viewport()->rect().contains(p->view()->cursorRect(c).center());
    };
    const auto marked = [&] {
        const auto x = s->page()->view()->extraSelections();
        return x.size() == 1 ? x.first().cursor.selectedText() : QString();
    };
    const auto pick = [&](const QString& verb, int row) {   // the list just opened: its rows, then one of them
        auto* d = s->findChild<QDialog*>(QStringLiteral("spyglassList"));
        if (d == nullptr) { return -1; }
        auto* list = d->findChild<QListWidget*>();
        const int rows = list->count();
        list->setCurrentRow(row);
        for (auto* p : d->findChildren<QPushButton*>()) { if (p->text() == verb) { p->click(); break; } }
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        return rows;
    };

    // ── §1 ────────────────────────────────────────────────────────────────────────────────────────────────────────────
    trunk->select(entryID);
    QTest::keyClick(trunk, Qt::Key_Return);
    check(ready(event(1)), QStringLiteral("§1 Return opens the passage at its revision"));
    if (s == nullptr) { return 1; }
    check(marked() == lost && inView(s->page(), lost), QStringLiteral("§1 marked, and in view, past accents (%1)").arg(marked()));
    check(text(s->page()).startsWith(QLatin1String("# ")) && text(s->page()).contains(QStringLiteral("The road ended")) && at > 0, QStringLiteral("§1 the whole work around it"));
    check(s->windowTitle() == QStringLiteral("Zephyr — Spyglass"), QStringLiteral("§1 the window's name (%1)").arg(s->windowTitle()));
    auto* heading = s->findChild<QLabel*>(QStringLiteral("spyglassHeading"));
    check(heading->text().startsWith(QStringLiteral("As it was ")) && !heading->text().contains(QStringLiteral("another branch")), QStringLiteral("§1 the heading (%1)").arg(heading->text()));
    check(s->page()->view()->isReadOnly(), QStringLiteral("§1 read-only"));
    QTest::keyClicks(s->page()->view(), QStringLiteral("typed"));
    check(!text(s->page()).contains(QStringLiteral("typed")), QStringLiteral("§1 nothing can be typed in it"));
    const auto selected = [&] { return s->page()->view()->textCursor().selectedText(); };
    check(s->page()->find(QStringLiteral("a marigold lay"), true) && selected() == QStringLiteral("A *marigold* lay"), QStringLiteral("§1 Find sees through emphasis (%1)").arg(selected()));
    check(s->page()->find(QStringLiteral("shut."), true) && selected().startsWith(QStringLiteral("shut")) && s->page()->place() < 40, QStringLiteral("§1 through an escape, and round to the start"));
    check(s->page()->find(QStringLiteral("shut."), true) && s->page()->view()->textCursor().selectionStart() > int(text(s->page()).indexOf(QStringLiteral("number 2 "))),
          QStringLiteral("§1 the next one"));
    check(!s->page()->drawn().text.contains(u'\\') && s->page()->drawn().text.contains(QStringLiteral("A marigold lay on the step.")), QStringLiteral("§1 no backslash is drawn"));
    check(s->page()->find(QStringLiteral("number 120"), false) && inView(s->page(), QStringLiteral("number 120")), QStringLiteral("§1 backward, round to the end"));
    auto* field = s->findChild<QLineEdit*>();
    field->setText(QStringLiteral("nosuchword"));
    QTest::keyClick(field, Qt::Key_Return);
    const auto notFound = [&] { for (auto* l : s->findChildren<QLabel*>()) { if (l->text() == QStringLiteral("Not found")) { return !l->isHidden(); } } return false; };
    check(notFound(), QStringLiteral("§1 not found is said"));

    SpyglassTarget ferry;   // in the second scene, past the first's accents
    ferry.eventID = event(1);
    ferry.sceneID = second;
    ferry.offsetUtf8 = secondText.left(secondText.indexOf(QStringLiteral("ferry"))).toUtf8().size();
    ferry.lengthUtf8 = 5;
    Spyglass::open(id, QStringLiteral("Zephyr"), path, ferry);
    check(ready(event(1)) && marked() == QStringLiteral("ferry") && inView(s->page(), QStringLiteral("ferry")), QStringLiteral("§1 a passage in a later scene (%1)").arg(marked()));
    trunk->look(entryID);
    ready(event(1));

    // ── §2 ────────────────────────────────────────────────────────────────────────────────────────────────────────────
    s->returnToStart();
    check(ready(event(1)) && marked() == lost && inView(s->page(), lost), QStringLiteral("§2 Return to the Start: the passage, marked"));
    button(QStringLiteral("Later"))->click();
    check(ready(event(2)) && text(s->page()).contains(QStringLiteral("juniper")) && !button(QStringLiteral("Later"))->isEnabled(), QStringLiteral("§2 Later, to the end"));
    // Live pass, steps 4–7: a revision opens where its words changed, wherever the writer was; and it says when it is reading.
    const auto toTop = [&] { s->page()->view()->verticalScrollBar()->setValue(0); QTest::qWait(20); };
    check(marked().contains(QStringLiteral("juniper")) && inView(s->page(), QStringLiteral("juniper")), QStringLiteral("§2 at what it changed, marked (%1)").arg(marked()));
    toTop();
    s->earlier();
    check(heading->text() == QStringLiteral("Reading…"), QStringLiteral("§2 it says it is reading (%1)").arg(heading->text()));
    check(ready(event(1)) && inView(s->page(), lost) && marked().contains(QStringLiteral("marigold")), QStringLiteral("§2 from the top of the work, at what that one changed (%1)").arg(marked()));
    check(heading->text().contains(QStringLiteral("2 scenes changed")), QStringLiteral("§2 and how many scenes it changed (%1)").arg(heading->text()));
    s->earlier();
    s->returnToStart();
    check(ready(event(1)) && marked() == lost, QStringLiteral("§2 chosen while another is being read: the last one chosen"));
    s->earlier();
    check(ready(event(0)) && !text(s->page()).contains(QStringLiteral("marigold")) && !button(QStringLiteral("Earlier"))->isEnabled() && button(QStringLiteral("Later"))->isEnabled(),
          QStringLiteral("§2 Earlier, to the beginning"));
    s->showRevisions();
    check(pick(QStringLiteral("Read"), 0) == 3 && ready(event(2)), QStringLiteral("§2 Revisions lists every session, newest first"));
    s->showBranches();
    int row = 0;
    for (int i = 0; i < branches.size(); ++i) { if (branches.at(i).toMap().value(QStringLiteral("tipEventID")).toString() == away) { row = i; } }
    check(pick(QStringLiteral("Read"), row) == 2 && ready(away) && text(s->page()).contains(QStringLiteral("Nothing lay")) && heading->text().contains(QStringLiteral("another branch")),
          QStringLiteral("§2 another branch, and the heading says so (%1)").arg(heading->text()));
    s->earlier();
    check(ready(event(1)), QStringLiteral("§2 Earlier, to what both branches share"));
    s->later();
    check(ready(away), QStringLiteral("§2 Later stays on the branch being read"));
    // The Mac asks again through the shared revision: does the core then answer for the work's own branch?
    std::printf("note: through the shared revision, the core's tip is %s\n",
                b.trunkRevisions(path, {{"through", event(1)}}).value(QStringLiteral("tip")).toString() == away ? "the branch read" : "the other branch's");
    check(b.trunkRevisions(path, {}).value(QStringLiteral("current")) == rev.value(QStringLiteral("current")), QStringLiteral("§2 the work's own branch has not moved"));

    // Live pass 2, step 4: a passage deleted in the session that wrote it is found once, and Earlier and Later come back to it.
    const QVariantList saffron = b.trunkSearchWork(path, {{"query", "saffron"}}).value(QStringLiteral("results")).toList();
    check(saffron.size() == 1, QStringLiteral("§2 found once, though made italic (%1)").arg(saffron.size()));
    const QVariantMap m = saffron.value(0).toMap().value(QStringLiteral("match")).toMap();
    SpyglassTarget sat;
    sat.eventID = m.value(QStringLiteral("eventID")).toString();
    sat.sceneID = sceneID;
    sat.offsetUtf8 = m.value(QStringLiteral("startUtf8")).toLongLong();
    sat.lengthUtf8 = m.value(QStringLiteral("endUtf8")).toLongLong() - sat.offsetUtf8;
    Spyglass::open(id, QStringLiteral("Zephyr"), path, sat);
    const auto atSaffron = [&] { return ready(sat.eventID) && marked() == QStringLiteral("saffron") && inView(s->page(), QStringLiteral("saffron")); };
    check(atSaffron(), QStringLiteral("§2 opened inside a session (%1)").arg(marked()));
    s->later();
    check(ready(event(1)) && !text(s->page()).contains(QStringLiteral("saffron")) && inView(s->page(), lost), QStringLiteral("§2 Later: the session's end, where the passage was"));
    s->earlier();
    check(atSaffron(), QStringLiteral("§2 Earlier: the passage again, marked (%1)").arg(marked()));
    s->earlier();
    check(ready(event(0)), QStringLiteral("§2 Earlier again: the session before"));
    s->later();
    check(atSaffron(), QStringLiteral("§2 and Later, back to it (%1)").arg(marked()));
    trunk->look(entryID);
    ready(event(1));

    // ── §3 ────────────────────────────────────────────────────────────────────────────────────────────────────────────
    s->returnToStart();
    ready(event(1));
    toTop();
    s->showCompare();
    check(pick(QStringLiteral("Compare"), 0) == 3 && soon([&] { return s->compared() != nullptr && !s->compared()->isLoading() && !s->compared()->eventID().isEmpty(); }),
          QStringLiteral("§3 Compare With… lists the sessions"));
    QTest::qWait(50);
    check(s->compared()->eventID() == event(2) && s->compared()->isVisible() && s->page()->eventID() == event(1) && inView(s->compared(), QStringLiteral("A juniper burned")),
          QStringLiteral("§3 the second revision beside the first, at the same scene"));
    check(inView(s->page(), lost) && s->page()->view()->extraSelections().isEmpty() == false && s->compared()->view()->extraSelections().isEmpty(),
          QStringLiteral("§3 both where they differ, from the top of the work; the difference is not marked (Q6)"));
    s->compareWith(event(1));
    soon([&] { return !s->compared()->isLoading(); });
    QTest::qWait(50);
    check(s->findChild<QLabel*>(QStringLiteral("spyglassComparedHeading"))->text().contains(QStringLiteral("the same words")), QStringLiteral("§3 the same revision says so"));
    s->compareWith(event(2));
    soon([&] { return !s->compared()->isLoading(); });
    check(std::abs(s->compared()->width() - s->page()->width()) < 20, QStringLiteral("§3 half the window each (%1, %2)").arg(s->page()->width()).arg(s->compared()->width()));
    check(!s->findChild<QLabel*>(QStringLiteral("spyglassComparedHeading"))->text().isEmpty(), QStringLiteral("§3 with its date"));
    if (const QString dir = qEnvironmentVariable("TRUNK_RENDER_DIR"); !dir.isEmpty()) { QDir().mkpath(dir); s->grab().save(dir + QStringLiteral("/compare.png")); }
    button(QStringLiteral("Close Comparison"))->click();
    check(s->compared() == nullptr && s->page()->eventID() == event(1), QStringLiteral("§3 closed, the first as it was"));

    // ── §4 ────────────────────────────────────────────────────────────────────────────────────────────────────────────
    if (const QString dir = qEnvironmentVariable("TRUNK_RENDER_DIR"); !dir.isEmpty()) { s->returnToStart(); ready(event(1)); s->grab().save(dir + QStringLiteral("/spyglass.png")); }
    s->later();
    ready(event(2));
    const auto closeIt = [&] { s->close(); QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete); return Spyglass::find(id) == nullptr; };
    check(closeIt(), QStringLiteral("§4 it closes"));
    const auto centre = [&](const QString& which) { for (const auto& o : trunk->objects()) { if (o.id == which) { return trunk->rectOf(o).center().toPoint(); } } return QPoint(); };
    trunk->fitAll();
    QTest::mouseDClick(trunk, Qt::LeftButton, {}, centre(folio));
    check(ready(event(2)) && marked().isEmpty() && s->page()->place() > 1000, QStringLiteral("§4 a Folio double-clicked: where the writer last was"));
    QTest::mouseDClick(trunk, Qt::LeftButton, {}, centre(entryID));
    check(ready(event(1)) && marked() == lost, QStringLiteral("§4 a passage double-clicked: the same window, at the passage"));
    int open = 0;
    for (QWidget* top : QApplication::topLevelWidgets()) { open += qobject_cast<Spyglass*>(top) != nullptr ? 1 : 0; }
    check(open == 1, QStringLiteral("§4 one window a work"));
    const auto command = [&](const QString& which, const QString& name) {
        QMenu menu;
        trunk->addCommands(&menu, which);
        for (QAction* a : menu.actions()) { if (a->text() == name) { a->trigger(); return true; } }
        return false;
    };
    check(command(folio, QStringLiteral("Look Back Through the Spyglass")) && command(entryID, QStringLiteral("See It in the Spyglass")), QStringLiteral("§4 the menus' commands"));
    ready(event(1));
    auto* searchField = trunk->findChild<QLineEdit*>(QStringLiteral("trunkSearchField"));
    searchField->setText(QStringLiteral("juniper"));
    trunk->search();
    check(soon([&] { return !trunk->isSearching() && trunk->settled(); }, 20000), QStringLiteral("§4 a search"));
    trunk->showPassages(folio);
    auto* passages = trunk->findChild<QListWidget*>(QStringLiteral("trunkPassagesList"));
    QTest::keyClick(passages, Qt::Key_Return);
    check(ready(event(2)) && marked() == QStringLiteral("juniper"), QStringLiteral("§4 Return on a search's passage: the words found, marked (%1)").arg(marked()));

    // ── §5 ────────────────────────────────────────────────────────────────────────────────────────────────────────────
    trunk->clear();
    s->showBranches();
    pick(QStringLiteral("Read"), row);
    ready(away);
    s->earlier();
    ready(event(1));
    const int place = s->page()->place();
    closeIt();
    trunk->look(folio);
    const bool back = ready(event(1));   // ⚠️ first: the message reads `s` too, and GCC on x86 works a call's last argument out first
    check(back && s->page()->place() == place && s->page()->tip() == away, QStringLiteral("§5 the revision, its branch and the place are kept (%1, %2)").arg(s->page()->place()).arg(place));
    s->earlier();
    ready(event(0));
    s->returnToStart();
    check(ready(event(1)) && s->page()->place() == place, QStringLiteral("§5 Return to the Start: where this window opened"));
    closeIt();
    QSettings().setValue(QStringLiteral("trunk/spyglass/") + id, QVariantMap{{"eventID", "evt_gone"}, {"through", "evt_gone"}, {"place", 5}});
    trunk->look(folio);
    check(ready(event(2)), QStringLiteral("§5 a kept revision that is gone: the work as it is now"));
    auto* more = s->findChild<QToolButton*>(QStringLiteral("spyglassMore"));
    s->resize(1000, 700);
    QTest::qWait(20);
    check(more->isHidden() && button(QStringLiteral("Branches"))->isVisible() && button(QStringLiteral("Return to the Start"))->isVisible(), QStringLiteral("§5 every command by name"));
    s->resize(520, 700);
    QTest::qWait(20);
    check(!more->isHidden() && more->menu()->actions().size() == 4 && button(QStringLiteral("Branches"))->isHidden() && button(QStringLiteral("Earlier"))->isVisible(),
          QStringLiteral("§5 narrow: four of them in one menu (%1 wide)").arg(s->width()));
    more->menu()->actions().at(0)->trigger();
    check(pick(QStringLiteral("Read"), 2) == 3 && ready(event(0)), QStringLiteral("§5 and they work from it"));

    // ── §6 ────────────────────────────────────────────────────────────────────────────────────────────────────────────
    check(filesOf(path) == files, QStringLiteral("§6 every file of the work is as it was"));
    searchField->setText(QStringLiteral("marigold"));
    trunk->search();
    SpyglassTarget there = ferry;
    there.sceneID = sceneID;
    there.offsetUtf8 = filler.toUtf8().size();
    there.lengthUtf8 = lost.toUtf8().size();
    check(trunk->isSearching(), QStringLiteral("§6 a search is running"));
    Spyglass::open(id, QStringLiteral("Zephyr"), path, there);
    check(ready(event(1)) && marked() == lost, QStringLiteral("§6 opened while a search is running"));
    check(soon([&] { return !trunk->isSearching() && trunk->settled(); }, 20000) && trunk->objects().size() >= 1, QStringLiteral("§6 and the search ends"));
    trunk->clear();
    QDir().rename(path, scratch + QStringLiteral("/away.inkwyn"));
    trunk->look(entryID);
    check(soon([&] { return !s->page()->failure().isEmpty(); }) && s->page()->view()->isHidden() && s->page()->failure().contains(QStringLiteral("cannot be read now")),
          QStringLiteral("§6 a work that is gone says so (%1)").arg(s->page()->failure()));
    check(!QFileInfo::exists(path), QStringLiteral("§6 and nothing is made where it was"));
    QDir().rename(scratch + QStringLiteral("/away.inkwyn"), path);
    trunk->look(entryID);
    check(ready(event(1)) && marked() == lost && !s->page()->view()->isHidden(), QStringLiteral("§6 back, it opens again"));
    closeIt();
    env.setLandingWindow(nullptr);

    if (failures == 0) { std::printf("spyglass-ok\n"); }
    return failures == 0 ? 0 : 1;
}
