// trunk_begin_smoke — EP-070 S7 (SP-311, T-0968–T-0970): a story begun from a Mosaic's order, offscreen, on real works and a World.
//
//   §1 the command: at the foot and in the menu; dimmed, with its reason, until something is in the order
//   §2 the dialog: what goes in and what does not; Cancel; a name in use; a place that cannot be written
//   §3 the new work: in the Keep, not opened; its scenes, outlines, tags, To Dos, ties and origins; the ceremony ends by itself
//   §4 again from the same Mosaic: a World out of reach is said; a key ends the ceremony and does nothing else; Reduce Motion has none
//   §5 where a scene came from: said, kept through an edit and a new scene after it, seen in the Spyglass; its work away
//   §7 a Folio in the order (SP-312): alone; among passages, in its own chapters; one that cannot be read
//   §8 in the background (I-0450): the dialog gone at once, a bar, the Mosaic still hers; gone on, she is told and not moved; quitting waits
//   §6 the Mosaic, every source and the World as they were
// ⚠️ NOT covered (live pass only): a real pointer, Orca, how the ceremony looks and its speed, a slow share.
//
//   argv[1] = scratch dir. $XDG_DATA_HOME drives appSupportRoot; offscreen (set by the script).

#include "AppEnvironment.hpp"
#include "AppSupport.hpp"
#include "BeginStoryDialog.hpp"
#include "Inscription.hpp"
#include "KeepModel.hpp"
#include "LandingWindow.hpp"
#include "MosaicSurface.hpp"
#include "ObjectKindScope.hpp"
#include "SceneInspector.hpp"
#include "ScriviBridge.hpp"
#include "Spyglass.hpp"
#include "TrunkPage.hpp"

#include <QAbstractButton>
#include <QApplication>
#include <QComboBox>
#include <QCryptographicHash>
#include <QDialogButtonBox>
#include <QDir>
#include <QDirIterator>
#include <QFrame>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QProgressBar>
#include <QPushButton>
#include <QRegularExpression>
#include <QTabWidget>
#include <QTest>
#include <QTimer>
#include <QToolButton>
#include <QTreeWidget>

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
    QApplication::setOrganizationName(QStringLiteral("CaposoftTrunkBeginSmoke"));
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    if (argc < 2) { std::fprintf(stderr, "usage: trunk_begin_smoke <scratchDir>\n"); return 2; }
    const QString scratch = QString::fromUtf8(argv[1]);
    QDir().mkpath(scratch);
    const QString root = scrivi::linux_app::appSupportRoot();
    QDir().mkpath(root);
    ScriviBridge b;
    b.bootstrap(QStringLiteral("Begin Tester"), root);

    // ── Two works; the first has a World, and an object of it tied to its scene ──────────────────────────────────────────
    const QString path = scratch + QStringLiteral("/one.inkwyn"), other = scratch + QStringLiteral("/two.inkwyn"), away = scratch + QStringLiteral("/away"),
                  world = scratch + QStringLiteral("/W.inkwynworld");
    struct Made { QString id, scene, event; };
    double clock = 1000;
    const auto make = [&](const QString& at, const QString& title, const QString& slug, const QString& words) {
        Made m;
        m.id = b.createProject(at, root, title, slug).value(QStringLiteral("projectID")).toString();
        const QVariantMap scene = b.openProject(at, root).value(QStringLiteral("scenes")).toList().value(0).toMap();
        m.scene = scene.value(QStringLiteral("sceneID")).toString();
        ScriviBridge::historyOpen(at);
        ScriviBridge::historyValidateScene(at, m.scene, QString());
        ScriviBridge::captureNoteEdit(at, m.scene, words, int(words.size()), QString(), clock += 1000);
        ScriviBridge::captureFlush(at, QStringLiteral("test"));
        b.saveScene(m.id, at, root, m.scene, scene.value(QStringLiteral("metadataPath")).toString(), scene.value(QStringLiteral("contentPath")).toString(), words, 0, 0, 0);
        ScriviBridge::historyNoteScenePersisted(at, m.scene, words);
        ScriviBridge::historyClose(at);
        b.closeProject(at);
        m.event = b.trunkRevisions(at, {}).value(QStringLiteral("current")).toString();
        return m;
    };
    const QString cat = QStringLiteral("The cat sat by the café door."), rain = QStringLiteral("Rain came down the lane."), lamp = QStringLiteral("A lamp burned.");
    const QString first = QStringLiteral("Night fell. ") + cat + QStringLiteral(" Then: ") + rain;
    const Made one = make(path, QStringLiteral("Zephyr"), QStringLiteral("one"), first), two = make(other, QStringLiteral("Quill"), QStringLiteral("two"), lamp);
    QString kind, relation;
    for (const auto& k : ObjectKindScope::kinds(&b)) { if (k.isWorldScoped) { kind = k.kind; break; } }
    b.openProject(path, root);
    for (const QVariant& t : b.listRelationTypes(path).value(QStringLiteral("types")).toList()) {
        const QVariantMap r = t.toMap();
        const QString from = r.value(QStringLiteral("sourceKind")).toString(), to = r.value(QStringLiteral("targetKind")).toString();
        if ((from == QLatin1String("scene") || to == QLatin1String("scene")) && (from.isEmpty() || to.isEmpty())) { relation = r.value(QStringLiteral("code")).toString(); break; }
    }
    const QString worldID = b.createWorld(path, world, QStringLiteral("Westmarch"), QStringLiteral("AE")).value(QStringLiteral("worldID")).toString();
    const QString abel = b.createObject(path, kind, QStringLiteral("Abel"), QString(), worldID).value(QStringLiteral("objectID")).toString();
    b.createEdge(path, abel, one.scene, relation, QString());
    b.closeProject(path);
    const auto passage = [&](const Made& m, const QString& title, const QString& all, const QString& words) {
        return MosaicModel::passageTile(words, {{"projectID", m.id}, {"workTitle", title}, {"eventID", m.event}, {"sceneID", m.scene}, {"chapterTitle", "Chapter 3"},
                                                {"offsetUtf8", int(all.left(all.indexOf(words)).toUtf8().size())}, {"length", int(words.toUtf8().size())}});
    };
    check(!one.event.isEmpty() && !two.event.isEmpty() && !abel.isEmpty() && !relation.isEmpty(), QStringLiteral("fixture"));

    AppEnvironment env(root);
    auto w = std::make_unique<LandingWindow>(&env, scratch);
    env.setLandingWindow(w.get());
    w->resize(1200, 800);
    w->show();
    w->activateWindow();
    KeepModel* keep = w->keep();
    keep->setPreference(QStringLiteral("reduceMotion"), false);
    MosaicModel* m = w->trunkPage()->mosaics();
    MosaicSurface* s = w->trunkPage()->surface();
    QStringList errors;
    QObject::connect(m, &MosaicModel::errorRaised, m, [&errors](const QString& e) { errors.append(e); });
    QObject::connect(keep, &KeepModel::errorRaised, m, [&errors](const QString& e) { errors.append(e); });
    w->setDestination(LandingWindow::Destination::Trunk);
    check(QTest::qWaitForWindowExposed(w.get()), QStringLiteral("the Landing Page"));
    const auto settle = [&] { return soon([&] { return m->settled() && !m->isLooking(); }) && (QTest::qWait(5), soon([&] { return m->settled() && !m->isLooking(); })); };
    keep->admit(one.id, path);
    check(soon([&] { return !keep->work(one.id).projectID.isEmpty(); }), QStringLiteral("the first in the Keep"));
    keep->admit(two.id, other);
    check(soon([&] { return keep->card(two.id).state == KeepModel::CardState::Ready && keep->card(one.id).state == KeepModel::CardState::Ready; }, 15000), QStringLiteral("both works in the Keep"));
    m->create();
    settle();
    if (!m->mosaic()) { check(false, QStringLiteral("a Mosaic")); return 1; }
    m->rename(QStringLiteral("Lamplight"));
    settle();
    const auto add = [&](const QVariantMap& t) { m->add(t, m->openID(), {}); settle(); return m->mosaic()->tiles.last().id; };
    const auto note = [&](const char* t) { return add({{"kind", "note"}, {"text", t}}); };
    const QString pCat = add(passage(one, QStringLiteral("Zephyr"), first, cat)), pLamp = add(passage(two, QStringLiteral("Quill"), lamp, lamp)),
                  pRain = add(passage(one, QStringLiteral("Zephyr"), first, rain)), planned = note("She opens the door."), tied = note("Whose cat?"), loose = note("Later");
    const QString work = add({{"kind", "work"}, {"projectID", two.id}, {"title", "Quill"}});
    m->connectTiles(tied, pCat);
    settle();
    m->setTags(pCat, {QStringLiteral("night")});
    settle();
    m->setTodo(pCat, {{QStringLiteral("Name the cat"), false}});
    settle();

    // ── §1 ────────────────────────────────────────────────────────────────────────────────────────────────────────────
    auto* begin = s->findChild<QAbstractButton*>(QStringLiteral("mosaicBegin"));
    const auto inMenu = [&] {
        QMenu menu;
        s->addDestinationCommands(&menu);
        for (const QAction* a : menu.actions()) { if (a->text().startsWith(QStringLiteral("Begin a Story…"))) { return std::pair{a->isEnabled(), a->text()}; } }
        return std::pair{false, QString()};
    };
    if (begin == nullptr) { check(false, QStringLiteral("§1 the command")); return 1; }
    check(begin->isVisible() && !begin->isEnabled() && begin->accessibleDescription() == QStringLiteral("Put passages, notes or Folios in the order first"), QStringLiteral("§1 dimmed, and says why"));
    check(!inMenu().first && inMenu().second.contains(QStringLiteral("in the order first")), QStringLiteral("§1 and in the menu (%1)").arg(inMenu().second));
    m->setOrder({work});
    settle();
    check(begin->isEnabled(), QStringLiteral("§1 a work alone is enough"));
    check(s->pieces().size() == 1 && s->pieces().first().weight == 18, QStringLiteral("§1 it gathers, as tall as its words"));
    m->setOrder({pLamp, pCat, planned, work, pRain});
    settle();
    check(begin->isEnabled() && begin->toolTip().isEmpty() && inMenu() == std::pair{true, QStringLiteral("Begin a Story…")}, QStringLiteral("§1 with passages in the order"));
    s->select({pCat});
    s->fitAll();
    const auto* bar = s->findChild<QWidget*>(QStringLiteral("mosaicSelection"));
    check(bar->isVisible() && bar->geometry().bottom() < static_cast<const Inscription*>(begin)->words().top(), QStringLiteral("§1 the chosen tiles' bar is above it"));
    for (const auto& p : s->placed()) { check(!s->rectOf(p.id).intersects(QRectF(begin->geometry())), QStringLiteral("§1 Fit All leaves it clear")); }

    // ── §2 ────────────────────────────────────────────────────────────────────────────────────────────────────────────
    const auto files = filesOf({path, other, world, root + QStringLiteral("/Trunk.inkwynworld")});
    const QString state = m->mosaic()->eventID;
    const auto dialog = [&] { return w->findChild<BeginStoryDialog*>(); };
    const auto field = [&](int i) { return dialog()->findChildren<QLineEdit*>().value(i); };   // the title, then the slug
    const auto says = [&] { return dialog()->findChild<QLabel*>(QStringLiteral("beginContents"))->text(); };
    const auto failed = [&] { for (const auto* l : dialog()->findChildren<QLabel*>()) { if (l->isVisible() && l->text().startsWith(QStringLiteral("The story could not"))) { return l->text(); } } return QString(); };
    const auto press = [&](const char* name) { if (auto* p = button<QPushButton>(dialog(), QString::fromLatin1(name))) { p->click(); } };
    const auto during = [&](std::function<void()> then) {   // the dialog runs until it is closed
        bool seen = false;
        QTimer::singleShot(0, w.get(), [&] {
            seen = soon([&] { return dialog() != nullptr && dialog()->isVisible() && says().contains(QStringLiteral("scene")); });
            if (seen) {
                dialog()->findChild<QComboBox*>(QStringLiteral("authorField"))->setEditText(QStringLiteral("A. Writer"));
                then();
            }
            if (dialog() != nullptr && dialog()->isVisible() && dialog()->result() != QDialog::Accepted) { dialog()->reject(); }
        });
        begin->click();
        return seen;
    };
    const auto ceremony = [&] {
        for (auto* c : w->findChildren<QWidget*>(QStringLiteral("beginCeremony"))) { if (c->isVisible()) { return c; } }
        return static_cast<QWidget*>(nullptr);
    };
    QString said;
    check(during([&] {
        said = says();
        check(field(0)->text() == QStringLiteral("Lamplight") && field(1)->text() == QStringLiteral("lamplight"), QStringLiteral("§2 named as the Mosaic (%1)").arg(field(0)->text()));
        const auto whole = [&] { for (const auto* l : dialog()->findChildren<QLabel*>()) { if (l->isVisible() && l->height() < l->heightForWidth(l->width())) { return false; } } return true; };
        check(soon(whole), QStringLiteral("§2 all of it can be read"));
        press("Cancel");
    }), QStringLiteral("§2 the dialog"));
    check(said == QStringLiteral("5 scenes in 3 chapters, 18 words\n1 scene planned from your notes, not yet written\nIncluding all of 1 work\nNot included: 1 note not in the order or connected to it"),
          QStringLiteral("§2 what goes in (%1)").arg(said));
    check(ceremony() == nullptr && w->destination() == LandingWindow::Destination::Trunk && keep->works().size() == 2 && !QFileInfo::exists(scratch + QStringLiteral("/lamplight.inkwyn")),
          QStringLiteral("§2 Cancel changes nothing"));
    QDir().mkpath(scratch + QStringLiteral("/taken.inkwyn"));
    QFile blocker(scratch + QStringLiteral("/blocker"));
    check(blocker.open(QIODevice::WriteOnly), QStringLiteral("fixture: a file where a folder must be"));
    blocker.close();
    during([&] {
        field(1)->setText(QStringLiteral("taken"));
        press("Begin");
        check(soon([&] { return failed().contains(QStringLiteral("already there")); }), QStringLiteral("§2 a name in use is said (%1)").arg(failed()));
        check(QDir(scratch + QStringLiteral("/taken.inkwyn")).isEmpty() && field(1)->isEnabled() && says() == said, QStringLiteral("§2 what was there is left, and she can choose again"));
        field(1)->setText(QStringLiteral("blocker/x"));
        press("Begin");
        check(soon([&] { return !failed().isEmpty() && field(1)->isEnabled(); }), QStringLiteral("§2 a place that cannot be written is said"));
        press("Cancel");
    });
    check(keep->works().size() == 2 && ceremony() == nullptr && m->mosaic().has_value(), QStringLiteral("§2 no Folio, and the Mosaic is still open"));

    // ── §3 ────────────────────────────────────────────────────────────────────────────────────────────────────────────
    auto* panel = w->findChild<QFrame*>(QStringLiteral("storyPanel"));
    const auto told = [&] { return panel->isVisible() ? panel->findChild<QLabel*>(QStringLiteral("storyText"))->text() : QString(); };
    const auto start = [&](const QString& slug) {   // until the dialog has gone, and no longer
        during([&] {
            field(1)->setText(slug);
            press("Begin");
            check(soon([&] { return dialog() == nullptr || !dialog()->isVisible(); }), QStringLiteral("%1: the dialog goes at once (%2)").arg(slug, dialog() != nullptr ? failed() : QString()));
        });
        check(w->isMakingStory() && told() == QStringLiteral("Making “Lamplight”…") && panel->findChild<QProgressBar*>()->isVisible(), QStringLiteral("%1: a bar says it is being made (%2)").arg(slug, told()));
    };
    const auto idAt = [&](const QString& slug) {
        for (const auto& k : keep->works()) { if (k.lastPath == scratch + u'/' + slug + QStringLiteral(".inkwyn")) { return k.projectID; } }
        return QString();
    };
    const auto beginAs = [&](const QString& slug) {
        start(slug);
        check(soon([&] { return !w->isMakingStory() && !idAt(slug).isEmpty(); }, 20000), QStringLiteral("%1: made, and in the Keep (%2)").arg(slug, told()));
        return idAt(slug);
    };
    const QString begun = scratch + QStringLiteral("/lamplight.inkwyn"), id = beginAs(QStringLiteral("lamplight"));
    check(!id.isEmpty() && ceremony() != nullptr && w->destination() == LandingWindow::Destination::Trunk, QStringLiteral("§3 begun; the ceremony starts in the Trunk"));
    check(soon([&] { return w->destination() == LandingWindow::Destination::Keep; }) && ceremony() != nullptr, QStringLiteral("§3 it comes to the Keep"));
    check(soon([&] { return ceremony() == nullptr; }), QStringLiteral("§3 and ends by itself"));
    check(keep->work(id).lastPath == begun && keep->selectedID() == id && env.windows().isEmpty(), QStringLiteral("§3 in the Keep, chosen, and not opened"));
    const QVariantList scenes = b.openProject(begun, root).value(QStringLiteral("scenes")).toList();
    QStringList ids, words;
    for (const QVariant& v : scenes) { ids.append(v.toMap().value(QStringLiteral("sceneID")).toString()); }
    const auto texts = b.readSceneTexts(begun, ids);
    for (const QString& i : ids) { words.append(texts.value(i).trimmed()); }
    check(words == QStringList({lamp, cat, QString(), lamp, rain}), QStringLiteral("§3 her passages, in her order (%1)").arg(words.join(u'|')));
    if (ids.size() != 5) { return 1; }
    const auto chapter = [&](int i) { return scenes[i].toMap().value(QStringLiteral("chapterID")).toString(); };
    check(chapter(0) == chapter(2) && chapter(3) != chapter(2) && chapter(4) != chapter(3), QStringLiteral("§7 the Folio in its own chapter, and what follows it in another"));
    check(b.getSceneNotes(begun, ids[3]).value(QStringLiteral("origin")).toMap().value(QStringLiteral("eventID")).toString() == two.event, QStringLiteral("§7 begun from the Folio as it is now"));
    const QVariantMap notes = b.getSceneNotes(begun, ids[1]);
    check(notes.value(QStringLiteral("outline")).toString().contains(QStringLiteral("Whose cat?")) && notes.value(QStringLiteral("tags")).toStringList() == QStringList{QStringLiteral("night")}
              && notes.value(QStringLiteral("todo")).toList().value(0).toMap().value(QStringLiteral("text")).toString() == QStringLiteral("Name the cat"), QStringLiteral("§3 a connected note, its tags and its To Dos"));
    check(b.getSceneNotes(begun, ids[2]).value(QStringLiteral("outline")).toString().contains(QStringLiteral("She opens the door.")), QStringLiteral("§3 a note in the order is a scene to write"));
    const auto ties = [&](const QString& at, const QString& scene) { return b.listEdgesFor(at, scene).value(QStringLiteral("edges")).toList().size(); };
    check(ties(begun, ids[1]) == 1 && ties(begun, ids[4]) == 1 && ties(begun, ids[0]) == 0 && b.listWorlds(begun).value(QStringLiteral("worlds")).toList().size() == 1, QStringLiteral("§3 tied to the same character, in the same World"));
    check(notes.value(QStringLiteral("origin")).toMap().value(QStringLiteral("projectID")).toString() == one.id && !b.getSceneNotes(begun, ids[2]).contains(QStringLiteral("origin")), QStringLiteral("§3 where it came from"));

    // ── §4 ────────────────────────────────────────────────────────────────────────────────────────────────────────────
    w->setDestination(LandingWindow::Destination::Trunk);
    settle();
    check(QDir().rename(world, away), QStringLiteral("fixture: the World away"));
    QStringList lost;
    const QString again = beginAs(QStringLiteral("again"));
    check(told().contains(QStringLiteral("Not everything could be linked")), QStringLiteral("§4 it says that not all came (%1)").arg(told()));
    check(!again.isEmpty() && again != id && ceremony() != nullptr, QStringLiteral("§4 the same Mosaic begins another"));
    QTest::keyClick(w.get(), Qt::Key_Shift);
    check(ceremony() != nullptr, QStringLiteral("§4 Shift alone is not a key pressed"));
    QTest::keyClick(QApplication::focusWidget() != nullptr ? QApplication::focusWidget() : w.get(), Qt::Key_Return);
    check(ceremony() == nullptr && w->destination() == LandingWindow::Destination::Keep && soon([&] { return keep->selectedID() == again; }), QStringLiteral("§4 a key ends it at the Keep"));
    QTest::qWait(200);
    check(env.windows().isEmpty() && dialog() == nullptr, QStringLiteral("§4 and does nothing else"));
    QTimer::singleShot(0, w.get(), [&] {
        soon([&] { return QApplication::activeModalWidget() != nullptr; });
        if (auto* d = QApplication::activeModalWidget()) {
            if (const auto* l = d->findChild<QListWidget*>()) { for (int i = 0; i < l->count(); ++i) { lost.append(l->item(i)->text()); } }
            d->close();
        }
    });
    if (auto* p = button<QPushButton>(panel, QStringLiteral("What Was Not Linked…"))) { p->click(); }
    check(!lost.isEmpty() && lost.first().contains(QStringLiteral("its World is not available")), QStringLiteral("§4 what could not be linked is said (%1)").arg(lost.join(u'|')));
    if (auto* p = button<QToolButton>(panel, QStringLiteral("Dismiss"))) { p->click(); }
    check(told().isEmpty(), QStringLiteral("§4 dismissed"));
    check(QDir().rename(away, world), QStringLiteral("fixture: the World back"));
    keep->setPreference(QStringLiteral("reduceMotion"), true);
    w->setDestination(LandingWindow::Destination::Trunk);
    settle();
    const QString still = beginAs(QStringLiteral("still"));
    check(!still.isEmpty() && ceremony() == nullptr && w->destination() == LandingWindow::Destination::Keep && soon([&] { return keep->selectedID() == still && !keep->work(still).projectID.isEmpty(); }),
          QStringLiteral("§4 Reduce Motion: straight to the Keep"));

    // ── §7 ────────────────────────────────────────────────────────────────────────────────────────────────────────────
    w->setDestination(LandingWindow::Destination::Trunk);
    settle();
    const QString otherAway = scratch + QStringLiteral("/two-away");
    check(QDir().rename(other, otherAway), QStringLiteral("fixture: the Folio away"));
    during([&] {
        check(says().contains(QStringLiteral("“Quill” cannot be read now")) && !says().contains(QStringLiteral("Including")), QStringLiteral("§7 named (%1)").arg(says()));
        auto* p = button<QPushButton>(dialog(), QStringLiteral("Begin"));
        field(0)->setText(QStringLiteral("Other"));
        check(p != nullptr && !p->isEnabled(), QStringLiteral("§7 Begin is dimmed, whatever is typed"));
    });
    check(QDir().rename(otherAway, other), QStringLiteral("fixture: the Folio back"));
    during([&] {
        const auto* p = button<QPushButton>(dialog(), QStringLiteral("Begin"));
        check(p != nullptr && p->isEnabled(), QStringLiteral("§7 and lit when it is back"));
        check(QDir().rename(other, otherAway), QStringLiteral("fixture: away while the dialog is open"));
        field(1)->setText(QStringLiteral("gone"));
        press("Begin");
        soon([&] { return dialog() == nullptr || !dialog()->isVisible(); });
    });
    check(soon([&] { return !w->isMakingStory() && told().contains(QStringLiteral("could not be begun")) && told().contains(QStringLiteral("Quill")); }) && !QFileInfo::exists(scratch + QStringLiteral("/gone.inkwyn")),
          QStringLiteral("§7 refused, named, and nothing made (%1)").arg(told()));
    check(ceremony() == nullptr && begin->isEnabled(), QStringLiteral("§7 and she can begin again"));
    check(QDir().rename(otherAway, other), QStringLiteral("fixture: back"));

    // ── §5 ────────────────────────────────────────────────────────────────────────────────────────────────────────────
    const QVariantMap made = scenes[1].toMap();
    b.saveScene(id, begun, root, ids[1], made.value(QStringLiteral("metadataPath")).toString(), made.value(QStringLiteral("contentPath")).toString(), cat + QStringLiteral(" It slept."), 0, 0, 0);
    b.createScene(begun, root, id, made.value(QStringLiteral("chapterID")).toString(), ids[1]);
    SceneInspector inspector;
    inspector.resize(400, 700);
    inspector.setContext(&b, begun);
    inspector.setScene(ids[1]);
    auto* box = inspector.findChild<QWidget*>(QStringLiteral("sceneOrigin"));
    const auto line = [&] { QStringList out; for (const auto* l : box->findChildren<QLabel*>()) { if (!l->isHidden()) { out.append(l->text()); } } return out.join(u'|'); };
    check(soon([&] { return !box->isHidden(); }) && line().startsWith(QStringLiteral("Begun from|From Zephyr · Chapter 3")) && line().contains(QRegularExpression(QStringLiteral(", \\d+ \\S+ \\d{4}$"))),
          QStringLiteral("§5 said after an edit and a new scene after it (%1)").arg(line()));
    inspector.findChild<QTabWidget*>()->setCurrentIndex(1);   // Worldbuilding
    const auto shown = [&] { QStringList out; for (const auto* t : inspector.findChildren<QTreeWidget*>(QStringLiteral("objectRows"))) { for (int i = 0; i < t->topLevelItemCount(); ++i) { out.append(t->topLevelItem(i)->text(0)); } } return out.join(u'|'); };
    check(soon([&] { return shown().startsWith(QStringLiteral("Abel")); }), QStringLiteral("§5 its character is on its card, with nothing added by hand (%1)").arg(shown()));
    auto* look = button<QPushButton>(box, QStringLiteral("See It in the Spyglass"));
    check(look != nullptr, QStringLiteral("§5 See It in the Spyglass"));
    if (look != nullptr) { look->click(); }
    check(soon([&] { return Spyglass::find(one.id) != nullptr && !Spyglass::find(one.id)->page()->isLoading(); }) && Spyglass::find(one.id)->page()->failure().isEmpty() && Spyglass::find(one.id)->page()->eventID() == one.event,
          QStringLiteral("§5 the Spyglass, at that revision"));
    if (Spyglass::find(one.id) != nullptr) { Spyglass::find(one.id)->close(); }
    settle();
    check(soon([&] { return Spyglass::find(one.id) == nullptr; }) && QDir().rename(path, away), QStringLiteral("fixture: the work away"));
    if (look != nullptr) { look->click(); }
    check(soon([&] { return line().contains(QStringLiteral("Not available")); }) && !look->isVisibleTo(&inspector) && Spyglass::find(one.id) == nullptr && !QFileInfo::exists(path), QStringLiteral("§5 its work away: said (%1)").arg(line()));
    check(QDir().rename(away, path), QStringLiteral("fixture: the work back"));
    inspector.setScene(ids[2]);
    check(soon([&] { return box->isHidden(); }), QStringLiteral("§5 a scene written here says nothing"));
    b.closeProject(begun);

    // ── §6 ────────────────────────────────────────────────────────────────────────────────────────────────────────────
    settle();
    check(m->mosaic()->eventID == state, QStringLiteral("§6 nothing in the Mosaic changed"));
    const auto now = filesOf({path, other, world, root + QStringLiteral("/Trunk.inkwynworld")});
    for (auto it = now.cbegin(); it != now.cend(); ++it) { check(files.value(it.key()) == it.value(), QStringLiteral("§6 as it was: %1").arg(it.key())); }
    check(now.size() == files.size(), QStringLiteral("§6 no file more or fewer (%1, %2)").arg(files.size()).arg(now.size()));

    // ── §8 ────────────────────────────────────────────────────────────────────────────────────────────────────────────
    keep->setPreference(QStringLiteral("reduceMotion"), false);
    w->setDestination(LandingWindow::Destination::Trunk);
    settle();
    const QString chosen = keep->selectedID();
    start(QStringLiteral("meanwhile"));
    check(!begin->isEnabled() && begin->accessibleDescription() == QStringLiteral("Another story is being made") && !inMenu().first, QStringLiteral("§8 one at a time, and says why (%1)").arg(begin->accessibleDescription()));
    m->rename(QStringLiteral("Lamplight II"));   // she goes on with the Mosaic
    check(soon([&] { return !w->isMakingStory(); }, 20000) && told() == QStringLiteral("“Lamplight” has begun. It is in the Keep."), QStringLiteral("§8 she is told (%1)").arg(told()));
    settle();
    check(m->mosaic()->name == QStringLiteral("Lamplight II") && ceremony() == nullptr && w->destination() == LandingWindow::Destination::Trunk && keep->selectedID() == chosen, QStringLiteral("§8 and left where she is"));
    check(begin->isEnabled() && !panel->findChild<QProgressBar*>()->isVisible() && soon([&] { return !idAt(QStringLiteral("meanwhile")).isEmpty(); }), QStringLiteral("§8 it can be begun from again"));
    s->select({pCat});
    const QSize wide = w->size();
    for (const int width : {1600, 1100, 820, 600}) {   // SP-313 Q7: at the foot, left; higher only where it would touch what stands there
        w->resize(width, 800);
        QTest::qWait(30);
        const QRect at = panel->geometry();
        bool clear = true;
        for (const QRect& r : w->trunkPage()->atFoot()) { clear = clear && !at.intersects(r); }
        check(clear && panel->parentWidget()->rect().contains(at) && (width < 1600 || at.bottom() > panel->parentWidget()->height() - 20), QStringLiteral("§8 the story's panel touches nothing at %1 (%2)").arg(width).arg(at.bottom()));
    }
    w->resize(wide);
    if (auto* p = button<QPushButton>(panel, QStringLiteral("Show in the Keep"))) { p->click(); }
    check(told().isEmpty() && ceremony() == nullptr && w->destination() == LandingWindow::Destination::Keep && soon([&] { return keep->selectedID() == idAt(QStringLiteral("meanwhile")); }), QStringLiteral("§8 Show in the Keep"));
    w->setDestination(LandingWindow::Destination::Trunk);
    settle();
    m->undo();
    settle();
    check(m->mosaic()->name == QStringLiteral("Lamplight"), QStringLiteral("fixture: the name back"));
    // Quitting waits: the story is whole and in the Keep first.
    w->setDestination(LandingWindow::Destination::Trunk);
    settle();
    start(QStringLiteral("quitting"));
    bool there = false;
    w->whenStoryMade([&] { there = !idAt(QStringLiteral("quitting")).isEmpty() && QFileInfo::exists(scratch + QStringLiteral("/quitting.inkwyn/project.json")); });
    check(!there && soon([&] { return there; }, 20000), QStringLiteral("§8 quitting waits until the Keep has it"));
    if (auto* c = ceremony()) { QTest::mouseClick(c, Qt::LeftButton); }

    check(errors.isEmpty(), QStringLiteral("no error was said (%1)").arg(errors.join(u'|')));
    env.setLandingWindow(nullptr);
    w.reset();

    if (failures == 0) { std::printf("begin-ok\n"); }
    return failures == 0 ? 0 : 1;
}
