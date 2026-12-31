#pragma once

#include <QHash>
#include <optional>
#include <functional>
#include <QList>
#include <QPointer>
#include <QSet>
#include <QString>
#include <QVariantMap>
#include <QWidget>

#include "AppEnvironment.hpp"
#include "OpenProjectRegistry.hpp"
#include "ProjectSession.hpp"
#include "FindBar.hpp"
#include "ManuscriptEditor.hpp"
#include "RangeVerify.hpp"
#include "SceneDocument.hpp"

class ProjectPreferences;
class NavigatorTree;
class QStandardItemModel;
class QStandardItem;
class QLabel;
class QLineEdit;
class QProgressBar;
class QTimer;
class QSplitter;
class ScriviBridge;
class WorldWarningStrip;
class ManuscriptEditor;
class HistoryCapture;
class QMenu;
class BufferService;
class ManuscriptPresenter;
class SceneInspector;
class ObjectDetailDialog;
class TimelinePanel;

// EditorShell — the Linux editor screen (SP-061 T-0235/0236, SP-062 T-0238…).
//
// Replaces EP-021's placeholder ProjectWindow. A native Qt Widgets screen with:
//   • a scene NAVIGATOR (QTreeView: chapter parent rows → scene child rows, in
//     manuscript order, live titles) — display + selection only (structure editing
//     is EP-023);
//   • a continuous VIEWPORT — every scene body concatenated into ONE
//     ManuscriptEditor / QTextDocument (undo disabled), with per-scene start offsets
//     kept in SceneDocument (the sceneStartMap seed).
//
// On load() it re-opens the project through its own ScriviBridge (the same
// endpoints EP-021's landing already used), reads the ordered scenes[] + the
// activeScene body from scrivi_open_project, then loops scrivi_open_scene for the
// remaining bodies, assembles the document, populates the navigator, and scrolls
// to the initial active scene.
//
// SP-062 (T-0238) makes the viewport EDITABLE: the ManuscriptEditor gates edits to
// stay inside scene bodies (boundary integrity), and this shell keeps the offset
// map in sync on every edit (contentsChange) and flags the touched scene dirty.
// Persisting those dirty scenes (scrivi_save_scene) is T-0239.
class EditorShell : public QWidget
{
    Q_OBJECT

public:
    // ⚠️ [SP-146] T-0559 — `env` is the app-global owner, or nullptr in tests.
    // ⛔ NOT owned here; it outlives this widget.
    explicit EditorShell(QWidget* parent = nullptr, AppEnvironment* env = nullptr);
    // ✅ [I-0310]: hides first, while the document the editor shows still exists (see the definition).
    ~EditorShell() override;

    // Open `projectPath` into the editor. `appSupportRoot` is the injected stable
    // path; `title` is the display title (from recents).
    //
    // ⚠️ T-0499 ([I-0195]): THIS IS NOW ASYNCHRONOUS AND RETURNS void. It used to
    // return bool, and the caller switched the view stack on that value -- which
    // it can no longer do, because the answer is not known when this returns.
    // ✅ Listen for `loadFinished(bool)` instead.
    //
    // ⚠️ WHY: the reads this performs are 1 openProject + ONE openScene PER SCENE,
    // all sequential and all blocking. On a slow mount that froze the UI for the
    // whole read with no progress and no way to cancel -- measured on the rig at
    // ~10x slower than local, and the cost is UNBOUNDED (worlds grow, a project
    // may bind several, and both may sit on slow network storage).
    // ⚠️ SP-144 ([I-0232] AC5) — `openedProject` is the envelope the LANDING
    // already obtained from `openProject`, handed over so this load does NOT open
    // the project a SECOND time.
    //
    // ⚠️ THE DEFECT IT REMOVES: the landing opened the project to decide whether
    // it was `ready`, then this method opened the SAME project again at full
    // cost. MEASURED: a second `openProject` costs ~79% of the first (196 → 155
    // filesystem calls), and NOTHING absorbed it — `ProjectIndex` accelerates
    // `openScene`, but `ProjectOpener` never consults it.
    //
    // ✅ THIS IS APPLE'S PROVEN SHAPE, NOT A NEW MECHANISM. `ProjectSession.loadAsync`
    // opens once on a worker and passes `result.scenes` straight into the scene
    // loop; Linux was the platform that had drifted.
    //
    // ⚠️ Pass an EMPTY map to open here instead — that path is retained because a
    // reload (`Scene ▸ …` structural edits) legitimately has no landing envelope
    // to hand over. ⛔ It must stay behaviourally identical to the handed-over
    // path; the only difference is WHO performed the open.
    void load(const QString& projectPath,
              const QString& appSupportRoot,
              const QString& title,
              const QVariantMap& openedProject = {});

    // [I-0285] How many times the timeline has been BUILT (past `reloadTimeline`'s guard). A load builds it once; the smoke
    // that opens a project asserts that, so the double build cannot return unnoticed.
    int timelineBuildCount() const { return timelineBuilds_; }
    // EP-053 S2a (SP-187): how many times this shell has loaded a project (a structural reload is one) — the baseline S2b
    // removes. `sceneDocument().builds()` counts the full document renders.
    int loadCount() const { return loads_; }
    // ✅ [SP-191] (tests): scenes with unsaved edits — after a structural edit, none (the core wrote every one it touched).
    int dirtySceneCount() const { return int(dirtyScenes_.size()); }
    const SceneDocument& sceneDocument() const { return sceneDoc_; }
    // SP-173 / I-0285 (AC4): how many timeline READS ran on the UI thread (`reloadTimeline`). A load reads it in the worker,
    // so a load alone leaves this at 0 unless the project changed under it.
    int timelineUiThreadReadCount() const { return timelineUiReads_; }

    // Flush any pending edits to disk immediately (T-0239). Called by the shell on
    // Close and by the host on app-quit so no edit is lost on the way out — the
    // Docker/VNC quit path in particular (the app is the container's foreground
    // process). Safe to call with nothing dirty (no-op).
    void saveDirtyScenes();

    // ⚠️ SP-144 — record the ACTIVE scene as the project's `lastWritingSurface`,
    // even when nothing is dirty. ✅ THIS IS APPLE'S `stampWritingSurface`
    // (`ViewportSceneLoader.swift:414`, from [I-0058]/[I-0131]); Linux never had it.
    //
    // ⚠️ WHY IT IS NEEDED NOW. `openScene` used to stamp the surface as a SIDE
    // EFFECT of reading a scene, and the viewport's bulk load called it once per
    // scene — which is the write amplification [I-0234] removed. ⛔ But Linux's
    // save path only writes DIRTY scenes, so without this a writer who NAVIGATES
    // and never edits would have nothing recording where they were, and reopening
    // would land them somewhere else.
    //
    // ✅ The backend stamps `lastWritingSurface` on every `saveScene`, so this
    // forces ONE save of the active scene. ⚠️ Cheap and bounded: one write on
    // close/quit, not one per scene on load.
    void stampWritingSurface();

    // Releases the core's in-memory state for the currently-open project (EP-039
    // T-0512). Call when the project is CLOSED (the landing page returns), not on
    // every scene change.
    //
    // ⚠️ Without this the core LEAKS ONE INDEX PER PROJECT OPENED: closing a project
    // and opening another leaves the first one's index resident for the life of the
    // process. ✅ A no-op when nothing is open, and never writes to the project —
    // everything released is derived and rebuildable from disk.
    void releaseProject();

    // ⚠️ [SP-146] T-0560 — the identity of the project this shell is showing, or
    // empty when none is loaded. ✅ Read by `ScriviWindow` for the window map and
    // for R3. ⛔ Reads the SESSION, not a widget.
    [[nodiscard]] QString currentProjectID() const { return session_.projectID(); }

    // ⚠️ [SP-147] T-0566 — what `session.ini` records for this window: the path the
    // project was opened from, and both splitters' current sizes. ✅ Read by
    // `ScriviWindow::closeEvent` BEFORE the project is released.
    [[nodiscard]] QString    currentProjectPath() const { return session_.projectPath(); }
    [[nodiscard]] QList<int> paneSizes() const;    // navigator | viewport | inspector
    [[nodiscard]] QList<int> outerSizes() const;   // panes above | timeline below

    // ⚠️ [SP-147] T-0567 — apply saved sizes. ✅ IGNORED unless the list has one
    // entry per pane and EVERY entry is positive: ⚠️ a pane that was HIDDEN when
    // the window closed recorded a ZERO, and navigator/inspector visibility is
    // session-scoped (T-0563) — ⛔ applying that zero to a now-VISIBLE pane would
    // collapse it. Defaults are the better fallback, as `SessionStore` rules for a
    // malformed list.
    void setPaneSizes(const QList<int>& sizes);
    void setOuterSizes(const QList<int>& sizes);

    // --- SP-077 menu-bar triggers (T-0310/T-0311) -------------------------
    //
    // Public entry points so the ScriviWindow menu bar can invoke the same operations
    // as the editor's keyboard shortcuts. Needed because the shortcut path is
    // unreliable over VNC (macOS swallows Ctrl-Shift-Backspace and Ctrl-Arrow) and a
    // menu action is a mouse-driven trigger that always reaches the app. Each simply
    // forwards to the corresponding existing handler / viewport slot; no new logic.
    void splitScene();     // Scene ▸ Split   (== Ctrl+Return)
    void mergeScene();     // Scene ▸ Merge   (== Ctrl+Backspace)
    void splitChapter();   // Chapter ▸ Split (== Ctrl+Shift+Return)
    void mergeChapter();   // Chapter ▸ Merge (== Ctrl+Shift+Backspace)
    void cutSelection();   // Edit ▸ Cut      → viewport cut()
    void copySelection();  // Edit ▸ Copy     → viewport copy()
    void applyFormat(ManuscriptEditor::Format format);   // Format ▸ … (SP-175) → viewport applyFormat()
    void find(FindCommand command);                      // Edit ▸ Find ▸ … (SP-176) → the find bar
    void pasteClipboard(); // Edit ▸ Paste    → viewport paste()

    // --- EP-026 S2 undo history (SP-178, T-0605) --------------------------
    // Edit ▸ Undo / Redo and Ctrl+Z / Ctrl+Shift+Z (the editor signals them). Applies the step the core returns —
    // Apple's `ManuscriptTextView.apply(step:)`: a barrier's notice, every scene's text, the caret, an immediate save, the
    // session-boundary warning. No-ops when no history is open.
    void undo();
    void redo();
    // EP-026 S3 ([SP-204]): Project ▸ Stale History Branches… ([SP-293] Q1/Q2: Archive, Delete Permanently…) — Apple's `StaleBranchesSheet`: scan (off the GUI
    // thread), list, and purge each only after its confirmation.
    void purgeStaleBranches();
    [[nodiscard]] bool canUndo() const;
    // ✅ [I-0302]: Edit ▸ Undo is available at a barrier too — the undo then shows the barrier's notice (Apple's rule).
    [[nodiscard]] bool undoAvailable() const;
    [[nodiscard]] bool canRedo() const;
    // Commits the pending typing now (Apple's `saveAllDirtyBlocking` flush). ✅ Called on every teardown BEFORE the dirty
    // scenes are saved; the history itself closes in `releaseProject()`, after them.
    void flushHistory();
    // ✅ [I-0305] (user, 2026-10-15: a close "must WAIT until the background process is completed"): true while a worker
    // is writing this project — the off-main scene saves, a Replace All, a structural step. `whenBackgroundWorkDone` runs
    // `then` on the GUI thread once none is left (at once when none is running).
    // EP-052 ([SP-195]): queued saves count while any is pending, but NOT while the queue is HELD ([SP-195] Q1 (a)) — those
    // cannot land until the drive is back, so a close or quit asks instead ([I-0322], `confirmDiscardingHeld`).
    [[nodiscard]] bool backgroundWorkInProgress() const { return backgroundWork_ > 0; }
    void whenBackgroundWorkDone(std::function<void()> then);
    // EP-052 [SP-195] Q1 (a): a save could not reach the disk; the core keeps it and retries it every 5 s.
    [[nodiscard]] bool writesHeld() const { return writesHeld_; }
    // [I-0322] (Apple: [T-0570]): before a close or quit, when any of `shells` holds writes that cannot land, asks the
    // writer. T-0628 (SP-315 Q8): the first choice keeps them on this computer. True to go on. Tests answer through `confirmHook`.
    enum class Held { Keep, Cancel, Lose };
    static bool confirmDiscardingHeld(QWidget* parent, const QList<EditorShell*>& shells, const QString& action);
    static inline std::function<Held(int unsaved, const QString& action)> confirmHook;
    // T-0628 (Q9): kept writing that could not be saved at the open. Tests read the text through `keptHook`.
    void askAboutKeptConflicts(const QString& title);
    static inline std::function<void(const QString& message, const QString& clipboard)> keptHook;
    // ── EP-048 S5a ([SP-182]): the project's settings — its type and Markup Hints ──
    // This project's preferences (nullptr until a load); Project ▸ Project Settings… edits them.
    [[nodiscard]] ProjectPreferences* preferences() const { return prefs_; }
    // View ▸ Show Markup Hints (absent = ON). A toggle re-presents only: no edit, no history event.
    [[nodiscard]] bool markupHints() const;
    void setMarkupHints(bool on);
    // For smokes: the open history, or nullptr.
    [[nodiscard]] HistoryCapture* history() const { return history_; }

    // --- EP-026 S5 copy buffers (SP-179, T-0606) --------------------------
    // Apple: the coordinator's `copyIntoBuffer` / `cutIntoBuffer` / `pasteFromBuffer`, reached from the chords
    // (Ctrl+N / Alt+N / Ctrl+Shift+N, the editor signals them), Edit ▸ … To/From Buffer and the Buffers palette.
    // `bufferID` is "1"–"9". Copy is no undo step; a cut and a paste are one each. Nothing selected / an empty slot → no-op.
    void copyIntoBuffer(const QString& bufferID);
    void cutIntoBuffer(const QString& bufferID);
    void pasteFromBuffer(const QString& bufferID);
    // --- EP-070 S2 (SP-305): the Trunk, while writing — Apple's `sendSelectionToTrunk` / `sendScenesToTrunk` ------
    // Set Aside (the text leaves the manuscript, ONE undo step the entry follows) or Send a Copy, of the selection or of
    // consecutive whole scenes: ONE Trunk entry, saved BEFORE the cut and taken back when there is no cut.
    void sendSelectionToTrunk(bool setAside);
    void sendScenesToTrunk(const QStringList& sceneIDs, bool setAside);
    void sendChapterToTrunk(const QString& chapterID, bool setAside);   // all its scenes, whatever the Navigator shows
    // --- EP-026 S4 structured paste (SP-180, T-0607; ✅ [SP-191] a Range) -----
    // Paste `range` (a `scrivi.range.v1`) at the caret, rebuilding its scenes and chapters — Ctrl+V of a cross-scene copy,
    // and Ctrl+Shift+N of a slot holding one. Apple: `pasteStructuredRange`. A selection is removed first, as its own undo
    // step ([SP-180] Q2); the paste is ONE range call off the GUI thread and ONE history node with the texts on both sides
    // of it ([I-0293]); the delta is applied (no reload) and the caret lands at the end of the pasted block.
    void pasteRange(const QJsonObject& range);
    // This project's slots (the palette shows the FRONT project's), or nullptr before a load.
    [[nodiscard]] BufferService* buffers() const { return buffers_; }

    // --- EP-035 AC3 Worlds surface (SP-127, T-0494) -----------------------
    //
    // Project ▸ Manage Worlds… — opens the Worlds dialog for THIS project.
    //
    // ⚠️ Lives on the shell rather than the window because the shell owns both
    // the bootstrapped bridge and the project path, and because it owns the
    // Scene Inspector that must be refreshed after a relink (I-0130). Reaching
    // into the shell from the window for all three would spread one concern
    // across two classes.
    // EP-058 S3 ([SP-211]): Who wrote “Title”? / Which of these authors are you? — over this window.
    void askAuthor(const QString& title);
    void manageWorlds();
    // [SP-231] D2 (Apple: `AppEnvironment.reconnectWorlds`): re-read this project's worlds and the links held toward
    // the away ones, on a worker, then refresh the warning strip and the Inspector. Coalesced: one read at a time.
    void refreshWorlds();
    // [SP-231] D3: View ▸ Show World Warnings (Apple: on by default, not saved) and the strip itself (tests).
    void setWorldWarningsVisible(bool visible);
    bool worldWarningsVisible() const;
    WorldWarningStrip* worldWarningStrip() const { return worldWarning_; }
    bool worldsRefreshSettled() const { return !worldsRefreshing_ && !worldsRefreshPending_; }   // tests

    // --- EP-024 Scene Inspector (SP-078, T-0319) --------------------------
    //
    // Show/hide the Scene Inspector panel (the third pane of the splitter, right
    // of the viewport). Hiding collapses the pane so the writing surface reclaims
    // the width (no dead space); showing restores Apple's default width. Visibility
    // is SESSION-scoped only — a member, not persisted to disk (mirrors Apple's
    // AppEnvironment.inspectorVisible). Driven by View ▸ Show Inspector (T-0320).
    void setInspectorVisible(bool visible);
    bool isInspectorVisible() const;

    // ⚠️ [I-0256] — THE SCENE NAVIGATOR'S VISIBILITY.
    //
    // ⛔ THERE WAS NO CONTROL FOR THIS AT ALL until 2026-09-29, and the reason is
    // worth keeping: ⚠️ on Apple the Navigator is a `NavigationSplitView` COLUMN
    // whose visibility belonged to SwiftUI, ⛔ not to the app — ✅ which is exactly
    // why it was [I-0203], *"the one pane a writer could not get back"*.
    // ⚠️ Linux's Navigator is a `QSplitter` PANE, so there was never an implicit
    // mechanism to expose; ✅ the control had to be built.
    //
    // ✅ USER RULING 2026-09-29: ⛔ do NOT invent a hide mechanism —
    // ⚠️ *"you can set its slider width to 0. That will be adequate."*
    // ✅ `setVisible(false)` on a COLLAPSIBLE splitter pane does exactly that.
    // Focus Mode (T-0556): only the manuscript shows. ⚠️ It COVERS the panes and changes none of their own settings, so ending
    // it shows whatever was showing.
    void setFocusMode(bool on);

    void setNavigatorVisible(bool visible);
    bool isNavigatorVisible() const;   // in Focus: what will show when it ends
    // [SP-226] (T-0657) Q6: View ▸ Expand All Chapters / Collapse All Chapters (the current chapter stays open).
    void expandAllChapters();
    void collapseAllChapters();
    QStringList expandedChapterIDs() const { return expandedChapters_.values(); }   // tests

    // [SP-230] E1 (Apple: the Navigator's title rule, [I-0327]): a scene's title; untitled, its first line as the page shows
    // it; blank, "Scene N" — its place in the manuscript. Every place Linux names a scene uses it.
    QString sceneName(int index) const;
    // [SP-230] E2 (Apple: Scene / Chapter / Project ▸ Go to …): the caret to the start or end of the scene or chapter it is
    // in, or of the manuscript, scrolled into view.
    enum class GoTo { SceneStart, SceneEnd, ChapterStart, ChapterEnd, ManuscriptStart, ManuscriptEnd };
    void goTo(GoTo where);
    // [SP-230] E3 (Apple: T-0569): the Navigator's search field (tests drive it), and whether body matches are in yet.
    QLineEdit* navigatorSearchField() const { return navSearch_; }
    bool navigatorSearchSettled() const { return navSearchPending_ == 0 && bodyMatchQuery_ == navigatorQuery(); }

    // --- EP-025 Timeline Panel (SP-079, T-0323) ---------------------------
    //
    // Show/hide the bottom Timeline strip (a resizable pane below the
    // navigator|viewport|inspector splitter). Session-scoped, default shown —
    // matching the inspector. Driven by View ▸ Show Timeline (T-0323).
    void setTimelineVisible(bool visible);
    bool isTimelineVisible() const;

    // Open the story-structure selector menu (SP-081, T-0330). Called from the
    // ScriviWindow View ▸ Story Structure… menu action; pops the built-ins + Remove
    // at the cursor and applies the choice. No-op if no project/timeline is loaded.
    void pickStoryStructure();

    // Import / Export the project timeline (SP-082, T-0345). Public triggers so the
    // File ▸ Import ▸ / Export ▸ Timeline… menu items can drive the same flows the timeline
    // panel's empty-area menu offers. Each forwards to the private slot (file dialog +
    // bridge). No-op if no project is loaded.
    void importTimeline();
    void exportTimeline();
    // [SP-206] File ▸ Export Archive… (Apple: `AppEnvironment.exportArchive`): this project, the world question when it
    // binds one, a save dialog for "<project>.inkwynarchive", the call on a worker with the progress row after 400 ms.
    // The caller has flushed the editor; the core drains the write queue.
    void exportArchive();
    // [SP-207] File ▸ Export ▸ Manuscript ▸ / Current Chapter ▸ and Copy as HTML (Apple: `AppEnvironment.exportManuscript` /
    // `copyManuscriptAsHTML`): `scrivi_export_manuscript` on a worker. [SP-215] The items are the scope and the format
    // (`markdown`, `html`, `docx`, `epub`, `pdf`; AC7) — `currentChapter`: the caret's chapter, no ePub. Copy asks (Q2) and
    // puts the HTML SOURCE (the body alone) on the clipboard as text. The caller has flushed the editor.
    void exportManuscript(const QString& format, bool currentChapter = false);
    void copyManuscriptAsHTML();
    // The chapter the caret is in, named as the editor names it; false when there is none (Current Chapter… is greyed).
    bool caretChapter(QString* chapterID = nullptr, QString* chapterName = nullptr) const;

private:
    // Copy as HTML: the whole manuscript, or the caret's chapter (asked only when there is one). False = cancelled; an
    // empty `chapterID` = the whole manuscript.
    bool askManuscriptScope(const QString& title, QString& chapterID, QString& chapterName);

protected:
    // Give the writing surface keyboard focus when the editor page becomes visible
    // (T-0246) — the QStackedWidget swaps to the editor after load(), so focusing
    // here (not just in load()) reliably lands focus on the QPlainTextEdit.
    void showEvent(QShowEvent* event) override;

signals:
    // The user asked to leave the editor (‹ Close). The shell returns to landing.
    void closeRequested();

    // T-0499 ([I-0195]): `load()` finished. `ok` is what `load()` used to return.
    // ⚠️ The caller MUST switch its view stack from here, not from load()'s return.
    void loadFinished(bool ok);

    // [SP-231] D2: the Worlds dialog's Reconnect Worlds — every open project re-reads its worlds (the window forwards it).
    void reconnectWorldsRequested();

    // [SP-191]: a structural edit (`runRangeEdit`) has landed — applied (`ok`) or not — and the editor takes input again.
    void structuralEditFinished(bool ok);

    // T-0500 ([I-0195]): progress through the per-scene body reads.
    //
    // ✅ DETERMINATE BY CONSTRUCTION, and this is a RULING, not an aspiration
    // (Sprint SP-128 §2a): `total` is `scenes[].size()`, which `openProject`
    // returns BEFORE the expensive per-scene loop begins. ⚠️ It is a COUNT, never
    // an estimate -- filesystem calls are deterministic and the package layout is
    // OURS. ⚠️ A spinner here would be a REGRESSION against a settled decision.
    //
    // ✅ [SP-178] Q1 (EP-026 S2): when the load also OPENS the undo history, `total` counts that too — 1 to open the
    // history log + 1 per scene validated against it — still known before the work starts. `scenes` is the scene count,
    // so the label can name the phase it is in.
    void loadProgress(int done, int total, int scenes);

private slots:
    // T-0500 ([I-0195]): update the determinate open-progress strip.
    // ⚠️ Queued from the worker thread — see the loadProgress signal.
    void onLoadProgress(int done, int total, int scenes);

    void onNavigatorActivated(const QModelIndex& index);
    // Right-click on a navigator row (T-0251): build a context menu with Delete for
    // the row under the cursor — scene rows and chapter rows both. `pos` is in the
    // navigator viewport's coordinates.
    void onNavigatorContextMenu(const QPoint& pos);
    // Document edit hook: reconcile the offset map, mark the touched scene dirty
    // (T-0238), and (re)arm the idle-save debounce (T-0239). Guarded against the
    // programmatic build in load().
    void onContentsChange(int position, int charsRemoved, int charsAdded);
    // Caret moved: if it crossed into a different scene, promote it active (which
    // saves the departing scene — the scene-switch leg of the T-0239 cadence).
    void onCursorMoved();
    // Viewport scrolled (T-0243): the visible scene becomes the active scene. Scroll
    // is the authority for "which scene is active"; crossing a boundary promotes the
    // newly-visible scene (and saves the departing one). Guarded against programmatic
    // scrolls (navigator click, promotion-driven moves).
    void onScrolled();
    // Ctrl+Return in the editor (T-0240): save the current scene, create a new one
    // after it in the same chapter, splice it into the document/map/navigator, and
    // drop the caret into its empty body.
    void onCreateSceneRequested();
    // Ctrl+Shift+Return in the editor (T-0261, I-0064): SPLIT the current chapter at
    // the caret (macOS ⌘⇧↩ parity, disk-correct). Creates a new chapter K after the
    // current chapter C, reassigns the scenes that followed the caret's scene into K,
    // splits the caret's scene head/tail when mid-scene, renumbers subsequent chapters,
    // and confirms first when a renumber will happen. No longer appends an empty chapter
    // at the manuscript end.
    void onCreateChapterRequested();
    // Ctrl+Backspace in the editor (EP-028 / T-0306, macOS ⌘⌫ parity): if the caret is
    // at the very START of a scene that is NOT its chapter's first scene, merge that
    // scene into the previous scene (bodies joined blank-line; the merged scene's files
    // removed). No-op at a scene's interior, at a chapter's first scene, or at the very
    // start of the manuscript. Reloads from disk (the merge relocated/removed files) and
    // re-anchors the caret at the survivor.
    void onMergeSceneRequested();
    // Ctrl+Shift+Backspace in the editor (EP-028 / T-0306, macOS ⇧⌘⌫ parity): if the
    // caret is at the START of a chapter's FIRST scene and that chapter is not the first
    // in the manuscript, merge the whole chapter into the previous chapter (every scene
    // relocated into the predecessor's folder, the emptied chapter removed — the atomic
    // I-0083 fix). No-op otherwise. Reloads from disk and re-anchors the caret.
    void onMergeChapterRequested();

    // --- EP-025 Timeline drag/picker (SP-080, T-0328) ---------------------
    // A timeline dot was dragged to `newOffsetMs` (TimelinePanel::dotDragged): open the
    // Time Delta Picker seeded with that offset, then commit + chain-propagate.
    void onDotDragged(const QString& sceneID, qint64 newOffsetMs);
    // Dot context-menu "Set Time Delta…" (TimelinePanel::setTimeDeltaRequested): open
    // the picker seeded with the scene's CURRENT offset (no drag).
    void onSetTimeDeltaRequested(const QString& sceneID);

    // Turn a core error into something a WRITER can act on. ⚠️ Only the
    // unavailable-world case is rephrased (it names a raw UUID otherwise);
    // everything else passes through verbatim, because inventing friendly text
    // for errors we have not seen would HIDE real faults.
    QString writerFacingError(int code, const QString& message) const;

    // --- EP-035 objects (SP-125, T-0482) ----------------------------------
    // A writer asked to open an object from the Scene Inspector — by double-click
    // or by its context menu. Both routes land here; the panel does not decide
    // what "open" means.
    //
    // [SP-235] B1: opens the object detail view (`ObjectDetailDialog`) over this window.
    //
    // ⚠️ `worldID` is EMPTY for a project-scoped object and must be threaded
    // through unchanged into every call that follows (SP-104).
    void onOpenObjectRequested(const QString& objectKind,
                               const QString& objectID,
                               const QString& worldID,
                               const QString& displayName,
                               bool pending);

public:
    // ✅ SP-290 Q7 (the Mac's SP-273 Q5): a mark's link followed into this project — its scene shown (the caret at its
    // start, as a navigator click), or its object opened (`kind` not empty). Waits for the load when it is still reading.
    void showLinked(const QString& otherID, const QString& kind, const QString& worldID, const QString& name);

private slots:

    // --- EP-025 story structure (SP-081, T-0330/0331/0332) ----------------
    // Band borders re-proportioned (TimelinePanel::bandProportionsChanged): apply the
    // new proportions to the current bands + persist via updateBandLayout.
    void onBandProportionsChanged(const QList<double>& proportions);
    // A dot was dragged onto a band label (TimelinePanel::sceneAssignedToBand): persist
    // via assignSceneToBand + refresh the strip.
    void onSceneAssignedToBand(const QString& sceneID, const QString& bandID);
    // Dot context-menu "Assign to Act…": pop a submenu of the current bands, then assign.
    void onAssignBandRequested(const QString& sceneID);
    // Dot context-menu "Unassign": clear the scene's band + refresh.
    void onUnassignBandRequested(const QString& sceneID);
    // SP-083 T-0338: persist the timeline zoom/pan for the open project (QSettings).
    void onTimelineViewStateChanged(double zoom, double panFraction);

    // --- EP-025 historical events + import/export (SP-082, T-0341/0342/0343) ---
    // A historical-event dot was dragged (TimelinePanel::historicalEventDragged): persist
    // the new absolute offset via updateHistoricalEvent + refresh.
    void onHistoricalEventDragged(const QString& eventID, qint64 newOffsetMs);
    // Empty-area "New Historical Event Here": open the editor dialog seeded at atOffsetMs,
    // then createHistoricalEvent + refresh.
    void onNewHistoricalEventRequested(qint64 atOffsetMs);
    // Historical-dot "Edit Historical Event…": open the editor dialog on the event, then
    // updateHistoricalEvent + refresh.
    void onEditHistoricalEventRequested(const QString& eventID);
    // Historical-dot "Delete Historical Event": deleteHistoricalEvent + refresh.
    void onDeleteHistoricalEventRequested(const QString& eventID);
    // Empty-area "Import Timeline…" (T-0342): pick a .scrivi-timeline.json → epoch-offset
    // dialog → importExternalTimeline + refresh.
    void onImportTimelineRequested();
    // Empty-area "Export Timeline…" (T-0343): exportProjectTimeline → save-as write.
    void onExportTimelineRequested();
    // Imported-row "Edit Epoch Offset…" (T-0342): re-run the offset dialog on an existing
    // import → updateImportedTimelineOffset + refresh.
    void onEditImportedOffsetRequested(const QString& timelineID);
    // Imported-row "Hide This Timeline" (T-0342): setImportedTimelineVisible + refresh.
    void onSetImportedTimelineVisible(const QString& timelineID, bool visible);
    // Imported-row "Remove Imported Timeline" (T-0342): removeImportedTimeline + refresh.
    void onRemoveImportedTimelineRequested(const QString& timelineID);

private:
    // T-0499 ([I-0195]) — everything the WORKER THREAD reads, carried back to the
    // UI thread in one payload.
    //
    // ⚠️ Plain data ONLY. This crosses a thread boundary, so it must hold no
    // widget, no model, and nothing owned by the UI thread (AsyncCall.hpp states
    // the rule; violating it is the classic way an async refactor introduces a
    // crash that only appears under load).
    // SP-173 / I-0285 (D3, D4): everything the timeline reads from the core, in ONE `scrivi_load_timeline` call. Fetched
    // on any thread (`fetchTimelineData`), applied on the UI thread (`applyTimelineData`), and only if `revision` is still
    // the project's revision — otherwise it describes a project that has since changed.
    struct TimelineData {
        bool    fetched  = false;
        qint64  revision = -1;
        QString epochLabel;
        struct StoryTime { qint64 gapMs = 0; qint64 durationMs = 0; QString bandID; };
        QHash<QString, StoryTime> storyTimes;    // EXPLICIT story times only; an absent scene is on the default chain
        QString eventsJSON;
        bool    hasStructure = false;
        QString structureID;
        QString bandLayoutJSON;
        QVariantMap imported;                     // the importedTimelines part, as listImportedTimelines returns it
    };
    static TimelineData fetchTimelineData(ScriviBridge* bridge, const QString& projectRootPath);
    // `{storyTimes:[…]}` (either endpoint's shape) → sceneID → explicit story time.
    static QHash<QString, TimelineData::StoryTime> storyTimesOf(const QVariantMap& part);
    void applyTimelineData(const TimelineData& data);
    // ✅ [SP-191]: what the panel was last built from — a structural edit re-reads only the story times and rebuilds from
    // this with them replaced (the events, structure and imported rows do not change with the manuscript).
    TimelineData timelineData_;

    struct LoadPayload {
        bool                       ok = false;
        QString                    failureMessage;   // writer-facing, already composed
        QString                    projectID;
        QString                    activeSceneID;
        QList<SceneDocument::Input> inputs;          // assembled, bodies included
        int                        restoredAnchor = 0;
        int                        restoredFocus  = 0;
        TimelineData               timeline;         // SP-173 (D4): read in the worker, after the bodies
        // EP-026 S2 ([SP-178] Q1): the undo history was opened (and every scene validated) IN THE WORKER. ⛔ Only on a
        // project's FIRST load — a structural reload keeps the history it has (`scrivi_history_open` would mint a new
        // session and drop the pending edit).
        bool                       historyRequested = false;
        bool                       historyOpened    = false;
        // EP-048 S5a ([SP-182]): `project.json`'s title and `project-settings.json`, read in the worker.
        QString                    projectTitle;
        QVariantMap                settings;
        // ✅ [I-0344] read in the worker too: the build on the UI thread read them from disk (0.6 s, and 1.8 s waiting for
        // the project lock behind an Inspector read, on dumas over a share).
        QVariantMap                inspectorLayout;
        bool                       inspectorLayoutFailed = true;
        QVariantMap                buffers;
        // EP-058 S3 ([SP-211]): the open's writing-as author and the question it asks ("none" | "nameAuthor" | "chooseAuthor").
        QVariantMap                writingAs;
        QString                    authorPrompt;
        QStringList                expandedChapterIDs;   // [SP-226]
    };

    // T-0500: stop the delayed reveal and hide the strip. ⚠️ Must run on EVERY
    // exit from a load -- success, failure and timeout alike -- or a finished
    // load leaves a stalled bar on screen claiming to still be working.
    void hideLoadProgress();

    // Phase B: build the document from an already-read payload. ⚠️ UI THREAD ONLY.
    void applyLoadedProject(const QString& projectPath,
                            const QString& appSupportRoot,
                            const LoadPayload& payload);

    // Load the imported-timeline rows into the panel (T-0342) from the importedTimelines part of the timeline read
    // (SP-173: no call of its own). Called from applyTimelineData.
    void reloadImportedTimelines(const QVariantMap& li);
    // Absolute path to the timeline view-state INI. Lives INSIDE the app-support root
    // (not the default ~/.config) so it survives the Docker/VNC container's --rm restart,
    // which only bind-mounts app-support (T-0338 persistence fix). Empty appSupportRoot_
    // → empty (persistence disabled). Keyed inside by projectID.
    QString timelineViewStatePath() const;
    // Select the navigator row for `sceneID` (highlight only; no scroll, no caret).
    // Used both by a click and by the scroll-driven active-scene follow.
    void selectNavigatorScene(const QString& sceneID);
    // EP-052 ([SP-195]): QUEUES one scene's save; the scene stays in dirtyScenes_ until its outcome says it was written
    // with the text it still holds. Returns true when queued.
    bool saveScene(int segmentIndex);
    // One `scrivi_enqueue_save_scenes` call: {segment index, caret anchor, caret focus, scroll} per scene.
    struct QueuedSaveEntry { int index; long long anchor; long long focus; double scroll; };
    bool enqueueSaves(const QList<QueuedSaveEntry>& entries);
    QueuedSaveEntry saveEntryFor(int segmentIndex) const;   // the caret scene carries its caret and scroll
    // One waiter at a time, on a worker: `scrivi_wait_for_writes`, its outcomes applied on the GUI thread.
    void startWaiting();
    void applyWriteOutcomes(const QVariantMap& wait);
    void setQueueCounted(bool counted);   // the queue as ONE piece of background work, for a close or quit
    // (Re)populate the navigator tree from the current SceneDocument segments.
    void rebuildNavigator();
    // [SP-230] E1: one scene's row follows her typing.
    void refreshSceneName(int index);
    // [SP-230] E3
    QString navigatorQuery() const;
    void onNavigatorSearchChanged();
    void searchSceneBodies();
    void applyNavigatorFilter();
    // [SP-226] (T-0657): the Navigator's chapters — open are the writer's own (`expandedChapters_`) and the current one.
    void applyChapterExpansion();
    void onChapterExpanded(const QModelIndex& index);
    void onChapterCollapsed(const QModelIndex& index);
    void writeExpandedChapters();   // Q2: on every change, on a worker; one at a time, the latest last

    // --- EP-025 Timeline (SP-079, T-0322/T-0324) --------------------------
    // ✅ SP-173 / I-0285: ONE core call (`scrivi_load_timeline`) instead of ~2 per scene; see TimelineData.
    // Rebuild the Timeline panel's dots from the current segments + the backend
    // story-time: epoch label from the timeline settings, then per-scene gapMs +
    // durationMs from the explicit story times, run through the default gap chain
    // (offset[i] = prevEnd + gapMs[i]) to get each dot's story-time offset — mirroring
    // Apple's TimelineViewModel.load + recomputeAllOffsets. Called on load() and after
    // any structural change so the strip tracks the manuscript. Guarded by loading_
    // (no work mid-assembly beyond the final call). Also caches per-scene
    // offsetMs/durationMs into timelineOffsets_/timelineDurations_ for the picker flow.
    void reloadTimeline();
    void rereadTimelineOffThread(int attempts);   // ✅ SP-197: the load's stale timeline, read again on a worker

    // Shared picker flow (SP-080, T-0328): open the Time Delta Picker for `sceneID`
    // seeded with `seedOffsetMs`, then apply the result — write the scene's story-time
    // via setSceneStoryTime (manual placement or reset-to-default). Later scenes are not
    // re-saved ([I-0329]): reloadTimeline derives their offsets from the gap chain.
    // Rebuilds the strip. No-op if the sceneID is unknown.
    void showTimeDeltaPicker(const QString& sceneID, qint64 seedOffsetMs);

    // Story-structure selector (SP-081, T-0330): show a menu of the built-in structures
    // + "None (Remove)" and apply the choice (setStoryStructure / removeStoryStructure),
    // then refresh the strip. Anchored at `globalPos` (the menu button / bar action).
    void chooseStoryStructure(const QPoint& globalPos);
    // Move the caret to the start of segment `index`'s body and center it; also
    // reflects the selection in the navigator. Updates activeSegment_.
    void moveCaretToSegment(int index);
    // The segment whose body occupies the vertical MIDDLE of the viewport — the
    // "visible scene" (Apple's midpoint-of-viewport rule). -1 if none/undeterminable.
    int visibleSceneIndex() const;
    // Single writer for the active scene (T-0243): if `newSeg` differs from
    // activeSegment_, save the departing dirty scene(s) and set activeSegment_.
    // Both the caret hook and the scroll hook route through here so they never
    // double-drive or double-save. No-op if newSeg is invalid or unchanged.
    void promoteActiveScene(int newSeg);

    // --- EP-023 delete (T-0251/T-0252) ------------------------------------
    // Delete the scene with `sceneID` after a confirmation dialog: drop it from disk
    // (scrivi_delete_scene), splice it out of the document/map/navigator, and if it was
    // the active scene, promote the nearest remaining scene + refocus the editor.
    void deleteSceneByID(const QString& sceneID);
    // Delete `chapterID` and ALL its scenes after a confirmation that names the count:
    // scrivi_delete_chapter, splice every member out, then re-anchor the active scene.
    void deleteChapterByID(const QString& chapterID);
    // Shared post-delete fixup: rebuild the navigator, then (if the previously active
    // scene is gone) promote `fallbackSeg` clamped into range as active, move the caret
    // to its start, and refocus the editor. `previouslyActiveSceneID` is checked
    // against the surviving segments to decide whether re-anchoring is needed.
    void afterStructuralRemoval(const QString& previouslyActiveSceneID,
                                int fallbackSeg);

    // --- EP-023 rename (T-0255) -------------------------------------------
    // Rename the scene with `sceneID`: prompt (QInputDialog) pre-filled with the current
    // title, call the bridge (sidecar `title`), update the map + navigator label. A
    // blank/whitespace title clears the custom title (navigator then falls back to the
    // first prose line).
    void renameSceneByID(const QString& sceneID);
    // Rename `chapterID`: prompt pre-filled with the current chapter title, call the
    // bridge on the chapter's metadata path, update every member's `chapterTitle` +
    // rewrite the live heading in place. Blank/whitespace → falls back to "Chapter N".
    void renameChapterByID(const QString& chapterID);
    // Editor focus back to the writing surface after a modal rename dialog closes.
    void refocusEditor();
    // Re-fetch the backend-derived scene + chapter titles from scrivi_open_project and
    // apply them to the SceneDocument (scene labels via setSceneTitle; each chapter's
    // title via setChapterTitle, which also rewrites the live heading in place). Used
    // after a rename so the live navigator/heading match exactly what a reload shows —
    // including the fallback chain (blank custom title → first prose line / "Chapter N"),
    // which ScriviCore owns. Runs under the loading_ guard (no dirty churn).
    void applyDerivedLabels();

    // --- EP-023 scene reorder (T-0260 / SP-067, AC4) ----------------------
    // A navigator scene row was dropped: move the dragged scene into targetChapterID
    // right after afterSceneID (empty = first in the target chapter). Saves dirty
    // scenes, calls scrivi_reorder_scene, re-splices via SceneDocument::moveScene,
    // renumbers created chapters (I-0063), rebuilds the navigator, and restores the
    // caret/active scene to the moved scene.
    void onSceneDropped(const QString& draggedSceneID,
                        const QString& targetChapterID,
                        const QString& afterSceneID);

    // --- SP-073 chapter reorder (T-0295, AC5) -----------------------------
    // A navigator chapter row was dropped: move the dragged chapter — as a container
    // with all its scenes — to sit right after afterChapterID (empty = manuscript
    // front). Saves dirty scenes, calls scrivi_reorder_chapter, refreshes the moved
    // chapter's stale paths from the reorder envelope (the reorder reslugs the
    // chapter's folder — I-0074/I-0079 class), re-splices via
    // SceneDocument::moveChapter, renumbers created chapters (I-0063), rebuilds the
    // navigator, and keeps the active scene anchored.
    void onChapterDropped(const QString& draggedChapterID,
                          const QString& afterChapterID);

    ScriviBridge*       bridge_    = nullptr;   // owns its own bootstrapped bridge
    ManuscriptEditor*   viewport_  = nullptr;
    FindBar*            findBar_   = nullptr;   // SP-176: above the manuscript, hidden until Find
    // EP-048 (SP-166): draws the manuscript (escapes hidden, headings + emphasis rendered). Child of this
    // shell; attached to the document only between loads, so a load highlights ONCE, with a current scene map.
    ManuscriptPresenter* presenter_ = nullptr;
    NavigatorTree*      navigator_ = nullptr;
    // [SP-230] E3: the Navigator's column (the search field over the tree) and its search.
    QWidget*            navigatorPane_ = nullptr;
    QLineEdit*          navSearch_ = nullptr;
    QLabel*             navSearching_ = nullptr;   // "Searching…" while the page's text is not built yet (Q4)
    QSet<QString>       bodyMatches_;              // scene IDs whose body matches `bodyMatchQuery_`
    QString             bodyMatchQuery_;
    int                 navSearchGeneration_ = 0;
    int                 navSearchPending_ = 0;
    QStandardItemModel* navModel_  = nullptr;
    QLabel*             errorLabel_ = nullptr;
    // T-0500 ([I-0195]) — the DETERMINATE project-open progress strip.
    //
    // ⚠️ Shown only while a load is in flight, and only once it has lasted long
    // enough to be worth mentioning: a local project opens in well under a
    // second, and flashing a bar for 200 ms is noise, not information.
    QWidget*      progressRow_   = nullptr;
    QProgressBar* progressBar_   = nullptr;
    QLabel*       progressLabel_ = nullptr;
    QTimer*       progressDelay_ = nullptr;
    QTimer*             saveTimer_ = nullptr;   // idle-save debounce (~1.5s)
    QSplitter*          splitter_  = nullptr;   // navigator | viewport | inspector
    SceneInspector*     inspector_ = nullptr;   // EP-024 right-side panel
    QPointer<ObjectDetailDialog> detailDialog_;
    bool loaded_ = false;   // SP-290: loadFinished(true) has fired   // [SP-235] the open object detail view, if any
    // World display names, cached from every SUCCESSFUL listWorlds (I-0193).
    //
    // ⚠️ WHY THIS EXISTS: writerFacingError() used to call listWorlds() to
    // recover a world's NAME for its message. That call runs on the UI thread
    // and only ever fires when a world is ALREADY known unusable -- so it hit a
    // dead share EVERY time it executed, blocking ~102 s while composing the
    // sentence explaining that very failure. The error handler froze the app to
    // explain the error.
    //
    // ✅ The name is knowable WITHOUT the volume: it is cached in the project's
    // own binding, which is local. Reading it from here is a hash lookup, and the
    // volume is by definition ABSENT when the message matters.
    QHash<QString, QString> worldNames_;
    QSplitter*          outerSplitter_ = nullptr;  // (panels) above | timeline below
    TimelinePanel*      timeline_  = nullptr;   // EP-025 bottom strip
    // Per-scene story-time cached on each reloadTimeline (SP-080): sceneID → resolved
    // offsetMs / durationMs. Feeds the picker (previous-scene-end anchor + current
    // duration) without re-hitting the backend.
    QHash<QString, qint64> timelineOffsets_;
    QHash<QString, qint64> timelineDurations_;

    // Current story structure (SP-081), cached on each reloadTimeline: the structureID
    // and the band layout JSON as persisted. Empty structureID = no structure. The
    // border-drag re-proportion (T-0331) edits + re-persists this layout.
    QString currentStructureID_;
    QString currentBandLayoutJSON_;

    // Historical events cached on each reloadTimeline (SP-082, T-0341): eventID → its
    // record, so the Edit dialog + a drag re-time can read title/description/offset
    // without a re-fetch. (Tags are read from disk on demand — the list drops them.) A
    // local struct keeps TimelinePanel forward-declared in this header (it's only used
    // as a pointer otherwise).
    struct HistEventCache {
        QString title;
        QString description;
        qint64  offsetMs = 0;
        // ⚠️ T-0542 / [I-0241]: tags come from the LIST PROJECTION now.
        // ⛔ They used to be re-read off disk per lookup by
        // `readHistoricalEventTagsFromDisk`, which listed and parsed EVERY file in
        // `objects/historical-events/` to recover this one field — and returned an
        // EMPTY list on any failure, so the drag path could silently erase them.
        QStringList tags;
    };
    QHash<QString, HistEventCache> histEvents_;
    // --- PER-PROJECT STATE — now owned by ProjectSession (SP-145, T-0551) ---
    //
    // ⚠️ THE STATE BELOW MOVED INTO `session_`. ✅ The members that follow are
    // REFERENCES INTO IT, deliberately keeping their original names.
    //
    // ⚠️ WHY REFERENCES AND NOT `session_.projectPath()` AT EVERY CALL SITE:
    // ⛔ there are ~300 uses of these seven members across 2,783 lines. ✅ Rewriting
    // every one would produce a diff in which a genuine behaviour change is
    // invisible — and [SP-145]'s ONE mandate is that it is behaviour-preserving
    // (⚠️ [EP-018]'s equivalent Sprint, T-0192, carried the same word).
    // ✅ Binding the names instead means the state genuinely lives in the session —
    // which is what [SP-146] needs — while every existing statement still reads,
    // and provably does, exactly what it did before.
    //
    // ⚠️ THE REFERENCES ARE NOT THE END STATE. ✅ [SP-146] gives each window its own
    // session; at that point these bindings are replaced by whatever the window
    // holds. ⛔ Until then they are the seam, and they are cheap to remove because
    // the names are unchanged.
    //
    // ⚠️ ORDER MATTERS: `session_` is declared FIRST so the references below are
    // bound to a live object in the constructor's init list. ⛔ Do not reorder.
    ProjectSession      session_;

    // --- The app-level owner (SP-146, T-0559) -----------------------------
    //
    // ✅ THE REGISTRY MOVED OUT. ⛔ It used to be an `OpenProjectRegistry` MEMBER
    // here, which [SP-145] flagged as a known seam: a per-shell registry cannot
    // answer R3 across windows, which is the entire point of having one.
    //
    // ⚠️ `env_` is the app-global owner (`AppEnvironment`), constructed in `main()`
    // and handed down. ⛔ NOT owned by this widget — it outlives every shell.
    // ✅ Apple's shape exactly: every reader of the registry is inside the app
    // environment, and the window is merely handed what it needs.
    //
    // ⚠️ MAY BE NULLPTR IN TESTS. ✅ Several smoke binaries construct an
    // `EditorShell` directly with no app environment; ⛔ they never exercise the
    // registry, so every use below is guarded rather than assumed.
    AppEnvironment*     env_ = nullptr;

    // [SP-231] D3: the world-warning strip over the manuscript's bottom edge, and D2's one-at-a-time read.
    WorldWarningStrip*  worldWarning_ = nullptr;
    bool       focusMode_ = false;       // T-0556
    QList<int> focusPaneSizes_;          // the splitters as they were before Focus
    QList<int> focusOuterSizes_;
    bool                worldsRefreshing_ = false;
    bool                worldsRefreshPending_ = false;

    SceneDocument&      sceneDoc_ = session_.sceneDoc();

    // Identity of the open project, stashed on load() for the save path.
    // ⚠️ `projectID_` is the project's IDENTITY ([R-Q2]) — the registry and, in
    // [SP-147], the persisted geometry both key by it. `projectPath_` RESOLVES it.
    //
    // ⚠️ THESE FOUR ARE BOUND BY REFERENCE TOO, AND THAT NEEDS A WORD. A `QString&`
    // to a member of `session_` cannot be RESEATED — so every write through it
    // writes into the session, which is exactly the intent. ✅ `session_` is never
    // replaced (it is reset in place by `resetForLoad()`), so the bindings stay
    // valid for the shell's whole life. ⛔ If [SP-146] ever swaps the session
    // OBJECT rather than resetting it, these references must go first — they are
    // the seam, and that is the moment to remove them.
    QString&            projectID_      = session_.projectIDRef();
    QString&            projectPath_    = session_.projectPathRef();
    QString&            appSupportRoot_ = session_.appSupportRootRef();

    // Dirty-scene tracking (T-0238): sceneIDs whose body changed since the last
    // save. saveDirtyScenes() (T-0239) drains this set. Populated by onContentsChange.
    QSet<QString>&      dirtyScenes_ = session_.dirtyScenes();

    // The segment index the caret last sat in — so onCursorMoved can detect a
    // scene switch and save the departing scene. -1 = none yet.
    int&                activeSegment_ = session_.activeSegmentRef();

    // True while load() is programmatically assembling the document, so the
    // contentsChange / cursor hooks ignore those (non-user) events.
    bool                loading_ = false;
    int                 timelineBuilds_ = 0;   // [I-0285] see timelineBuildCount()
    int                 loads_ = 0;            // EP-053 S2a: see loadCount()
    int                 timelineUiReads_ = 0;  // [I-0285] see timelineUiThreadReadCount()

    // Guard against a scroll↔selection feedback loop (T-0243/T-0244): set while the
    // shell is programmatically scrolling/selecting the viewport (navigator click,
    // caret move) so onScrolled doesn't re-promote/re-scroll off its own change.
    bool                programmaticViewportChange_ = false;
    bool                applyingHistory_ = false;   // [I-0339]: an undo's scene edits — the caret/scroll hooks stay out

    // ⚠️ SP-145 / T-0553 ([I-0251]) — set while RESTORING the persisted pane
    // visibility at load, so `setInspectorVisible` records the value on the session
    // WITHOUT writing it straight back to disk.
    // ⛔ Without this, every project open rewrites `inspector-layout.json` with the
    // value it just read — a pointless write on the open path, which is exactly the
    // class [I-0234] removed (a per-scene write that made small projects slow).
    // ✅ Same shape as `loading_` and `programmaticViewportChange_`: a "this change
    // is MINE, not the writer's" flag, which is how this shell already distinguishes
    // programmatic from user-driven change.
    bool                restoringPaneVisibility_ = false;

    // --- EP-026 S2 undo history (SP-178, T-0605) --------------------------
    // ✅ Owned here, not by `session_`: `ProjectSession` holds state and never talks to the core; this does.
    // Created on a project's first load; closed and released in `releaseProject()`.
    HistoryCapture*         history_ = nullptr;
    QPointer<QMenu>         branchChooser_;            // EP-026 S3: the open branch chooser, if any
    bool                    branchMarksScheduled_ = false;
    // EP-026 S5 (SP-179): this project's copy buffers — owned here for the same reason as `history_`. Created on load,
    // released in `releaseProject()`.
    BufferService*          buffers_ = nullptr;
    // [SP-187] Q2: an old `structuredCut` node's redo cuts what its undo's paste inserted — kept for this window's session
    // only (Apple: `oldCutRedo`). Keyed by caret scene | caret byte | fragment.
    QHash<QString, QString> oldCutRedo_;
    // Each scene's text as history last saw it — the "text before" of the next report (Apple keeps the text before the
    // edit, `preEditText`; Qt's `contentsChange` arrives AFTER the change). Refilled on every load.
    QHash<QString, QString> historyText_;
    // The caret move this turn came from an edit (Apple's `editInFlight`); cleared when the event loop turns.
    bool                    editInFlight_ = false;
    // `applyLoadedProject` is placing the caret — not a writer's move, never reported (see there).
    bool                    applyingLoad_ = false;
    // [SP-226] (T-0657): the chapters the writer opened herself, on this device, and the chapter the Navigator follows.
    QSet<QString>           expandedChapters_;
    QString                 navCurrentChapterID_;
    bool                    applyingChapterExpansion_ = false;   // our own expand()/collapse() are not her choice
    bool                    expandedWriteInFlight_ = false;
    bool                    expandedWritePending_  = false;
    // [I-0270] A multi-scene edit in progress: each scene's text before it and where its part began (UTF-16, scene-local).
    struct GroupPart { QString sceneID; QString before; int caret = 0; };
    bool                    grouping_ = false;
    QList<GroupPart>        groupParts_;

    // Report one scene edit to history (`onContentsChange`).
    void reportEdit(int segmentIndex, int position, int charsAdded);
    // A document position as a UTF-16 offset into segment `index`'s STORED text (the pending pair is not scene text).
    int storedOffset(int index, int docPos) const;
    // Apply one undo/redo result (Apple's `apply(step:)`).
    void applyHistoryStep(const QVariantMap& step, bool isUndo);
    // ── SP-305 (Apple: `trunkCuts`, `followTrunkCuts`) ──
    void toTrunk(int start, int end, bool setAside, bool selected);
    // The pending typing committed, then the event the history stands at.
    QString currentHistoryNode();
    // Each passage set aside: the events before and after its cut, whether its entry should be in the Trunk (`live`) and is.
    // The core remembers them (SP-306): an earlier session's are read at this window's first undo or redo.
    struct TrunkCut { QString before, cut, entryID; bool live = true, stored = true, busy = false; };
    QList<std::shared_ptr<TrunkCut>> trunkCuts_;
    using TrunkStep = std::pair<QString, QString>;   // the event an undo or redo left, and the one it landed on
    void followTrunkCuts(const TrunkStep& step);
    QList<TrunkStep> trunkSteps_;                    // not followed yet: the earlier cuts are being read
    enum class TrunkCutsRead { No, Reading, Yes } trunkCutsRead_ = TrunkCutsRead::No;
    void storeTrunkCut(const std::shared_ptr<TrunkCut>& cut);
    TrunkStep trunkStep_;   // a structural undo or redo in flight: followed once it has landed (Q4)
    // ── EP-026 S3 ([SP-204]): branching ──
    // [I-0320]: the chooser for `fork` (a `redoFork`), a `QMenu` (Q2) at `anchor` (the editor's coordinates). Choosing
    // re-primaries the fork, then redoes onto it; Esc or a click away redoes nothing.
    void showBranchChooser(const QVariantMap& fork, const QRect& anchor);
    void redoBranch(const QString& forkNodeID, const QString& childEventID);
    // Where the chooser opens: the mark nearest the caret, else the caret ([SP-192]).
    [[nodiscard]] QRect branchChooserAnchor() const;
    // [T-0620]: the marks follow every report, after the turn (a report can come before its step is applied).
    void scheduleBranchMarks();
    void refreshBranchMarks();
    // Undo/redo crossed a structural node — ✅ [SP-191] its inverse range call, off the GUI thread, the delta applied (Apple's
    // `applyStructuralInverse`); an old fragment node is converted to a Range ([SP-187] Q2).
    void applyStructuralInverse(const QVariantMap& inverse, bool isUndo);
    // ✅ [I-0319] (user, 2026-10-24): the next undo would undo an earlier session's change — asked BEFORE it, Undo / Cancel
    // (Apple's `confirmEarlierSessionUndo`). True: undo.
    bool confirmEarlierSessionUndo(const QString& timestamp);
    // ✅ [SP-191] The ONE path every structural edit takes — paste, split, chapter split, merge, chapter merge, and the
    // undo and redo of each (Apple: `runStructuralEdit` + `ViewportSceneLoader.runStructural`):
    //  1. the cue, in the key press's own turn (Q5): read-only (`lockForWork`), the progress row after 400 ms;
    //  2. on a WORKER: the unsaved scenes written, the pending typing committed, the ONE range call (`call`), its history
    //     node (`node`, on the worker too — empty for an undo/redo, which crosses a node rather than adding one), the
    //     timeline's read;
    //  3. back on the GUI thread: the delta applied (`applyRangeResult`), the caret placed (`caret`). Nothing re-reads the
    //     project (⛔ `reloadThen` and [I-0297]'s `reloadTexts_` are gone).
    // ✅ [I-0309]: `call` is handed the worker's OWN bridge — it must never capture `bridge_`. `node` runs on the worker.
    // Returns false, doing nothing, while another edit is in flight (Q5: ignored, not queued).
    // ✅ [SP-196] W7a: `call` QUEUES the range operation (`enqueueRange…`) and returns its ticket; the result comes back in
    // the job's outcome, through the one waiter (`applyWriteOutcomes`).
    using RangeCall  = std::function<qint64(ScriviBridge&)>;
    using RangeNode  = std::function<QJsonObject(const QVariantMap&)>;
    using RangeCaret = std::function<std::pair<QString, qint64>(const QVariantMap&)>;
    // `then` runs once it has landed and the caret is placed (✅ [SP-188]: a cut's clipboard, a paste over the selection).
    bool runRangeEdit(const QString& label, RangeCall call, RangeNode node, RangeCaret caret,
                      std::function<void()> failed = {}, std::function<void(const QVariantMap&)> then = {});
    // The delta of a range call's result → the scene list and the document (`SceneDocument::applyRangeDelta`); the
    // written scenes clean, history's view of their text, the navigator.
    void applyRangeResult(const QVariantMap& result);
    void applyDelta(const RangeDelta& delta);
    // ✅ EP-053 S4 ([SP-189]): once a delta is applied, a worker reads what the disk holds for the files it named and the
    // differences are put right from the disk, silently (`RangeVerify`). Discarded when another structural edit has started
    // since (the disk is then ahead of the list).
    void verifyAgainstDisk(RangeVerify::Request request);
    int  structuralGeneration_ = 0;
    // Where a structural edit anchors for a caret at `pos`: stepped back over every hidden marker run that ends exactly there
    // and whose caret home is after it — so a caret resting after a heading's `## ` anchors BEFORE it (a split there takes
    // the heading with the new scene). `beforeLineMarker`: it stepped over a heading or list prefix. Apple:
    // `structuralAnchorAndLine`.
    struct StructuralAnchor { int pos = 0; bool beforeLineMarker = false; };
    // Draw a structural edit's run [lo, hi] (hi < lo: none) and every chapter boundary after it again, once the scene
    // offsets are current.
    void rehighlightAfterEdit(int lo, int hi);
    StructuralAnchor structuralAnchor(int pos) const;
    // ⌃↩ / ⌃⇧↩: a paste of a break at the caret (Q1); `newChapter` puts its second entry in another chapter.
    void insertBreak(bool newChapter, const QString& label);
    // A merge: a cut of `rangeJson` (the zero-length range across a break), recorded as a `rangeCut` node.
    bool cutRange(const QString& rangeJson, const QString& label, std::function<void(const QVariantMap&)> then = {},
                  std::function<void()> failed = {});
    // ✅ [SP-188] (design R4, §4.3; Apple: `cutAcrossScenes`) — a cut, Alt+N, Backspace or Delete over a selection that takes
    // more than one scene REMOVES THE STRUCTURE: ONE `rangeCut` of the editor's `crossSceneCutRange`, off the GUI thread,
    // the delta applied. ⛔ It was [I-0270]'s "delete the text, keep the scenes". Ctrl+X: other apps get the text at the key
    // press; when the cut lands Scrivi's clipboard (or the slot) takes the Range it returned — sidecars included, its pieces
    // the balanced copy's, its join dropped (Q4). Backspace / Delete leave both alone. `then` runs once it has landed (Q6).
    // False when the selection takes one scene; true when handled (cut, or ignored while an edit is in flight).
    enum class CutKeeping { Nothing, Clipboard, Buffer };
    bool cutAcrossScenes(CutKeeping keeping, const QString& bufferID = {}, std::function<void()> then = {});
    // A chapter merge / a chapter split at a scene's start (Q8): a relabel of the run into `target` ("" = a new chapter).
    void relabel(const QString& rangeJson, const QString& target, const QString& keepCaretIn, const QString& label);
    // A paste of `rangeJson` at (caretScene, caretByte); `records` = a new `rangePaste` node (false for an undo/redo).
    // `inserted` sees the result (the Range it inserted). The caret goes to the end of what it put in.
    bool pasteRangeAt(const QString& rangeJson, const QString& caretScene, qint64 caretByte, const QString& caretText,
                      const QString& label, bool records, std::function<void()> failed,
                      std::function<void(const QVariantMap&)> inserted = {});
    // The caret `byteOffset` UTF-8 bytes into `sceneID`'s body, the navigator following; false when the scene is not loaded.
    bool placeCaret(const QString& sceneID, qint64 byteOffset);
    std::optional<int> caretHeight_;   // [I-0347] the caret's height in the window when a structural edit began
    // Replace segment `index`'s body with `text`, under `isApplying`; returns the document position of `caretUtf16`.
    // A structural barrier (§4.5), Apple's kinds and notes. ⚠️ AFTER the op: `sceneTexts` is what it left in each
    // scene it rewrote or created ([I-0287]).
    void recordBarrier(const QString& kind, const QString& note, const QHash<QString, QString>& sceneTexts = {});

    // ── SP-181 (EP-048 S4b): Replace All ──
    // ✅ Q3 (ruled 2026-10-15: "Replace All must not run on the gui thread. always use the worker"): the balanced
    // replacements are computed OFF the GUI thread, applied as ONE grouped `replace` step, and the touched scenes —
    // ONLY those holding a match — written off it too. The editor is read-only, with the progress row, throughout.
    // `done(replaced)` runs on the GUI thread at the end (0 when nothing was replaced).
    void replaceAll(const QVector<MarkdownRange>& matches, const QString& typed, std::function<void(int)> done);
    // Queues the dirty scenes at `indices` (Apple: `ViewportSceneLoader.saveScenesOffMain`): body-only saves (0/0/0.0).
    void saveScenesOffMain(const QList<int>& indices);
    // Replace `before` (segment `index`'s body) by `after`, raw, editing only the span that differs.
    void replaceSceneSpan(int index, const QString& before, const QString& after);
    // ONE edit across several scenes ([I-0270]) — the parts in between are collected and reported together.
    void beginGroupedEdit();
    void endGroupedEdit(const QString& kind);
    // The editor read-only and `loading_` set, with the progress row showing `label` — and back.
    void lockForWork(const QString& label);
    void unlockAfterWork();
    // [SP-182]: the project's face and size become the editor's font and the document's default font (THE one source,
    // EP-047 AC4); the presenter re-presents. No document edit, no dirty scene, no history event.
    void applyChapterTitles(bool on);   // [SP-184]
    void applyTypography();
    ProjectPreferences* prefs_ = nullptr;   // owned (Qt parent); one per loaded project
    // [I-0305]: brackets one piece of background work; the last `end` runs the `whenBackgroundWorkDone` waiters.
    void beginBackgroundWork();
    void endBackgroundWork();
    int                                backgroundWork_ = 0;
    QList<std::function<void()>>       backgroundWaiters_;
    // EP-052: the scene and text each queued ticket carries; a ticket leaves when it lands, is replaced, or is refused.
    QHash<qint64, QPair<QString, QString>> queued_;
    bool                               waiting_ = false;
    bool                               writesHeld_ = false;
    bool                               queueCounted_ = false;
    // [SP-196] The structural job this editor queued and has not seen land: its ticket, and what runs with its outcome
    // (an empty map: the wait itself failed). A structural outcome the waiter took before its ticket was known here.
    struct PendingRangeEdit { qint64 ticket = 0; std::function<void(const QVariantMap&)> landed; };
    std::optional<PendingRangeEdit>    structural_;
    QHash<qint64, QVariantMap>         unclaimedStructural_;
    // [SP-196] v0.2 Q5: an undo or redo pressed while a structural edit is in flight waits its turn.
    bool                               rangeEditInFlight_ = false;
    QList<std::function<void()>>       deferredSteps_;
    void runDeferredSteps();

public:
    // [SP-189] (smokes): the verifications that came back and compared, and what they put right.
    struct VerifyStats { int compared = 0; int corrected = 0; int skipped = 0; int uncorrectable = 0; int superseded = 0; };
    const VerifyStats& verifyStats() const { return verifyStats_; }
    // [SP-189] (smokes): runs on the WORKER just before the disk is read — a test changes the disk behind the list here.
    std::function<void()> beforeVerifyRead;

private:
    VerifyStats verifyStats_;
};
