// trunk_follow_smoke — EP-070 S6 (SP-310, T-0964–T-0967): what a Mosaic knows of the works and Worlds it draws on, offscreen, on a real work
// with a World of its own.
//
//   §1 following: two chosen, one act; a change before, after and inside; no words change; removed, back, moved away; not in the history
//   §2 Review: by the mark on the tile; Adopt and Undo; Keep Mine, and a later change said again; back from the manuscript
//   §3 World objects: the list, one added, looked at, renamed, out of reach; never in the order
//   §4 tags and To Dos: the panel, Undo, the foot, which the words end above
//   §5 AT-SPI, a restart; no file of the work or the World changed but by the edits made here
// ⚠️ NOT covered (live pass only): a real pointer, Orca, how it looks, a slow share.
//
//   argv[1] = scratch dir. $XDG_DATA_HOME drives appSupportRoot; offscreen (set by the script).

#include "AppEnvironment.hpp"
#include "AppSupport.hpp"
#include "KeepModel.hpp"
#include "LandingWindow.hpp"
#include "MosaicSurface.hpp"
#include "ObjectKindScope.hpp"
#include "ScriviBridge.hpp"
#include "TrunkPage.hpp"

#include <QAccessible>
#include <QApplication>
#include <QCheckBox>
#include <QCryptographicHash>
#include <QDialog>
#include <QDir>
#include <QDirIterator>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QPlainTextEdit>
#include <QPushButton>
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

QMap<QString, QByteArray> filesOf(const QStringList& packages)
{
    QMap<QString, QByteArray> out;
    for (const QString& package : packages) {
        for (QDirIterator it(package, QDir::Files | QDir::Hidden, QDirIterator::Subdirectories); it.hasNext();) {
            const QString path = it.next();
            QFile f(path);
            if (path.contains(QStringLiteral(".scrivi-cache")) || !f.open(QIODevice::ReadOnly)) { continue; }
            out.insert(path, QCryptographicHash::hash(f.readAll(), QCryptographicHash::Sha256));
        }
    }
    return out;
}

template <class T> T* button(const QWidget* in, const QString& name)
{
    for (T* b : in->findChildren<T*>()) { if ((b->text() == name || b->accessibleName() == name) && !b->isHidden()) { return b; } }
    return nullptr;
}

} // namespace

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    QApplication::setOrganizationName(QStringLiteral("CaposoftTrunkFollowSmoke"));
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    if (argc < 2) { std::fprintf(stderr, "usage: trunk_follow_smoke <scratchDir>\n"); return 2; }
    const QString scratch = QString::fromUtf8(argv[1]);
    QDir().mkpath(scratch);
    const QString root = scrivi::linux_app::appSupportRoot();
    QDir().mkpath(root);
    ScriviBridge b;
    b.bootstrap(QStringLiteral("Follow Tester"), root);

    // ── A work with a World of its own; a character-like object tied to its scene ──────────────────────────────────────
    const QString path = scratch + QStringLiteral("/one.inkwyn"), away = scratch + QStringLiteral("/away.inkwyn"), world = scratch + QStringLiteral("/W.inkwynworld");
    const QString id = b.createProject(path, root, QStringLiteral("Zephyr"), QStringLiteral("one")).value(QStringLiteral("projectID")).toString();
    const QVariantMap scene = b.openProject(path, root).value(QStringLiteral("scenes")).toList().value(0).toMap();
    const QString sceneID = scene.value(QStringLiteral("sceneID")).toString();
    b.setSceneTags(path, sceneID, QStringLiteral("[\"harbour\",\"night\"]"));
    QString kind, relation;
    for (const auto& k : ObjectKindScope::kinds(&b)) { if (k.isWorldScoped) { kind = k.kind; break; } }
    for (const QVariant& t : b.listRelationTypes(path).value(QStringLiteral("types")).toList()) {
        const QVariantMap r = t.toMap();
        const QString from = r.value(QStringLiteral("sourceKind")).toString(), to = r.value(QStringLiteral("targetKind")).toString();
        if ((from == QLatin1String("scene") || to == QLatin1String("scene")) && (from.isEmpty() || to.isEmpty())) { relation = r.value(QStringLiteral("code")).toString(); break; }
    }
    const QString worldID = b.createWorld(path, world, QStringLiteral("Westmarch"), QStringLiteral("AE")).value(QStringLiteral("worldID")).toString();
    const QString abel = b.createObject(path, kind, QStringLiteral("Abel"), QString(), worldID).value(QStringLiteral("objectID")).toString();
    const QString beth = b.createObject(path, kind, QStringLiteral("Beth"), QString(), worldID).value(QStringLiteral("objectID")).toString();
    for (const QString& o : {abel, beth}) { b.createEdge(path, o, sceneID, relation, QString()); }
    b.createObject(path, kind, QStringLiteral("Loose"), QString(), worldID);   // tied to no scene: never offered
    const auto saveObject = [&](const char* key, const QString& value) {
        QJsonObject json = QJsonDocument::fromJson(b.openObject(path, kind, abel, worldID).value(QStringLiteral("objectJson")).toString().toUtf8()).object();
        json.insert(QLatin1String(key), value);
        b.saveObject(path, kind, QString::fromUtf8(QJsonDocument(json).toJson(QJsonDocument::Compact)));
    };
    saveObject("notes", QStringLiteral("He keeps the lamps."));
    b.closeProject(path);

    QString was;
    double clock = 1000;
    const auto write = [&](const QString& now) {   // as the writer does, in her project: the Landing Page is not up beside it
        b.openProject(path, root);
        ScriviBridge::historyOpen(path);
        ScriviBridge::historyValidateScene(path, sceneID, was);
        ScriviBridge::captureNoteEdit(path, sceneID, now, int(now.size()), was, clock += 1000);
        ScriviBridge::captureFlush(path, QStringLiteral("test"));
        b.saveScene(id, path, root, sceneID, scene.value(QStringLiteral("metadataPath")).toString(), scene.value(QStringLiteral("contentPath")).toString(), now, 0, 0, 0);
        ScriviBridge::historyNoteScenePersisted(path, sceneID, now);
        ScriviBridge::historyClose(path);
        b.closeProject(path);
        was = now;
    };
    const QString cat = QStringLiteral("The cat sat by the café door."), rain = QStringLiteral("Rain came down the lane.");
    write(QStringLiteral("Night fell. ") + cat + QStringLiteral(" Then: ") + rain);
    const QString event = b.trunkRevisions(path, {}).value(QStringLiteral("current")).toString();
    const auto passage = [&](const QString& words, const QString& at) {
        return MosaicModel::passageTile(words, {{"projectID", id}, {"workTitle", "Zephyr"}, {"eventID", at}, {"sceneID", sceneID},
                                                {"offsetUtf8", int(was.left(was.indexOf(words)).toUtf8().size())}, {"length", int(words.toUtf8().size())}});
    };
    check(!event.isEmpty() && !worldID.isEmpty() && !abel.isEmpty() && !relation.isEmpty(), QStringLiteral("fixture"));

    AppEnvironment env(root);
    auto w = std::make_unique<LandingWindow>(&env, scratch);
    env.setLandingWindow(w.get());
    MosaicModel* m = nullptr;
    MosaicSurface* s = nullptr;
    QStringList errors;
    const auto up = [&] {
        w->resize(1200, 800);
        w->show();
        m = w->trunkPage()->mosaics();
        s = w->trunkPage()->surface();
        QObject::connect(m, &MosaicModel::errorRaised, m, [&errors](const QString& e) { errors.append(e); });
        w->setDestination(LandingWindow::Destination::Trunk);
        QTest::qWaitForWindowExposed(w.get());
    };
    const auto settle = [&] { return soon([&] { return m->settled() && !m->isLooking(); }) && (QTest::qWait(5), soon([&] { return m->settled() && !m->isLooking(); })); };
    const auto back = [&] { w->hide(); w->show(); return settle(); };   // from the manuscript: the Landing Page comes up again
    const auto tile = [&](const QString& t) { const auto* p = m->tile(t); return p != nullptr ? *p : MosaicModel::Tile{}; };
    const auto mark = [&](const QString& t) { return m->mark(tile(t)); };
    const auto trigger = [&](const QString& on, const QString& name) {
        QMenu menu;
        s->addCommands(&menu, on);
        for (QAction* a : menu.actions()) { if (a->text() == name) { a->trigger(); return true; } }
        return false;
    };
    const auto dialog = [&](const char* name) {
        QDialog* out = nullptr;
        for (auto* d : s->findChildren<QDialog*>(QString::fromLatin1(name))) { if (d->isVisible()) { out = d; } }
        return out;
    };
    up();
    w->keep()->admit(id, path);
    check(soon([&] { return w->keep()->card(id).state == KeepModel::CardState::Ready; }, 15000), QStringLiteral("the work in the Keep"));
    m->create();
    settle();
    if (!m->mosaic()) { check(false, QStringLiteral("a Mosaic")); return 1; }
    for (const QVariantMap& t : {passage(cat, event), passage(rain, event), passage(cat, QStringLiteral("evt_nope"))}) { m->add(t, m->openID(), {}); settle(); }
    const QString a = m->mosaic()->tiles.value(0).id, c = m->mosaic()->tiles.value(1).id, lost = m->mosaic()->tiles.value(2).id;
    auto files = filesOf({path, world});

    // ── §1 ────────────────────────────────────────────────────────────────────────────────────────────────────────────
    check(mark(a).isEmpty() && s->stateOf(a).isEmpty(), QStringLiteral("§1 nothing follows until she says so"));
    s->select({a, c});
    check(trigger(a, QStringLiteral("Follow Its Work")) && settle() && mark(a) == QStringLiteral("Following") && mark(c) == mark(a), QStringLiteral("§1 both chosen follow (%1, %2)").arg(mark(a), mark(c)));
    m->undo();
    check(settle() && mark(a).isEmpty() && mark(c).isEmpty(), QStringLiteral("§1 as one act"));
    m->redo();
    settle();
    auto* follow = button<QToolButton>(s, QStringLiteral("Stop Following"));
    check(follow != nullptr, QStringLiteral("§1 the bar at the foot offers Stop Following"));
    s->select({a, lost});
    follow = button<QToolButton>(s, QStringLiteral("Follow Its Work"));
    check(follow != nullptr, QStringLiteral("§1 one that does not follow yet: Follow Its Work"));
    if (follow != nullptr) { follow->click(); }
    check(settle() && mark(lost) == QStringLiteral("Could not be traced") && mark(a) == QStringLiteral("Following"), QStringLiteral("§1 an event the history does not hold (%1)").arg(mark(lost)));
    write(QString(was).replace(QStringLiteral("fell."), QStringLiteral("fell early.")));   // each an edit of its own, as she types
    write(QString(was).replace(QStringLiteral("Then:"), QStringLiteral("Then at last:")));
    write(was + QStringLiteral(" The end."));
    check(back() && mark(a) == QStringLiteral("Following") && mark(c) == QStringLiteral("Following"), QStringLiteral("§1 a change before, between and after is not theirs (%1, %2)").arg(mark(a), mark(c)));
    const QString dog = QStringLiteral("The cat slept by the café door.");
    write(QString(was).replace(cat, dog));
    check(back() && mark(a) == QStringLiteral("Newer revision") && mark(c) == QStringLiteral("Following"), QStringLiteral("§1 a change inside is said (%1)").arg(mark(a)));
    check(tile(a).text == cat, QStringLiteral("§1 and her words are as they were"));
    const QString with = was;
    write(QString(was).remove(rain));
    check(back() && mark(c) == QStringLiteral("No longer in the work"), QStringLiteral("§1 removed (%1)").arg(mark(c)));
    write(with);
    check(back() && mark(c) != QStringLiteral("No longer in the work"), QStringLiteral("§1 and back (%1)").arg(mark(c)));
    check(QDir().rename(path, away) && back() && mark(a) == QStringLiteral("Work not available") && tile(a).text == cat, QStringLiteral("§1 its work moved away (%1)").arg(mark(a)));
    check(!QFileInfo::exists(path), QStringLiteral("§1 and no folder is made in its place [I-0443]"));
    check(QDir().rename(away, path) && back() && mark(a) == QStringLiteral("Newer revision"), QStringLiteral("§1 and returned (%1)").arg(mark(a)));

    // ── §2 ────────────────────────────────────────────────────────────────────────────────────────────────────────────
    s->fitAll();
    s->select({});
    const QRectF pill = s->newerMark(a);
    check(!pill.isNull() && s->rectOf(a).contains(pill) && s->newerMark(c).isNull(), QStringLiteral("§2 the mark is on the tile"));
    QTest::mouseClick(s, Qt::LeftButton, {}, pill.center().toPoint());
    QDialog* review = dialog("mosaicReview");
    check(review != nullptr && !review->isModal(), QStringLiteral("§2 a click on it opens Review, the Spyglass free beside it"));
    const auto texts = [&] {
        QStringList out;
        if (review != nullptr) { for (const auto* t : review->findChildren<QPlainTextEdit*>()) { if (!t->isReadOnly()) { out.append(QStringLiteral("editable")); } out.append(t->toPlainText()); } }
        return out;
    };
    check(texts() == QStringList({cat, dog}), QStringLiteral("§2 hers and the newer, to read (%1)").arg(texts().join(u'|')));
    if (review != nullptr) { button<QPushButton>(review, QStringLiteral("Adopt"))->click(); }
    check(settle() && tile(a).text == dog && mark(a) == QStringLiteral("Following"), QStringLiteral("§2 adopted (%1, %2)").arg(tile(a).text, mark(a)));
    m->undo();
    check(settle() && tile(a).text == cat && mark(a) == QStringLiteral("Newer revision"), QStringLiteral("§2 Undo brings hers back (%1)").arg(mark(a)));
    check(trigger(a, QStringLiteral("Review…")), QStringLiteral("§2 Review… by name"));
    review = dialog("mosaicReview");
    if (review != nullptr) { button<QPushButton>(review, QStringLiteral("Keep Mine"))->click(); }
    check(settle() && tile(a).text == cat && mark(a) == QStringLiteral("Following") && s->newerMark(a).isNull() && !trigger(a, QStringLiteral("Review…")), QStringLiteral("§2 kept: that revision is not said again (%1)").arg(mark(a)));
    check(back() && mark(a) == QStringLiteral("Following"), QStringLiteral("§2 nor when she comes back"));
    write(QString(was).replace(dog, QStringLiteral("The cat purred by the café door.")));
    check(back() && mark(a) == QStringLiteral("Newer revision"), QStringLiteral("§2 a later one is (%1)").arg(mark(a)));

    // ── §3 ────────────────────────────────────────────────────────────────────────────────────────────────────────────
    files = filesOf({path, world});
    s->addObject();
    QDialog* add = dialog("mosaicObjects");
    auto* list = add != nullptr ? add->findChild<QListWidget*>() : nullptr;
    check(list != nullptr && soon([&] { return list->count() == 2; }) && list->item(0)->text().startsWith(QStringLiteral("Abel")) && list->item(1)->text().startsWith(QStringLiteral("Beth")),
          QStringLiteral("§3 the objects tied to a scene (%1)").arg(list != nullptr ? list->count() : -1));
    if (add == nullptr) { return 1; }
    QTest::keyClicks(add->findChild<QLineEdit*>(), QStringLiteral("abe"));
    check(list->count() == 1, QStringLiteral("§3 found by name"));
    const qsizetype before = m->mosaic()->tiles.size();
    QTest::keyClick(add->findChild<QLineEdit*>(), Qt::Key_Return);
    check(settle() && m->mosaic()->tiles.size() == before + 1 && m->mosaic()->tiles.last().objectID == abel && dialog("mosaicObjects") == nullptr, QStringLiteral("§3 Return adds one, once (%1)").arg(m->mosaic()->tiles.size()));
    const QString plaque = m->mosaic()->tiles.last().id;
    check(s->selection() == QSet<QString>{plaque} && s->view().contains(s->rectOf(plaque)) && soon([&] { return !m->object(tile(plaque)).isEmpty(); }), QStringLiteral("§3 chosen, in view, and read"));
    m->addToOrder({plaque, a});
    check(settle() && m->mosaic()->order == QStringList{a} && !trigger(plaque, QStringLiteral("Add to the Order")), QStringLiteral("§3 it has no place in the order"));
    s->open(plaque);
    QDialog* look = dialog("mosaicObject");
    check(look != nullptr && soon([&] { return look->findChild<QPlainTextEdit*>()->toPlainText().contains(QStringLiteral("He keeps the lamps.")); }) && look->findChild<QPlainTextEdit*>()->isReadOnly(),
          QStringLiteral("§3 what is written of it, to read"));
    if (look != nullptr) { look->close(); }
    check(filesOf({path, world}) == files, QStringLiteral("§3 nothing of the work or its World is written"));
    saveObject("displayName", QStringLiteral("Abelard"));
    files = filesOf({path, world});
    check(back() && soon([&] { return m->objectName(tile(plaque)) == QStringLiteral("Abelard"); }) && s->nameOf(plaque).endsWith(QStringLiteral("Abelard")), QStringLiteral("§3 renamed in its World, it says so (%1)").arg(s->nameOf(plaque)));
    check(QDir().rename(path, away) && back() && soon([&] { return m->objectAway(tile(plaque)); }) && s->stateOf(plaque) == QStringLiteral("Not available") && !m->objectName(tile(plaque)).isEmpty(),
          QStringLiteral("§3 out of reach: said, its last name kept (%1, %2)").arg(m->objectName(tile(plaque)), s->stateOf(plaque)));
    check(QDir().rename(away, path) && back() && soon([&] { return !m->objectAway(tile(plaque)); }), QStringLiteral("§3 and back"));

    // ── §4 ────────────────────────────────────────────────────────────────────────────────────────────────────────────
    check(trigger(a, QStringLiteral("Tags and To Dos…")), QStringLiteral("§4 by name"));
    QDialog* notes = dialog("mosaicNotes");
    if (notes == nullptr) { check(false, QStringLiteral("§4 its panel")); return 1; }
    check(soon([&] { return button<QToolButton>(notes, QStringLiteral("Add the tag night")) != nullptr; }), QStringLiteral("§4 its scene's tags are offered"));
    if (auto* offer = button<QToolButton>(notes, QStringLiteral("Add the tag night"))) { offer->click(); }
    const auto field = [&](const char* name) {
        for (auto* l : notes->findChildren<QLineEdit*>()) { if (l->accessibleName() == QString::fromUtf8(name)) { return l; } }
        return static_cast<QLineEdit*>(nullptr);
    };
    QTest::keyClicks(field("Add a tag…"), QStringLiteral("cats"));
    QTest::keyClick(field("Add a tag…"), Qt::Key_Return);
    check(notes->isVisible() && settle() && tile(a).tags == QStringList({QStringLiteral("night"), QStringLiteral("cats")}), QStringLiteral("§4 tags (%1)").arg(tile(a).tags.join(u'|')));
    for (const char* t : {"Ask who owns it", "Name the cat"}) {
        QTest::keyClicks(field("Add an item…"), QString::fromLatin1(t));
        QTest::keyClick(field("Add an item…"), Qt::Key_Return);
    }
    settle();
    check(MosaicModel::todoSays(tile(a)) == QStringLiteral("2 to do"), QStringLiteral("§4 to do (%1)").arg(MosaicModel::todoSays(tile(a))));
    if (auto* down = button<QToolButton>(notes, QStringLiteral("Move Down"))) { down->click(); }
    settle();
    check(tile(a).todo.value(0).text == QStringLiteral("Name the cat"), QStringLiteral("§4 moved (%1)").arg(tile(a).todo.value(0).text));
    for (auto* t : notes->findChildren<QCheckBox*>()) { if (t->isVisible()) { t->click(); } }
    QTest::keyClicks(field("Add a tag…"), QStringLiteral("half"));   // typed, and Escape: kept
    QTest::keyClick(notes, Qt::Key_Escape);
    check(settle() && dialog("mosaicNotes") == nullptr && MosaicModel::todoSays(tile(a)) == QStringLiteral("All done") && tile(a).tags.contains(QStringLiteral("half")), QStringLiteral("§4 done, and what was typed is kept"));
    check(m->undoTitle() == QStringLiteral("Change Tags and To Dos"), QStringLiteral("§4 Undo names it (%1)").arg(m->undoTitle()));
    m->undo();
    check(settle() && !tile(a).tags.contains(QStringLiteral("half")) && tile(a).todo.size() == 2, QStringLiteral("§4 each change an act of its own"));
    check(!trigger(plaque, QStringLiteral("Tags and To Dos…")) && s->stateOf(a).contains(QStringLiteral("Tags: night, cats")) && s->stateOf(a).contains(QStringLiteral("All done")) && s->stateOf(a).contains(QStringLiteral("Newer revision")),
          QStringLiteral("§4 said to a screen reader (%1)").arg(s->stateOf(a)));
    m->follow({a, c}, false);
    check(settle() && mark(a).isEmpty() && tile(a).tags.size() == 2, QStringLiteral("§4 it stops following, and keeps them"));
    m->undo();
    settle();

    // ── §5 ────────────────────────────────────────────────────────────────────────────────────────────────────────────
    const QString open = m->openID();
    env.setLandingWindow(nullptr);
    w.reset();
    w = std::make_unique<LandingWindow>(&env, scratch);
    env.setLandingWindow(w.get());
    up();
    check(soon([&] { return m->openID() == open; }) && settle() && mark(a) == QStringLiteral("Newer revision") && tile(a).text == cat && tile(a).tags.size() == 2 && MosaicModel::todoSays(tile(a)) == QStringLiteral("All done"),
          QStringLiteral("§5 after a restart (%1)").arg(mark(a)));
    check(soon([&] { return s->nameOf(plaque).endsWith(QStringLiteral("Abelard")); }), QStringLiteral("§5 and its World object"));
    QAccessibleInterface* spi = QAccessible::queryAccessibleInterface(s);
    QStringList said;
    for (int i = 0; i < spi->childCount(); ++i) { if (auto* child = spi->child(i)) { said.append(child->text(QAccessible::Description)); } }
    check(!said.filter(QStringLiteral("Newer revision")).isEmpty(), QStringLiteral("§5 AT-SPI has the mark (%1)").arg(said.join(u'|')));
    s->grab();   // it draws
    check(filesOf({path, world}) == files, QStringLiteral("§5 every file of the work and its World is as she left it"));
    check(errors.isEmpty(), QStringLiteral("no error was said (%1)").arg(errors.join(u'|')));
    env.setLandingWindow(nullptr);
    w.reset();

    if (failures == 0) { std::printf("follow-ok\n"); }
    return failures == 0 ? 0 : 1;
}
