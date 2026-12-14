#pragma once

#include <QHash>
#include <QImage>
#include <QList>
#include <QRectF>
#include <QSet>
#include <QStringList>
#include <QVariantMap>
#include <QWidget>

#include <functional>

class HallGround;
class KeepModel;
class QMenu;
class QPainter;
class QScrollBar;

// EP-069 S1 (SP-284, T-0861) — the Arcade on Linux: the Mac's `ArcadeSurface` / `ArchView` (ArcadeView.swift) as one painted
// widget (Q5). Its arches in rows that wrap to the width, each row on one baseline, centred; each work its own arch, a
// Collection's works under its plate — side by side, then overlapping evenly past the arch's widest (Q3; S3 brings the
// presenter and its carousel). Covers in their own proportions, decoded once off the UI thread (I-0411). The stone in the
// Mac's unlit default and the Weave seeded by the works shown, fixed while the arches scroll (Q4). Read-only: arranging is S2's.
class ArcadeSurface : public QWidget
{
    Q_OBJECT

public:
    explicit ArcadeSurface(QString appSupportRoot, QWidget* parent = nullptr);

    void setKeep(KeepModel* keep);   // Reduce Motion, and the device's Arcade settings for the Weave
    void load();                     // reads the works and the arrangement off the UI thread; `loaded` when done
    [[nodiscard]] bool isLoaded() const { return loaded_; }
    [[nodiscard]] bool isEmpty() const { return arches_.isEmpty(); }
    [[nodiscard]] QString appSupportRoot() const { return appSupportRoot_; }

    struct Arch {
        QString id;            // a Collection's ID, or the work's for one standing alone
        bool collection = false;
        QString name, description;
        QStringList members;
    };
    struct Occurrence {        // a work where it is shown: in which arch (a work may be in several Collections)
        QString arch, work;
        bool operator==(const Occurrence& o) const { return arch == o.arch && work == o.work; }
    };
    struct Placed {            // an arch laid out, in content coordinates (before scrolling)
        QString arch;
        QRectF rect, plate;
        double rise = 0;
        QList<QPair<QString, QRectF>> covers;
    };

    [[nodiscard]] const QList<Arch>& arches() const { return arches_; }
    [[nodiscard]] QVariantMap work(const QString& id) const { return works_.value(id); }
    [[nodiscard]] QString spacing() const { return spacing_; }
    [[nodiscard]] QList<Occurrence> occurrences() const;   // every cover, in arch order
    [[nodiscard]] const QList<Occurrence>& selection() const { return selection_; }
    void select(const Occurrence& o, bool extend = false);
    [[nodiscard]] QList<Placed> layout() const { return placed_; }
    [[nodiscard]] QRectF rectOf(const Occurrence& o) const;      // on screen (scrolled)
    [[nodiscard]] QRectF plateOf(const QString& arch) const;     // on screen
    [[nodiscard]] Occurrence occurrenceAt(QPointF p) const;      // a cover, or a plate (work empty), or none
    [[nodiscard]] QString nameOf(const Occurrence& o) const;     // what AT-SPI says (the Mac's spokenLabel)
    [[nodiscard]] bool coverReady(const QString& id) const;      // tests: its image or its design is in hand
    [[nodiscard]] HallGround* ground() const { return ground_; }
    void showMenuFor(const Occurrence& o, QPoint global);
    void addCommands(QMenu* m, const Occurrence& o);             // the cover's or plate's commands; shared with the menus

    // The aspect a cover is drawn at: its image's, or 2:3 for a generated one, clamped 0.5…1.6 (the Mac's `aspect`).
    [[nodiscard]] static double aspect(const QVariantMap& work);

signals:
    void loaded();
    void addRequested(const QStringList& paths);   // files or folders dropped (Q6)
    void chooseRequested(bool folder);             // Add a Work… or Add a Folder… from a menu
    void infoRequested(const QString& collectedID);

protected:
    void paintEvent(QPaintEvent*) override;
    void resizeEvent(QResizeEvent*) override;
    void wheelEvent(QWheelEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void contextMenuEvent(QContextMenuEvent*) override;
    void keyPressEvent(QKeyEvent*) override;
    void dragEnterEvent(QDragEnterEvent*) override;
    void dropEvent(QDropEvent*) override;
    void focusInEvent(QFocusEvent*) override;

private:
    void relayout();
    void loadCovers();
    void paintArch(QPainter& g, const Placed& p, const Arch& a);
    void paintCover(QPainter& g, const QRectF& r, const QString& id, bool selected);
    void paintEmpty(QPainter& g);
    void scrollToShow(const QRectF& r);
    void announceFocus();
    [[nodiscard]] const Arch* arch(const QString& id) const;
    [[nodiscard]] double scrollY() const;

    QString appSupportRoot_;
    KeepModel* keep_ = nullptr;
    HallGround* ground_ = nullptr;
    QScrollBar* scroll_ = nullptr;

    QHash<QString, QVariantMap> works_;
    QList<Arch> arches_;
    QString spacing_ = QStringLiteral("balanced");
    QList<Placed> placed_;
    double contentHeight_ = 0;
    QList<Occurrence> selection_;
    bool loaded_ = false, loading_ = false, again_ = false;

    QHash<QString, QImage> coverArt_;    // by path, decoded once and kept for the launch (the Mac's coverArt)
    QHash<QString, QImage> generated_;   // by seed: the design drawn
    QSet<QString> coverLoading_;
};
