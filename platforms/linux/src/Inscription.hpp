#pragma once

#include <QAbstractButton>
#include <QColor>
#include <QPainterPath>
#include <QPixmap>
#include <QSizeF>
#include <QStringList>

#include <functional>

// EP-070 S8 (SP-313, T-0974) — each place's invitation, cut into its Ground: the Mac's Inscription.swift (SP-303) in QPainter, its
// constants named alike. The letters are any font's, their curves turned into a few straight strokes, so a translation in any script
// needs no font of its own.
namespace Lettering {

struct Carved {
    QPainterPath path;   // its box's top left at zero
    QSizeF size;
};

[[nodiscard]] Carved carve(const QString& words, double size);   // on one line, `size` pixels
// The outline in straight strokes, none further than `tol` from the curve it stands for; what was straight stays as it was.
[[nodiscard]] QPainterPath hewn(const QPainterPath& p, double tol);
// Two lines broken at the space nearest the middle; one when there is none.
[[nodiscard]] QStringList lines(const QString& words);

}   // namespace Lettering

// The invitation at the foot of a place's surface: a button without a lozenge. Its face is drawn once and kept.
class Inscription : public QAbstractButton
{
    Q_OBJECT

public:
    enum class Place { Keep, Hall, Arcade, Trunk };

    struct Face {
        QStringList lines;
        Place place = Place::Keep;
        double size = 50, reach = 70;   // `reach`: how long the line-work's straight run is, at 44 pixels
        bool dark = false, strong = false, enabled = true, lit = false, pressed = false;
        QColor ground;   // what the words are cut into: they are quieted in it, so nothing shows where there is only ground
    };
    [[nodiscard]] static QSizeF sizeOf(const Face& f);
    static void draw(QPainter& g, const Face& f, const QPointF& centre);

    Inscription(const QString& words, Place place, QWidget* parent);

    void setReason(const QString& reason);        // why it is disabled, said below it; empty: it is not
    // What the words are cut into at a height in the parent; none: the Landing Page's own backdrop.
    struct Cut { QColor ground; bool dark = false; };
    std::function<Cut(double y)> cutInto;

    static constexpr int kFoot = 16;
    // At the foot of `room`, in its middle: as large as fits, the line-work giving way before the words do; then two lines.
    void stand(const QRect& room, int foot = kFoot);
    [[nodiscard]] QRect words() const;                          // where they and their line-work are, in the parent; the reason with them
    [[nodiscard]] double wordsHeight() const { return sizeOf(face_).height(); }
    [[nodiscard]] static int footRoom(bool reason = false);     // what a surface leaves clear for one, at its largest
    [[nodiscard]] QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;
    void changeEvent(QEvent* event) override;
    bool event(QEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;

private:
    [[nodiscard]] static double baseSize();
    [[nodiscard]] int margin() const;             // above and below the words' own frame, where the quieting fades out

    Face    face_;
    QString reason_, kept_;
    QRect   room_;
    int     foot_ = kFoot;
    QPixmap picture_;
};
