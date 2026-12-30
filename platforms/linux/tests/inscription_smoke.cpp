// inscription_smoke — EP-070 S8 (SP-313, T-0974–T-0976): each place's invitation, cut into its Ground, offscreen.
//
//   §1 the button itself: mouse, Space, Return, the pointer, AT-SPI; disabled, and why; four scripts; two lines; high contrast
//   §2 the Keep, Hall, Arcade, Trunk and a Mosaic, four window sizes, light and dark: whole, in the page, and each opens what it did
//   §3 nothing trapped behind it: the Hall's last row and the Arcade's last arch scroll clear, by the bar and by the keyboard
//   §4 one tab's Ground gives way to another's in 0.3 s; at once under Reduce Motion; nothing drawn while hidden
//   §5 LT10's three calls: trunk_note_cut, trunk_cuts, mosaic_begin_progress
// ⚠️ NOT covered (live pass only): a real pointer and screen, Orca, how it looks. With a second argument, pictures go there.
//
//   argv[1] = scratch dir. $XDG_DATA_HOME drives appSupportRoot; offscreen (set by the script).

#include "AppEnvironment.hpp"
#include "AppSupport.hpp"
#include "ArcadeSurface.hpp"
#include "HallSurface.hpp"
#include "Inscription.hpp"
#include "KeepModel.hpp"
#include "KeepShelf.hpp"
#include "KeepSettings.hpp"
#include "LandingWindow.hpp"
#include "ManuscriptTypography.hpp"
#include "MosaicSurface.hpp"
#include "ScriviBridge.hpp"
#include "TrunkPage.hpp"

#include <QAccessible>
#include <QApplication>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QListWidget>
#include <QMenu>
#include <QScrollBar>
#include <QTest>
#include <QTimer>
#include <QToolButton>

#include <algorithm>
#include <cstdio>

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

QImage shot(QWidget* w) { return w->grab().toImage(); }

// The words' own drawing on plain ground, to compare one state with another.
QImage face(const Inscription::Face& f)
{
    QImage img((Inscription::sizeOf(f) + QSizeF(40, 40)).toSize(), QImage::Format_ARGB32_Premultiplied);
    img.fill(f.ground);
    QPainter g(&img);
    Inscription::draw(g, f, QPointF(img.width() / 2.0, img.height() / 2.0));
    return img;
}

// What modal window `press` opens; it is closed again.
QString opens(const std::function<void()>& press)
{
    QString seen;
    QTimer t;
    t.setInterval(50);
    QObject::connect(&t, &QTimer::timeout, [&] {
        if (QWidget* m = QApplication::activeModalWidget()) {
            if (seen.isEmpty()) { seen = QString::fromLatin1(m->metaObject()->className()); }
            if (auto* d = qobject_cast<QDialog*>(m)) { d->reject(); } else { m->close(); }
        }
    });
    t.start();
    press();
    (void)soon([&] { return !seen.isEmpty() && QApplication::activeModalWidget() == nullptr; }, 3000);
    return seen;
}

void dress(bool dark)
{
    QPalette p;
    const QColor paper = dark ? QColor(0x24, 0x24, 0x24) : QColor(0xfa, 0xfa, 0xfa), ink = dark ? QColor(0xee, 0xee, 0xee) : QColor(0x22, 0x22, 0x22);
    for (const auto r : {QPalette::Window, QPalette::Base, QPalette::Button}) { p.setColor(r, paper); }
    for (const auto r : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText}) { p.setColor(r, ink); }
    QApplication::setPalette(p);
}

}   // namespace

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
    QApplication::setOrganizationName(QStringLiteral("CaposoftInscriptionSmoke"));
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    if (argc < 2) { std::fprintf(stderr, "usage: inscription_smoke <scratchDir> [picturesDir]\n"); return 2; }
    BundledFonts::registerAll();
    const QString scratch = QString::fromUtf8(argv[1]), root = scrivi::linux_app::appSupportRoot();
    const QString shots = argc > 2 ? QString::fromUtf8(argv[2]) : QString();
    for (const QString& d : {scratch, root, shots}) { if (!d.isEmpty()) { QDir().mkpath(d); } }
    dress(false);

    // ── §1 the button itself ──────────────────────────────────────────────────────────────────────────────────────────
    {
        QWidget page;
        page.resize(900, 400);
        Inscription i(QStringLiteral("Begin a Story"), Inscription::Place::Keep, &page);
        i.stand(page.rect());
        page.show();
        page.activateWindow();
        (void)QTest::qWaitForWindowActive(&page);
        int pressed = 0;
        QObject::connect(&i, &Inscription::clicked, [&] { ++pressed; });
        QTest::mouseClick(&i, Qt::LeftButton);
        i.setFocus();
        QTest::keyClick(&i, Qt::Key_Space);
        QTest::keyClick(&i, Qt::Key_Return);
        check(pressed == 3, QStringLiteral("§1 the mouse, Space and Return each work it (%1)").arg(pressed));
        check(i.focusPolicy() == Qt::StrongFocus, QStringLiteral("§1 Tab reaches it"));
        const QImage ringed = shot(&page);
        i.clearFocus();
        const QImage plain = shot(&page);
        check(ringed != plain, QStringLiteral("§1 the keyboard's ring shows"));
        QTest::mousePress(&i, Qt::LeftButton);
        check(shot(&page) != plain, QStringLiteral("§1 it sinks when pressed"));
        QTest::mouseRelease(&i, Qt::LeftButton);
        QAccessibleInterface* a = QAccessible::queryAccessibleInterface(&i);
        check(a != nullptr && a->role() == QAccessible::Button && a->text(QAccessible::Name) == QStringLiteral("Begin a Story") && a->actionInterface() != nullptr,
              QStringLiteral("§1 AT-SPI: a button of that name, with an action"));
        if (a != nullptr && a->actionInterface() != nullptr) { a->actionInterface()->doAction(QAccessibleActionInterface::pressAction()); }
        check(soon([&] { return pressed == 5; }, 1000), QStringLiteral("§1 AT-SPI works it (%1)").arg(pressed));
        const int above = i.words().top();
        i.setReason(QStringLiteral("Put something in the order first"));
        check(!i.isEnabled() && i.accessibleDescription() == QStringLiteral("Put something in the order first") && i.words().top() < above && page.rect().contains(i.words()),
              QStringLiteral("§1 disabled, it says why, below itself"));
        QTest::mouseClick(&i, Qt::LeftButton);
        check(pressed == 5 && shot(&page) != plain, QStringLiteral("§1 and does nothing"));
        i.setReason({});
        check(i.isEnabled() && i.words().top() == above, QStringLiteral("§1 awake again, where it was"));
        // Narrower: the line-work gives way, then the size, then two lines; always whole.
        for (const int w : {900, 560, 440, 330, 240}) {
            page.resize(w, 400);
            i.stand(page.rect());
            check(i.words().width() <= w && page.rect().contains(i.words()), QStringLiteral("§1 whole at %1 px (%2)").arg(w).arg(i.words().width()));
            check(400 - i.words().top() <= Inscription::footRoom(), QStringLiteral("§1 within the room a surface leaves it at %1 px").arg(w));
        }
    }
    for (const char* words : {"Begin a Story", "Начать историю", "物語を始める", "ابدأ قصة"}) {
        const QString w = QString::fromUtf8(words);
        const auto c = Lettering::carve(w, 50);
        check(c.path.elementCount() > 20 && c.size.width() > 60 && c.size.height() > 20, QStringLiteral("§1 %1 is cut (%2 × %3)").arg(w).arg(c.size.width()).arg(c.size.height()));
        bool straight = true;
        for (int k = 0; k < c.path.elementCount(); ++k) { straight = straight && !c.path.elementAt(k).isCurveTo(); }
        check(straight, QStringLiteral("§1 %1: in straight strokes").arg(w));
    }
    check(Lettering::lines(QStringLiteral("Begin a Story")) == QStringList{QStringLiteral("Begin a"), QStringLiteral("Story")} && Lettering::lines(QString::fromUtf8("物語を始める")).size() == 1,
          QStringLiteral("§1 two lines break at a space, or not at all"));
    {
        Inscription::Face f{{QStringLiteral("Build a Mosaic")}, Inscription::Place::Trunk, 50, 70};
        f.ground = QColor(0xe0, 0xda, 0xd2);
        const QImage plain = face(f);
        for (bool Inscription::Face::* state : {&Inscription::Face::lit, &Inscription::Face::pressed, &Inscription::Face::strong, &Inscription::Face::dark}) {
            Inscription::Face g = f;
            g.*state = true;
            check(face(g) != plain, QStringLiteral("§1 each state looks its own"));
        }
    }

    // ── A Keep of one work, one resting; a full Hall and Arcade ─────────────────────────────────────────────────────────
    ScriviBridge b;
    b.bootstrap(QStringLiteral("Inscription Tester"), root);
    QStringList ids, paths;
    for (const char* name : {"Zephyr", "Lamplight"}) {
        const QString path = scratch + u'/' + QString::fromLatin1(name).toLower() + QStringLiteral(".inkwyn");
        ids << b.createProject(path, root, QString::fromLatin1(name), QString::fromLatin1(name).toLower()).value(QStringLiteral("projectID")).toString();
        b.closeProject(path);
        paths << path;
    }
    for (int i = 0; i < 24; ++i) {
        QFile f(scratch + QStringLiteral("/work%1.md").arg(i));
        check(f.open(QIODevice::WriteOnly), QStringLiteral("fixture"));
        f.write(QStringLiteral("# The Work Numbered %1\n\nIt stood in the marsh all morning.\n").arg(i).toUtf8());
        f.close();
        const QVariantMap titled{{QStringLiteral("title"), QStringLiteral("The Work Numbered %1").arg(i)}};
        (void)b.bibliographyAdmit(root, f.fileName(), titled);
        (void)b.arcadeAdmit(root, f.fileName(), titled);
    }
    AppEnvironment env(root);
    LandingWindow w(&env, scratch);
    env.setLandingWindow(&w);
    KeepModel* keep = w.keep();
    HallSurface* hall = w.hall();
    ArcadeSurface* arcade = w.arcade();
    TrunkPage* trunk = w.trunkPage();
    MosaicModel* m = trunk->mosaics();
    hall->askFolder = [&] { hall->chooseFolder(QString()); };
    w.resize(1100, 720);
    w.show();
    w.activateWindow();
    (void)QTest::qWaitForWindowExposed(&w);
    for (int i = 0; i < 2; ++i) { keep->admit(ids[i], paths[i]); }
    check(soon([&] { return std::ranges::all_of(ids, [&](const QString& id) { return keep->card(id).state == KeepModel::CardState::Ready && keep->art(id); }); }), QStringLiteral("the works in the Keep"));
    keep->setAside(ids[1]);
    QTest::keyClick(&w, Qt::Key_Shift);   // ends the Awakening

    using D = LandingWindow::Destination;
    struct Where { const char* name; const char* words; D place; bool mosaic; };
    const Where places[] = {{"keep", "Begin a Story", D::Keep, false}, {"hall", "Tell a Story", D::Hall, false}, {"arcade", "Add a Story", D::Arcade, false},
                            {"trunk", "Build a Mosaic", D::Trunk, false}, {"mosaic", "Begin a Story", D::Trunk, true}};
    const auto settle = [&] { return soon([&] { return m->settled(); }); };
    w.setDestination(D::Trunk);
    check(soon([&] { return w.trunk()->isLoaded() && w.trunk()->settled(); }) && settle(), QStringLiteral("the Trunk is read"));
    const auto go = [&](const Where& p) {
        w.setDestination(p.place);
        if (p.place == D::Hall) { (void)soon([&] { return hall->isLoaded() && hall->grid()->count() >= 24 && hall->grid()->isVisible(); }); }
        if (p.place == D::Arcade) { (void)soon([&] { return arcade->isLoaded() && arcade->arches().size() == 24; }); }
        if (p.place != D::Trunk) { return; }
        if (p.mosaic && !m->mosaic()) { if (m->all().isEmpty()) { m->create(); } else { m->open(m->all().first().id); } }
        if (!p.mosaic && m->mosaic()) { m->close(); }
        (void)settle();
        (void)soon([&] { return bool(m->mosaic()) == p.mosaic; });
    };
    const auto shown = [&] {
        QList<Inscription*> out;
        for (Inscription* i : w.findChildren<Inscription*>()) { if (i->isVisible()) { out.append(i); } }
        return out;
    };

    // ── §1a the destination menu: every command of every place, as on every platform (SP-314 live pass, I-0454) ─────────
    {
        QFile f(QStringLiteral(SCRIVI_FIXTURES "/destination_menus.txt"));
        check(f.open(QIODevice::ReadOnly), QStringLiteral("§1a the list is there"));
        QMap<QString, QStringList> wanted;
        QString place;
        for (const QString& line : QString::fromUtf8(f.readAll()).split(u'\n', Qt::SkipEmptyParts)) {
            if (line.startsWith(u'#')) { continue; }
            if (line.startsWith(u'[')) { place = line.mid(1, line.size() - 2).toLower(); } else { wanted[place].append(line); }
        }
        check(wanted.size() == 5, QStringLiteral("§1a five places"));
        QMenu* menu = w.findChild<QToolButton*>()->menu();
        for (const Where& p : places) {
            go(p);
            emit menu->aboutToShow();
            const QStringList want = wanted.value(QLatin1String(p.name));
            QStringList got;
            for (QAction* a : menu->actions()) {
                if (a->isSeparator()) { continue; }
                got.append(a->text());
                const qsizetype at = want.indexOf(a->text());   // a submenu whose items the list names
                if (a->menu() == nullptr || at < 0 || !want.value(at + 1).startsWith(u' ')) { continue; }
                for (QAction* s : a->menu()->actions()) { if (!s->isSeparator()) { got.append(QStringLiteral("  ") + s->text()); } }
            }
            got = got.mid(4, got.size() - 5);   // the four destinations before, Inkwyn Settings… after
            check(got.size() == want.size(), QStringLiteral("§1a %1: as many as the list's %2: %3").arg(QLatin1String(p.name)).arg(want.size()).arg(got.join(u',')));
            for (qsizetype i = 0; i < std::min(got.size(), want.size()); ++i) {
                const QString indent = want[i].startsWith(u' ') ? QStringLiteral("  ") : QString();
                const QStringList names = want[i].mid(indent.size()).split(u'|');
                check(std::ranges::any_of(names, [&](const QString& n) {
                          return n.endsWith(u'*') ? got[i].startsWith(indent + n.chopped(1)) : got[i] == indent + n;
                      }), QStringLiteral("§1a %1: %2, where the list has %3").arg(QLatin1String(p.name), got[i], want[i]));
            }
        }
    }

    // ── §2 every place ──────────────────────────────────────────────────────────────────────────────────────────────────
    for (const bool dark : {false, true}) {
        dress(dark);
        for (const QSize size : {QSize(1600, 1000), QSize(1100, 720), QSize(820, 560), QSize(520, 480)}) {
            w.resize(size);
            for (const Where& p : places) {
                go(p);
                QTest::qWait(p.place == D::Arcade && size.width() == 1600 ? 700 : 60);
                const QString at = QStringLiteral("§2 %1 %2×%3 %4").arg(QLatin1String(p.name)).arg(size.width()).arg(size.height()).arg(dark ? QStringLiteral("dark") : QStringLiteral("light"));
                const auto is = shown();
                check(is.size() == 1 && is.first()->text() == QLatin1String(p.words) && is.first()->accessibleName() == is.first()->text(), at + QStringLiteral(": its words, and no others"));
                if (is.isEmpty()) { continue; }
                QWidget* page = is.first()->parentWidget();
                check(page->rect().adjusted(0, 0, 0, 12).contains(is.first()->words()), at + QStringLiteral(": whole"));   // the Arcade's earth may be lower than its frame, not its letters
                check(is.first()->isEnabled() == !p.mosaic, at + QStringLiteral(": an empty Mosaic cannot begin one"));
                if (p.place == D::Keep) { check(!is.first()->words().intersects(w.findChild<KeepShelf*>()->geometry()), at + QStringLiteral(": beside the Shelf")); }
                if (p.place == D::Arcade) {
                    const double earth = page->height() * arcade->horizon(), middle = is.first()->words().center().y();
                    check(middle > earth && middle < page->height(), at + QStringLiteral(": on the earth (%1, from %2)").arg(middle).arg(earth));
                }
                if (!shots.isEmpty()) { shot(&w).save(QStringLiteral("%1/%2-%3-%4.png").arg(shots, QLatin1String(p.name)).arg(size.width()).arg(dark ? QStringLiteral("dark") : QStringLiteral("light"))); }
            }
        }
    }
    dress(false);
    go(places[0]);
    keep->setShelfSide(QStringLiteral("left"));
    QTest::qWait(50);
    check(!shown().value(0)->words().intersects(w.findChild<KeepShelf*>()->geometry()), QStringLiteral("§2 beside the Shelf on the left too"));
    keep->setShelfSide(QStringLiteral("right"));
    w.resize(1100, 720);
    for (int i = 0; i < 3; ++i) {
        go(places[i]);
        const auto is = shown();
        const QString got = is.isEmpty() ? QString() : opens([&] { QTest::mouseClick(is.first(), Qt::LeftButton); });
        const QStringList wanted{QStringLiteral("BeginStoryDialog"), QString(), QString()};
        check(!got.isEmpty() && (wanted[i].isEmpty() || got == wanted[i]), QStringLiteral("§2 %1 opens what its button did (%2)").arg(QLatin1String(places[i].name), got));
    }

    // ── §3 nothing trapped behind the words ────────────────────────────────────────────────────────────────────────────
    go(places[1]);
    QTest::qWait(100);
    {
        QListWidget* grid = hall->grid();
        const Inscription* tell = shown().value(0);
        const int words = tell != nullptr ? grid->viewport()->mapFrom(tell->parentWidget(), tell->words().topLeft()).y() : 0;
        check(grid->viewport()->height() >= words + 60, QStringLiteral("§3 the Hall's Ground lies under its words"));
        grid->verticalScrollBar()->setValue(grid->verticalScrollBar()->maximum());
        int lowest = 0;
        for (int i = 0; i < grid->count(); ++i) { lowest = std::max(lowest, grid->visualItemRect(grid->item(i)).bottom()); }
        check(grid->verticalScrollBar()->maximum() > 0 && lowest < words + 6, QStringLiteral("§3 the Hall's last row scrolls clear (%1, words %2)").arg(lowest).arg(words));
        grid->verticalScrollBar()->setValue(0);
        grid->setFocus();
        grid->setCurrentRow(0);
        QTest::keyClick(grid, Qt::Key_End);
        QTest::qWait(50);
        const QRect r = grid->visualItemRect(grid->currentItem());
        check(grid->currentRow() > 0 && r.bottom() < words + 6 && r.top() >= 0, QStringLiteral("§3 the keyboard's cover is never behind the words (%1–%2, words %3)").arg(r.top()).arg(r.bottom()).arg(words));
        // One row: the room alone must not make the bar come and go.
        const int bar = grid->verticalScrollBar()->maximum();
        QTest::qWait(200);
        check(grid->verticalScrollBar()->maximum() == bar, QStringLiteral("§3 the Hall's scroll bar rests"));
    }
    go(places[2]);
    {
        auto* bar = arcade->findChild<QScrollBar*>();
        const Inscription* add = shown().value(0);
        bar->setValue(bar->maximum());
        double lowest = 0;
        for (const auto& a : arcade->arches()) { lowest = std::max(lowest, arcade->rectOf({a.id, a.members.value(0)}).bottom()); }
        check(bar->maximum() > 0 && add != nullptr && lowest > 0 && lowest < add->words().top(), QStringLiteral("§3 the Arcade's last arch scrolls clear (%1)").arg(lowest));
    }

    // ── §4 from one tab's Ground to another's ──────────────────────────────────────────────────────────────────────────
    go(places[3]);
    TrunkGroundLayer *one = w.trunk()->groundLayer(), *other = trunk->surface()->ground();
    QTest::qWait(400);
    check(!one->isFading(), QStringLiteral("§4 at rest"));
    keep->setPreference(QString::fromLatin1(KeepSettings::kTrunkRest), true);
    int ones = one->fades(), others = other->fades();   // counted, not watched for: a pause of 0.3 s hides a whole fade
    m->open(m->all().first().id);
    check(soon([&] { return other->fades() > others; }, 3000), QStringLiteral("§4 the Mosaic's comes over the Trunk's"));
    check(soon([&] { return !other->isFading(); }, 1500), QStringLiteral("§4 and is there in a moment"));
    others = other->fades();
    m->create();
    check(soon([&] { return other->fades() > others; }, 5000) && soon([&] { return !other->isFading(); }, 1500) && settle(), QStringLiteral("§4 from one Mosaic to another"));
    m->close();
    check(soon([&] { return one->fades() > ones; }, 3000) && soon([&] { return !one->isFading(); }, 1500), QStringLiteral("§4 and back"));
    keep->setPreference(QStringLiteral("reduceMotion"), true);
    others = other->fades();
    m->open(m->all().first().id);
    bool faded = false;
    (void)soon([&] { faded = faded || other->fades() > others || other->isRunning(); return false; }, 400);
    check(m->mosaic() && trunk->surface()->isVisible() && !faded, QStringLiteral("§4 at once under Reduce Motion, and nothing moves"));
    keep->setPreference(QStringLiteral("reduceMotion"), {});
    keep->setPreference(QString::fromLatin1(KeepSettings::kTrunkRest), {});
    w.hide();
    QTest::qWait(100);
    check(!one->isRunning() && !other->isRunning(), QStringLiteral("§4 hidden, nothing is drawn"));

    // ── §5 the calls only the app's own code reached ────────────────────────────────────────────────────────────────────
    const QString entry = b.trunkAdmit(root, {{"mode", "setAside"}, {"projectID", ids[0]}, {"workTitle", "Zephyr"}, {"eventID", "evt_a"}, {"sceneID", "scene_a"},
                                              {"offsetUtf8", 0}, {"length", 5}, {"text", "words"}}).value(QStringLiteral("entry")).toMap().value(QStringLiteral("entryID")).toString();
    const auto cuts = [&](const QString& path) { return b.trunkCuts(root, ids[0], path).value(QStringLiteral("cuts")).toList(); };
    check(!entry.isEmpty() && cuts(paths[0]).isEmpty(), QStringLiteral("§5 no cut noted yet"));
    (void)b.trunkNoteCut(root, entry, {{"beforeEventID", "evt_a"}, {"cutEventID", "evt_b"}, {"projectRoot", paths[0]}});
    const QVariantMap cut = cuts(paths[0]).value(0).toMap();
    check(!b.lastCallFailed() && cut.value(QStringLiteral("entryID")).toString() == entry && cut.value(QStringLiteral("cutEventID")).toString() == QStringLiteral("evt_b")
              && cut.value(QStringLiteral("inTrunk")).toBool() && cuts(paths[1]).isEmpty(), QStringLiteral("§5 the cut is noted, and found where the work is"));
    const QVariantMap none = b.mosaicBeginProgress(scratch + QStringLiteral("/nowhere.inkwyn"));
    check(!b.lastCallFailed() && !none.contains(QStringLiteral("fraction")), QStringLiteral("§5 nothing is being begun there"));

    if (failures > 0) { std::printf("%d failure(s)\n", failures); return 1; }
    std::printf("inscription-ok\n");
    return 0;
}
