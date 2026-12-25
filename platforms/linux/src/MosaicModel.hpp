#pragma once

#include <QHash>
#include <QObject>
#include <QPointF>
#include <QSet>
#include <QThreadPool>
#include <QVariantMap>

#include <functional>
#include <optional>

#include "TrunkSurface.hpp"

class QMenu;
class ScriviBridge;

// EP-070 S5 (SP-309, T-0959–T-0963) — the writer's MOSAICS on Linux: the Mac's `MosaicModel.swift`. The core keeps each Mosaic and its
// History; this asks, and shows the answer. Nothing here writes to a work.
//
// ⛔ The core's calls go one after another, in the order made (`pool_` has one thread). An answer is shown only when no later change is on
// its way, so the screen never steps back. Closing the app waits for every change already made.
class MosaicModel : public QObject
{
    Q_OBJECT

public:
    struct Head { QString id, name, createdAt; int tiles = 0; };
    struct Tile {
        QString              id, kind;        // the core's word: passage | work | note | object
        QPointF              at;              // its top left, whole points
        QString              text, projectID, title;
        QVariantMap          from;            // a passage's provenance
        TrunkSurface::Object card;            // a passage's, its text cut to what a card can show
    };
    struct Link { QString id, from, to, direction, name, note; };
    struct Mosaic {
        QString     id, name, eventID, undo, redo;   // the act each would undo or redo; empty: none
        QList<Tile> tiles;
        QList<Link> links;
        QStringList order;
    };

    MosaicModel(QString appSupportRoot, KeepModel* keep, QObject* parent = nullptr);
    ~MosaicModel() override;

    [[nodiscard]] KeepModel* keep() const { return keep_; }
    [[nodiscard]] const QList<Head>& all() const { return all_; }                 // oldest first
    [[nodiscard]] const std::optional<Mosaic>& mosaic() const { return mosaic_; }   // the one open
    [[nodiscard]] QString openID() const { return mosaic_ ? mosaic_->id : QString(); }
    [[nodiscard]] QString openName() const;
    [[nodiscard]] static QString nameOf(const Head& h);                           // its name, or "Untitled, 25 Dec"
    [[nodiscard]] const Tile* tile(const QString& id) const;
    [[nodiscard]] bool settled() const { return asked_ == 0; }                    // for the smoke

    // ---- Finding, making, naming, deleting (T-0959) ---------------------------------------------------------------------------
    void load();                         // the list; the first time, the one left open here
    void open(const QString& id, std::function<void()> then = {});
    void close();                        // back to the Trunk's own tab
    void create();                       // and goes to it
    void rename(const QString& name);
    void remove();                       // the open one; `undo` on the Trunk's tab brings it back
    void undoDelete();
    [[nodiscard]] const std::optional<Head>& deleted() const { return deleted_; }
    [[nodiscard]] bool sayingDeleted() const { return sayingDeleted_; }
    void dismissDeleted();

    // ---- Adding (T-0961) ----------------------------------------------------------------------------------------------------------
    // New Mosaic, then each one, newest first. `chosen`: its ID, or empty for a new one.
    void fillMenu(QMenu* menu, const std::function<void(const QString& id)>& chosen);
    // `tile` as the core takes it, without a place: in clear space beside the others. `added`: the Mosaic it is in.
    void add(QVariantMap tile, const QString& id, std::function<void(const Head&)> added);
    // A passage that keeps no words of its own (retained, or a search's): its exact words, read from the work's history.
    void addPassage(const QVariantMap& from, const QString& id, std::function<void(const Head&)> added);
    [[nodiscard]] bool isReading() const { return reading_ > 0; }   // for `addPassage`: a slow drive takes seconds
    [[nodiscard]] static QVariantMap passageTile(const QString& text, const QVariantMap& from);

    // ---- The layout (T-0960) --------------------------------------------------------------------------------------------------------
    struct Kept { bool ordered = false; std::optional<TrunkSurface::Camera> free, inOrder; };   // on this device, never in its History
    [[nodiscard]] static Kept kept(const QString& id);
    static void keep(const QString& id, const Kept& k);
    [[nodiscard]] QSizeF sizeOf(const Tile& t) const;
    static constexpr double kPassageGap = 32, kOrderGap = 48;

    // Each is one act of its History.
    void addHere(QVariantMap tile, const QRectF& clearOf, const QList<QRectF>& frames, std::function<void(const QString& id)> made);
    void removeItems(const QStringList& ids);            // tiles or connections
    void move(const QSet<QString>& ids, QPointF by);
    void connectTiles(const QString& a, const QString& b);
    void editLink(const Link& l, bool reverse);
    void setOrder(const QStringList& ids);
    void addToOrder(const QSet<QString>& ids);
    void shift(const QString& id, int by);

    // ---- A note's words (T-0962): one act when the typing ends; kept on this device until then, so quitting loses nothing ---------------
    [[nodiscard]] QString editingNote() const { return editing_; }
    void beginNote(const QString& id);
    void type(const QString& text);
    void endNote();

    // ---- Undo and earlier states (T-0960, T-0963) ---------------------------------------------------------------------------------------
    [[nodiscard]] static QString titleOf(const QString& act);
    [[nodiscard]] QString undoTitle() const;             // empty: nothing to undo
    [[nodiscard]] QString redoTitle() const;
    void undo();
    void redo();
    void states(std::function<void(const QVariantList&)> done);   // newest first, every branch
    void goTo(const QString& eventID);

signals:
    void listChanged();
    void changed();                      // the open Mosaic, or that none is
    void errorRaised(const QString& message);

private:
    using Work = std::function<QVariantMap(ScriviBridge&, const QString& root)>;
    void inTurn(Work work, std::function<void(const QVariantMap&)> done);
    void change(const QString& failing, const QVariantMap& op, std::function<void(bool, const QStringList&)> done = {});
    void ask(const QString& failing, std::function<QVariantMap(ScriviBridge&, const QString& root, const QString& id)> work,
             std::function<void(bool, const QStringList&)> done = {});
    void show(const QVariantMap& m);
    void setList(const QVariantMap& r);
    void leave();
    void write(const QString& note, const QString& text);

    QString               root_;
    KeepModel*            keep_;
    QThreadPool           pool_;
    int                   reading_ = 0, asked_ = 0, waiting_ = 0;      // calls, and of them changes to the open Mosaic
    QList<Head>           all_;
    std::optional<Mosaic> mosaic_;
    std::optional<Head>   deleted_;
    bool                  sayingDeleted_ = false, restored_ = false;
    QString               wanted_;                       // the one last asked for: an earlier answer is not shown
    QString               editing_, draft_;
};
