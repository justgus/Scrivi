// trunk_mosaic_smoke — EP-070 S5 (SP-309, T-0959–T-0963): the writer's Mosaics, offscreen, from the real Trunk on a real work.
//
//   §1 the tabs: make, rename, delete and Undo; the row that scrolls
//   §2 adding: a retained passage's exact words in two Mosaics, a work, a search's passage; a Spyglass selection across two scenes
//   §3 the surface: choosing, a drag as one act, Escape, the Ground held; In Order leaves Free alone, and Free it
//   §4 a note typed, Undo of the typing; a connection drawn, changed, removed; every command by name; AT-SPI
//   §5 Undo and Redo, a branch kept, Earlier States
//   §6 a restart: the open tab, the camera, Undo, a note half typed; every file of the work as it was
// ⚠️ NOT covered (live pass only): a real pointer, Orca, how it looks.
//
//   argv[1] = scratch dir. $XDG_DATA_HOME drives appSupportRoot; offscreen (set by the script).

#include "AppEnvironment.hpp"
#include "AppSupport.hpp"
#include "KeepModel.hpp"
#include "LandingWindow.hpp"
#include "MosaicSurface.hpp"
#include "ScriviBridge.hpp"
#include "Spyglass.hpp"
#include "TrunkPage.hpp"

#include <QAccessible>
#include <QAction>
#include <QAbstractButton>
#include <QApplication>
#include <QComboBox>
#include <QCryptographicHash>
#include <QDialog>
#include <QDir>
#include <QDirIterator>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QTest>
#include <QToolButton>

#include <algorithm>
#include <cstdio>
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

// An action by its name (its keys aside), in the menu or one of its own.
QAction* named(const QMenu* menu, const QString& name)
{
    for (QAction* a : menu->actions()) {
        if (a->text() == name && a->menu() == nullptr) { return a; }
        if (a->menu() != nullptr) { if (QAction* in = named(a->menu(), name)) { return in; } }
    }
    return nullptr;
}

QMenu* sub(const QMenu* menu, const QString& name)
{
    for (QAction* a : menu->actions()) { if (a->menu() != nullptr && a->text() == name) { return a->menu(); } }
    return nullptr;
}

template <class T> T* button(const QWidget* in, const QString& name)
{
    for (T* b : in->findChildren<T*>()) { if (b->text() == name) { return b; } }
    return nullptr;
}

} // namespace

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    QApplication::setOrganizationName(QStringLiteral("CaposoftTrunkMosaicSmoke"));
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    if (argc < 2) { std::fprintf(stderr, "usage: trunk_mosaic_smoke <scratchDir>\n"); return 2; }
    const QString scratch = QString::fromUtf8(argv[1]);
    QDir().mkpath(scratch);
    const QString root = scrivi::linux_app::appSupportRoot();
    QDir().mkpath(root);
    ScriviBridge b;
    b.bootstrap(QStringLiteral("Mosaic Tester"), root);

    // ── A work of two scenes; a sentence of the first deleted ──────────────────────────────────────────────────────────
    const QString path = scratch + QStringLiteral("/one.inkwyn");
    const QString id = b.createProject(path, root, QStringLiteral("Zephyr"), QStringLiteral("one")).value(QStringLiteral("projectID")).toString();
    const QVariantMap scene = b.openProject(path, root).value(QStringLiteral("scenes")).toList().value(0).toMap();
    const QString first = scene.value(QStringLiteral("sceneID")).toString();
    const QString second = b.createScene(path, root, id, scene.value(QStringLiteral("chapterID")).toString(), first).value(QStringLiteral("sceneID")).toString();
    const QString lost = QStringLiteral("A marigold lay on the step."), before = QStringLiteral("The café was shut. "), after = QStringLiteral(" The road ended.");
    const QString secondText = QStringLiteral("Élan, and the *ferry* left.");
    const QString was = before + lost + after, now = before + after.trimmed();
    ScriviBridge::historyOpen(path);
    ScriviBridge::historyValidateScene(path, first, QString());
    ScriviBridge::captureNoteEdit(path, first, was, int(was.size()), QString(), 1000);
    ScriviBridge::captureFlush(path, QStringLiteral("test"));
    ScriviBridge::historyValidateScene(path, second, QString());
    ScriviBridge::captureNoteEdit(path, second, secondText, int(secondText.size()), QString(), 2000);
    ScriviBridge::captureFlush(path, QStringLiteral("test"));
    ScriviBridge::historyClose(path);
    const QString event = b.trunkRevisions(path, {}).value(QStringLiteral("current")).toString();
    QTest::qWait(1100);
    ScriviBridge::historyOpen(path);
    ScriviBridge::historyValidateScene(path, first, was);
    ScriviBridge::captureNoteEdit(path, first, now, int(now.size()), was, 3000);
    ScriviBridge::captureFlush(path, QStringLiteral("test"));
    b.saveScene(id, path, root, first, scene.value(QStringLiteral("metadataPath")).toString(), scene.value(QStringLiteral("contentPath")).toString(), now, 0, 0, 0);
    ScriviBridge::historyNoteScenePersisted(path, first, now);
    ScriviBridge::historyClose(path);
    b.closeProject(path);
    const QString entryID = b.trunkAdmit(root, {{"mode", "retained"}, {"projectID", id}, {"workTitle", "Zephyr"}, {"eventID", event}, {"sceneID", first},
                                                {"offsetUtf8", int(before.toUtf8().size())}, {"length", int(lost.toUtf8().size())}})
                                .value(QStringLiteral("entry")).toMap().value(QStringLiteral("entryID")).toString();
    check(!entryID.isEmpty() && !event.isEmpty() && !second.isEmpty(), QStringLiteral("fixture"));

    AppEnvironment env(root);
    auto w = std::make_unique<LandingWindow>(&env, scratch);
    env.setLandingWindow(w.get());
    TrunkPage* page = nullptr;
    TrunkSurface* trunk = nullptr;
    MosaicModel* m = nullptr;
    MosaicSurface* s = nullptr;
    QStringList errors;
    const auto up = [&] {
        w->resize(1200, 800);
        w->show();
        page = w->trunkPage();
        trunk = w->trunk();
        m = page->mosaics();
        s = page->surface();
        QObject::connect(m, &MosaicModel::errorRaised, m, [&errors](const QString& e) { errors.append(e); });
        w->setDestination(LandingWindow::Destination::Trunk);
        QTest::qWaitForWindowExposed(w.get());
        w->activateWindow();
    };
    const auto settle = [&] { return soon([&] { return m->settled(); }) && (QTest::qWait(1), m->settled()); };
    up();
    w->keep()->admit(id, path);
    check(soon([&] { return w->keep()->card(id).state == KeepModel::CardState::Ready; }, 15000), QStringLiteral("the work in the Keep"));
    w->keep()->setAside(id);
    check(soon([&] { return w->keep()->setAsideWorks().size() == 1; }, 15000), QStringLiteral("set aside"));
    const QString folio = w->keep()->setAsideWorks().value(0).id;   // SP-314: its own name in the Trunk
    check(soon([&] { return trunk->isLoaded() && trunk->objects().size() == 2 && trunk->settled(); }, 20000) && settle(), QStringLiteral("a work and a passage rest"));
    const auto files = filesOf(path);

    const auto tabs = [&] { return page->findChild<QScrollArea*>()->widget()->findChildren<QToolButton*>(QString(), Qt::FindDirectChildrenOnly); };
    const auto shownTabs = [&] {
        QStringList out;
        for (const QToolButton* t : tabs()) { if (!t->isHidden()) { out.append(t->toolTip()); } }
        return out;
    };
    const auto notice = [&](const char* name) {
        const auto* n = page->findChild<QWidget*>(QString::fromLatin1(name));
        return n->isVisible() ? n->findChild<QLabel*>()->text() : QString();
    };
    const auto choose = [&](const std::function<void(QMenu*)>& fill, const QString& mosaic) {   // …Add to Mosaic ▸ this one
        QMenu menu;
        fill(&menu);
        const QMenu* add = sub(&menu, QStringLiteral("Add to Mosaic"));
        QAction* a = add != nullptr ? named(add, mosaic) : nullptr;
        if (a != nullptr) { a->trigger(); }
        return a != nullptr;
    };
    const auto ofKind = [&](const char* kind) {
        QStringList out;
        if (m->mosaic()) { for (const auto& t : m->mosaic()->tiles) { if (t.kind == QLatin1String(kind)) { out.append(t.id); } } }
        return out;
    };

    // ── §1 ────────────────────────────────────────────────────────────────────────────────────────────────────────────
    auto* build = page->findChild<QAbstractButton*>(QStringLiteral("buildMosaic"));
    check(build->isVisible() && shownTabs().isEmpty() && !w->undoCommands().undo, QStringLiteral("§1 the Trunk alone, Build a Mosaic at its foot"));
    build->click();
    check(settle() && m->mosaic() && s->isVisible() && !build->isVisible() && shownTabs().size() == 1 && shownTabs()[0].startsWith(QStringLiteral("Untitled, ")),
          QStringLiteral("§1 made, and gone to (%1)").arg(shownTabs().join(u'|')));
    if (!m->mosaic()) { return 1; }
    const auto whole = [&] {   // every tab as wide as its name, and in the frame
        const auto* frame = page->findChild<QWidget*>(QStringLiteral("trunkTabs"));
        for (const QToolButton* t : frame->findChildren<QToolButton*>()) {
            if (!t->isHidden() && (t->width() < t->sizeHint().width() || !frame->rect().contains(QRect(t->mapTo(frame, QPoint()), t->size())))) { return false; }
        }
        return true;
    };
    check(whole(), QStringLiteral("§1 its tab whole at once"));
    const QString one = m->openID();
    QTest::mouseDClick(tabs().last(), Qt::LeftButton);
    settle();
    auto* rename = s->findChild<QInputDialog*>(QStringLiteral("mosaicRename"));
    check(rename != nullptr, QStringLiteral("§1 a double click renames"));
    if (rename != nullptr) { rename->setTextValue(QStringLiteral("The Garden & After")); rename->accept(); }
    check(settle() && shownTabs() == QStringList{QStringLiteral("The Garden & After")} && w->undoCommands().undoText.contains(QStringLiteral("Rename")),
          QStringLiteral("§1 renamed (%1; %2)").arg(shownTabs().join(u'|'), w->undoCommands().undoText));
    m->create();
    check(settle() && whole() && m->openID() != one && shownTabs().size() == 2 && shownTabs()[0] == QStringLiteral("The Garden & After"), QStringLiteral("§1 a second, oldest first"));
    m->rename(QStringLiteral("Second"));
    settle();
    s->askDelete();
    auto* sure = s->findChild<QMessageBox*>(QStringLiteral("mosaicDelete"));
    check(sure != nullptr && sure->text().contains(QStringLiteral("Second")), QStringLiteral("§1 Delete… asks first"));
    if (sure != nullptr) { button<QPushButton>(sure, QStringLiteral("Delete"))->click(); }
    check(settle() && !m->mosaic() && whole() && shownTabs().size() == 1 && trunk->isVisible() && notice("mosaicNotice") == QStringLiteral("Deleted “Second”"),
          QStringLiteral("§1 deleted: the Trunk's tab says so (%1)").arg(notice("mosaicNotice")));
    m->dismissDeleted();
    check(notice("mosaicNotice").isEmpty() && w->undoCommands().undo, QStringLiteral("§1 dismissed, Edit ▸ Undo still brings it back"));
    if (const auto u = w->undoCommands(); u.undo) { u.undo(); }
    check(settle() && shownTabs().size() == 2 && !w->undoCommands().undo, QStringLiteral("§1 and does"));
    for (int i = 0; i < 14; ++i) { m->create(); }
    settle();
    m->rename(QStringLiteral("The last of a great many Mosaics"));
    settle();
    QTest::qWait(20);
    const auto* scroll = page->findChild<QScrollArea*>();
    const auto inRow = [&](const QWidget* t) { return scroll->viewport()->rect().contains(QRect(t->mapTo(scroll->viewport(), QPoint()), t->size())); };
    const auto all16 = tabs();   // made within one second, their order among themselves is not known
    const auto open16 = std::ranges::find_if(all16, [](const QToolButton* t) { return t->isChecked(); });
    check(shownTabs().size() == 16 && open16 != all16.end() && inRow(*open16) && !std::ranges::all_of(all16, inRow) && page->findChild<QWidget*>(QStringLiteral("trunkTabs"))->geometry().right() < page->width(),
          QStringLiteral("§1 a row that scrolls shows the open tab"));
    QMenu destination;
    page->addDestinationCommands(&destination);
    check(named(&destination, QStringLiteral("Build a Mosaic")) && named(&destination, QStringLiteral("Rename…")) && named(&destination, QStringLiteral("Delete…")), QStringLiteral("§1 all three in the destination menu"));
    page->focusSearch();
    check(!m->mosaic() && trunk->isVisible(), QStringLiteral("§1 Find… is the Trunk's tab's"));

    // ── §2 ────────────────────────────────────────────────────────────────────────────────────────────────────────────
    const auto ofEntry = [&](QMenu* menu) { trunk->addCommands(menu, entryID); };
    check(choose(ofEntry, QStringLiteral("The Garden && After")) && notice("mosaicNotice").startsWith(QStringLiteral("Reading the passage")) && soon([&] { return notice("mosaicNotice") == QStringLiteral("Added to The Garden & After"); }),
          QStringLiteral("§2 a retained passage is added, and said (%1)").arg(notice("mosaicNotice") + errors.join(u'|')));
    check(choose(ofEntry, QStringLiteral("Second")) && soon([&] { return notice("mosaicNotice") == QStringLiteral("Added to Second"); }), QStringLiteral("§2 and to another"));
    button<QPushButton>(page->findChild<QWidget*>(QStringLiteral("mosaicNotice")), QStringLiteral("Open"))->click();
    check(settle() && m->openName() == QStringLiteral("Second") && m->mosaic()->tiles.size() == 1 && m->mosaic()->tiles[0].text == lost,
          QStringLiteral("§2 Open goes to it; its exact words (%1)").arg(m->mosaic() && !m->mosaic()->tiles.isEmpty() ? m->mosaic()->tiles[0].text : QString()));
    m->open(one);
    settle();
    check(m->mosaic()->tiles.size() == 1 && m->mosaic()->tiles[0].text == lost, QStringLiteral("§2 in both"));
    m->close();
    check(choose([&](QMenu* menu) { trunk->addCommands(menu, folio); }, QStringLiteral("The Garden && After")) && settle(), QStringLiteral("§2 a work"));
    trunk->findChild<QLineEdit*>()->setText(QStringLiteral("marigold"));
    trunk->search();
    check(soon([&] { return !trunk->isSearching() && trunk->settled(); }, 20000), QStringLiteral("§2 a search"));
    trunk->showPassages(folio);
    auto* list = trunk->findChild<QListWidget*>(QStringLiteral("trunkPassagesList"));
    check(soon([&] { return list->count() == 1; }), QStringLiteral("§2 its passage (%1)").arg(list->count()));
    QTimer::singleShot(300, qApp, [&] {   // its menu is modal
        auto* menu = qobject_cast<QMenu*>(QApplication::activePopupWidget());
        check(menu != nullptr && sub(menu, QStringLiteral("Add to Mosaic")) != nullptr, QStringLiteral("§2 a search's passage has it too"));
        if (menu != nullptr) { if (QAction* a = named(sub(menu, QStringLiteral("Add to Mosaic")), QStringLiteral("The Garden && After"))) { a->trigger(); } menu->close(); }
    });
    emit list->customContextMenuRequested(list->visualItemRect(list->item(0)).center());
    m->open(one);
    check(soon([&] { return m->settled() && m->mosaic() && m->mosaic()->tiles.size() == 3; }) && ofKind("work").size() == 1 && ofKind("passage").size() == 2,
          QStringLiteral("§2 a passage, a work and a search's passage (%1)").arg(errors.join(u'|')));
    trunk->clear();
    bool apart = true;
    for (const auto& p : s->placed()) { for (const auto& q : s->placed()) { apart = apart && (p.id == q.id || !p.frame.intersects(q.frame)); } }
    check(apart, QStringLiteral("§2 each in clear space"));

    SpyglassTarget t;
    t.eventID = event;
    t.sceneID = first;
    Spyglass* glass = Spyglass::open(id, QStringLiteral("Zephyr"), path, t);
    check(soon([&] { return !glass->page()->isLoading() && glass->page()->eventID() == event; }), QStringLiteral("§2 the Spyglass"));
    QTest::qWait(50);
    auto* add = glass->findChild<QPushButton*>(QStringLiteral("spyglassAdd"));
    check(!add->isEnabled() && !add->isHidden(), QStringLiteral("§2 Add to Mosaic… waits for a selection"));
    QPlainTextEdit* view = glass->page()->view();
    const QString text = view->toPlainText();
    QTextCursor c = view->textCursor();
    c.setPosition(int(text.indexOf(QStringLiteral("marigold"))));
    c.setPosition(int(text.indexOf(QStringLiteral(" left."))), QTextCursor::KeepAnchor);   // to the end of the italic word
    view->setTextCursor(c);
    check(add->isEnabled(), QStringLiteral("§2 and has one"));
    emit add->menu()->aboutToShow();
    if (QAction* a = named(add->menu(), QStringLiteral("Second"))) { a->trigger(); }
    auto* said = glass->findChild<QWidget*>(QStringLiteral("spyglassNotice"));
    check(soon([&] { return said->isVisible(); }) && said->findChild<QLabel*>()->text() == QStringLiteral("Added to Second") && button<QPushButton>(said, QStringLiteral("Open"))->isVisible(),
          QStringLiteral("§2 said there, with Open (%1)").arg(said->findChild<QLabel*>()->text()));
    button<QPushButton>(said, QStringLiteral("Open"))->click();
    check(settle() && m->openName() == QStringLiteral("Second") && m->mosaic()->tiles.size() == 2, QStringLiteral("§2 Open comes to the Mosaic"));
    const auto across = m->mosaic()->tiles.last();
    const QVariantList spans = across.from.value(QStringLiteral("scenes")).toList();
    check(spans.size() == 2 && spans[0].toMap().value(QStringLiteral("offsetUtf8")).toInt() == (before + QStringLiteral("A ")).toUtf8().size()
              && spans[1].toMap().value(QStringLiteral("sceneID")).toString() == second && spans[1].toMap().value(QStringLiteral("offsetUtf8")).toInt() == 0
              && spans[1].toMap().value(QStringLiteral("length")).toInt() == QStringLiteral("Élan, and the *ferry").toUtf8().size(),
          QStringLiteral("§2 a selection across two scenes: each and its bytes (%1)").arg(spans.size()));
    check(across.text.startsWith(QStringLiteral("marigold lay")) && across.text.endsWith(QStringLiteral("*ferry")), QStringLiteral("§2 the work's own text (%1)").arg(across.text));
    // A comparison's other side: what is selected there, from its revision.
    glass->compareWith(glass->page()->sessions().last().toMap().value(QStringLiteral("lastEventID")).toString());
    check(soon([&] { return glass->compared() != nullptr && !glass->compared()->isLoading() && !glass->compared()->eventID().isEmpty(); }), QStringLiteral("§2 two side by side"));
    QTest::qWait(50);
    if (glass->compared() != nullptr) {
        QPlainTextEdit* right = glass->compared()->view();
        QTextCursor r = right->textCursor();
        const int road = int(right->toPlainText().indexOf(QStringLiteral("The road")));
        r.setPosition(road);
        r.setPosition(road + 8, QTextCursor::KeepAnchor);
        right->setTextCursor(r);
        emit add->menu()->aboutToShow();
        if (QAction* x = named(add->menu(), QStringLiteral("Second"))) { x->trigger(); }
        check(settle() && m->mosaic()->tiles.size() == 3 && m->mosaic()->tiles.last().text == QStringLiteral("The road")
                  && m->mosaic()->tiles.last().from.value(QStringLiteral("eventID")).toString() == glass->compared()->eventID() && glass->compared()->eventID() != event,
              QStringLiteral("§2 the other side's selection, from its revision"));
    }
    // Its heading alone is no scene's.
    c.setPosition(0);
    c.setPosition(3, QTextCursor::KeepAnchor);
    view->setTextCursor(c);
    check(glass->page()->passage(id).isEmpty(), QStringLiteral("§2 a heading alone is not a passage"));
    glass->close();
    // A work that is gone: said, nothing added, and no folder made where it was.
    QDir().rename(path, scratch + QStringLiteral("/away.inkwyn"));
    m->close();
    choose(ofEntry, QStringLiteral("Second"));
    check(soon([&] { return !errors.isEmpty(); }) && errors.size() == 1 && errors[0].startsWith(QStringLiteral("It could not be read")) && !QFileInfo::exists(path),
          QStringLiteral("§2 a work that cannot be read says so (%1)").arg(errors.join(u'|')));
    QDir().rename(scratch + QStringLiteral("/away.inkwyn"), path);
    errors.clear();

    // ── §3 ────────────────────────────────────────────────────────────────────────────────────────────────────────────
    m->open(one);
    settle();
    w->activateWindow();
    s->setFocus();
    const auto at = [&](const QString& tile) { return m->tile(tile)->at; };
    const auto mouse = [&](QEvent::Type type, const QPointF& p, Qt::KeyboardModifiers mods = {}) {
        QMouseEvent e(type, p, s->mapToGlobal(p), type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton, type == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton, mods);
        QApplication::sendEvent(s, &e);
    };
    const auto drag = [&](const QPointF& from, const QPointF& to) { mouse(QEvent::MouseButtonPress, from); mouse(QEvent::MouseMove, (from + to) / 2); mouse(QEvent::MouseMove, to); };
    const auto middle = [&](const QString& tile) { return s->rectOf(tile).center() + QPointF(0, -10); };
    const QString work = ofKind("work")[0], pa = ofKind("passage")[0], pb = ofKind("passage")[1];
    check(s->view().contains(s->rectOf(work)) && s->view().contains(s->rectOf(pa)), QStringLiteral("§3 the first look has everything in it"));
    mouse(QEvent::MouseButtonPress, middle(pa));
    mouse(QEvent::MouseButtonRelease, middle(pa));
    check(s->selection() == QSet<QString>{pa}, QStringLiteral("§3 a click chooses"));
    mouse(QEvent::MouseButtonPress, middle(work), Qt::ControlModifier);
    mouse(QEvent::MouseButtonRelease, middle(work), Qt::ControlModifier);
    check(s->selection() == QSet<QString>{pa, work}, QStringLiteral("§3 Ctrl adds"));
    const QPointF a0 = at(pa), w0 = at(work), b0 = at(pb), by(60, 40);
    const double z = s->camera().zoom;
    drag(middle(pa), middle(pa) + by * z);
    check(s->ground()->isHeld() && at(pa) == a0, QStringLiteral("§3 the Ground holds still while they are dragged"));
    QTest::keyClick(s, Qt::Key_Escape);
    mouse(QEvent::MouseButtonRelease, middle(pa));
    check(settle() && at(pa) == a0 && !s->ground()->isHeld() && s->selection().size() == 2, QStringLiteral("§3 Escape gives it up"));
    const QPointF grab = middle(pa);
    drag(grab, grab + by * z);
    mouse(QEvent::MouseButtonRelease, grab + by * z);
    check((at(pa) - a0 - by).manhattanLength() <= 2 && at(work) - w0 == at(pa) - a0 && at(pb) == b0, QStringLiteral("§3 dropped, both where they were left at once"));
    check(settle() && w->undoCommands().undoText.contains(QStringLiteral("Move")), QStringLiteral("§3 one act (%1)").arg(w->undoCommands().undoText));
    m->undo();
    check(settle() && at(pa) == a0 && at(work) == w0, QStringLiteral("§3 undone together"));
    // In Order
    // A tile's own menu, on one of several chosen, does it to them all (SP-309's live pass: only the last clicked joined).
    const auto menuDo = [&](const QString& on, const char* what) {
        QMenu menu;
        s->addCommands(&menu, on);
        QAction* act = named(&menu, QString::fromLatin1(what));
        if (act != nullptr) { act->trigger(); }
        return act != nullptr && settle();
    };
    s->select({pa, pb});
    check(menuDo(pb, "Add to the Order") && m->mosaic()->order.size() == 2, QStringLiteral("§3 both chosen join the order (%1)").arg(m->mosaic()->order.size()));
    check(menuDo(pb, "Remove from the Order") && m->mosaic()->order.isEmpty(), QStringLiteral("§3 both leave it (%1)").arg(m->mosaic()->order.size()));
    m->undo();
    check(settle() && m->mosaic()->order.size() == 2, QStringLiteral("§3 one act: undone together"));
    s->select({pa, pb});
    check(menuDo(pb, "Remove from the Mosaic") && m->tile(pa) == nullptr && m->tile(pb) == nullptr, QStringLiteral("§3 both are removed"));
    m->undo();
    check(settle() && m->tile(pa) != nullptr && m->tile(pb) != nullptr && m->mosaic()->order.size() == 2, QStringLiteral("§3 and both come back, in the order"));
    s->select({pa, work});
    check(menuDo(pa, "Add to the Order") && m->mosaic()->order.size() == 3, QStringLiteral("§3 one of the chosen is in it already: the other joins"));
    m->undo();
    settle();
    s->select({pa});
    check(menuDo(work, "Add to the Order") && m->mosaic()->order.last() == work && m->mosaic()->order.size() == 3, QStringLiteral("§3 a tile not chosen: itself alone"));
    m->undo();
    settle();
    s->select({});
    const auto camera = s->camera();
    s->setInOrder(true);
    const auto numbers = [&] {
        QStringList out;
        for (const auto& p : s->placed()) { if (p.number > 0) { out.append(p.id); } }
        return out;
    };
    const QStringList order = m->mosaic()->order;
    check(numbers() == order && order.size() == 2 && s->placed().last().id == work && s->placed().last().number == 0, QStringLiteral("§3 In Order: numbered, the rest after"));
    const QString front = order[0], back = order[1];
    const QPointF f0 = at(front);
    drag(middle(front), middle(back) + QPointF(s->rectOf(back).width() / 2, 0));
    mouse(QEvent::MouseButtonRelease, middle(back) + QPointF(s->rectOf(back).width() / 2, 0));
    check(settle() && m->mosaic()->order == QStringList({back, front}) && at(front) == f0, QStringLiteral("§3 a drag there changes the order, not the places"));
    drag(middle(work), s->rectOf(back).topLeft() + QPointF(4, 10));
    mouse(QEvent::MouseButtonRelease, s->rectOf(back).topLeft() + QPointF(4, 10));
    check(settle() && m->mosaic()->order == QStringList({work, back, front}), QStringLiteral("§3 one from below joins it (%1)").arg(m->mosaic()->order.size()));
    s->setInOrder(false);
    check(at(work) == w0 && std::abs(s->camera().x - camera.x) < 1e-6 && s->camera().zoom == camera.zoom, QStringLiteral("§3 Free is as it was, its camera too"));
    m->move({work}, {30, 0});
    check(settle() && m->mosaic()->order.size() == 3, QStringLiteral("§3 and a move there leaves the order"));

    // ── §4 ────────────────────────────────────────────────────────────────────────────────────────────────────────────
    s->addNote();
    check(settle() && ofKind("note").size() == 1 && m->editingNote() == ofKind("note").value(0) && s->editor()->isVisible(), QStringLiteral("§4 a note, being typed"));
    const QString note = ofKind("note").value(0);
    check(QRectF(s->editor()->parentWidget()->geometry()).intersects(s->rectOf(note)) && s->editor()->parentWidget()->x() > 0, QStringLiteral("§4 over the note"));
    QTest::keyClicks(s->editor(), QStringLiteral("Why the step?"));
    check(w->undoCommands().undoText == QStringLiteral("Typing") && w->undoCommands().undo, QStringLiteral("§4 Undo is the typing's"));
    if (const auto u = w->undoCommands(); u.undo) { u.undo(); }
    check(s->editor()->toPlainText().isEmpty() && ofKind("note").size() == 1, QStringLiteral("§4 and takes back only that"));
    QTest::keyClicks(s->editor(), QStringLiteral("Who left it?"));
    QTest::keyClick(s->editor(), Qt::Key_Escape);
    check(settle() && m->tile(note)->text == QStringLiteral("Who left it?") && !s->editor()->isVisible() && s->hasFocus(), QStringLiteral("§4 Escape finishes it (%1)").arg(m->tile(note)->text));
    s->fitAll();
    s->select({note});
    const QPointF handle = s->handle().center();
    drag(handle, middle(pa));
    check(s->ground()->isHeld(), QStringLiteral("§4 the Ground holds still while a connection is drawn"));
    mouse(QEvent::MouseButtonRelease, middle(pa));
    check(settle() && m->mosaic()->links.size() == 1 && m->mosaic()->links[0].from == note && m->mosaic()->links[0].to == pa, QStringLiteral("§4 drawn from its handle"));
    const QString link = m->mosaic()->links.value(0).id;
    mouse(QEvent::MouseButtonPress, s->rectOf(link).center());
    auto* d = s->findChild<QDialog*>(QStringLiteral("mosaicLink"));
    check(d != nullptr, QStringLiteral("§4 its dot opens it"));
    if (d != nullptr) {
        d->findChild<QComboBox*>()->setCurrentIndex(1);
        button<QPushButton>(d, QStringLiteral("Reverse"))->click();
        d->findChild<QLineEdit*>()->setText(QStringLiteral("answers"));
        button<QPushButton>(d, QStringLiteral("Done"))->click();
    }
    check(settle() && m->mosaic()->links[0].name == QStringLiteral("answers") && m->mosaic()->links[0].from == pa && m->mosaic()->links[0].direction == QStringLiteral("forward"),
          QStringLiteral("§4 named, one way, turned about"));
    s->select({note});
    QMenu menu;
    s->addCommands(&menu, pa);
    for (const char* n : {"See It in the Spyglass", "Move Earlier", "Move Later", "Remove from the Order", "Left", "Down", "Connect to the Selected Tile", "Select with the Others", "Remove from the Mosaic"}) {
        check(named(&menu, QString::fromLatin1(n)) != nullptr, QStringLiteral("§4 by name: %1").arg(QLatin1String(n)));
    }
    check(sub(&menu, QStringLiteral("Edit Connection")) != nullptr, QStringLiteral("§4 and its connections"));
    const QPointF p0 = at(pa);
    named(&menu, QStringLiteral("Right"))->trigger();
    check(settle() && at(pa) == p0 + QPointF(80, 0), QStringLiteral("§4 Move ▸ Right"));
    QAccessibleInterface* spi = QAccessible::queryAccessibleInterface(s);
    QStringList names;
    for (int i = 0; i < spi->childCount(); ++i) { if (auto* child = spi->child(i)) { names.append(child->text(QAccessible::Name)); } }
    check(names.contains(QStringLiteral("Your note: Who left it?")) && names.contains(QStringLiteral("The work Zephyr")) && names.filter(QStringLiteral("Connection, answers, between")).size() == 1,
          QStringLiteral("§4 AT-SPI has each tile and connection (%1)").arg(names.join(u'|')));
    check(spi->childCount() > int(s->placed().size()) + 1, QStringLiteral("§4 and the bars after them"));
    {   // offscreen, no window manager gives the keys back after a dialog, and the window still counts as the active one
        QWidget other;
        other.show();
        other.activateWindow();
        QTest::qWait(20);
    }
    w->activateWindow();
    QTest::qWait(20);
    s->setFocus();
    s->select({pa});
    QTest::keyClick(s, Qt::Key_Left);
    QTest::keyClick(s, Qt::Key_Right, Qt::ShiftModifier);
    check(s->hasFocus() && s->selection().size() == 2 && s->view().intersects(s->rectOf(s->current())), QStringLiteral("§4 the arrows go from tile to tile (%1, %2, in %3)").arg(s->hasFocus()).arg(s->selection().size()).arg(QApplication::focusWidget() ? QString::fromLatin1(QApplication::focusWidget()->metaObject()->className()) + QApplication::focusWidget()->objectName() : QStringLiteral("nothing")));
    s->select({note});
    QTest::keyClick(s, Qt::Key_Delete);
    check(settle() && m->tile(note) == nullptr && m->mosaic()->links.isEmpty(), QStringLiteral("§4 Delete removes it, and what joined it"));
    QTest::keyClick(w.get(), Qt::Key_Z, Qt::ControlModifier);
    check(settle() && m->tile(note) != nullptr && m->mosaic()->links.size() == 1, QStringLiteral("§4 Ctrl+Z brings both back"));

    // ── §5 ────────────────────────────────────────────────────────────────────────────────────────────────────────────
    QTest::keyClick(w.get(), Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
    check(settle() && m->tile(note) == nullptr, QStringLiteral("§5 Ctrl+Shift+Z takes them again"));
    m->undo();
    settle();
    m->rename(QStringLiteral("The Garden"));   // another way on: the removal stays, on its own branch
    settle();
    s->showStates(true);
    auto* states = s->findChild<QListWidget*>(QStringLiteral("mosaicStatesList"));
    check(soon([&] { return states->count() > 8; }), QStringLiteral("§5 Earlier States (%1)").arg(states->count()));
    int branched = -1;
    for (int i = 0; i < states->count(); ++i) { if (states->item(i)->text().contains(QStringLiteral("another branch"))) { branched = i; } }
    check(branched >= 0 && states->currentRow() >= 0, QStringLiteral("§5 what was undone and left is there, on another branch"));
    const int rows = states->count(), here = states->currentRow();
    states->setCurrentRow(std::max(branched, 0));
    check(settle() && m->tile(note) == nullptr && m->mosaic()->name != QStringLiteral("The Garden"), QStringLiteral("§5 chosen, it is seen"));
    QTest::qWait(50);
    settle();
    check(!states->isHidden() && states->count() == rows, QStringLiteral("§5 the list stays, and nothing is lost from it (%1 of %2)").arg(states->count()).arg(rows));
    states->setCurrentRow(rows - 1);
    states->setCurrentRow(here);   // two at once: the later one is what is shown
    check(settle() && m->mosaic()->name == QStringLiteral("The Garden") && m->tile(note) != nullptr && states->currentRow() == here, QStringLiteral("§5 and back"));
    s->showStates(false);

    // As a screen reader works them: a toggle, never a click.
    const auto toggle = [](QWidget* b) {
        QAccessibleInterface* a = QAccessible::queryAccessibleInterface(b);
        if (a != nullptr && a->actionInterface() != nullptr) { a->actionInterface()->doAction(QAccessibleActionInterface::toggleAction()); }
    };
    {
        const QString here = m->openID();
        for (QToolButton* t : page->findChildren<QToolButton*>()) { if (t->accessibleName() == QStringLiteral("The Trunk")) { toggle(t); } }
        check(settle() && !m->mosaic() && trunk->isVisible(), QStringLiteral("§5 AT-SPI's toggle goes to the Trunk"));
        for (QToolButton* t : tabs()) { if (t->property("mosaicID").toString() == here) { toggle(t); } }
        check(settle() && m->openID() == here && s->isVisible(), QStringLiteral("§5 and back to the Mosaic"));
        const QString read = QAccessible::queryAccessibleInterface(s)->text(QAccessible::Name);
        check(read == QStringLiteral("The Garden"), QStringLiteral("§5 a Mosaic is read out by its name, also once renamed (%1)").arg(read));
        const bool ordered = s->inOrder();
        for (const char* name : {"In Order", "Free", "Free"}) { toggle(button<QToolButton>(s, QString::fromLatin1(name))); check(s->inOrder() == (name[0] == 'I'), QStringLiteral("§5 AT-SPI: %1").arg(QLatin1String(name))); }
        s->setInOrder(ordered);
        toggle(button<QToolButton>(s, QStringLiteral("Earlier States…")));
        check(settle() && s->findChild<QListWidget*>()->isVisible(), QStringLiteral("§5 AT-SPI: Earlier States"));
        toggle(button<QToolButton>(s, QStringLiteral("Earlier States…")));
        check(!s->findChild<QListWidget*>()->isVisible(), QStringLiteral("§5 and closed"));
    }

    // ── §6 ────────────────────────────────────────────────────────────────────────────────────────────────────────────
    s->zoomBy(1.3);
    s->open(note);
    const auto left = s->camera();
    QTest::keyClicks(s->editor(), QStringLiteral(" Half"));
    env.setLandingWindow(nullptr);
    w.reset();
    w = std::make_unique<LandingWindow>(&env, scratch);
    env.setLandingWindow(w.get());
    up();
    check(soon([&] { return m->mosaic().has_value(); }) && settle() && m->openID() == one && s->isVisible(), QStringLiteral("§6 the tab left open returns"));
    if (!m->mosaic()) { return 1; }
    check(m->tile(note) != nullptr && m->tile(note)->text == QStringLiteral("Who left it? Half"), QStringLiteral("§6 with what was being typed"));
    check(std::abs(s->camera().zoom - left.zoom) < 1e-6 && std::abs(s->camera().x - left.x) < 1e-6, QStringLiteral("§6 where it was looked at"));
    const auto u = w->undoCommands();
    if (u.undo) { u.undo(); }
    check(settle() && m->tile(note)->text == QStringLiteral("Who left it?"), QStringLiteral("§6 and its Undo"));
    check(filesOf(path) == files, QStringLiteral("§6 every file of the work is as it was"));
    check(errors.isEmpty(), QStringLiteral("no error was said (%1)").arg(errors.join(u'|')));
    env.setLandingWindow(nullptr);
    w.reset();

    if (failures == 0) { std::printf("mosaic-ok\n"); }
    return failures == 0 ? 0 : 1;
}
