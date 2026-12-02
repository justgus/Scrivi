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

#include <QLinearGradient>
#include <QPainter>

#include "KeepArtwork.hpp"
#include "KeepGround.hpp"
#include "ScriviBridge.hpp"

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
