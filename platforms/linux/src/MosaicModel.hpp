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
    struct Todo { QString text; bool done = false; bool operator==(const Todo&) const = default; };
    struct Tile {
        QString              id, kind;        // the core's word: passage | work | note | object
        QPointF              at;              // its top left, whole points
        QString              text, projectID, title;
        QString              version;   // SP-314: a work's, when it was placed; empty: placed before there were any
        QVariantMap          from;            // a passage's provenance
        TrunkSurface::Object card;            // a passage's, its text cut to what a card can show
        bool                 follows = false; // its work (SP-310)
        QString              seen;            // the newer revision she kept hers over
        QStringList          tags;
        QList<Todo>          todo;
        QString              objectID, objectKind, worldID;   // a World object's; `title` is its name as last seen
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

    // ---- Following (SP-310, T-0964, T-0965): where each following passage stands in its work, asked when a Mosaic opens, when the Landing
    // Page comes back and when Inkwyn comes to the front. Never recorded; no tile's words change unless adopted. ------------------------------
    void lookAgain();                                    // the works' newer words, and the World objects as they are now
    [[nodiscard]] bool isLooking() const { return looking_ > 0; }
    [[nodiscard]] QVariantMap standing(const Tile& t) const;   // the core's answer, `away` when the work cannot be read; empty: not known
    [[nodiscard]] QVariantMap newer(const Tile& t) const;      // a newer wording she has not kept hers over; empty: none
    [[nodiscard]] QString mark(const Tile& t) const;           // what the tile says of it; empty: it does not follow
    void follow(const QStringList& ids, bool on);        // every passage of them, as one act
    void adopt(const QString& id, const QVariantMap& newer);
    void keepMine(const QString& id, const QVariantMap& newer);

    // ---- World objects (T-0966): references; what they are called is read through the work, and nothing of a World is written --------------
    [[nodiscard]] QVariantMap object(const Tile& t) const;     // as its World has it now
    [[nodiscard]] QString objectName(const Tile& t) const;
    [[nodiscard]] bool objectAway(const Tile& t) const;        // read, and not there
    [[nodiscard]] static QString kindName(const QString& kind);   // the core's word for it: a list of kinds here would go stale
    // Every World object tied to a scene of `works` or of a work this Mosaic uses. `each` runs as each work is read: those so far, by kind and
    // then name; how many works are left; the titles of those that could not be read.
    void objectChoices(QObject* context, QSet<QString> works, std::function<void(const QVariantList&, int, const QStringList&)> each) const;

    // ---- Tags and To Dos (T-0967): each change one act --------------------------------------------------------------------------------------
    void setTags(const QString& id, const QStringList& tags);
    void setTodo(const QString& id, const QList<Todo>& todo);
    void sourceTags(QObject* context, const Tile& t, std::function<void(const QStringList&)> done) const;   // its scenes', offered and never added by themselves
    [[nodiscard]] static QString todoSays(const Tile& t);      // “2 to do”, “All done”, or empty

    // ---- Begin a Story (SP-311, T-0968): a new work from the order. The Mosaic and its sources are only read --------------------------------
    [[nodiscard]] QString whyNotBegin() const;           // empty: a passage, a note or a work is in the order, and no story is being made
    [[nodiscard]] bool canBegin() const { return whyNotBegin().isEmpty(); }
    [[nodiscard]] int newerInOrder() const;              // passages whose work has newer words than the tile shows
    void previewBegin(QObject* context, std::function<void(const QVariantMap&)> done);   // what will be made, and what is left out
    // Can a new work be made at `path`? `done` with what is wrong, or empty.
    void checkPlace(const QString& path, QObject* context, std::function<void(const QString&)> done);
    // `newProject` as scrivi_mosaic_begin takes it. In the background, after every change already made; only while it reads the sources do
    // the other whole-history reads wait for it (HistoryGate).
    void begin(const QVariantMap& newProject, QObject* context, std::function<void(const QVariantMap&)> done);

    // ---- Undo and earlier states (T-0960, T-0963) ---------------------------------------------------------------------------------------
    [[nodiscard]] static QString titleOf(const QString& act);
    [[nodiscard]] KeepModel::Work workOf(const Tile& t) const { return keep_->work(t.version.isEmpty() ? t.projectID : t.version); }   // a Folio's: the version placed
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
    [[nodiscard]] QVariantMap sources() const;   // projectID, or a Folio's version → where each work the Mosaic draws on is now
    [[nodiscard]] QVariantMap versions() const;  // projectID → where every version is, of a passage's work that has several (SP-314 Q12)
    void inTurn(Work work, std::function<void(const QVariantMap&)> done);
    void change(const QString& failing, const QVariantMap& op, std::function<void(bool, const QStringList&)> done = {});
    void changeAll(const QString& failing, const QVariantList& ops, std::function<void(bool, const QStringList&)> done = {});   // one act
    void checkFollowed();
    void refreshObjects();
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
    struct Standing { QVariantMap from, now; };              // the place asked about, and the answer
    QHash<QString, Standing> standings_;                     // by tile
    bool                  making_ = false;                   // a story, in the background
    int                   looking_ = 0;                      // works being asked
    bool                  lookAgain_ = false;                // asked for meanwhile
    QHash<QString, QHash<QString, QVariantMap>> objects_;    // by work, then object; a work that is here has been read
    QHash<QString, QString> askedAt_;                        // by work: where it was when last asked
    QHash<QString, int>   objectsAsked_;                     // by work: only the last asking is shown
};
