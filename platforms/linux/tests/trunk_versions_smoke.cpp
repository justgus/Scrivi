// trunk_versions_smoke — SP-314 (T-0978, T-0980; I-0452): several versions of one work, offscreen, through the real LandingWindow.
//
//   §1 the destination menu: the four destinations first, a line, the place's own commands, a line, Settings — in every place
//   §2 one version set aside: another is added without a question, both held; each keeps its own card; the packages untouched
//   §3 each is told by its folder's name, and to a screen reader; a work with one version looks as it did
//   §4 the search finds each version as itself; what is retained is seen in the version whose History holds it
//   §5 a second version while one is in the Keep: Cancel, and Set the Other Aside with one Undo; the same from the Shelf
//   §6 the older one resumed while the newer is in the Keep: they change places, one Undo; Cancel changes nothing
//   §7 the very package that is set aside, added: it comes back
//   §8 a Mosaic's Folio stays the version placed
//   §9 a restart: all as it was
//
//   argv[1] = scratch dir. $XDG_DATA_HOME drives appSupportRoot; offscreen (set by the script).

#include "AppEnvironment.hpp"
#include "AppSupport.hpp"
#include "HallSurface.hpp"
#include "KeepModel.hpp"
#include "KeepSurface.hpp"
#include "LandingWindow.hpp"
#include "MosaicModel.hpp"
#include "ScriviBridge.hpp"
#include "Spyglass.hpp"
#include "TrunkPage.hpp"
#include "TrunkSurface.hpp"

#include <QApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QProcess>
#include <QPushButton>
#include <QTest>
#include <QToolButton>
#include <QUndoStack>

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

template <class F> bool soon(F f, int ms = 15000) { return QTest::qWaitFor(f, ms); }

// Every file of a package but the caches, and its bytes.
QByteArray digest(const QString& package)
{
    QStringList files;
    for (QDirIterator it(package, QDir::Files | QDir::Hidden, QDirIterator::Subdirectories); it.hasNext();) {
        const QString p = it.next();
        if (!p.contains(QStringLiteral("/.scrivi-cache/"))) { files.append(p); }
    }
    files.sort();
    QCryptographicHash h(QCryptographicHash::Sha256);
    for (const QString& p : files) {
        QFile f(p);
        h.addData(p.toUtf8());
        if (f.open(QIODevice::ReadOnly)) { h.addData(f.readAll()); }
    }
    return h.result();
}

// Answers the next question of that name with the button of that text; `asked` its text.
void answer(const QString& name, const QString& button, QString* asked, QObject* context)
{
    auto* poll = new QTimer(context);
    QObject::connect(poll, &QTimer::timeout, context, [=] {
        auto* q = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
        if (q == nullptr || q->objectName() != name) { return; }
        poll->deleteLater();
        *asked = q->text();
        for (QAbstractButton* b : q->buttons()) { if (b->text().remove(u'&') == button) { b->click(); return; } }
        check(false, QStringLiteral("no button %1").arg(button));
        q->reject();
    });
    poll->start(20);
}

} // namespace

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    QApplication::setOrganizationName(QStringLiteral("CaposoftVersionsSmoke"));
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    if (argc < 2) { std::fprintf(stderr, "usage: trunk_versions_smoke <scratchDir>\n"); return 2; }
    const QString scratch = QString::fromUtf8(argv[1]);
    QDir().mkpath(scratch);
    const QString root = scrivi::linux_app::appSupportRoot();
    QDir().mkpath(root);
    ScriviBridge b;
    b.bootstrap(QStringLiteral("Trunk Tester"), root);
    const auto at = [&](const QString& name) { return scratch + u'/' + name + QStringLiteral(".inkwyn"); };
    qint64 clock = 1'000'000;
    // Words written on to a package's one scene, through its History.
    const auto write = [&](const QString& path, const QString& was, const QString& text) {
        const QVariantMap open = b.openProject(path, root), scene = open.value(QStringLiteral("scenes")).toList().value(0).toMap();
        const QString s = scene.value(QStringLiteral("sceneID")).toString(), id = open.value(QStringLiteral("projectID")).toString();
        ScriviBridge::historyOpen(path);
        ScriviBridge::historyValidateScene(path, s, was);
        ScriviBridge::captureNoteEdit(path, s, text, int(text.size()), was, clock += 1000);
        ScriviBridge::captureFlush(path, QStringLiteral("test"));
        b.saveScene(id, path, root, s, scene.value(QStringLiteral("metadataPath")).toString(), scene.value(QStringLiteral("contentPath")).toString(), text, 0, 0, 0);
        ScriviBridge::historyNoteScenePersisted(path, s, text);
        ScriviBridge::historyClose(path);
        b.closeProject(path);
        return id;
    };
    const QString old = at(QStringLiteral("musket copy")), fine = at(QStringLiteral("musket")), third = at(QStringLiteral("musket third")), plain = at(QStringLiteral("plain"));
    b.createProject(old, root, QStringLiteral("Musketeers"), QStringLiteral("musket"));
    b.createProject(plain, root, QStringLiteral("Plain"), QStringLiteral("plain"));
    const QString s0 = QStringLiteral("The road was long. ");
    const QString id = write(old, {}, s0), other = write(plain, {}, QStringLiteral("Nothing much. "));
    for (const QString& to : {fine, third}) { check(QProcess::execute(QStringLiteral("cp"), {QStringLiteral("-R"), old, to}) == 0, QStringLiteral("fixture: a copy")); }
    write(old, s0, s0 + QStringLiteral("An old marigold lay there. "));
    write(fine, s0, s0 + QStringLiteral("A marigold, and a finer one, a marigold indeed. "));
    const auto bytes = [&] { return QList<QByteArray>{digest(old), digest(fine), digest(third)}; };
    check(id == b.getProjectSummary(fine).value(QStringLiteral("projectID")).toString() && !id.isEmpty(), QStringLiteral("fixture: one projectID"));

    AppEnvironment env(root);
    auto w = std::make_unique<LandingWindow>(&env, scratch);
    env.setLandingWindow(w.get());
    w->resize(1100, 750);
    w->show();
    KeepModel* keep = w->keep();
    TrunkSurface* trunk = w->trunk();
    HallSurface* hall = w->hall();
    hall->askFolder = [hall] { hall->chooseFolder(QString()); };   // §1 visits it: its first showing asks where to keep it
    const auto ready = [&](const QString& key) { return keep->card(key).state == KeepModel::CardState::Ready; };
    const auto inTrunk = [&] { QStringList out; for (const KeepModel::Work& k : keep->setAsideWorks()) { out.append(k.lastPath); } out.sort(); return out; };
    const auto kept = [&] { return keep->work(id).setAsideAt.isEmpty() ? keep->work(id).lastPath : QString(); };
    keep->admit(id, old);
    keep->admit(other, plain);
    check(soon([&] { return ready(id) && ready(other); }) && keep->work(id).lastPath == old, QStringLiteral("two works in the Keep"));
    check(soon([&] { return keep->art(id).has_value(); }), QStringLiteral("fixture: its glyph"));   // its package is written once more by this

    // ── §1 ────────────────────────────────────────────────────────────────────────────────────────────────────────────
    std::printf("§1\n");
    const QStringList four{QStringLiteral("The Keep"), QStringLiteral("The Hall"), QStringLiteral("The Arcade"), QStringLiteral("The Trunk")};
    QMenu* menu = nullptr;
    for (QToolButton* t : w->findChildren<QToolButton*>()) { if (t->menu() != nullptr && menu == nullptr) { emit t->menu()->aboutToShow(); if (!t->menu()->actions().isEmpty() && t->menu()->actions().first()->text() == four.first()) { menu = t->menu(); } } }
    check(menu != nullptr, QStringLiteral("§1 the destination menu begins with The Keep"));
    for (int i = 0; i < 4 && menu != nullptr; ++i) {
        w->setDestination(static_cast<LandingWindow::Destination>(i));
        emit menu->aboutToShow();
        QStringList says;
        for (const QAction* a : menu->actions()) { says.append(a->isSeparator() ? QStringLiteral("—") : a->text()); }
        check(says.mid(0, 5) == four + QStringList{QStringLiteral("—")} && says.last() == QStringLiteral("Inkwyn Settings…") && says.at(says.size() - 2) == QStringLiteral("—")
                  && says.size() > 7 && menu->actions().at(i)->isChecked() && !says.join(u'|').contains(QStringLiteral("—|—")),
              QStringLiteral("§1 %1's menu: %2").arg(four.at(i), says.join(QStringLiteral(" | "))));
    }
    w->setDestination(LandingWindow::Destination::Keep);

    // ── §2 ────────────────────────────────────────────────────────────────────────────────────────────────────────────
    std::printf("§2\n");
    const QByteArray oldBytes = digest(old);
    const KeepModel::Work before = keep->work(id);
    const auto glyph = keep->art(id);
    keep->setAside(id);
    check(soon([&] { return inTrunk() == QStringList{old} && kept().isEmpty(); }), QStringLiteral("§2 it leaves the Keep for the Trunk"));
    const QString oldKey = keep->setAsideWorks().value(0).id;
    check(oldKey == before.version && ready(oldKey) && keep->art(oldKey) && glyph && keep->art(oldKey)->entryID == glyph->entryID,
          QStringLiteral("§2 its card and artwork go with it, unread again"));
    QString asked;
    bool questioned = false;
    QTimer watch;
    QObject::connect(&watch, &QTimer::timeout, [&] { if (auto* q = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) { questioned = true; q->reject(); } });
    watch.start(20);
    w->openPath(fine, true);   // the user's case, 2026-12-30
    check(soon([&] { return kept() == fine && ready(id); }), QStringLiteral("§2 the other version goes into the Keep"));
    watch.stop();
    check(!questioned && inTrunk() == QStringList{old} && keep->work(oldKey).lastPath == old, QStringLiteral("§2 with no question, and the first stays in the Trunk"));
    check(keep->card(id).summary.value(QStringLiteral("wordCount")) != keep->card(oldKey).summary.value(QStringLiteral("wordCount")), QStringLiteral("§2 each has its own card"));
    check(digest(old) == oldBytes, QStringLiteral("§2 nothing in the set-aside package changes"));
    check(soon([&] { return keep->art(id).has_value(); }), QStringLiteral("§2 the newcomer has its art"));
    QTest::qWait(300);
    const QList<QByteArray> all = bytes();

    // ── §3 ────────────────────────────────────────────────────────────────────────────────────────────────────────────
    std::printf("§3\n");
    auto* surface = w->findChild<KeepSurface*>();
    check(keep->folderOf(keep->work(id)) == QStringLiteral("musket") && keep->folderOf(keep->work(oldKey)) == QStringLiteral("musket copy")
              && keep->folderOf(keep->work(other)).isEmpty(), QStringLiteral("§3 the folder's name, only where there are several"));
    check(surface->nameOf(id) == QStringLiteral("Musketeers, musket") && surface->nameOf(other) == QStringLiteral("Plain"), QStringLiteral("§3 AT-SPI in the Keep: %1").arg(surface->nameOf(id)));
    w->setDestination(LandingWindow::Destination::Trunk);
    const auto object = [&](const QString& key) -> const TrunkSurface::Object* {
        for (const TrunkSurface::Object& o : trunk->objects()) { if (o.id == key) { return &o; } }
        return nullptr;
    };
    check(soon([&] { return object(oldKey) != nullptr; }) && trunk->nameOf(*object(oldKey)) == QStringLiteral("Musketeers, musket copy, set aside"), QStringLiteral("§3 AT-SPI in the Trunk"));
    if (const QString dir = qEnvironmentVariable("VERSIONS_PICTURES"); !dir.isEmpty()) {
        QTest::qWait(500);
        w->grab().save(dir + QStringLiteral("/trunk.png"));
        w->setDestination(LandingWindow::Destination::Keep);
        QTest::qWait(2500);
        w->grab().save(dir + QStringLiteral("/keep.png"));
        w->setDestination(LandingWindow::Destination::Trunk);
    }

    // ── §4 ────────────────────────────────────────────────────────────────────────────────────────────────────────────
    std::printf("§4\n");
    auto* field = trunk->findChild<QLineEdit*>();
    field->setText(QStringLiteral("marigold"));
    trunk->search();
    check(soon([&] { return !trunk->isSearching() && object(oldKey) != nullptr; }) && object(oldKey)->folder == QStringLiteral("musket copy"), QStringLiteral("§4 the set-aside version is found as itself"));
    check(object(id) == nullptr, QStringLiteral("§4 the Keep's still holds its words: not looked for here (SP-307 Q3)"));
    trunk->select(oldKey);
    trunk->retain(0);
    const auto passage = [&]() -> const TrunkSurface::Object* {
        for (const TrunkSurface::Object& o : trunk->objects()) { if (o.kind == TrunkSurface::Object::Kind::Fragment || o.kind == TrunkSurface::Object::Kind::Gathering) { return &o; } }
        return nullptr;
    };
    trunk->clear();
    check(soon([&] { return passage() != nullptr && passage()->text.contains(QStringLiteral("marigold")); }) && passage()->from.value(QStringLiteral("projectID")).toString() == id,
          QStringLiteral("§4 retained: its words read from the version that holds them, by its projectID"));
    if (passage() != nullptr) { trunk->look(passage()->id); }
    check(soon([&] { Spyglass* s = Spyglass::find(oldKey); return s != nullptr && !s->page()->isLoading() && s->page()->failure().isEmpty() && s->page()->drawn().text.contains(QStringLiteral("old marigold")); }, 20000),
          QStringLiteral("§4 seen in the version whose History holds it, not the Keep's"));
    if (Spyglass* s = Spyglass::find(oldKey)) {
        check(s->windowTitle() == QStringLiteral("Musketeers — musket copy — Spyglass"), QStringLiteral("§4 its window says which: %1").arg(s->windowTitle()));
        trunk->lookThrough(*keep, keep->work(id), {});
        check(Spyglass::find(id) == nullptr && Spyglass::find(keep->work(id).version) != nullptr && Spyglass::find(keep->work(id).version) != s, QStringLiteral("§4 the other version has a window of its own"));
        if (Spyglass* t = Spyglass::find(keep->work(id).version)) { soon([&] { return !t->page()->isLoading(); }); t->close(); }
        s->close();
    }

    // ── §5 ────────────────────────────────────────────────────────────────────────────────────────────────────────────
    std::printf("§5\n");
    w->setDestination(LandingWindow::Destination::Keep);
    answer(QStringLiteral("copyQuestion"), QStringLiteral("Cancel"), &asked, &app);
    w->openPath(third, true);
    check(soon([&] { return !asked.isEmpty(); }) && asked.contains(QStringLiteral("in the Keep")) && asked.contains(fine), QStringLiteral("§5 asked: %1").arg(asked));
    QTest::qWait(300);
    check(kept() == fine && inTrunk() == QStringList{old}, QStringLiteral("§5 Cancel changes nothing"));
    const KeepModel::Work place = keep->work(id);
    for (const bool shelved : {false, true}) {
        const QString said = shelved ? QStringLiteral("§5 from the Shelf: ") : QStringLiteral("§5 ");
        if (shelved) { keep->placeOnShelf(id); soon([&] { return keep->shelf().contains(id); }); QTest::qWait(300); }
        const int undos = keep->undoStack()->index();
        asked.clear();
        answer(QStringLiteral("copyQuestion"), QStringLiteral("Set the Other Aside"), &asked, &app);
        w->openPath(third, true);
        check(soon([&] { return kept() == third && ready(id); }) && inTrunk() == QStringList({old, fine}), said + QStringLiteral("the other goes to the Trunk, this one takes its place"));
        check(asked.contains(shelved ? QStringLiteral("on the Shelf") : QStringLiteral("in the Keep")), said + QStringLiteral("it says where the other is"));
        check(std::abs(keep->work(id).x - place.x) < 0.5 && std::abs(keep->work(id).y - place.y) < 0.5 && !keep->shelf().contains(id), said + QStringLiteral("at its place in the Keep"));
        check(keep->undoStack()->index() == undos + 1, said + QStringLiteral("one undo entry"));
        QTest::qWait(300);
        keep->undoStack()->undo();
        check(soon([&] { return kept() == fine && inTrunk() == QStringList{old} && ready(id); }) && keep->shelf().contains(id) == shelved, said + QStringLiteral("one Undo puts both back"));
        for (QWidget* top : QApplication::topLevelWidgets()) { if (top != w.get() && top->isVisible() && top->objectName() != QStringLiteral("landing")) { top->close(); } }
        QTest::qWait(300);
    }
    keep->undoStack()->undo();   // the Shelf
    check(soon([&] { return !keep->shelf().contains(id); }), QStringLiteral("§5 off the Shelf again"));

    // ── §6 ────────────────────────────────────────────────────────────────────────────────────────────────────────────
    std::printf("§6\n");
    w->setDestination(LandingWindow::Destination::Trunk);
    soon([&] { return object(oldKey) != nullptr; });
    const auto resume = [&](const QString& button) {
        asked.clear();
        answer(QStringLiteral("resumeQuestion"), button, &asked, &app);
        QMenu m;
        trunk->addCommands(&m, oldKey);
        for (QAction* a : m.actions()) { if (a->text() == QStringLiteral("Resume Production")) { a->trigger(); return; } }
        check(false, QStringLiteral("§6 no Resume Production"));
    };
    resume(QStringLiteral("Cancel"));
    QTest::qWait(300);
    check(asked.contains(fine) && kept() == fine, QStringLiteral("§6 Cancel changes nothing"));
    resume(QStringLiteral("Set the Other Aside"));
    check(soon([&] { return kept() == old && ready(id); }) && inTrunk() == QStringList{fine}, QStringLiteral("§6 they change places"));
    QTest::qWait(300);
    check(keep->card(id).summary.value(QStringLiteral("wordCount")).toInt() == b.getProjectSummary(old).value(QStringLiteral("wordCount")).toInt(), QStringLiteral("§6 the card is the resumed one's"));
    keep->undoStack()->undo();
    check(soon([&] { return kept() == fine && inTrunk() == QStringList{old}; }), QStringLiteral("§6 one Undo"));
    QTest::qWait(300);

    // ── §7 ────────────────────────────────────────────────────────────────────────────────────────────────────────────
    std::printf("§7\n");
    keep->remove(id);
    check(soon([&] { return kept().isEmpty() && inTrunk() == QStringList{old}; }), QStringLiteral("§7 removed from the Keep: the Trunk's stays"));
    QTest::qWait(300);
    check(keep->folderOf(keep->work(oldKey)).isEmpty(), QStringLiteral("§7 one version: no folder's name"));
    w->openPath(old, true);
    check(soon([&] { return kept() == old && inTrunk().isEmpty(); }), QStringLiteral("§7 the very package set aside comes back"));
    keep->setAside(id);
    check(soon([&] { return inTrunk() == QStringList{old}; }) && keep->setAsideWorks().value(0).id == oldKey, QStringLiteral("§7 set aside again: the same version"));

    // ── §8 ────────────────────────────────────────────────────────────────────────────────────────────────────────────
    std::printf("§8\n");
    MosaicModel* mosaics = w->trunkPage()->mosaics();
    QString made;
    {
        QMenu m;
        trunk->addCommands(&m, oldKey);
        for (QAction* a : m.actions()) {
            if (a->menu() == nullptr || a->text() != QStringLiteral("Add to Mosaic")) { continue; }
            const auto c = QObject::connect(trunk, &TrunkSurface::addedToMosaic, [&](const QString& mosaic, const QString&) { made = mosaic; });
            a->menu()->actions().last()->trigger();
            soon([&] { return !made.isEmpty(); });
            QObject::disconnect(c);
        }
    }
    check(!made.isEmpty(), QStringLiteral("§8 its Folio in a Mosaic"));
    keep->admit(id, fine);
    check(soon([&] { return kept() == fine; }), QStringLiteral("§8 the other version in the Keep"));
    const QVariantMap tile = b.mosaicGet(root, made).value(QStringLiteral("mosaic")).toMap().value(QStringLiteral("tiles")).toList().value(0).toMap();
    MosaicModel::Tile t;
    t.kind = QStringLiteral("work");
    t.projectID = tile.value(QStringLiteral("projectID")).toString();
    t.version = tile.value(QStringLiteral("version")).toString();
    check(t.projectID == id && t.version == oldKey && mosaics->workOf(t).lastPath == old, QStringLiteral("§8 it stays the version placed"));
    t.version.clear();
    check(mosaics->workOf(t).lastPath == fine, QStringLiteral("§8 one placed before there were versions: the Keep's"));

    // ── §9 ────────────────────────────────────────────────────────────────────────────────────────────────────────────
    std::printf("§9\n");
    QTest::qWait(500);
    const QList<QByteArray> now = bytes();   // the third was in the Keep since: it was given its glyph
    check(now.at(0) == all.at(0), QStringLiteral("§9 the version set aside has not changed since §2"));
    check(now.at(1) == all.at(1), QStringLiteral("§9 nor has the other"));
    env.setLandingWindow(nullptr);
    w.reset();
    KeepModel again(root);
    again.load();
    check(soon([&] { return again.isLoaded(); }) && again.versionsOf(id).size() == 2 && again.work(id).lastPath == fine && again.setAsideWorks().value(0).lastPath == old
              && again.setAsideWorks().value(0).id == oldKey, QStringLiteral("§9 a restart: both, each where it was"));

    if (failures == 0) { std::printf("versions-ok\n"); }
    return failures == 0 ? 0 : 1;
}
