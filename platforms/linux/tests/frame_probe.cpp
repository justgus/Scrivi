// frame_probe — I-0433 (SP-313, Q10): what one whole frame of the Keep and of the Trunk costs, with ten Folios with artwork at
// 1600 × 1000, the Ground and the Weave moving. On demand; not a test. The median of 15. Run: scrivi_linux_frame_probe <scratchDir>
// (its own $XDG_DATA_HOME; offscreen). With pictures as a second argument, the last frame of each as <dir>/<name>.png.
#include <QApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QImage>
#include <QPainter>
#include <QTest>

#include <algorithm>
#include <cstdio>

#include "AppEnvironment.hpp"
#include "AppSupport.hpp"
#include "KeepModel.hpp"
#include "KeepSurface.hpp"
#include "LandingWindow.hpp"
#include "HallSurface.hpp"
#include "ManuscriptTypography.hpp"
#include "ScriviBridge.hpp"
#include "TrunkSurface.hpp"

namespace {

template <class F> double median(F&& once)
{
    QList<double> ms;
    for (int i = 0; i < 15; ++i) {
        QElapsedTimer t;
        t.start();
        once();
        ms.append(double(t.nsecsElapsed()) / 1e6);
    }
    std::ranges::sort(ms);
    return ms[7];
}

QString shots;

void measure(const char* name, QWidget* w)
{
    QImage img(w->size(), QImage::Format_ARGB32_Premultiplied);
    const auto frame = [&] { w->render(&img, {}, {}, QWidget::DrawWindowBackground | QWidget::DrawChildren); };
    frame();
    std::printf("%-28s %6.1f ms  (%d × %d)\n", name, median(frame), w->width(), w->height());
    if (!shots.isEmpty()) { img.save(shots + u'/' + QString::fromLatin1(name).replace(u' ', u'-') + QStringLiteral(".png")); }
}

}   // namespace

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    if (argc < 2) { return 2; }
    BundledFonts::registerAll();
    const QString scratch = QString::fromUtf8(argv[1]), root = scrivi::linux_app::appSupportRoot();
    if (argc > 2) { shots = QString::fromUtf8(argv[2]); QDir().mkpath(shots); }
    QDir().mkpath(scratch);
    QDir().mkpath(root);
    ScriviBridge b;
    b.bootstrap(QStringLiteral("Frame Probe"), root);
    AppEnvironment env(root);
    LandingWindow w(&env, scratch);
    w.hall()->askFolder = [&] { w.hall()->chooseFolder(QString()); };
    env.setLandingWindow(&w);
    w.resize(1600, 1000);
    KeepModel* keep = w.keep();
    QStringList ids;
    for (int i = 0; i < 10; ++i) {
        const QString path = scratch + QStringLiteral("/w%1.inkwyn").arg(i);
        const QString id = b.createProject(path, root, QStringLiteral("The Work Numbered %1").arg(i), QStringLiteral("w%1").arg(i)).value(QStringLiteral("projectID")).toString();
        const QVariantMap scene = b.openProject(path, root).value(QStringLiteral("scenes")).toList().value(0).toMap();
        b.saveScene(id, path, root, scene.value(QStringLiteral("sceneID")).toString(), scene.value(QStringLiteral("metadataPath")).toString(),
                    scene.value(QStringLiteral("contentPath")).toString(), QStringLiteral("word ").repeated(2000 + 9000 * i), 0, 0, 0);
        b.closeProject(path);
        keep->admit(id, path);
        ids.append(id);
    }
    w.show();
    (void)QTest::qWaitFor([&] { return std::ranges::all_of(ids, [&](const QString& id) { return keep->art(id) && !keep->drawingIn(id); }); }, 30000);
    QTest::keyClick(&w, Qt::Key_Shift);   // ends the Awakening
    for (int i = 0; i < 10; ++i) {
        const KeepModel::Work at = keep->work(ids[i]);
        keep->moveBy(ids[i], 40 + i % 5 * 310 - at.x, 40 + i / 5 * 450 - at.y);
    }
    QTest::qWait(3000);
    auto* surface = w.findChild<KeepSurface*>();
    measure("keep surface", surface);
    measure("keep window", &w);
    QImage img(surface->size(), QImage::Format_ARGB32_Premultiplied);
    std::printf("%-28s %6.1f ms\n", "  ten Folios, drawn afresh", median([&] {
        QPainter g(&img);
        g.setRenderHint(QPainter::Antialiasing);
        for (const KeepModel::Work& k : keep->surfaceWorks()) { surface->paintWork(g, k, {}); }
    }));
    for (const QString& id : std::as_const(ids)) { keep->setAside(id); }
    w.setDestination(LandingWindow::Destination::Trunk);
    (void)QTest::qWaitFor([&] { return w.trunk()->objects().size() == 10; }, 20000);
    w.trunk()->fitAll();
    QTest::qWait(3000);
    measure("trunk surface", w.trunk());
    measure("trunk window", &w);
    return 0;
}
