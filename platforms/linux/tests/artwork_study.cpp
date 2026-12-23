// artwork_study — EP-066 S4 (SP-257, T-0754, Q1): the render study's Linux half. Each study seed's design, from the core,
// drawn by KeepArtwork at 512 px into <out>/linux-<style>-<n>.png — the Mac's half is ScriviInteropTests' artworkStudy,
// with the same seeds. On demand; not a test.
// EP-066 S5a (SP-258, T-0758, Q2): `ground` as a second argument draws the Ground study instead — ground-<membership>-
// <complexity>-<light|dark>-t<time>.png on the Mac study's backdrop (to sit beside ScriviInteropTests' groundParity), and
// keep-<light|dark>.png on the Linux Keep's own backdrop.

#include <QDir>
#include <QGuiApplication>
#include <QVariantMap>

#include <cstdio>
#include <tuple>

#include <QLinearGradient>
#include <QPainter>

#include "KeepArtwork.hpp"
#include <QElapsedTimer>

#include "KeepGround.hpp"
#include "KeepWeave.hpp"
#include "ScriviBridge.hpp"
#include "TrunkGround.hpp"

int main(int argc, char* argv[])
{
    QGuiApplication app(argc, argv);
    if (argc < 2) {
        std::fprintf(stderr, "usage: scrivi_linux_artwork_study <outDir>\n");
        return 2;
    }
    const QDir out(QString::fromUtf8(argv[1]));
    QDir().mkpath(out.path());
    ScriviBridge bridge;
    // EP-066 S5b (SP-259, T-0763, Q4): `weave` draws the Weave study — weave-<membership>-<density>-<light|dark>-t<time>.png, the
    // Weave over the Balanced Ground on the Mac study's backdrop (beside ScriviInteropTests' weaveParity), keep-weave-<light|dark>.png
    // over the Linux Keep's own, and the time of one frame's crossing call through ScriviBridge at Dense (Q2).
    if (argc > 2 && QByteArray(argv[2]) == "weave") {
        const QList<QPair<QString, QStringList>> memberships{
            {"empty", {}}, {"three", {"w-a", "w-b", "w-c"}}, {"eight", {"w-0", "w-1", "w-2", "w-3", "w-4", "w-5", "w-6", "w-7"}}};
        int written = 0;
        for (const auto& [name, members] : memberships) {
            const QVariantMap ground = bridge.keepGround({{"membership", members}, {"complexity", "balanced"}});
            for (const QString density : {"sparse", "normal", "dense"}) {
                const QVariantMap weave = bridge.keepWeave({{"membership", members}, {"density", density}});
                if (!weave.contains("paths")) {
                    std::fprintf(stderr, "FAIL: no weave for %s %s\n", qPrintable(name), qPrintable(density));
                    return 1;
                }
                for (const bool dark : {false, true}) {
                    for (const int t : {0, 100}) {
                        QImage img(800, 500, QImage::Format_RGB32);
                        img.fill(dark ? QColor::fromRgbF(0.12, 0.23, 0.17) : QColor::fromRgbF(0.96, 0.94, 0.89));
                        QPainter g(&img);
                        KeepGround::draw(g, ground, t, {.opacity = 0.34, .dark = dark}, img.size());
                        KeepWeave::draw(g, bridge, weave, KeepWeave::restCrossings(bridge, weave, img.size()), t, 1, dark, img.size());
                        g.end();
                        img.save(out.filePath(QStringLiteral("weave-%1-%2-%3-t%4.png").arg(name, density, dark ? "dark" : "light").arg(t)));
                        ++written;
                    }
                }
                if (name == QLatin1String("eight") && density == QLatin1String("normal")) {
                    for (const bool dark : {false, true}) {
                        QImage img(1200, 800, QImage::Format_RGB32);
                        QPainter g(&img);
                        QLinearGradient bg(0, 0, 0, img.height());
                        bg.setColorAt(0, dark ? QColor("#45403b") : QColor("#ece7e0"));
                        bg.setColorAt(1, dark ? QColor("#2e2a27") : QColor("#d8d1c7"));
                        g.fillRect(img.rect(), bg);
                        KeepGround::draw(g, ground, 0, {.opacity = 0.34, .dark = dark}, img.size());
                        KeepWeave::draw(g, bridge, weave, KeepWeave::restCrossings(bridge, weave, img.size()), 0, 1, dark, img.size());
                        g.end();
                        img.save(out.filePath(QStringLiteral("keep-weave-%1.png").arg(dark ? "dark" : "light")));
                    }
                }
            }
        }
        // Q2: one frame's call — the threads placed, through ScriviBridge, the base included — at Dense on the fullest Weave.
        const QVariantMap dense = bridge.keepWeave({{"membership", QStringList{}}, {"density", "dense"}});
        const QSizeF big(1600, 1000);
        const QVariantList base = KeepWeave::restCrossings(bridge, dense, big);
        QImage scratch(big.toSize(), QImage::Format_RGB32);
        QElapsedTimer clock;
        clock.start();
        for (int i = 0; i < 100; ++i) {
            QPainter g(&scratch);
            KeepWeave::draw(g, bridge, dense, base, i * 0.8, 2.5, false, big);
        }
        const double drawMs = clock.nsecsElapsed() / 1e6 / 100;
        clock.restart();
        for (int i = 0; i < 100; ++i) {
            QVariantList threads;
            for (const auto& th : KeepWeave::layout(dense, big, i * 0.8, 2.5).threads) {
                QVariantList pts;
                for (const QPointF& q : th.points) { pts << q.x() << q.y(); }
                threads << QVariantMap{{"points", pts}, {"closed", th.closed}};
            }
            (void)bridge.keepWeaveCrossings({{"threads", threads}, {"base", base}});
        }
        std::printf("wrote %d to %s; at Dense (%lld crossings): the crossing call %.3f ms, a whole Weave frame %.3f ms\n", written,
                    qPrintable(out.path()), static_cast<long long>(base.size()), clock.nsecsElapsed() / 1e6 / 100, drawMs);
        return 0;
    }
    // EP-070 S1 (SP-304, T-0941, Q8): `trunk` draws the Trunk's Ground — trunk-<what>-<light|dark>.png, the Trunk holding five things
    // at two window sizes, and half-way from three to five — beside ScriviInteropTests' trunkGroundParity.
    if (argc > 2 && QByteArray(argv[2]) == "trunk") {
        const auto ground = [&](const QString& holding) {
            return bridge.trunkGround({{"seed", QStringLiteral("the Trunk\n") + holding}, {"complexity", "balanced"}});
        };
        const QVariantMap three = ground("a\nb\nc"), five = ground("a\nb\nc\nd\ne");
        if (!three.contains("primitives") || !five.contains("primitives")) { std::fprintf(stderr, "FAIL: no Trunk ground\n"); return 1; }
        for (const bool dark : {false, true}) {
            for (const auto& [name, size, turning, t] : {std::tuple{"wide", QSize(1200, 760), false, 0.0}, std::tuple{"small", QSize(820, 560), false, 0.0},
                                                         std::tuple{"turning", QSize(820, 560), true, 100.0}}) {
                QImage img(size, QImage::Format_RGB32);
                QPainter g(&img);
                g.setRenderHint(QPainter::Antialiasing);
                QLinearGradient bg(0, 0, 0, img.height());
                bg.setColorAt(0, dark ? QColor("#45403b") : QColor("#ece7e0"));
                bg.setColorAt(1, dark ? QColor("#2e2a27") : QColor("#d8d1c7"));
                g.fillRect(img.rect(), bg);
                TrunkGround::draw(g, five, t, {.opacity = 0.34, .dark = dark}, size, turning ? three : QVariantMap{}, turning ? 0.5 : 1);
                g.end();
                img.save(out.filePath(QStringLiteral("trunk-%1-%2.png").arg(name, dark ? "dark" : "light")));
            }
        }
        return 0;
    }
    if (argc > 2 && QByteArray(argv[2]) == "ground") {
        const QList<QPair<QString, QStringList>> memberships{
            {"empty", {}}, {"three", {"w-a", "w-b", "w-c"}}, {"eight", {"w-0", "w-1", "w-2", "w-3", "w-4", "w-5", "w-6", "w-7"}}};
        int written = 0;
        for (const auto& [name, members] : memberships) {
            for (const QString complexity : {"simple", "balanced", "rich"}) {
                const QVariantMap ground = bridge.keepGround({{"membership", members}, {"complexity", complexity}});
                if (!ground.contains("primitives")) {
                    std::fprintf(stderr, "FAIL: no ground for %s %s\n", qPrintable(name), qPrintable(complexity));
                    return 1;
                }
                for (const bool dark : {false, true}) {
                    for (const int t : {0, 100}) {
                        QImage img(800, 500, QImage::Format_RGB32);
                        img.fill(dark ? QColor::fromRgbF(0.12, 0.23, 0.17) : QColor::fromRgbF(0.96, 0.94, 0.89));
                        QPainter g(&img);
                        KeepGround::draw(g, ground, t, {.opacity = 0.34, .dark = dark}, img.size());
                        g.end();
                        img.save(out.filePath(QStringLiteral("ground-%1-%2-%3-t%4.png").arg(name, complexity, dark ? "dark" : "light").arg(t)));
                        ++written;
                    }
                }
                if (name == QLatin1String("eight") && complexity == QLatin1String("balanced")) {
                    for (const bool dark : {false, true}) {   // as the Linux Keep shows it: over its own backdrop (Q2)
                        QImage img(1200, 800, QImage::Format_RGB32);
                        QPainter g(&img);
                        QLinearGradient bg(0, 0, 0, img.height());
                        bg.setColorAt(0, dark ? QColor("#45403b") : QColor("#ece7e0"));
                        bg.setColorAt(1, dark ? QColor("#2e2a27") : QColor("#d8d1c7"));
                        g.fillRect(img.rect(), bg);
                        KeepGround::draw(g, ground, 0, {.opacity = 0.34, .dark = dark}, img.size());
                        g.end();
                        img.save(out.filePath(QStringLiteral("keep-%1.png").arg(dark ? "dark" : "light")));
                    }
                }
            }
        }
        std::printf("wrote %d to %s\n", written, qPrintable(out.path()));
        return 0;
    }
    const QList<QPair<QString, int>> styles{{"mixed", 8}, {"kanji", 8}, {"rune", 8}, {"design", 6}};
    for (const auto& [style, count] : styles) {
        for (int n = 0; n < count; ++n) {
            const QVariantMap design = bridge.artworkGenerate({{"seed", QStringLiteral("study-%1-%2").arg(style).arg(n)},
                                                               {"avoid", QVariantList{}}, {"style", style}});
            const QString file = out.filePath(QStringLiteral("linux-%1-%2.png").arg(style).arg(n));
            if (design.value("strokes").toList().isEmpty() || !KeepArtwork::render(design).save(file)) {
                std::fprintf(stderr, "FAIL: %s\n", qPrintable(file));
                return 1;
            }
        }
    }
    std::printf("wrote 30 to %s\n", qPrintable(out.path()));
    return 0;
}
