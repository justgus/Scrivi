// inscription_study — EP-070 S8 (SP-313, Q9): the inscriptions drawn before they replace a button. Each case as <out>/<name>.png on a
// flat ground; docs/Sprints/SP-313-render-study/study.swift draws the same cases with the Mac's own code. On demand; not a test.
#include <QApplication>
#include <QDir>
#include <QImage>
#include <QPainter>

#include <cstdio>

#include "Inscription.hpp"
#include "ManuscriptTypography.hpp"

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    if (argc < 2) { return 2; }
    BundledFonts::registerAll();
    const QDir out(QString::fromUtf8(argv[1]));
    QDir().mkpath(out.path());
    using P = Inscription::Place;
    struct Case { const char* name; QStringList lines; P place; double size, reach; bool enabled = true; bool lit = false; bool pressed = false; };
    const QList<Case> cases{
        {"1-keep", {"Begin a Story"}, P::Keep, 50, 70},
        {"2-hall", {"Tell a Story"}, P::Hall, 50, 70},
        {"3-arcade", {"Add a Story"}, P::Arcade, 50, 70},
        {"4-trunk", {"Build a Mosaic"}, P::Trunk, 50, 70},
        {"5-mosaic-disabled", {"Begin a Story"}, P::Trunk, 50, 70, false},
        {"6-pointer", {"Begin a Story"}, P::Keep, 50, 70, true, true},
        {"7-pressed", {"Begin a Story"}, P::Keep, 50, 70, true, true, true},
        {"8-narrow-keep", {"Begin a Story"}, P::Keep, 35, 10},   // as fitted to the smallest window
        {"8-narrow-hall", {"Tell a Story"}, P::Hall, 35, 10},
        {"8-narrow-arcade", {"Add a Story"}, P::Arcade, 35, 10},
        {"8-narrow-trunk", {"Build a Mosaic"}, P::Trunk, 35, 10},
        {"8-narrow-mosaic", {"Begin a Story"}, P::Trunk, 35, 10, false},
        {"9-russian", {QString::fromUtf8("Начать историю")}, P::Keep, 50, 14},
        {"a-japanese", {QString::fromUtf8("物語を始める")}, P::Hall, 50, 14},
        {"b-arabic", {QString::fromUtf8("ابدأ قصة")}, P::Trunk, 50, 14},
    };
    for (const Case& c : cases) {
        for (const bool dark : {false, true}) {
            const bool arcade = c.place == P::Arcade;   // its earth, by day and by night: pale words on both
            const QColor ground = arcade ? dark ? QColor::fromRgbF(0.17f, 0.17f, 0.18f) : QColor::fromRgbF(0.41f, 0.38f, 0.32f) : QColor(dark ? "#302c29" : "#dad3c9");
            QImage img(1400, 200, QImage::Format_ARGB32_Premultiplied);
            img.setDevicePixelRatio(2);
            img.fill(ground);
            QPainter g(&img);
            Inscription::draw(g, {c.lines, c.place, c.size, c.reach, dark || arcade, false, c.enabled, c.lit, c.pressed, ground}, QPointF(350, 50));
            g.end();
            img.save(out.filePath(QStringLiteral("%1-%2.png").arg(QLatin1String(c.name), dark ? "dark" : "light")));
        }
    }
    std::printf("Qt %s: %d cases in %s\n", qVersion(), int(cases.size()), qPrintable(out.path()));
}
