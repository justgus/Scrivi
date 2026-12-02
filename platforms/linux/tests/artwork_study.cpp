// artwork_study — EP-066 S4 (SP-257, T-0754, Q1): the render study's Linux half. Each study seed's design, from the core,
// drawn by KeepArtwork at 512 px into <out>/linux-<style>-<n>.png — the Mac's half is ScriviInteropTests' artworkStudy,
// with the same seeds. On demand; not a test.

#include <QDir>
#include <QGuiApplication>
#include <QVariantMap>

#include <cstdio>

#include "KeepArtwork.hpp"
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
