#include "Inscription.hpp"

#include <QApplication>
#include <QEvent>
#include <QFontMetricsF>
#include <QGlyphRun>
#include <QHash>
#include <QImage>
#include <QKeyEvent>
#include <QLinearGradient>
#include <QPainter>
#include <QPolygonF>
#include <QRawFont>
#include <QTextLayout>
#include <QTransform>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <set>

#include "ArcadeSky.hpp"
#include "KeepSurface.hpp"
#include "KeepWeave.hpp"
#include "ManuscriptTypography.hpp"

namespace {

QPointF mid(QPointF a, QPointF b, double t) { return a + (b - a) * t; }

// Douglas–Peucker: the fewest points that stay within `tol`.
QList<QPointF> simplified(const QList<QPointF>& a, double tol)
{
    if (a.size() < 3) { return a; }
    const QPointF s = a.first(), e = a.last();
    const double l = std::hypot(e.x() - s.x(), e.y() - s.y());
    double most = 0;
    qsizetype k = 0;
    for (qsizetype i = 1; i + 1 < a.size(); ++i) {
        const double d = l < 0.01 ? std::hypot(a[i].x() - s.x(), a[i].y() - s.y())
                                  : std::abs((e.x() - s.x()) * (s.y() - a[i].y()) - (s.x() - a[i].x()) * (e.y() - s.y())) / l;
        if (d > most) { most = d; k = i; }
    }
    if (most <= tol) { return {s, e}; }
    QList<QPointF> out = simplified(a.first(k + 1), tol);
    out.removeLast();
    return out + simplified(a.sliced(k), tol);
}

QFont lettering(double size, bool joined)
{
    QFont f = QGuiApplication::font();
    if (const BundledFonts::Face* face = BundledFonts::face(QStringLiteral("Figtree")); face != nullptr && !face->family.isEmpty()) { f.setFamily(face->family); }
    f.setPixelSize(std::max(1, int(std::lround(size))));
    f.setHintingPreference(QFont::PreferNoHinting);
#if QT_VERSION >= QT_VERSION_CHECK(6, 7, 0)
    f.setVariableAxis(QFont::Tag("wght"), 550);
#endif
    f.setWeight(QFont::Weight(550));
    if (!joined) { f.setLetterSpacing(QFont::AbsoluteSpacing, size * 0.07); }   // it would break the joins of Arabic and its kin
    return f;
}

// To the right of the words, from x = 0; mirrored on the left. Each place's own shapes.
QPainterPath lineWork(Inscription::Place place, double reach, double k)
{
    QPainterPath p;
    const double end = 28 + reach;
    const auto ring = [&](double x, double r) { p.addEllipse(QPointF(x, 0), r, r); };
    const auto run = [&](const QPolygonF& points) { p.addPolygon(points); };
    const auto polygon = [&](int n, double x, double r, double from) {
        QPolygonF pts;
        for (int i = 0; i < n; ++i) {
            const double a = from + 2 * std::numbers::pi * i / n;
            pts << QPointF(x + r * std::cos(a), r * std::sin(a));
        }
        p.addPolygon(pts);
        p.closeSubpath();
    };
    switch (place) {
    case Inscription::Place::Keep:   // circles
        ring(17, 11);
        ring(17, 5);
        run({{28, 0}, {end, 0}});
        ring(end + 3, 3);
        if (reach > 40) { run({{38, -6}, {end - 26, -6}}); }
        break;
    case Inscription::Place::Hall: {   // branches
        const double fork = 14 + reach * 0.55;
        run({{4, 0}, {fork, 0}, {fork + 16, -12}, {end + 6, -12}});
        run({{fork, 0}, {fork + 18, 10}, {end, 10}});
        run({{14, 0}, {26, -10}});
        run({{20, 0}, {32, 11}});
        if (reach > 40) { run({{fork - 14, 0}, {fork - 2, -12}}); }
        break;
    }
    case Inscription::Place::Arcade:   // arches
        run({{6, 12}, {6, -2}, {13, -12}, {23, -12}, {30, -2}, {30, 12}});
        run({{18, 12}, {18, -4}});
        run({{0, 12}, {end + 6, 12}});
        break;
    case Inscription::Place::Trunk:   // the Trunk's polygons
        polygon(5, 17, 12, -std::numbers::pi / 2);
        polygon(5, 17, 6, -std::numbers::pi / 2);
        run({{29, 0}, {end, 0}});
        polygon(4, end + 6, 6, 0);
        break;
    }
    return QTransform::fromScale(k, k).map(p);
}

double widest(const Inscription::Face& f)
{
    double w = 0;
    for (const QString& l : f.lines) { w = std::max(w, Lettering::carve(l, f.size).size.width()); }
    return w;
}

}   // namespace

namespace Lettering {

QPainterPath hewn(const QPainterPath& p, double tol)
{
    QPainterPath out;
    out.setFillRule(Qt::WindingFill);   // a variable font's strokes overlap
    QList<QPointF> points;
    std::set<qsizetype> fixed;   // the ends of straight strokes stay exactly where the letter has them
    const auto finish = [&] {
        if (points.size() > 1 && points.first() == points.last()) {
            points.removeLast();
            if (fixed.erase(points.size()) > 0) { fixed.insert(0); }
        }
        const qsizetype n = points.size();
        if (n > 2) {
            QList<qsizetype> cuts(fixed.begin(), fixed.end());
            if (cuts.isEmpty()) { cuts = {0, n / 4, n / 2, n * 3 / 4}; }
            const qsizetype first = cuts.first();
            QList<QPointF> around = points.sliced(first) + points.first(first);
            around << points[first];
            for (qsizetype& c : cuts) { c -= first; }
            cuts << n;
            QPolygonF kept;
            for (qsizetype i = 0; i + 1 < cuts.size(); ++i) {
                if (cuts[i] >= cuts[i + 1]) { continue; }
                QList<QPointF> part = simplified(around.sliced(cuts[i], cuts[i + 1] - cuts[i] + 1), tol);
                part.removeLast();
                kept << part;
            }
            out.addPolygon(kept);
            out.closeSubpath();
        }
        points.clear();
        fixed.clear();
    };
    for (int i = 0; i < p.elementCount(); ++i) {
        const QPainterPath::Element e = p.elementAt(i);
        if (e.isMoveTo()) {
            finish();
            points << e;
        } else if (e.isLineTo()) {
            const QPointF at = points.last();
            if (std::hypot(e.x - at.x(), e.y - at.y()) > tol * 2.4) { fixed.insert({points.size() - 1, points.size()}); }
            points << e;
        } else if (e.isCurveTo() && i + 2 < p.elementCount()) {
            const QPointF a = points.last(), b = e, c = p.elementAt(i + 1), d = p.elementAt(i + 2);
            for (int s = 1; s <= 6; ++s) {
                const double t = s / 6.0;
                const QPointF ab = mid(a, b, t), bc = mid(b, c, t), cd = mid(c, d, t);
                points << mid(mid(ab, bc, t), mid(bc, cd, t), t);
            }
            i += 2;
        }
    }
    finish();
    return out;
}

Carved carve(const QString& words, double size)
{
    static QHash<QString, Carved> kept;
    const QString key = QStringLiteral("%1|%2").arg(size).arg(words);
    if (const auto it = kept.constFind(key); it != kept.constEnd()) { return *it; }
    if (kept.size() > 200) { kept.clear(); }
    const bool joined = std::ranges::any_of(words, [](QChar c) {
        const ushort u = c.unicode();
        return (u >= 0x0600 && u <= 0x08FF) || (u >= 0xFB50 && u <= 0xFEFF);
    });
    QTextLayout layout(words, lettering(size, joined));
    layout.beginLayout();
    QTextLine line = layout.createLine();
    if (line.isValid()) { line.setLineWidth(1e6); }
    layout.endLayout();
    QPainterPath out;
    out.setFillRule(Qt::WindingFill);
    for (const QGlyphRun& run : layout.glyphRuns()) {   // each in the font that has it
        const QList<quint32> glyphs = run.glyphIndexes();
        const QList<QPointF> at = run.positions();
        for (qsizetype i = 0; i < glyphs.size(); ++i) {
            out.addPath(hewn(run.rawFont().pathForGlyph(glyphs[i]), size * 0.034).translated(at[i]));
        }
    }
    const QRectF box = out.boundingRect();
    const Carved made{out.translated(-box.topLeft()), box.size()};
    kept.insert(key, made);
    return made;
}

QStringList lines(const QString& words)
{
    qsizetype best = -1;
    for (qsizetype i = words.indexOf(u' '); i >= 0; i = words.indexOf(u' ', i + 1)) {
        if (best < 0 || std::abs(i - words.size() / 2.0) < std::abs(best - words.size() / 2.0)) { best = i; }
    }
    return best < 0 ? QStringList{words} : QStringList{words.left(best), words.mid(best + 1)};
}

}   // namespace Lettering

QSizeF Inscription::sizeOf(const Face& f)
{
    const double k = f.size / 44, side = (48 + f.reach) * k;
    return {widest(f) + 2 * (f.size * 0.3 + side), f.size * 0.95 * double(std::max<qsizetype>(f.lines.size() - 1, 0)) + f.size * 1.25};
}

void Inscription::draw(QPainter& g, const Face& f, const QPointF& centre)
{
    const double k = f.size / 44, row = f.size * 0.95, sink = f.size * 0.034;
    QPainterPath words;
    words.setFillRule(Qt::WindingFill);
    for (qsizetype i = 0; i < f.lines.size(); ++i) {
        const Lettering::Carved c = Lettering::carve(f.lines[i], f.size);
        words.addPath(c.path.translated(centre.x() - c.size.width() / 2,
                                        centre.y() + (double(i) - double(f.lines.size() - 1) / 2) * row - c.size.height() / 2));
    }
    const QColor teal = KeepWeave::teal(f.dark);
    const QColor ink = f.strong ? (f.dark ? QColor(Qt::white) : QColor(Qt::black))
                                : f.dark ? QColor::fromRgbF(0.90f, 0.93f, 0.80f) : QColor::fromRgbF(0.30f, 0.21f, 0.11f);
    const auto with = [](QColor c, double a) { c.setAlphaF(float(a)); return c; };

    g.save();
    g.setRenderHint(QPainter::Antialiasing);
    {   // what passes beneath is quieted just behind the words
        const qreal dpr = g.device() != nullptr ? g.device()->devicePixelRatioF() : 1;
        const double pad = f.size * 0.7;
        const QRectF box = words.boundingRect().adjusted(-pad, -pad, pad, pad);
        QImage quiet((box.size() * dpr).toSize(), QImage::Format_ARGB32_Premultiplied);
        quiet.setDevicePixelRatio(dpr);
        quiet.fill(Qt::transparent);
        QPainter q(&quiet);
        q.setRenderHint(QPainter::Antialiasing);
        q.translate(-box.topLeft());
        q.setPen(QPen(Qt::black, f.size * 0.3, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        q.setBrush(Qt::black);
        q.drawPath(words);
        q.end();
        ArcadeSky::blurAlpha(quiet, std::max(1, int(std::lround(f.size * 0.16 * dpr))));
        q.begin(&quiet);
        q.setCompositionMode(QPainter::CompositionMode_SourceIn);
        q.fillRect(QRectF(QPointF(), box.size()), f.ground);
        q.end();
        g.setOpacity(f.enabled ? 0.9 : 0.6);
        g.drawImage(box.topLeft(), quiet);
        g.setOpacity(1);
    }
    const QPainterPath work = lineWork(f.place, f.reach, k);
    const double out = widest(f) / 2 + f.size * 0.3;
    g.setBrush(Qt::NoBrush);
    g.setPen(QPen(with(teal, f.enabled ? 1 : 0.45), (f.lit ? 2.4 : 1.7) * std::max(k, 0.7), Qt::SolidLine, Qt::RoundCap, Qt::MiterJoin));
    for (const double d : {1.0, -1.0}) { g.drawPath(QTransform(d, 0, 0, 1, centre.x() + d * out, centre.y()).map(work)); }

    if (!f.enabled) {   // not yet cut: outlined only. One outline, where strokes overlap in the font
        g.setPen(QPen(with(ink, f.strong ? 1 : 0.55), f.strong ? 1.6 : 1.1));
        g.drawPath(words.simplified());
        g.restore();
        return;
    }
    if (!f.pressed) { g.fillPath(words.translated(0, sink), with(Qt::white, f.dark ? 0.22 : 0.9)); }   // the lit lower edge of the cut
    const QPainterPath sunk = words.translated(0, f.pressed ? sink : 0);
    g.fillPath(sunk, ink);
    if (f.lit) { g.fillPath(sunk, with(teal, f.pressed ? 0.8 : 0.5)); }
    g.restore();
}

// ---- the button --------------------------------------------------------------------------------------------------------------

Inscription::Inscription(const QString& words, Place place, QWidget* parent) : QAbstractButton(parent)
{
    setFocusPolicy(Qt::StrongFocus);
    setCursor(Qt::PointingHandCursor);
    setAttribute(Qt::WA_Hover);
    face_.place = place;
    face_.lines = {words};
    setText(words);
    setAccessibleName(words);
}

double Inscription::baseSize()
{
    // 50 as the Mac's, following the desktop's text size (11 points is GNOME's own).
    const double points = QApplication::font().pointSizeF();
    return 50 * std::clamp(points > 0 ? points / 11 : 1, 0.85, 1.5);
}

int Inscription::margin() const { return int(std::lround(face_.size * 0.2)); }

int Inscription::footRoom(bool reason)
{
    return int(std::lround(kFoot + baseSize() * 1.6)) + (reason ? QFontMetrics(QApplication::font()).height() + 6 : 0);
}

void Inscription::setReason(const QString& reason)
{
    if (reason_ == reason) { return; }
    reason_ = reason;
    setEnabled(reason.isEmpty());
    setAccessibleDescription(reason);
    stand(room_, foot_);
}

void Inscription::stand(const QRect& room, int foot)
{
    room_ = room;
    foot_ = foot;
    if (room.isEmpty()) { return; }
    const QStringList one{text()}, two = Lettering::lines(text());
    struct Try { const QStringList& lines; double k, reach; };
    for (const Try& t : {Try{one, 1, 70}, Try{one, 1, 14}, Try{one, 0.85, 14}, Try{one, 0.7, 10}, Try{two, 0.7, 10}, Try{two, 0.5, 6}}) {
        face_.lines = t.lines;
        face_.size = baseSize() * t.k;
        face_.reach = t.reach;
        if (sizeOf(face_).width() <= room.width() - 16) { break; }
    }
    const QSize s = sizeHint();
    setGeometry(room.center().x() - s.width() / 2, room.bottom() + 1 - foot - s.height() + (reason_.isEmpty() ? margin() : 0), s.width(), s.height());
    update();
}

QRect Inscription::words() const { return geometry().adjusted(0, margin(), 0, reason_.isEmpty() ? -margin() : 0); }

QSize Inscription::sizeHint() const
{
    QSizeF s = sizeOf(face_);
    s.rheight() += 2 * margin();
    if (!reason_.isEmpty()) {
        const QFontMetricsF fm(QApplication::font());
        s.rheight() += fm.height() + 6 - margin();   // it lies in the margin
        s.setWidth(std::max(s.width(), fm.horizontalAdvance(reason_) + 28));
    }
    return s.toSize() + QSize(2, 0);
}

void Inscription::paintEvent(QPaintEvent*)
{
    Face f = face_;
    f.enabled = isEnabled();
    f.lit = f.enabled && (underMouse() || isDown());
    f.pressed = isDown();
    // The desktop's high contrast is a theme whose text and window are the two extremes.
    const QPalette p = QApplication::palette();
    f.strong = std::abs(p.color(QPalette::WindowText).lightness() - p.color(QPalette::Window).lightness()) >= 250;
    const double tall = sizeOf(f).height(), over = margin(), y = this->y() + over + tall / 2;
    const bool dark = p.color(QPalette::Window).lightness() < 128;
    const Cut cut = cutInto ? cutInto(y) : Cut{KeepSurface::backdropAt(y / std::max(1, parentWidget()->height()), dark), dark};
    f.ground = cut.ground;
    f.dark = cut.dark;
    const qreal dpr = devicePixelRatioF();
    const QString key = QStringLiteral("%1|%2|%3|%4|%5%6%7%8%9|").arg(f.lines.join(u'\n')).arg(f.size).arg(f.reach).arg(f.ground.name())
                            .arg(f.dark).arg(f.strong).arg(f.enabled).arg(f.lit).arg(f.pressed)
                        + QStringLiteral("%1|%2x%3|%4").arg(dpr).arg(width()).arg(height()).arg(reason_);
    if (key != kept_) {
        kept_ = key;
        picture_ = QPixmap((QSizeF(size()) * dpr).toSize());
        picture_.setDevicePixelRatio(dpr);
        picture_.fill(Qt::transparent);
        QPainter g(&picture_);
        g.setRenderHint(QPainter::Antialiasing);
        draw(g, f, QPointF(width() / 2.0, over + tall / 2));
        // The quieting reaches a little past the widget: faded out there, never cut off.
        g.setCompositionMode(QPainter::CompositionMode_DestinationIn);
        for (const bool below : {false, true}) {
            if (below && !reason_.isEmpty()) { continue; }
            const double edge = below ? height() : 0, inner = below ? height() - over : over;
            QLinearGradient fade(0, edge, 0, inner);
            fade.setColorAt(0, Qt::transparent);
            fade.setColorAt(1, Qt::black);
            g.fillRect(QRectF(0, std::min(edge, inner), width(), over), fade);
        }
        g.setCompositionMode(QPainter::CompositionMode_SourceOver);
        if (!reason_.isEmpty()) {
            const QFontMetricsF fm(QApplication::font());
            const double w = fm.horizontalAdvance(reason_) + 20;
            const QRectF line((width() - w) / 2, over + tall, w, fm.height() + 4);
            QColor back = f.ground;
            back.setAlphaF(0.8f);
            g.setPen(Qt::NoPen);
            g.setBrush(back);
            g.drawRoundedRect(line, line.height() / 2, line.height() / 2);
            QColor quiet = f.dark ? QColor(Qt::white) : QColor(Qt::black);
            quiet.setAlphaF(f.strong ? 1.0f : 0.72f);
            g.setPen(quiet);
            g.setFont(QApplication::font());
            g.drawText(line, Qt::AlignCenter, reason_);
        }
    }
    QPainter g(this);
    g.drawPixmap(0, 0, picture_);
    if (hasFocus()) {
        g.setRenderHint(QPainter::Antialiasing);
        g.setPen(QPen(palette().color(QPalette::Highlight), 2));
        g.setBrush(Qt::NoBrush);
        g.drawRoundedRect(QRectF(rect()).adjusted(1.5, margin() - 1.5, -1.5, reason_.isEmpty() ? 1.5 - margin() : -1.5), 12, 12);
    }
}

void Inscription::changeEvent(QEvent* event)
{
    if (event->type() == QEvent::FontChange || event->type() == QEvent::ApplicationFontChange) { stand(room_, foot_); }
    if (event->type() == QEvent::PaletteChange || event->type() == QEvent::EnabledChange) { update(); }
    QAbstractButton::changeEvent(event);
}

bool Inscription::event(QEvent* event)
{
    if (event->type() == QEvent::HoverEnter || event->type() == QEvent::HoverLeave) { update(); }
    return QAbstractButton::event(event);
}

void Inscription::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) { click(); return; }   // Space is the button's own
    QAbstractButton::keyPressEvent(event);
}
