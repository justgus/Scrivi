// keep_smoke — EP-066 S1 (SP-254, T-0742–T-0745): the Keep window on Linux, offscreen, through the real LandingWindow.
//
//   §1 the first launch admits the recents (the unreadable one too, dimmed) and then no recents list exists (Q4)
//   §2 a Folio per work from its summary and construction; each named to AT-SPI (L3, L13)
//   §3 the four destinations (L1)
//   §4 what admits: Add a Work admits, opening an existing work does not, admitting twice moves nothing,
//      cancelling Begin a Story changes nothing (L2, Q3)
//   §5 form and the bar: notches 2/1/0, the bar, the suggestion (L4)
//   §6 a placeholder takes its real ID once its project can be read (Q4)
//
//   argv[1] = scratch dir. $XDG_DATA_HOME drives appSupportRoot; offscreen (set by the script).

#include "AppEnvironment.hpp"
#include "AppSupport.hpp"
#include "KeepModel.hpp"
#include "KeepSurface.hpp"
#include "LandingWindow.hpp"
#include "ScriviBridge.hpp"

#include <QAccessible>
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStackedWidget>
#include <QTest>
#include <QTimer>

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

QByteArray readAll(const QString& path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

KeepModel::Work workFor(KeepModel* keep, const QString& id)
{
    for (const KeepModel::Work& w : keep->surfaceWorks()) {
        if (w.projectID == id) { return w; }
    }
    return {};
}

// The Keep's refreshes are off the UI thread: wait until every card is read and no growth is still showing.
bool settled(KeepModel* keep, int works)
{
    return QTest::qWaitFor([&] {
        if (keep->surfaceWorks().size() != works) { return false; }
        for (const KeepModel::Work& w : keep->surfaceWorks()) {
            if (keep->card(w.projectID).state == KeepModel::CardState::Loading) { return false; }
        }
        return true;
    }, 15000);
}

} // namespace

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    if (argc < 2) {
        std::fprintf(stderr, "usage: keep_smoke <scratchDir>\n");
        return 2;
    }
    const QString scratch = QString::fromUtf8(argv[1]);
    QDir().mkpath(scratch);
    const QString appSupport = scrivi::linux_app::appSupportRoot();
    QDir().mkpath(appSupport);
    ScriviBridge bridge;
    bridge.bootstrap(QStringLiteral("Keep Tester"), appSupport);

    const QString first = scratch + QStringLiteral("/first.inkwyn");
    const QString firstID = bridge.createProject(first, appSupport, QStringLiteral("The First Work"), QStringLiteral("first"))
                                .value(QStringLiteral("projectID")).toString();
    const QString away = scratch + QStringLiteral("/away.inkwyn");   // on a drive that is not here
    QFile recents(QDir(appSupport).filePath(QStringLiteral("recents.json")));
    recents.open(QIODevice::WriteOnly);
    recents.write(QJsonDocument(QJsonArray{QJsonObject{{"path", first}, {"title", "The First Work"}},
                                           QJsonObject{{"path", away}, {"title", "Away"}}}).toJson());
    recents.close();

    // ── §1 the first launch ────────────────────────────────────────────────────────────────────────────────────────────
    AppEnvironment env(appSupport);
    LandingWindow keepWindow(&env, scratch);
    env.setLandingWindow(&keepWindow);
    keepWindow.show();
    KeepModel* keep = keepWindow.keep();
    check(settled(keep, 2), QStringLiteral("§1 both recents admitted (%1 works)").arg(keep->surfaceWorks().size()));
    check(QFile::exists(QDir(appSupport).filePath(QStringLiteral("keep.json"))), QStringLiteral("§1 keep.json written"));
    check(!QFile::exists(recents.fileName()), QStringLiteral("§1 recents.json gone: no recents list remains"));
    const QString placeholder = KeepModel::kPlaceholderPrefix + away;
    check(keep->card(firstID).state == KeepModel::CardState::Ready, QStringLiteral("§1 the readable work is ready"));
    check(keep->card(placeholder).state == KeepModel::CardState::Unavailable && !keep->card(placeholder).reason.isEmpty(),
          QStringLiteral("§1 the unreadable one is admitted, unavailable, with a reason"));

    // ── §2 the Folio and AT-SPI ────────────────────────────────────────────────────────────────────────────────────────
    check(keep->card(firstID).summary.value(QStringLiteral("title")).toString() == QStringLiteral("The First Work"),
          QStringLiteral("§2 the card carries the summary's title"));
    check(keep->folio(firstID).value(QStringLiteral("primary")).toMap().value(QStringLiteral("envelopeHeight")).toInt()
              == KeepModel::kNascentHeight,
          QStringLiteral("§2 a work with no words: the nascent 3:2 envelope"));
    auto* surface = keepWindow.findChild<KeepSurface*>();
    QAccessibleInterface* a = QAccessible::queryAccessibleInterface(surface);
    check(a != nullptr && a->childCount() == 2, QStringLiteral("§2 two Folios to AT-SPI"));
    bool named = false;
    for (int i = 0; a != nullptr && i < a->childCount(); ++i) {
        named = named || a->child(i)->text(QAccessible::Name) == QStringLiteral("The First Work");
    }
    check(named, QStringLiteral("§2 a Folio is named by its title"));
    keep->select(firstID);
    check(keep->selectedID() == firstID, QStringLiteral("§2 select"));

    // ── §3 destinations ───────────────────────────────────────────────────────────────────────────────────────────────
    auto* stack = keepWindow.findChild<QStackedWidget*>();
    keepWindow.setDestination(LandingWindow::Destination::Hall);
    check(stack->currentIndex() == 1, QStringLiteral("§3 the Hall shows its placeholder"));
    keepWindow.setDestination(LandingWindow::Destination::Keep);
    check(stack->currentIndex() == 0, QStringLiteral("§3 back to the Keep"));

    // ── §4 what admits ────────────────────────────────────────────────────────────────────────────────────────────────
    const QString keepPath = QDir(appSupport).filePath(QStringLiteral("keep.json"));
    const QString second = scratch + QStringLiteral("/second.inkwyn");
    const QString secondID = bridge.createProject(second, appSupport, QStringLiteral("Second"), QStringLiteral("second"))
                                 .value(QStringLiteral("projectID")).toString();
    QByteArray before = readAll(keepPath);
    keepWindow.openPath(second, false);   // File ▸ Open: opens, never admits (Q3)
    QTest::qWait(1500);
    check(readAll(keepPath) == before, QStringLiteral("§4 opening an existing work does not admit it"));
    keepWindow.openPath(second, true);   // Add a Work ▸ Inkwyn Project…
    check(settled(keep, 3), QStringLiteral("§4 Add a Work admits"));
    const KeepModel::Work admitted = workFor(keep, secondID);
    check(admitted.x > 300 && admitted.x < 1100 && admitted.y > 200 && admitted.y < 700,
          QStringLiteral("§4 the newcomer goes near the centre (%1, %2)").arg(admitted.x).arg(admitted.y));
    before = readAll(keepPath);
    keep->admit(secondID, second);
    QTest::qWait(500);
    check(readAll(keepPath) == before, QStringLiteral("§4 admitting it again moves nothing"));
    QTimer::singleShot(200, [] { if (QWidget* m = QApplication::activeModalWidget()) { m->close(); } });
    keepWindow.beginStory();
    QTest::qWait(300);
    check(readAll(keepPath) == before, QStringLiteral("§4 cancelling Begin a Story changes nothing"));

    // ── §5 form and the bar ───────────────────────────────────────────────────────────────────────────────────────────
    const auto notches = [&] {
        return keep->folio(secondID).value(QStringLiteral("primary")).toMap().value(QStringLiteral("notches")).toList().size();
    };
    const auto formIs = [&](const QString& f) {
        return QTest::qWaitFor([&] {
            return keep->card(secondID).summary.value(QStringLiteral("form")).toString() == f
                && keep->folio(secondID).value(QStringLiteral("form")).toString() == f;
        }, 15000);
    };
    keep->setLiterary(secondID, {{QStringLiteral("form"), QStringLiteral("shortStory")}});
    check(formIs(QStringLiteral("shortStory")) && notches() == 2, QStringLiteral("§5 a short story: two notches"));
    keep->setLiterary(secondID, {{QStringLiteral("form"), QStringLiteral("novella")}});
    check(formIs(QStringLiteral("novella")) && notches() == 1, QStringLiteral("§5 a novella: one"));
    keep->setLiterary(secondID, {{QStringLiteral("form"), QStringLiteral("novel")}});
    check(formIs(QStringLiteral("novel")) && notches() == 0, QStringLiteral("§5 a novel: none"));
    keep->setLiterary(secondID, {{QStringLiteral("bar"), 1234}});
    check(QTest::qWaitFor([&] { return keep->card(secondID).summary.value(QStringLiteral("bar")).toInt() == 1234; }, 15000),
          QStringLiteral("§5 Change the Bar…"));

    // ── §5b growth (L5): words written while the Keep was away grow the Folio; past the bar, another volume ─────────────
    {
        const QVariantMap opened = bridge.openProject(second, appSupport);
        const QVariantMap scene = opened.value(QStringLiteral("scenes")).toList().value(0).toMap();
        QStringList body;
        for (int i = 0; i < 3000; ++i) { body << QStringLiteral("word"); }
        bridge.saveScene(secondID, second, appSupport, scene.value(QStringLiteral("sceneID")).toString(),
                         scene.value(QStringLiteral("metadataPath")).toString(),
                         scene.value(QStringLiteral("contentPath")).toString(), body.join(QLatin1Char(' ')), 0, 0, 0);
        bridge.closeProject(second);
    }
    keep->load();
    check(QTest::qWaitFor([&] {
              const QVariantMap f = keep->folio(secondID);
              return f.value(QStringLiteral("wordCount")).toInt() == 3000 && f.value(QStringLiteral("volumeCount")).toInt() >= 2;
          }, 15000),
          QStringLiteral("§5b 3,000 words past a 1,234 bar: grown, with further volumes (%1 words, %2 volumes)")
              .arg(keep->folio(secondID).value(QStringLiteral("wordCount")).toInt())
              .arg(keep->folio(secondID).value(QStringLiteral("volumeCount")).toInt()));
    check(keep->size(workFor(keep, secondID)).height() > KeepModel::kCardHeight,
          QStringLiteral("§5b the Folio is taller than a nascent one"));

    // ── §6 the placeholder takes its real ID ─────────────────────────────────────────────────────────────────────────
    const QString awayID = bridge.createProject(away, appSupport, QStringLiteral("Away"), QStringLiteral("away"))
                               .value(QStringLiteral("projectID")).toString();
    keep->load();
    check(QTest::qWaitFor([&] { return workFor(keep, awayID).projectID == awayID
                                    && workFor(keep, placeholder).projectID.isEmpty(); }, 15000),
          QStringLiteral("§6 the dimmed recents entry becomes its project once it can be read"));
    check(settled(keep, 3) && keep->card(awayID).state == KeepModel::CardState::Ready, QStringLiteral("§6 and is ready"));

    // KEEP_SMOKE_SHOT=<png>: the window as drawn, for a look (not an assertion).
    if (const QByteArray shot = qgetenv("KEEP_SMOKE_SHOT"); !shot.isEmpty()) {
        if (qEnvironmentVariableIsSet("KEEP_SMOKE_DARK")) {   // the Keep reads its scheme from the palette
            QPalette dark;
            dark.setColor(QPalette::Window, QColor(0x2d, 0x2d, 0x2d));
            dark.setColor(QPalette::WindowText, Qt::white);
            dark.setColor(QPalette::Text, Qt::white);
            dark.setColor(QPalette::Base, QColor(0x1e, 0x1e, 0x1e));
            dark.setColor(QPalette::Button, QColor(0x3a, 0x3a, 0x3a));
            dark.setColor(QPalette::ButtonText, Qt::white);
            QApplication::setPalette(dark);
        }
        keep->setLiterary(secondID, {{QStringLiteral("bar"), 6000}});   // half grown: the frontier shows
        QTest::qWaitFor([&] { return keep->folio(secondID).value(QStringLiteral("bar")).toInt() == 6000; }, 15000);
        keepWindow.resize(1200, 760);
        QTest::qWait(300);
        keepWindow.grab().save(QString::fromLocal8Bit(shot));
    }
    if (failures == 0) { std::printf("keep-ok\n"); }
    return failures == 0 ? 0 : 1;
}
