// trunk_search_smoke — EP-070 S3 (SP-307, T-0952–T-0955): the search, its results, Discovery and the World criteria, offscreen, through
// the real LandingWindow on real works with real histories.
//
//   §1 a word deleted, one on another branch, one still written; the Folios, their places and names; a passage resting here
//   §2 a query's mistake; a work that cannot be read is named; the Ground and the camera unchanged by a search
//   §3 a newer query; Cancel; leaving; one read of a history at a time
//   §4 the passages, and Retain: its words shown, none stored
//   §5 each Organization, Recompose…, Settings' weights
//   §6 World criteria without and with a query; Discover Related Material…; Clear
//   §7 a restart: the query, the Organization, the criteria
// ⚠️ NOT covered (live pass only): Ctrl+F through the menu bar, Orca, a large history, how it looks.
//
//   argv[1] = scratch dir. $XDG_DATA_HOME drives appSupportRoot; offscreen (set by the script).

#include "AppEnvironment.hpp"
#include "AppSupport.hpp"
#include "KeepModel.hpp"
#include "KeepSettings.hpp"
#include "LandingWindow.hpp"
#include "ObjectKindScope.hpp"
#include "ScriviBridge.hpp"
#include "TrunkSurface.hpp"

#include <QAccessible>
#include <QApplication>
#include <QDialog>
#include <QDir>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QPushButton>
#include <QSlider>
#include <QTest>

#include <cmath>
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

} // namespace

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    QApplication::setOrganizationName(QStringLiteral("CaposoftTrunkSearchSmoke"));
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    if (argc < 2) { std::fprintf(stderr, "usage: trunk_search_smoke <scratchDir>\n"); return 2; }
    const QString scratch = QString::fromUtf8(argv[1]);
    QDir().mkpath(scratch);
    const QString root = scrivi::linux_app::appSupportRoot();
    QDir().mkpath(root);
    ScriviBridge b;
    b.bootstrap(QStringLiteral("Search Tester"), root);

    // ── Three works, each written as the editor writes ────────────────────────────────────────────────────────────────
    const auto pathOf = [&](const QString& slug) { return scratch + u'/' + slug + QStringLiteral(".inkwyn"); };
    struct Made { QString id, scene; };
    qint64 clock = 0;
    const auto make = [&](const QString& slug, const QString& title, const QStringList& texts, const QString& branch = {}) {
        const QString path = pathOf(slug);
        const QString id = b.createProject(path, root, title, slug).value(QStringLiteral("projectID")).toString();
        const QVariantMap scene = b.openProject(path, root).value(QStringLiteral("scenes")).toList().value(0).toMap();
        const QString sceneID = scene.value(QStringLiteral("sceneID")).toString();
        ScriviBridge::historyOpen(path);
        ScriviBridge::historyValidateScene(path, sceneID, QString());
        QString was;
        const auto write = [&](const QString& t) {
            ScriviBridge::captureNoteEdit(path, sceneID, t, int(t.size()), was, clock += 1000);
            ScriviBridge::captureFlush(path, QStringLiteral("test"));
            was = t;
        };
        for (const QString& t : texts) { write(t); }
        if (!branch.isEmpty()) {   // the last text undone and another written: it stays on its own branch
            ScriviBridge::captureUndo(path);
            was = texts.at(texts.size() - 2);
            ScriviBridge::captureNoteApplied(path, sceneID, was);
            write(branch);
        }
        b.saveScene(id, path, root, sceneID, scene.value(QStringLiteral("metadataPath")).toString(), scene.value(QStringLiteral("contentPath")).toString(),
                    was, 0, 0, 0);
        ScriviBridge::historyNoteScenePersisted(path, sceneID, was);
        ScriviBridge::historyClose(path);
        b.closeProject(path);
        return Made{id, sceneID};
    };
    const QString s0 = QStringLiteral("The road was long. "), lost = QStringLiteral("A marigold lay on the step. ");
    Made one = make(QStringLiteral("one"), QStringLiteral("Zephyr"), {s0, s0 + lost, s0}, {});
    Made two = make(QStringLiteral("two"), QStringLiteral("Anvil"), {QStringLiteral("Harbour lights. "), QStringLiteral("Harbour lights. The juniper burned. ")},
                          QStringLiteral("Harbour lights. The lantern swung. "));
    const Made three = make(QStringLiteral("three"), QStringLiteral("Mistral"), {QStringLiteral("The lantern swung by 50% <b>once</b>. ")});
    check(!one.scene.isEmpty() && !two.scene.isEmpty() && !three.scene.isEmpty(), QStringLiteral("fixture: three works"));

    // A World object tied to Anvil's scene and Zephyr's, another to Zephyr's alone.
    ObjectKindScope::KindInfo kind;
    QString relation;
    for (const auto& k : ObjectKindScope::kinds(&b)) { if (k.isWorldScoped) { kind = k; break; } }
    for (const QVariant& t : b.listRelationTypes(pathOf(QStringLiteral("one"))).value(QStringLiteral("types")).toList()) {
        const QVariantMap m = t.toMap();
        const QString from = m.value(QStringLiteral("sourceKind")).toString(), to = m.value(QStringLiteral("targetKind")).toString();
        if ((from == QLatin1String("scene") || to == QLatin1String("scene")) && (from.isEmpty() || to.isEmpty())) { relation = m.value(QStringLiteral("code")).toString(); break; }
    }
    b.openProject(pathOf(QStringLiteral("one")), root);
    const QString world = b.createWorld(pathOf(QStringLiteral("one")), scratch + QStringLiteral("/W.inkwynworld"), QStringLiteral("Westmarch"), QStringLiteral("AE"))
                              .value(QStringLiteral("worldID")).toString();
    const auto object = [&](const QString& name) {
        const QString id = b.createObject(pathOf(QStringLiteral("one")), kind.kind, name, QString(), world).value(QStringLiteral("objectID")).toString();
        b.createEdge(pathOf(QStringLiteral("one")), id, one.scene, relation, QString());
        return id;
    };
    const QString abel = object(QStringLiteral("Abel")), beth = object(QStringLiteral("Beth"));
    b.closeProject(pathOf(QStringLiteral("one")));
    check(!abel.isEmpty() && !beth.isEmpty() && !relation.isEmpty(), QStringLiteral("fixture: two World objects tied to a scene"));

    AppEnvironment env(root);
    auto w = std::make_unique<LandingWindow>(&env, scratch);
    env.setLandingWindow(w.get());
    w->resize(1100, 750);
    w->show();
    KeepModel* keep = w->keep();
    TrunkSurface* trunk = w->trunk();
    keep->admit(one.id, pathOf(QStringLiteral("one")));
    keep->admit(two.id, pathOf(QStringLiteral("two")));
    keep->admit(three.id, pathOf(QStringLiteral("three")));
    check(soon([&] {
        return keep->card(one.id).state == KeepModel::CardState::Ready && keep->card(two.id).state == KeepModel::CardState::Ready
               && keep->card(three.id).state == KeepModel::CardState::Ready;
    }, 15000), QStringLiteral("three works in the Keep"));
    keep->setAside(one.id);
    QTest::qWait(1100);   // the core's dates are to the second: each its own
    keep->setAside(two.id);
    const auto admit = [&](const Made& m, const QString& title, const QString& text) {
        QTest::qWait(1100);
        return b.trunkAdmit(root, {{"mode", "copy"}, {"projectID", m.id}, {"workTitle", title}, {"eventID", "event_x"}, {"sceneID", m.scene}, {"offsetUtf8", 0},
                                   {"length", int(text.toUtf8().size())}, {"text", text}}).value(QStringLiteral("entry")).toMap()
            .value(QStringLiteral("entryID")).toString();
    };
    const QString copied = admit(one, QStringLiteral("Zephyr"), QStringLiteral("A lantern copied."));
    check(soon([&] { return keep->setAsideWorks().size() == 2; }, 15000), QStringLiteral("two set aside"));
    one.id = keep->work(one.id).id;   // SP-314: each work's own name in the Trunk
    two.id = keep->work(two.id).id;
    w->setDestination(LandingWindow::Destination::Trunk);
    check(soon([&] { return trunk->isLoaded() && trunk->objects().size() == 3 && trunk->settled(); }, 20000), QStringLiteral("two works and a passage rest"));

    auto* field = trunk->findChild<QLineEdit*>(QStringLiteral("trunkSearchField"));
    auto* status = trunk->findChild<QLabel*>(QStringLiteral("trunkSearchStatus"));
    auto* list = trunk->findChild<QListWidget*>(QStringLiteral("trunkPassagesList"));
    const auto ask = [&](const QString& q) {
        field->setText(q);
        QTest::keyClick(field, Qt::Key_Return);
        return soon([&] { return !trunk->isSearching() && trunk->settled(); }, 20000);
    };
    const auto ids = [&] {
        QStringList out;
        for (const auto& o : trunk->objects()) { out.append(o.id); }
        return out;
    };
    const auto said = [&](int row) { return list->item(row) == nullptr ? QString() : list->item(row)->data(Qt::AccessibleTextRole).toString(); };

    // ── §1 ────────────────────────────────────────────────────────────────────────────────────────────────────────────
    const QVariantMap ground = trunk->ground();
    const auto camera = trunk->camera();
    const QStringList resting = ids();
    trunk->focusSearch();
    check(ask(QStringLiteral("marigold")) && ids() == QStringList{one.id} && trunk->objects().first().kind == TrunkSurface::Object::Kind::Found,
          QStringLiteral("§1 a deleted word finds its work (%1)").arg(ids().join(u' ')));
    check(trunk->nameOf(trunk->objects().first()) == QStringLiteral("Zephyr, 1 passage") && trunk->placeNow(one.id) == QStringLiteral("In the Trunk"),
          QStringLiteral("§1 its name and its place"));
    check(QRectF(trunk->view()).intersects(trunk->rectOf(trunk->objects().first())), QStringLiteral("§1 what is found is in view"));
    check(ask(QStringLiteral("juniper")) && ids() == QStringList{two.id}, QStringLiteral("§1 a word on another branch"));
    check(ask(QStringLiteral("lantern")) && ids().size() == 2 && ids().contains(two.id) && ids().contains(copied) && !ids().contains(three.id),
          QStringLiteral("§1 in the Trunk every match, elsewhere only what is gone; and a passage resting here (%1)").arg(ids().join(u' ')));

    // ── §2 ────────────────────────────────────────────────────────────────────────────────────────────────────────────
    check(trunk->ground() == ground, QStringLiteral("§2 a search does not change the Ground"));
    field->setText(QStringLiteral("  (lantern"));
    QTest::keyClick(field, Qt::Key_Return);
    check(status->text().contains(QStringLiteral("at character")) && !trunk->isSearching() && !trunk->isQuerying(),
          QStringLiteral("§2 a query's mistake is said (%1)").arg(status->text()));
    const auto c1 = trunk->camera();
    check(std::abs(c1.x - camera.x) < 1e-6 && std::abs(c1.y - camera.y) < 1e-6 && c1.zoom == camera.zoom && ids() == resting,
          QStringLiteral("§2 back to rest, the camera where it was"));
    QDir().rename(pathOf(QStringLiteral("three")), pathOf(QStringLiteral("away")));
    check(ask(QStringLiteral("marigold")) && ids() == QStringList{one.id} && status->text().contains(QStringLiteral("Could not search"))
              && status->text().contains(QStringLiteral("Mistral")),
          QStringLiteral("§2 a work that cannot be read is named (%1)").arg(status->text()));
    check(!QFileInfo::exists(pathOf(QStringLiteral("three"))), QStringLiteral("§2 and nothing is made where it was"));
    check(QDir().rename(pathOf(QStringLiteral("away")), pathOf(QStringLiteral("three"))), QStringLiteral("§2 so it can come back"));
    check(ask(QStringLiteral("nosuchword")) && ids().isEmpty() && status->text().contains(QStringLiteral("Nothing matches.")), QStringLiteral("§2 nothing matches"));

    // ── §3 ────────────────────────────────────────────────────────────────────────────────────────────────────────────
    field->setText(QStringLiteral("marigold"));
    trunk->search();
    field->setText(QStringLiteral("juniper"));
    trunk->search();
    check(soon([&] { return !trunk->isSearching() && trunk->settled(); }) && ids() == QStringList{two.id}, QStringLiteral("§3 a newer query replaces the older"));
    field->setText(QStringLiteral("marigold"));
    trunk->search();
    const bool was = trunk->isSearching();
    trunk->cancelSearch();
    check(was && !trunk->isSearching() && status->text().contains(QStringLiteral("Not searched")) && status->text().contains(QStringLiteral("Zephyr"))
              && status->text().contains(QStringLiteral("Mistral")), QStringLiteral("§3 Cancel names what was not searched (%1)").arg(status->text()));
    // Live pass, step 5: a list of several lines, whole. Narrow, so that three titles wrap; asked again there, as the resize lays it out anew.
    w->resize(420, 750);
    soon([&] { return trunk->settled(); });
    trunk->search();
    trunk->cancelSearch();
    QTest::qWait(50);
    check(status->height() > 2 * status->fontMetrics().height() && status->height() >= status->heightForWidth(status->width())
              && status->parentWidget()->rect().contains(status->geometry()),
          QStringLiteral("§3 the whole list shows (%1 of %2 px, %3 wide)").arg(status->height()).arg(status->heightForWidth(status->width())).arg(status->width()));
    w->resize(1100, 750);
    check(soon([&] { return trunk->settled(); }) && ids().isEmpty(), QStringLiteral("§3 and the one being read is not shown"));
    trunk->search();
    w->setDestination(LandingWindow::Destination::Keep);
    check(!trunk->isSearching(), QStringLiteral("§3 leaving the Trunk drops the search"));
    w->setDestination(LandingWindow::Destination::Trunk);
    check(soon([&] { return ids() == QStringList{one.id} && trunk->settled(); }), QStringLiteral("§3 coming back asks it again"));

    // ── §4 ────────────────────────────────────────────────────────────────────────────────────────────────────────────
    const QRectF seen = trunk->rectOf(trunk->objects().first());
    trunk->showPassages(one.id);
    check(list->count() == 1 && said(0).contains(QStringLiteral("A marigold lay on the step.")) && said(0).contains(QStringLiteral("no longer in the work")),
          QStringLiteral("§4 the passage and its citation (%1)").arg(said(0)));
    check((trunk->rectOf(trunk->objects().first()).topLeft() - seen.topLeft()).manhattanLength() < 0.01 || !trunk->view().contains(seen),
          QStringLiteral("§4 the panel does not move what is seen"));
    QTest::qWait(1100);   // a second of its own
    trunk->retain(0);
    check(soon([&] { return status->text().contains(QStringLiteral("Retained")); }), QStringLiteral("§4 Retain says so"));
    QVariantMap kept;
    for (const QVariant& e : b.trunkList(root).value(QStringLiteral("entries")).toList()) {
        if (e.toMap().value(QStringLiteral("mode")) == QLatin1String("retained")) { kept = e.toMap(); }
    }
    const QString retained = kept.value(QStringLiteral("entryID")).toString();
    check(!retained.isEmpty() && !kept.contains(QStringLiteral("text")), QStringLiteral("§4 kept, and no copy of its words"));
    trunk->clear();
    check(field->text().isEmpty() && soon([&] {
        for (const auto& o : trunk->objects()) { if (o.id == retained) { return o.text.contains(QStringLiteral("marigold")) && o.text.contains(QStringLiteral("The road")); } }
        return false;
    }), QStringLiteral("§4 its words are read from the work, with those around them"));
    check(soon([&] { return trunk->settled(); }) && trunk->ground() != ground, QStringLiteral("§4 and the Ground is of four things now"));
    ask(QStringLiteral("swung"));
    trunk->showPassages(two.id);
    check(said(0).contains(QStringLiteral("The lantern swung")), QStringLiteral("§4 another work's passages"));
    trunk->grab();
    QTest::keyClick(list, Qt::Key_Escape);
    check(!list->isVisible(), QStringLiteral("§4 Escape puts the passages away"));
    trunk->clear();

    // ── §5 ────────────────────────────────────────────────────────────────────────────────────────────────────────────
    check(trunk->organization() == TrunkSurface::Organization::Discovery && trunk->canRecompose(), QStringLiteral("§5 Discovery first"));
    trunk->setOrganization(TrunkSurface::Organization::Chronological);
    check(soon([&] { return trunk->settled(); }) && ids() == QStringList({retained, copied, two.id, one.id}) && !trunk->canRecompose(),
          QStringLiteral("§5 Chronological: newest first (%1)").arg(ids().join(u' ')));
    trunk->setOrganization(TrunkSurface::Organization::Origin);
    check(ids() == QStringList({two.id, one.id, copied, retained}), QStringLiteral("§5 Literary Origin: by work, oldest first (%1)").arg(ids().join(u' ')));
    trunk->setOrganization(TrunkSurface::Organization::Discovery);
    std::unique_ptr<QWidget> pane(KeepSettings::trunkPane(keep, nullptr));
    for (const auto& t : KeepSettings::kTrunkWeights) { pane->findChild<QSlider*>(QString::fromLatin1(t.key))->setValue(0); }
    check(soon([&] { return trunk->settled() && ids() == QStringList({retained, copied, two.id, one.id}); }), QStringLiteral("§5 every weight at zero: by date"));
    pane->findChild<QSlider*>(QString::fromLatin1(KeepSettings::kTrunkWeights[2].key))->setValue(100);
    soon([&] { return trunk->settled(); });
    const QStringList first = ids();
    bool other = false;
    for (int i = 0; i < 20 && !other; ++i) {
        trunk->recompose();
        soon([&] { return trunk->settled(); });
        other = ids() != first && ids().size() == 4;
    }
    check(other, QStringLiteral("§5 Recompose… deals again"));
    pane->findChild<QPushButton*>(QStringLiteral("restoreTrunkDefaults"))->click();
    check(!keep->preference(QString::fromLatin1(KeepSettings::kTrunkWeights[2].key)).isValid()
              && pane->findChild<QSlider*>(QString::fromLatin1(KeepSettings::kTrunkWeights[0].key))->value() == 50, QStringLiteral("§5 Restore"));

    // ── §6 ────────────────────────────────────────────────────────────────────────────────────────────────────────────
    soon([&] { return trunk->settled(); });
    const QVariantList choices = trunk->criteriaChoices();
    check(choices.size() == 2 && choices.first().toMap().value(QStringLiteral("displayName")) == QLatin1String("Abel"),
          QStringLiteral("§6 what rests here is tied to two World objects (%1)").arg(choices.size()));
    trunk->showCriteria();
    auto* dialog = trunk->findChild<QDialog*>(QStringLiteral("trunkCriteria"));
    auto* objects = dialog != nullptr ? dialog->findChild<QListWidget*>() : nullptr;
    check(objects != nullptr && objects->count() == 2, QStringLiteral("§6 the list of them"));
    if (objects != nullptr && objects->count() == 2) { objects->item(0)->setCheckState(Qt::Checked); }
    check(soon([&] { return trunk->settled() && trunk->criteria().size() == 1 && ids().size() == 3 && !ids().contains(two.id); }),
          QStringLiteral("§6 one chosen narrows the surface to what is tied to it (%1)").arg(ids().join(u' ')));
    if (dialog != nullptr) { dialog->close(); }
    check(ask(QStringLiteral("lantern")) && ids() == QStringList{copied}, QStringLiteral("§6 and a search to its scenes (%1)").arg(ids().join(u' ')));
    check(ask(QStringLiteral("marigold")) && ids().contains(one.id), QStringLiteral("§6 where the word is"));
    trunk->clear();
    check(trunk->criteria().isEmpty() && soon([&] { return trunk->settled() && ids().size() == 4; }), QStringLiteral("§6 Clear takes the criteria away"));
    QMenu m;
    trunk->addCommands(&m, copied);
    for (QAction* a : m.actions()) { if (a->text() == QStringLiteral("Discover Related Material…")) { a->trigger(); break; } }
    check(soon([&] { return trunk->settled() && ids().size() == 3 && ids().first() == copied && !ids().contains(two.id); }) && !trunk->canRecompose(),
          QStringLiteral("§6 related: it first, then those that share its World objects (%1)").arg(ids().join(u' ')));
    trunk->showRelated({});
    check(soon([&] { return trunk->settled() && ids().size() == 4; }), QStringLiteral("§6 Show All"));

    // ── §7 ────────────────────────────────────────────────────────────────────────────────────────────────────────────
    trunk->setOrganization(TrunkSurface::Organization::Origin);
    trunk->setCriterion(choices.first().toMap(), true);
    ask(QStringLiteral("marigold"));
    w->hide();
    env.setLandingWindow(nullptr);
    w.reset();
    LandingWindow again(&env, scratch);
    env.setLandingWindow(&again);
    again.resize(1100, 750);
    again.show();
    again.setDestination(LandingWindow::Destination::Trunk);
    TrunkSurface* t2 = again.trunk();
    check(soon([&] { return t2->isQuerying() && !t2->isSearching() && t2->settled() && !t2->objects().isEmpty(); }, 20000)
              && t2->organization() == TrunkSurface::Organization::Origin && t2->criteria().size() == 1,
          QStringLiteral("§7 a restart: the query, the Organization and the criteria are as they were"));
    if (const QString dir = qEnvironmentVariable("TRUNK_RENDER_DIR"); !dir.isEmpty()) {
        QDir().mkpath(dir);
        t2->showPassages(one.id);
        QTest::qWait(300);
        again.grab().save(dir + QStringLiteral("/search.png"));
        t2->clear();
        t2->setOrganization(TrunkSurface::Organization::Discovery);
        soon([&] { return t2->settled(); });
        t2->fitAll();
        again.grab().save(dir + QStringLiteral("/rest.png"));
    }
    env.setLandingWindow(nullptr);

    if (failures == 0) { std::printf("search-ok\n"); }
    return failures == 0 ? 0 : 1;
}
