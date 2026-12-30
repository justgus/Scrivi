#pragma once

#include <QHash>
#include <QPixmap>
#include <QSet>
#include <QList>
#include <QString>
#include <QWidget>

#include <functional>
#include <optional>
#include <utility>

#include "InspectorLayoutStore.hpp"

class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QTimer;
class QTabWidget;
class QToolButton;
class QVBoxLayout;
class HistorySection;
class QTextEdit;
class QTreeWidget;
class QTreeWidgetItem;
class ScriviBridge;

// SceneInspector — the Linux Scene Inspector panel.
//
// EP-024 / SP-078 (T-0318) built a UI SKELETON wired to no project data.
// EP-035 / SP-125 (T-0481–T-0483) gave it the scene's real objects — the first
// object surface the Linux app ever had. EP-035 / SP-126 (T-0485–T-0489) gives
// it the THREE-TAB SHELL it should always have had.
//
// A hideable, tabbed side panel docking to the RIGHT of the manuscript surface in
// EditorShell (the third pane of its QSplitter). Visibility is owned by
// EditorShell (setInspectorVisible), toggled from View ▸ Show Inspector (T-0320).
//
// ## ⚠️ "Scene Entities" was never a real tab
//
// SP-125 wired a tab named "Scene Entities". ⚠️ **That is the name of Apple's
// SP-090 PLACEHOLDER, which Apple itself deleted** — `SceneInspectorView.swift:6`
// records SP-090 as *"replaces the SP-090 placeholder (a single segmented tab
// over a stub 'Scene Entities' body)"*. ⚠️ **EP-024 copied the placeholder rather
// than its successor**, and SP-125 then wired the copy. It retires here.
//
// ## The three tabs, and two different orderings
//
// ⚠️ **DISPLAY order is Writing | Worldbuilding | Properties**, defaulting to
// Writing. That is Apple's `InspectorTab` DECLARATION order
// (InspectorCard.swift:19-22), which is what `allCases` — and therefore the tab
// bar (SceneInspectorView.swift:100) — iterates.
//
// ⚠️ **BUILD order was Writing → Properties → Worldbuilding** (user ruling): the
// cheap surfaces prove the shell before the expensive one sits on it. ⚠️ **These
// are different orderings and must not be conflated** — SP-126's own draft got
// the display order wrong by assuming they were the same.
//
// ⚠️ **The selected tab persists at PROJECT level and does NOT follow the scene.**
// Switching scenes reloads the current tab's content for the new scene; it never
// changes which tab is showing.
//
// ## The read path — ASK THE SCENE, never infer
//
// Mirrors Apple's ObjectCardModel.load() (Worldbuilding Object Model v0.2 §6)
// exactly, and for the same reason: nothing is inferred from scene text.
//
//   1. `listEdgesFor(sceneID)`  — the scene's edges, each carrying the far
//      endpoint already resolved (its ID, display name, kind, world and label).
//   2. `listObjects(root, "")`  — one listing per load, to confirm each far
//      endpoint and pick up its image path, rather than a lookup per edge.
//   3. Group by kind, with the kind partition DERIVED from ObjectKindScope
//      (T-0480) — never restated here.
//
// ⚠️ **The label travels on the edge ALREADY RESOLVED for the queried endpoint.**
// `listEdgesFor` does the direction projection in the core; recomputing it in Qt
// is the same defect class as restating the kind list, and it is explicitly
// called out as a known trap for this Epic.
//
// ⚠️ **A pending endpoint is absent from the object listing** — its world is
// away — so it CANNOT be confirmed against the index. Dropping unconfirmed edges
// would silently HIDE pending objects, which §7.2 forbids: show it, name it,
// refuse to modify it. A pending edge is admitted on its own `otherKind`, which
// is the binding's cached kind (Apple's I-0124: checking the CARD's kind instead
// of the far endpoint's put locations under Characters with a world away).
//
// ## Three distinct states, never one blank panel (T-0483)
//
// A scene with no objects, a world that is unavailable, an object that is
// pending, and a core that could not be reached are DIFFERENT conditions and are
// each explained in their own words. Absence is never deletion.
class SceneInspector : public QWidget
{
    Q_OBJECT

public:
    explicit SceneInspector(QWidget* parent = nullptr);

    // Hand the panel its project context. Called by EditorShell once the project
    // is open, before any scene is set. A null bridge or empty root leaves the
    // panel in its "no project" state rather than showing a bare empty list.
    void setContext(ScriviBridge* bridge, const QString& projectRootPath);
    // ✅ [I-0344] The same, with the project's layout already read on the load worker (no disk read on the main thread).
    void setContext(ScriviBridge* bridge, const QString& projectRootPath, const QVariantMap& layoutRead, bool layoutFailed);

    // ---- Persisted pane visibility (EP-043 / SP-145 T-0553, [I-0251]) -----
    //
    // ⚠️ THE PANEL OWNS THE LAYOUT DOCUMENT, SO IT OWNS THIS ACCESS. `EditorShell`
    // decides whether the pane is SHOWN (it owns the splitter); this class is the
    // only thing that can read or write `inspector-layout.json`.
    // ⛔ Do NOT move `layout_` to the shell to "simplify" this — one owner per
    // schema is the [I-0215] lesson, and the panel is that owner.
    //
    // ⚠️ Valid only AFTER setContext() has loaded the layout. Before that it
    // reports "not hidden", which is the correct default for a project with no
    // stored preference.
    [[nodiscard]] bool storedInspectorHidden() const { return layout_.inspectorHidden(); }

    // Record the writer's show/hide choice for THIS project. ⚠️ Called by the shell
    // when visibility actually changes, ⛔ never while restoring it (that would
    // rewrite the file with the value just read — the same trap `setSelectedTab`
    // avoids with a signal blocker at load).
    void setStoredInspectorHidden(bool hidden) { layout_.setInspectorHidden(hidden); }

    // [I-0255] — the timeline's and the Scene Navigator's stored choice. ✅ Same owner,
    // same document, same "never while restoring" rule as the inspector's above.
    [[nodiscard]] bool storedTimelineHidden() const { return layout_.timelineHidden(); }
    void setStoredTimelineHidden(bool hidden) { layout_.setTimelineHidden(hidden); }
    [[nodiscard]] bool storedNavigatorHidden() const { return layout_.navigatorHidden(); }
    void setStoredNavigatorHidden(bool hidden) { layout_.setNavigatorHidden(hidden); }

    // Follow the active scene. EditorShell routes BOTH the caret hook and the
    // scroll hook through selectNavigatorScene(), which is the single existing
    // active-scene notification point — the same hook the navigator highlight and
    // the timeline dot already use, so the inspector stays in sync without a
    // separate wiring.
    //
    // Re-entrant and cheap when the scene has not changed: a repeat of the
    // current sceneID is a no-op, so scroll traffic does not re-hit the backend.
    void setScene(const QString& sceneID);
    // EP-026 S3 ([SP-204]): the Writing tab's History section (the shell hands it the history and the caret).
    [[nodiscard]] HistorySection* historySection() const { return historySection_; }

    // SP-311 (T-0970): opens the Spyglass at a scene's origin; `done(false)`: its work is not in the Keep or the Trunk, or cannot be reached.
    // The Landing Page's to give: it has the Keep. Without it the button is not shown.
    using LookAtOrigin = std::function<void(const QVariantMap& origin, QObject* context, std::function<void(bool)> done)>;
    static LookAtOrigin& lookAtOrigin();

    // [SP-233] Apply Layout to All Scenes… needs every scene's ID; the shell owns the manuscript.
    void setAllSceneIDsProvider(std::function<QStringList()> provider) { allSceneIDs_ = std::move(provider); }

    // ✅ [I-0315]: the scene the panel shows was REMOVED (a merge, an undo of a paste) — drop it WITHOUT flushing, so no
    // note is written to a scene that is gone. The next setScene() loads its successor.
    void forgetScene(const QString& sceneID);

    // Re-read the current scene's objects from disk. For callers that changed the
    // graph or the object set behind the panel's back.
    void reload();

    // I-0193: `reload()` GATHERS on a worker thread; `applyReload` is the UI-thread
    // half that parses the payload and rebuilds the tree. ⚠️ Split so the blocking
    // core reads cannot freeze the UI -- measured at 1m42s against a dead share.
    struct ReloadPayload;
    void applyReload(const ReloadPayload& payload);
    void applyMetrics(const ReloadPayload& payload);   // T-0647

private:
    // The tabs, in Apple's DISPLAY order. Index order here IS the on-screen
    // order, so it must stay Writing, Worldbuilding, Properties.
    enum Tab { TabWriting = 0, TabWorldbuilding = 1, TabProperties = 2 };

    // Tab identifier as the layout file spells it, and the inverse. Kept next to
    // the enum so the two can never drift.
    static QString tabID(int index);
    static int     tabIndex(const QString& id);

public:

protected:
    // ⚠️ QTextEdit has NO editingFinished signal — unlike QLineEdit — so the
    // outline and todo fields commit on FOCUS-OUT, caught here. Without this
    // they only ever save when the scene changes, and a writer who types a note
    // and then clicks into the manuscript loses it. (Found by typing into the
    // real panel; the build was green and every smoke passed.)
    bool eventFilter(QObject* watched, QEvent* event) override;

signals:
    // A writer asked to open an object — by double-click or by the context menu
    // (T-0482: both affordances, no gesture-only path). EditorShell owns what
    // "open" means; this panel only reports the request.
    //
    // ⚠️ `worldID` is EMPTY for a project-scoped object and MUST be threaded
    // through every subsequent call — omitting it is how SP-104 blocked object
    // creation outright.
    // [SP-235]: the row's name and whether its world is away travel with it, so the detail view can NAME an object it
    // cannot read (I-0166) without calling into a dead volume.
    void openObjectRequested(const QString& objectKind,
                             const QString& objectID,
                             const QString& worldID,
                             const QString& displayName,
                             bool pending);

    // The bound worlds' display names, emitted after every SUCCESSFUL world read
    // (I-0193). ⚠️ EditorShell needs them to NAME a world in an error message
    // without calling the core -- see EditorShell::writerFacingError, where doing
    // so blocked ~102 s on a dead share. ✅ This carries names the panel has
    // ALREADY paid for, so it adds no core call.
    //
    // ⚠️ NOT emitted when the read fails: a failed listing must never be allowed
    // to CLEAR names that were valid a moment ago, which is precisely when the
    // writer most needs them.
    void worldNamesResolved(const QHash<QString, QString>& namesByWorldID);

private slots:
    void onItemActivated(QTreeWidgetItem* item, int column);
    // ⚠️ [SP-233]: one tree per kind card, so the menu is raised on the SENDER's tree.
    void onContextMenuRequested(const QPoint& pos);

    // Tab changed by the writer. Persists the choice at PROJECT level and loads
    // the newly-shown tab's content for the current scene.
    void onTabChanged(int index);

    // --- Writing tab (T-0487) -------------------------------------------
    // Each commits on focus-out / editing-finished rather than per keystroke:
    // a scene note is not worth a disk write per character, and the scene-switch
    // flush below is what guarantees nothing is lost.
    void showTags(const QStringList& tags);
    void addTag();
    bool saveTags(const QStringList& tags);   // false: not written, and nothing shown
    void onOutlineEdited();
    void onTodoEdited();

private:
    void setContext(ScriviBridge* bridge, const QString& projectRootPath,
                    const std::optional<std::pair<QVariantMap, bool>>& layoutRead);
    // One row as the panel renders it — the far endpoint of one of the scene's
    // edges, already resolved by the core.
    struct Entry {
        QString edgeID;
        QString objectID;
        QString kind;
        QString displayName;
        QString label;        // ⚠️ resolved BY THE CORE for this scene; never recomputed
        double  sortIndex = 0.0;
        QString worldID;      // "" = project-scoped
        bool    pending = false;
        QString pendingStatus;  // core's WorldStatus name when pending
        QString imagePath;      // [SP-234] A6: the core's thumbnail (or image) path; empty = none
    };

    HistorySection* historySection_ = nullptr;

    // Tab bodies, built once in the constructor.
    QWidget* buildWritingTab();
    QWidget* buildWorldbuildingTab();
    QWidget* buildPropertiesTab();

    // Load the scene's notes once and populate BOTH the Writing and Properties
    // tabs from that single read — they are two views of one `getSceneNotes`
    // result, so reading twice would be pure waste.
    void loadSceneNotes();
    // ✅ SP-197: fills both tabs from the notes part of the scene's one read (`reload`), on the UI thread.
    void applyNotes(const QVariantMap& notes, bool failed, const QString& why = {});

    // Enable/disable the Writing fields. ⚠️ Disabled IN FACT when the scene's
    // notes could not be read — typing into a field we failed to load would
    // save over notes we never saw.
    void setWritingEnabled(bool on);

    // ⚠️ Flush any pending Writing-tab edit to disk NOW. Called before the scene
    // changes, because the commit-on-focus-out model otherwise loses an edit
    // when the writer clicks straight from a note into another scene.
    void flushPendingEdits();

    // Rebuild the Worldbuilding cards from `entries_`, and its explained state.
    void rebuildTree();

    // ---- The card stacks ([SP-233]; Apple: `InspectorCardStackView.swift`) ----
    // Writing and Worldbuilding are each a column of the scene's cards, read from `inspector-layout.json` (`layout_`):
    // + adds a card, ⋯ holds the stack's sort and Apply Layout to All Scenes…, each card collapses and has ✕.
    struct StackUI {
        QString      stack;                 // "writing" | "worldbuilding" — the layout's keys
        QWidget*     cardsHost = nullptr;   // the column (scrolled); objectName "<stack>Cards"
        QVBoxLayout* cards     = nullptr;
        QLabel*      empty     = nullptr;   // "No cards yet. Use + to add one."
        QToolButton* add       = nullptr;
        QToolButton* options   = nullptr;
    };
    StackUI writingStack_;
    StackUI worldStack_;
    struct CardInfo {
        QString type;    // the card's typeID as the layout spells it (Apple's)
        QString title;
        QString kind;    // a Worldbuilding card's ObjectKind; empty for a Writing card
    };
    QWidget* buildStack(StackUI& ui);
    void rebuildStack(StackUI& ui);
    // The cards this build has for a stack. Worldbuilding's: one per world-scoped kind, DERIVED from the core.
    [[nodiscard]] QList<CardInfo> availableCards(const QString& stack) const;
    QWidget* objectCardBody(const QString& kind, const QString& title, QWidget* parent);

    // ---- The object verbs on a card ([SP-234], EP-059 A3–A6; Apple: `ObjectCard.swift`, `ObjectPickerView.swift`) ----
    // A card under construction or under edit. App-side ONLY until committed (§4.6): nothing is written before Create.
    // ⚠️ It belongs to the PANEL, not the card's widgets: a card is rebuilt on every read, and the draft outlives a scene
    // change (I-0119), so it carries the scene it was STARTED in.
    struct Draft {
        QString kind;
        QString title;          // the card's ("Characters")
        QString objectID;       // empty = a new object
        QString name;
        QString originalName;
        QString worldID;
        QString originSceneID;
        [[nodiscard]] bool isNew() const { return objectID.isEmpty(); }
        [[nodiscard]] bool hasUnsavedChanges() const { return name.trimmed() != originalName.trimmed(); }
    };
    std::optional<Draft> draft_;
    bool focusDraft_ = false;       // the editor takes focus once, when the draft opens
    bool promptShown_ = false;
    bool writingDraft_ = false;     // the draft's Create / Save is out; it clears when it lands
    QString objectError_;           // the last failed write, shown on its card until the next commit or discard
    QString objectErrorKind_;
    struct WorldInfo { QString worldID; QString name; QString status; };
    QList<WorldInfo> worlds_;       // from the scene's read (status for the New draft's default)
    QHash<QString, QPixmap> thumbnails_;   // path → 20 × 20, decoded off the UI thread
    QSet<QString> thumbnailsLoading_;

    QWidget* draftEditor(QWidget* parent);
    void startDraft(const QString& kind, const QString& title, const QString& name);
    void startRename(QTreeWidgetItem* item);
    void commitDraft();
    void discardDraft();
    void promptUnfinishedDraft();
    void openPicker(const QString& kind, const QString& title);
    void removeFromScene(QTreeWidgetItem* item);
    // Runs a write on a worker (the main thread is for UI only); `work` returns an error for the card, or empty.
    void runObjectWrite(const QString& kind, std::function<QString(ScriviBridge&)> work);
    void loadThumbnail(const QString& path);
    [[nodiscard]] bool kindIsWorldScoped(const QString& kind) const;
    [[nodiscard]] QString originSceneLabel() const;
    static QString singular(const QString& title);
    // ---- [SP-236] C4: the Sources card (Apple: `SourcesCard.swift`) — the sources this scene's OBJECTS cite, read-only ----
    struct SourceRow { QString sourceID; QString name; QStringList via; QString kind; };   // kind: source, or a cited passage (mark)
    QList<SourceRow> sourceRows_;
    QWidget* sourcesBody_ = nullptr;
    QListWidget* sourcesList_ = nullptr;
    QLabel* sourcesEmpty_ = nullptr;
    QTimer* sourceClick_ = nullptr;   // a click waits out the double-click interval: one gesture, one action
    int sourceClickRow_ = -1;
    [[nodiscard]] bool wantsCitations() const;
    void applySources(const ReloadPayload& payload);
    void showSourceCitation(int row);
    void openSource(int row);
    QWidget* parkedBodies_ = nullptr;          // the Writing cards' widgets while their card is not shown
    QHash<QString, QWidget*> writingBodies_;   // typeID → the widget the card shows
    std::function<QStringList()> allSceneIDs_;

    // Set the explanatory line beneath the tree. Empty text hides it.
    void setStatusLine(const QString& text, bool warning);

    // Writer-facing phrasing for a core WorldStatus name. Mirrors Apple's
    // WorldStatus.writerDescription (ScriviError.swift:115) word for word, so the
    // two platforms describe the same condition identically.
    //
    // ⚠️ Never says "missing" unless the core positively established it: a wrong
    // "missing" is materially worse than an honest "unavailable", because only
    // "missing" invites destructive remedies.
    static QString writerDescription(const QString& statusName);

    // Resolve a worldID to its display name for the pending line, falling back to
    // the ID. ⚠️ An unnamed world is still better than an unattributed warning.
    QString worldDisplayName(const QString& worldID);

    // ✅ SP-197: the read in flight. A newer reload() bumps it, so an older payload or its 400 ms "Loading…" cue is
    // dropped; `reloadAttempts_` counts reads lost to a moved revision (D4).
    int reloadGeneration_ = 0;
    int reloadAttempts_ = 0;
    // ✅ [SP-197] rig: ONE read out at a time. A reload() while it is out only marks it stale; when it lands, the scene
    // shown NOW is read. (Every scrolled-past scene's read used to run, each holding the project's disk lock, until
    // they filled the worker pool and a cut could not even be queued for 10 minutes.)
    bool readInFlight_ = false;
    bool rereadWanted_ = false;
    void startRead();
    void readMetrics();   // [I-0337]: after the cards fill, never before
    bool metricsInFlight_ = false;   // one at a time: each holds the project's lock ~1.4 s over the share
    QLabel* readCue_ = nullptr;   // [I-0337]: "Loading…" above the tabs, so every tab shows it (Apple: on every card)
    void setReadCue(const QString& text);

    QTabWidget*  tabs_    = nullptr;
    QLabel*      status_  = nullptr;   // the explained empty/pending/error line

    // --- Writing tab widgets (T-0487) ------------------------------------
    QWidget*    tagsBody_    = nullptr;   // [SP-314] I-0368: chips, "No tags yet." and "Add a tag…"
    QWidget*    tagChips_    = nullptr;
    QLabel*     noTags_      = nullptr;
    QLineEdit*  newTag_      = nullptr;
    QStringList tags_;
    QTextEdit*  outlineEdit_ = nullptr;
    QTextEdit*  todoEdit_    = nullptr;   // one item per line, "[x] " = done
    QLabel*     writingStatus_ = nullptr;

    // --- Properties tab widgets (T-0488) ---------------------------------
    // ⚠️ Every one is READ-ONLY IN FACT, not merely styled — see the .cpp.
    QLabel* propTitle_    = nullptr;
    QLabel* propWords_    = nullptr;
    QLabel* propChars_    = nullptr;
    QLabel* propCreated_  = nullptr;
    QLabel* propModified_ = nullptr;
    QLabel* propLinks_    = nullptr;   // T-0647: the scene's links
    QLabel* propProject_  = nullptr;   // T-0647: the Project and World sections
    QLabel* propStatus_   = nullptr;
    void showOrigin(const QVariantMap& origin);   // SP-311: where the scene's first words came from; empty: written here
    QVariantMap  origin_;
    QWidget*     originBox_  = nullptr;
    QLabel*      originSays_ = nullptr;
    QLabel*      originAway_ = nullptr;
    QPushButton* originLook_ = nullptr;

    // Guards the programmatic population of the Writing tab, so filling the
    // widgets from disk does not immediately look like a writer edit and
    // schedule a save.
    bool loadingNotes_ = false;
    // ✅ [I-0315]: the outline and to-do as last loaded or written — a commit writes only when the field differs, so a
    // scene switch writes nothing for notes nobody changed.
    QString loadedOutline_;
    QString loadedTodo_;

    ScriviBridge* bridge_ = nullptr;
    QString projectRootPath_;
    QString sceneID_;

    // Tab selection persists HERE, at project level (T-0486).
    InspectorLayoutStore layout_;

    QList<Entry> entries_;
    // worldID → display name, refreshed per load from listWorlds.
    QHash<QString, QString> worldNames_;
    // worldID → the package path resolution LOOKED AT, whatever the outcome
    // (`lastKnownPackagePath`; T-0419/[I-0137] carries it regardless of status).
    //
    // ⚠️ I-0182: `worldNames_` is filled ONLY when `listWorlds` SUCCEEDS, so when
    // the volume is down the map is empty and the status line named the world by
    // its raw `worldID` -- a UUID, in the very message whose job is to explain
    // the outage. ✅ The package's FOLDER NAME is readable, is what the writer
    // chose, and is what we tried to open, so it degrades far better than an ID.
    QHash<QString, QString> worldPaths_;
    // [SP-293] T-0663: the file facts, read once per project (fileInfoRoot_), and the last metrics, so either can redraw.
    QString fileInfoRoot_;
    QVariantMap fileInfo_;
    QVariantMap lastMetrics_;
    void renderProject();
    // Set when the last load failed outright, so an empty tree is never reported
    // as "no objects" when it is really "we could not read them".
    QString loadError_;
    // The edges read, but the object index did not. Rows are drawn from the graph
    // alone and are UNCONFIRMED — a distinct state from both "empty" and
    // "unreadable", and reported as its own sentence.
    bool indexUnreadable_ = false;
};
