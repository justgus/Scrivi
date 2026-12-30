#pragma once

#include <QColor>
#include <QHash>
#include <QImage>
#include <QSet>
#include <QList>
#include <QObject>
#include <QSizeF>
#include <QString>
#include <QTimer>
#include <QVariantMap>
#include <QElapsedTimer>
#include <QPointF>
#include <QJsonObject>

#include <optional>

#include "KeepGround.hpp"
#include "KeepWeave.hpp"

#include <functional>
#include <memory>

class ScriviBridge;
class QUndoStack;

// KeepModel — the Keep's state on Linux (EP-066 S1, SP-254): the works on this device's Keep (`keep.json`, the core's), each
// work's card (its summary, read without opening it) and its Folio (the core's construction). The Linux counterpart of
// Apple's `KeepModel.swift`; every decision is the core's, this only holds and shows the answers.
//
// Every core call runs off the UI thread (L3). Positions are the core's logical units on its 1600 × 1000 surface.
class KeepModel : public QObject
{
    Q_OBJECT

public:
    struct Work {
        QString projectID;
        QString lastPath;
        double  x = 0, y = 0, scale = 1, z = 0;
        QString shelvedAt;   // ISO 8601, only while shelved (SP-249 Q11)
        QString setAsideAt;   // only while set aside in the Trunk — neither on the surface nor the Shelf (SP-304)
        // SP-314: the Keep holds one version of a work, the Trunk any number. `version` names it for as long as it is held; `id` is its
        // key here (cards, Folios, art): the projectID in the Keep, its version in the Trunk.
        QString version, id;
    };
    enum class CardState { Loading, Ready, Unavailable };
    struct Card {
        CardState   state = CardState::Loading;
        QVariantMap summary;   // scrivi_get_project_summary, when Ready
        QString     reason;    // why, when Unavailable
    };

    // The Mac's numbers (KeepModel.swift), so the same Keep reads the same on both.
    static constexpr double kSurfaceWidth = 1600, kSurfaceHeight = 1000;
    static constexpr double kCardWidth = 240, kCardHeight = 160;   // a nascent (3:2) Folio
    static constexpr int    kGridWidth = 48, kNascentHeight = 32, kBehindStep = 2;
    static constexpr int    kFrameMs = 33;   // growth, one construction per frame
    // SP-255 (the Mac's SP-247 Q9, SP-248 Q3, T-0724): the core's scale range; a keyboard nudge; a menu's size step; a glide.
    static constexpr double kMinScale = 0.25, kMaxScale = 4.0, kNudge = 40, kSizeStep = 1.1;
    static constexpr int    kGlideMs = 250, kScrollRunEndMs = 500;
    static constexpr double kShelfReserve = 128;   // SP-249 Q9: the logical width the collapsed Shelf may cover — Organize keeps clear

    // SP-254 Q4: a recents entry whose project could not be read on the first launch has no projectID yet. It is admitted
    // under this prefix + its path, dimmed, and takes its real ID the first time its project can be read.
    static inline const QString kPlaceholderPrefix = QStringLiteral("recent:");

    KeepModel(QString appSupportRoot, QObject* parent = nullptr);

    // Reads the Keep (seeding it from the recents on its first launch — SP-254 Q4) and every work's summary and Folio.
    void load();

    // Back to front, WHERE THEY ARE SHOWN (mid-glide, between places) — S1 shows no Shelf: a shelved work is not here.
    [[nodiscard]] QList<Work> surfaceWorks() const;
    [[nodiscard]] QList<Work> works() const { return works_; }   // every one: the surface's, the Shelf's, those set aside
    // By `id`, or by `version` wherever it is now; by projectID: the Keep's, else the one set aside last (SP-314).
    [[nodiscard]] Work work(const QString& id) const;
    [[nodiscard]] QList<Work> versionsOf(const QString& projectID) const;   // the Keep's first, then the last set aside first
    [[nodiscard]] QString folderOf(const Work& w) const;                    // what tells it from the work's other versions; empty when it has none
    // Q12: a scene's text at an event, from the first of `paths` whose History holds it ("at": which). On the History's worker.
    [[nodiscard]] static QVariantMap textAt(const QStringList& paths, const QString& eventID, const QString& sceneID);
    [[nodiscard]] QStringList pathsOf(const QString& projectID) const;      // versionsOf's
    // The version a provenance came from: `done` with an empty Work when none is held. Reads only when there are several.
    void findHolding(QObject* context, const QVariantMap& from, std::function<void(const Work&)> done) const;
    // [SP-293] T-0897: the Keep's place for this work when `path` is a COPY of it — the Keep holds the work somewhere else
    // and the package there still holds it. Empty when the work is not in the Keep, is here, or has moved.
    // `projectID` empty: read from `path`. Any reading is off the UI thread ([I-0432]); `done` runs on it.
    void findKeptCopy(const QString& path, const QString& projectID, std::function<void(const QString& kept)> done);
    [[nodiscard]] Card card(const QString& projectID) const { return cards_.value(projectID); }
    [[nodiscard]] QVariantMap folio(const QString& projectID) const { return folios_.value(projectID); }
    [[nodiscard]] QVariantMap ghost(const QString& projectID) const { return ghosts_.value(projectID); }
    [[nodiscard]] QSizeF size(const Work& work) const;
    [[nodiscard]] static int volumeOffset(const QVariantMap& folio);
    [[nodiscard]] static int rowSpan(const QVariantMap& folio);
    [[nodiscard]] bool isLoaded() const { return loaded_; }

    [[nodiscard]] QString selectedID() const { return selected_; }
    // A click selects and brings the work forward (SP-246 Q6) — selection, never an undo entry.
    void select(const QString& projectID);
    void clearSelection();

    // Begin a Story / Add a Work (SP-246 Q4, Q5): at the centre, others jostled aside by the core; already there → nothing moves.
    // The very package that is set aside comes back instead (SP-314 Q3).
    void admit(const QString& projectID, const QString& path);
    // SP-314 Q9: the version in the Keep goes to the Trunk and this one takes its place: one undo entry.
    void admitInstead(const QString& projectID, const QString& path);

    // Literary Form ▸, Change the Bar…, the suggestion (SP-247 Q6): `literary` is scrivi_set_project_literary's input.
    void setLiterary(const QString& projectID, const QVariantMap& literary);

    // ---- Handling (SP-255; the Mac's KeepModel) ----------------------------------------------------------------------------
    // A gesture changes the Folios ON SCREEN; `commit` then writes what changed as ONE op = ONE undo entry (SP-248 Q11).
    void beginDrag(const QString& projectID);                // selected, raised on screen (written with the drag)
    void dragTo(const QString& projectID, double x, double y);   // within the soft bounds; never glides
    void endDrag();
    void rummage(const QString& projectID);                  // a shake: the core pushes the overlapped aside (SP-255 Q1)
    void scaleLocally(const QString& projectID, double scale);   // about its centre, on screen only
    void scrollScale(const QString& projectID, double notches);  // Ctrl+wheel: a run is one entry, 0.5 s after the last
    void revert(const QString& projectID);                   // Adjust Size… cancelled
    void commit(const QString& name, const QVariantList& extra = {});   // nothing changed: nothing written; `extra` rides along
    void moveBy(const QString& projectID, double dx, double dy);   // keyboard / AT-SPI: one entry, glides
    void setScale(const QString& projectID, double scale);         // a menu's size: one entry, glides
    void bringToFront(const QString& projectID);
    void sendToBack(const QString& projectID);
    void remove(const QString& projectID);                   // forgets its place only (SP-254 Q7, amended); undoable

    // ---- The Trunk (SP-304, T-0940; the Mac's SP-296 Q9) -------------------------------------------------------------------
    [[nodiscard]] QList<Work> setAsideWorks() const;   // newest first
    // To the Trunk: nothing in the project changes; Undo puts it back exactly where it was. `withdraw`: its Hall editions go with it.
    void setAside(const QString& projectID, bool withdraw = false);
    // Not a recents entry still without its project's ID: it could not keep its place in the Trunk when it takes its real one.
    [[nodiscard]] static bool canSetAside(const QString& projectID) { return !projectID.startsWith(kPlaceholderPrefix); }
    void resume(const QString& id);   // Resume Production: back to the Keep's surface, where it was
    void resumeInstead(const QString& id);   // SP-314 Q10: it and the version in the Keep change places: one undo entry

    // ---- The Shelf (SP-256; the Mac's SP-249) ------------------------------------------------------------------------------
    [[nodiscard]] QStringList shelf() const { return shelf_; }          // front first
    [[nodiscard]] QString shelfSide() const { return shelfSide_; }      // "left" | "right"
    [[nodiscard]] bool shelfExpanded() const { return shelfExpanded_; }
    void setShelfExpanded(bool open);
    void placeOnShelf(const QString& projectID, int index = 0);       // its Keep place and scale stay for its return
    void returnToKeep(const QString& projectID, std::optional<QPointF> at = std::nullopt);   // in front; `at`: its new top-left
    void reorderShelf(const QString& projectID, int index);
    enum class ShelfOrder { Title, LastModified, DateShelved, Extent, Form, PenName };
    void arrangeShelf(ShelfOrder order, bool descending);              // rewrites the order — one entry (SP-249 Q11)
    void setShelfSide(const QString& side);                            // a preference, not an undo entry (Q5)
    // A shelved work's CURRENT construction, for its spine (a form changed on the Shelf shows there at once).
    [[nodiscard]] QVariantMap spine(const QString& projectID) const { return spines_.value(projectID); }

    // ---- Organize… (SP-249 Q7) ---------------------------------------------------------------------------------------------
    struct OrganizeOptions {
        QString order = QStringLiteral("none"), group = QStringLiteral("none"), spacing = QStringLiteral("balanced");
        bool descending = false;
    };
    [[nodiscard]] OrganizeOptions organizeOptions() const;   // remembered on this device (SP-256 Q5)
    void organize(const OrganizeOptions& options);           // one undo entry; never shelves or resizes
    [[nodiscard]] QUndoStack* undoStack() const { return undo_; }

    // ---- Artwork (SP-257; the Mac's SP-250 / SP-251) ----------------------------------------------------------------------
    // A work's committed appearance, as its Folio draws it: the image the core keeps and its colours (the volumes behind take
    // the field, darker). What is drawn is ALWAYS the committed image (SP-250 Q10) — never a re-render.
    struct Art {
        QString entryID;
        QImage  image;
        QColor  field, fieldDark, ink;
        QString mode = QStringLiteral("glyph");   // "glyph" | "design" | "cover"
        QString style;                            // a glyph's: "mixed" | "kanji" | "rune" (for AT-SPI, SP-257 Q7)
        QPointF focus{0.5, 0.5};                  // a cover's, where it is cut (SP-251 D3)
    };
    [[nodiscard]] std::optional<Art> art(const QString& projectID) const;
    [[nodiscard]] QString artworkMode(const QString& projectID) const;   // "glyph" when it has none
    // T-0757 (SP-251 D4): a design arriving on a Folio is drawn stroke by stroke for kDrawInMs, then its image.
    static constexpr int kDrawInMs = 250;
    struct DrawIn { QVariantMap design; double progress = 0; };   // progress 0–1
    [[nodiscard]] std::optional<DrawIn> drawingIn(const QString& projectID) const;
    // Folio Artwork ▸ (SP-251 D2): each commits at once and adds ONE History entry; none is on the Keep's undo (SP-250 Q6).
    void anotherSymbol(const QString& projectID);                    // the mode it is in (from a cover, a glyph)
    void newArtwork(const QString& projectID, bool design);          // Glyph / Generated Design
    void commitCover(const QString& projectID, const QImage& image, QPointF focus);   // ≤ 1600 px already (Q4)
    // Use This Design: a new entry; `done` once it is written (the History reads itself again).
    void restoreArtwork(const QString& projectID, const QString& entryID, std::function<void()> done = {});
    // The History, oldest first (scrivi_artwork_history), read off the UI thread; `images` keyed by entryID.
    void readArtworkHistory(const QString& projectID, std::function<void(QVariantMap history, QHash<QString, QImage> images)> done);
    static constexpr int kMaxCover = 1600;
    // The image's average colour as the field, and an ink that reads on it (the Mac's `averageColour`).
    [[nodiscard]] static std::pair<QString, QString> averageColour(const QImage& image);
    static constexpr double kFieldDarken = 0.72;   // a volume behind takes its field ×0.72 (SP-250 Q7)

    // ---- Settings ▸ Keep and At startup (SP-258 Q7, Q8): this device's keep-preferences.json ---------------------------------
    // groundActivity · groundProminence · groundComplexity · weaveActivity · weaveDensity · weaveResponsiveness (SP-259 Q7) · rest ·
    // reduceMotion · artworkStyle · startup · destination.
    [[nodiscard]] QVariant preference(const QString& key, const QVariant& fallback = {}) const;
    void setPreference(const QString& key, const QVariant& value);   // shown at once
    void restoreKeepDefaults();   // Settings ▸ Keep only — never artwork, arrangement, History, startup (AC-S07)
    [[nodiscard]] QString startupBehavior() const;   // "resumeWorkspace" (default) | "previousDestination" | "keep"

    // ---- Reduce Motion (SP-258 Q6): GNOME's enable-animations, or Settings ▸ Keep's switch — either stills every Keep animation.
    [[nodiscard]] bool reduceMotion() const;
    void readSystemMotion();   // asks gsettings, off the UI thread; at launch and whenever the app becomes active

    // ---- The Ground (SP-258, T-0758; the Mac's SP-252) ------------------------------------------------------------------
    static constexpr int kGroundFrameMs = 50, kGroundRecomposeMs = 1200;
    [[nodiscard]] QVariantMap ground() const { return ground_; }     // scrivi_keep_ground for the works ON the Keep
    [[nodiscard]] QVariantMap previousGround() const { return previousGround_; }
    // While the works on the Keep have just changed: how far the old Ground has turned into the new (0–1).
    [[nodiscard]] std::optional<double> groundChange() const;
    [[nodiscard]] KeepGround::Style groundStyle(bool dark) const;
    // Something on the Ground or the Weave moves: ambient motion is on, or it is recomposing, or the Awakening is playing, or a
    // touch on the Weave has not settled (SP-258 Q9, SP-259 Q9).
    [[nodiscard]] bool groundMoves() const;

    // ---- The Weave (SP-259, T-0763/T-0764; the Mac's SP-253) -----------------------------------------------------------------
    [[nodiscard]] QVariantMap weave() const { return weave_; }       // scrivi_keep_weave for the same works, at Weave Density
    [[nodiscard]] QVariantMap previousWeave() const { return previousWeave_; }   // fading out while the Ground recomposes
    [[nodiscard]] double weaveActivity() const;   // 0 at Rest or under Reduce Motion; else Still 0 · Calm 1 · Lively 2.5
    // The hand (Q6): a passing disturbance (selection 1, a rummage's shake 1.4, growth 0.8) or one held under a dragged Folio,
    // relaxed on release; in surface units. Not ambient: it shows at Rest; none under Reduce Motion or Responsiveness Off.
    static constexpr double kTouchSpan = 1.6, kTouchRelax = 0.8;
    // SP-282: public, so the Hall's Weave answers the hand with the same envelope.
    struct WeaveTouch {
        QPointF at;
        double start = 0, strength = 1;
        bool held = false;
        double released = -1;   // seconds on touchClock_, once a held touch is let go
        [[nodiscard]] double envelope(double now) const;
        [[nodiscard]] bool ended(double now) const;
    };
    void stirWeave(QPointF at, double strength = 1);
    void holdWeave(QPointF at);
    void releaseWeave();
    // The touches now, each with how far it pushes (Responsiveness: Off 0 · Gentle 5 · Lively 11 px), at = surface units.
    [[nodiscard]] QList<KeepWeave::Touch> weaveTouches() const;

    // ---- The Awakening (SP-258, T-0759; R2-Q1, R2-Q2) --------------------------------------------------------------------
    static constexpr int kAwakeningMs = 2000, kGroundDrawMs = 1600;
    static constexpr int kWeaveDrawStartMs = 400;   // SP-259 Q8: the Weave's threads trace from here to kGroundDrawMs; nodes bloom last
    void awaken();          // once per launch, when the Keep is read, its Ground made and it is seen
    void endAwakening();    // where it is: everything shown at once
    [[nodiscard]] std::optional<double> awakeningMs() const;   // time into it, while it plays
    [[nodiscard]] double arrival(const QString& projectID) const;   // a Folio's arrival, 0–1 (1 once arrived or none)

    [[nodiscard]] QString appSupportRoot() const { return appSupportRoot_; }

    // The undo machinery (KeepModel.cpp): an entry's state is shared with the write that fills it.
    struct EntryState;
    void replay(const std::shared_ptr<EntryState>& entry);

signals:
    void changed();
    void errorRaised(const QString& message);
    // Emitted BEFORE a work goes onto (or off) the Shelf, so the window can capture where it is coming from (SP-256 Q3).
    void shelfTransfer(const QString& projectID, bool toShelf);
    // A told work's editions follow it: withdrawn when it is set aside so (redo too), shown again whenever it returns (Resume or Undo).
    void withdrawalChanged(const QString& projectID, bool withdrawn);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;   // a key or a click anywhere ends the Awakening

private:
    struct Refreshed;
    void refreshGround();
    [[nodiscard]] QString preferencesPath() const;
    struct Job {
        std::function<QVariantMap()> op;                                   // on the UI thread, when it is this job's turn
        std::function<QVariantMap(ScriviBridge&, const QVariantMap&)> work;   // on a worker
        std::function<void(const QVariantMap&)> done;                     // on the UI thread
    };
    // Every write to keep.json runs off the UI thread, ONE AT A TIME, in the order made — so a later undo waits for the write
    // that fills it (the Mac's `lastChange` chain).
    void enqueue(Job job);
    void runNext();
    void write(std::function<QVariantMap()> op, std::function<void(bool, const QVariantMap&, const QVariantMap&)> done);
    void record(const QString& name, const QVariantMap& op);   // writes `op` as one undo entry
    void place(const QString& projectID, double x, double y);
    [[nodiscard]] bool onSurface(const Work& w) const { return !shelf_.contains(w.id) && w.setAsideAt.isEmpty(); }
    void beginGlide(const QString& except = {});
    void apply(const QVariantMap& keep, bool glide = false);
    void rekey(const QList<Work>& now);
    void replaceKept(const QString& name, const QString& projectID, const QVariantMap& with);
    void refresh();
    void finishRefresh(const Refreshed& r);
    void animate(const QString& projectID, const QList<QVariantMap>& frames);
    void advanceFrames();
    void change(const QVariantMap& op, bool thenRefresh);   // a write that is not an undo entry
    void loadArt();
    void giveGlyphs();
    void commitGenerated(const QStringList& projectIDs, bool design);
    void startDrawIn(const QString& projectID, const QVariantMap& design);
    [[nodiscard]] QStringList takenColours(const QString& except) const;
    [[nodiscard]] QString artworkStyle() const;   // keep-preferences.json's artworkStyle; "" = Any (SP-257 Q2)

    QString                    appSupportRoot_;
    QList<Work>                works_;       // what the screen shows (a gesture changes it first)
    QHash<QString, Work>       committed_;   // what the core holds — what a gesture is written against
    QHash<QString, bool>       withdraws_;   // version → the writer's choice at Set Aside, this launch
    QStringList                shelf_;
    QString                    shelfSide_ = QStringLiteral("right");
    bool                       shelfExpanded_ = false;
    QHash<QString, QVariantMap> spines_;
    QHash<QString, Card>       cards_;
    QHash<QString, QVariantMap> folios_;
    QHash<QString, QVariantMap> ghosts_;
    QHash<QString, QList<QVariantMap>> pendingFrames_;   // growth still to show, per work
    QTimer                     frameTimer_;
    QString                    selected_;
    bool                       loaded_ = false;
    bool                       refreshing_ = false;     // [I-0432]: one read of the works at a time…
    bool                       refreshAgain_ = false;   // …and at most one waiting, which replaces its result
    QList<Job>                 jobs_;
    bool                       writing_ = false;
    QUndoStack*                undo_ = nullptr;
    QString                    dragging_;
    QTimer                     scrollRun_;
    QString                    scrollTarget_;
    QHash<QString, Work>       glideFrom_;   // where each Folio was shown when the glide began
    QElapsedTimer              glideClock_;
    QTimer                     glideTimer_;
    QHash<QString, Art>        art_;
    QSet<QString>              artLoading_;   // entryIDs being read
    QSet<QString>              glyphTried_;   // given an automatic glyph (or tried) this session — a failure is not retried
    struct Drawing { QVariantMap design; QElapsedTimer clock; };
    QHash<QString, Drawing>    drawing_;
    QTimer                     drawTimer_;
    QJsonObject                prefs_;   // keep-preferences.json as last read or written
    bool                       systemReducesMotion_ = false;
    QVariantMap                ground_, previousGround_;
    QVariantMap                weave_, previousWeave_;
    mutable QList<WeaveTouch>  touches_;
    QElapsedTimer              touchClock_;
    [[nodiscard]] bool weaveResponds() const;
    [[nodiscard]] QPointF centreOf(const QString& projectID) const;
    QElapsedTimer              groundChanged_;
    QString                    groundKey_;
    int                        groundGeneration_ = 0;
    bool                       awakened_ = false;
    QElapsedTimer              awakening_;
    QHash<QString, int>        arrivalOrder_;
    double                     arrivalStep_ = 0;
};
