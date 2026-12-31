// structural_baseline_smoke — EP-053 S2a (SP-187 / T-0615): what each structural operation costs on Linux TODAY.
//
// A REAL `EditorShell` loads a real project; each operation runs through the shell's own slot (or the real key dispatch
// for copy and paste). For each it prints the baseline S2b ([SP-191]) is measured against: core calls on the GUI thread,
// project loads (a structural reload is one), and full document builds. The manuscript is read back FROM DISK after each,
// and every scene's text is checked against the document (SCRIVI_VERIFY_SCENE_TEXT, set by the script).
// ⚠️ It asserts what the operations DO, not what they cost: the costs are the baseline, recorded in SP-187.
// ✅ [SP-191]: and now that they are range calls — no project load and no document build per operation; the scene list
// equal to the disk after every operation, undo and redo (`listMatchesDisk`, ⛔ [I-0314] shipped because nothing compared
// them); each operation undone and redone in ONE step; Q5's cue and an ignored repeat; Q7 and Q8 at a scene's start.
//
//   argv[1] = project dir to create; $XDG_DATA_HOME drives appSupportRoot; Qt offscreen (set by the script).

#include "AppSupport.hpp"
#include "EditorShell.hpp"
#include "ManuscriptEditor.hpp"
#include "SceneInspector.hpp"
#include <QLabel>
#include "ScriviBridge.hpp"
#include "RangeVerify.hpp"

#include <QAbstractButton>
#include <QApplication>
#include <QClipboard>
#include <QEventLoop>
#include <QMessageBox>
#include <QScrollBar>
#include <QMenu>
#include <QTest>
#include <QTextBlock>
#include <QTextLayout>
#include <QTextCursor>
#include <QTextDocument>
#include <QTimer>
#include <QThread>
#include <QFile>
#include <QTreeWidget>

#include <array>
#include <atomic>
#include <cstdio>
#include <functional>
#include <memory>

namespace {

int failures = 0;
// ✅ [SP-184]: the script runs this harness twice — titles on (the default) and OFF (`SCRIVI_SMOKE_TITLES=off`, written to the
// project's settings as the Mac would), so every structural edit, undo and redo is checked with and without chapter titles.
const bool titlesOn = qgetenv("SCRIVI_SMOKE_TITLES") != "off";

void check(bool cond, const QString& what)
{
    if (!cond) {
        std::printf("FAIL: %s\n", qUtf8Printable(what));
        ++failures;
    }
}

// [I-0318]: Qt's own warnings (a caret set past the end is only a qWarning), passed on as before.
QStringList qtWarnings;
QtMessageHandler previousHandler = nullptr;
void catchWarnings(QtMsgType type, const QMessageLogContext& context, const QString& message)
{
    qtWarnings.append(message);
    if (previousHandler != nullptr) { previousHandler(type, context, message); }
}

// A structural operation may ask first (a chapter split renumbers the chapters after it): answer yes.
void armConfirmer(QObject* owner)
{
    auto* t = new QTimer(owner);
    t->setInterval(20);
    QObject::connect(t, &QTimer::timeout, [] {
        if (auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
            if (QAbstractButton* yes = box->button(QMessageBox::Yes)) { yes->click(); }
            else if (QAbstractButton* ok = box->button(QMessageBox::Ok)) { ok->click(); }
            else { box->accept(); }
        }
    });
    t->start();
}

struct Rig {
    ScriviBridge bridge;
    QString projectDir, appSupport, projectID;
    std::unique_ptr<EditorShell> shell;
    ManuscriptEditor* editor = nullptr;

    bool load()
    {
        shell = std::make_unique<EditorShell>();
        // ✅ [SP-233] Sized and SHOWN before the load, as the app's window is (`AppEnvironment.cpp`: show, then showEditor).
        // Loaded hidden, the restore centred the caret in an unlaid-out view, and showing it then clamped the scroll: the
        // checks below held only by the accident of the panels' size hints (a 26 px-wide editor), which the card stacks
        // changed.
        shell->resize(1200, 800);
        shell->show();
        QEventLoop loop;
        bool ok = false;
        QObject::connect(shell.get(), &EditorShell::loadFinished, &loop, [&](bool r) { ok = r; loop.quit(); });
        shell->load(projectDir, appSupport, QStringLiteral("Baseline"));
        QTimer::singleShot(60000, &loop, &QEventLoop::quit);
        loop.exec();
        editor = shell->findChild<ManuscriptEditor*>();
        if (!ok || editor == nullptr) { return false; }
        shell->activateWindow();
        if (!QTest::qWaitForWindowActive(shell.get())) { return false; }   // key clicks need the window active
        editor->setFocus();
        QApplication::processEvents();
        return true;
    }
    QStringList texts()
    {
        shell->saveDirtyScenes();
        QStringList ids;
        for (const QVariant& v : bridge.openProject(projectDir, appSupport).value(QStringLiteral("scenes")).toList()) {
            ids.append(v.toMap().value(QStringLiteral("sceneID")).toString());
        }
        const QHash<QString, QString> t = bridge.readSceneTexts(projectDir, ids);
        QStringList out;
        for (const QString& id : ids) { out.append(t.value(id)); }
        return out;
    }
    // ✅ [SP-191] The scene list IS the disk: identity, chapter, paths and text, against a fresh open.
    void listMatchesDisk(const QString& what)
    {
        shell->saveDirtyScenes();
        QStringList disk;
        QStringList ids;
        const QVariantList scenes = bridge.openProject(projectDir, appSupport).value(QStringLiteral("scenes")).toList();
        for (const QVariant& v : scenes) { ids.append(v.toMap().value(QStringLiteral("sceneID")).toString()); }
        const QHash<QString, QString> t = bridge.readSceneTexts(projectDir, ids);
        for (const QVariant& v : scenes) {
            const QVariantMap m = v.toMap();
            disk.append(QStringList{m.value(QStringLiteral("sceneID")).toString(), m.value(QStringLiteral("chapterID")).toString(),
                                    m.value(QStringLiteral("chapterTitle")).toString(),
                                    m.value(QStringLiteral("metadataPath")).toString(),
                                    m.value(QStringLiteral("contentPath")).toString(),
                                    t.value(m.value(QStringLiteral("sceneID")).toString())}.join(QLatin1Char('|')));
        }
        QStringList list;
        for (const SceneSegment& seg : shell->sceneDocument().segments()) {
            list.append(QStringList{seg.sceneID, seg.chapterID, seg.chapterTitle, seg.metadataPath, seg.contentPath, seg.text}
                            .join(QLatin1Char('|')));
        }
        check(list == disk, QStringLiteral("%1: the scene list is what is on disk\n  list: %2\n  disk: %3")
                                .arg(what, list.join(QStringLiteral(" ; ")), disk.join(QStringLiteral(" ; "))));
    }
    // The scenes as the editor holds them: identity, chapter, text.
    QStringList state() const
    {
        QStringList out;
        for (const SceneSegment& seg : shell->sceneDocument().segments()) {
            out.append(seg.sceneID + QLatin1Char('|') + seg.chapterID + QLatin1Char('|') + seg.text);
        }
        return out;
    }
    // [SP-191] `act` starts a structural edit: wait for it to land.
    bool landing(const std::function<void()>& act)
    {
        QEventLoop loop;
        bool ok = false;
        bool done = false;
        QObject::connect(shell.get(), &EditorShell::structuralEditFinished, &loop, [&](bool r) { ok = r; done = true; loop.quit(); });
        QTimer::singleShot(30000, &loop, &QEventLoop::quit);
        act();
        if (!done) { loop.exec(); }
        QTest::qWait(60);
        return ok;
    }
    void caretAtSceneStart(int index)
    {
        QTextCursor c = editor->textCursor();
        c.setPosition(shell->sceneDocument().segments().at(index).bodyStart);
        editor->setTextCursor(c);
        QApplication::processEvents();
    }
    int chapterCount()
    {
        QStringList seen;
        for (const QVariant& v : bridge.openProject(projectDir, appSupport).value(QStringLiteral("scenes")).toList()) {
            const QString c = v.toMap().value(QStringLiteral("chapterID")).toString();
            if (seen.isEmpty() || seen.last() != c) { seen.append(c); }
        }
        return seen.size();
    }
    void caretAt(const QString& marker, bool before = false)
    {
        const QTextCursor found = editor->document()->find(marker);
        QTextCursor c = editor->textCursor();
        c.setPosition(before ? found.selectionStart() : found.selectionEnd());
        editor->setTextCursor(c);
        QApplication::processEvents();
    }
    void select(const QString& from, const QString& to)
    {
        const QTextCursor a = editor->document()->find(from);
        const QTextCursor b = editor->document()->find(to);
        QTextCursor c = editor->textCursor();
        c.setPosition(a.selectionStart());
        c.setPosition(b.selectionEnd(), QTextCursor::KeepAnchor);
        editor->setTextCursor(c);
        QApplication::processEvents();
    }
    void control(Qt::Key k, Qt::KeyboardModifiers extra = Qt::NoModifier)
    {
        const QString text(QChar(char16_t(k - Qt::Key_A + 1)));
        QTest::sendKeyEvent(QTest::Press, editor, k, text, Qt::ControlModifier | extra);
        QTest::sendKeyEvent(QTest::Release, editor, k, text, Qt::ControlModifier | extra);
    }
    // ✅ [SP-191] rig pass: every chapter heading is DRAWN as one (bold), and no scene line is — judged from what the
    // presenter actually laid out, not from the text. A Markdown heading inside a scene (`## …`) is bold by design.
    void headingsDrawnRight(const QString& what)
    {
        int headings = 0;
        for (QTextBlock b = editor->document()->begin(); b.isValid(); b = b.next()) {
            const QString text = b.text();
            if (text.trimmed().isEmpty() || text.startsWith(QLatin1Char('#'))) { continue; }
            bool bold = false;
            for (const QTextLayout::FormatRange& f : b.layout()->formats()) {
                if (f.start == 0 && f.length >= text.size() && f.format.fontWeight() == QFont::Bold) { bold = true; }
            }
            const bool heading = shell->sceneDocument().sceneIndexForEditablePosition(b.position()) < 0;
            headings += heading ? 1 : 0;
            check(bold == heading, QStringLiteral("%1: \"%2\" is drawn as %3").arg(what, text,
                                                                                     bold ? QStringLiteral("a heading")
                                                                                          : QStringLiteral("body text")));
        }
        check(headings == (titlesOn ? chapterCount() : 0),
              QStringLiteral("%1: %2 (%3 drawn)").arg(what, titlesOn ? QStringLiteral("one heading per chapter") : QStringLiteral("no heading with titles off")).arg(headings));
    }
    // Runs `act`, lets any background work and reload land, then prints the baseline. Returns the GUI-thread core calls.
    qint64 measured(const char* what, const std::function<void()>& act, bool structural = true)
    {
        const qint64 calls = ScriviBridge::guiThreadCallCount();
        const EditorShell::VerifyStats verified = shell->verifyStats();
        const int loads = shell->loadCount();
        const int builds = shell->sceneDocument().builds();
        QStringList endpoints;   // which project calls the count is made of, so a red CI log names them
        ScriviBridge::guiCoreCallObserver() = [&](const ScriviBridge::GuiCoreCall& c) { endpoints.append(c.endpoint); };
        act();
        if (structural) {
            check(editor->isReadOnly(), QStringLiteral("%1: Q5's cue — read-only at once, in the key press's own turn").arg(what));
        }
        for (int i = 0; i < 300; ++i) {   // ≤ 15 s for a worker to land
            QTest::qWait(50);
            if (!editor->isReadOnly()) { break; }
        }
        QTest::qWait(200);
        if (structural) {
            // ✅ [SP-189]: the background verification came back, and found nothing to put right.
            for (int i = 0; i < 100 && shell->verifyStats().compared + shell->verifyStats().superseded
                                       == verified.compared + verified.superseded; ++i) {
                QTest::qWait(50);
            }
            check(shell->verifyStats().compared == verified.compared + 1,
                  QStringLiteral("%1: verified against the disk once").arg(what));
            check(shell->verifyStats().corrected == verified.corrected && shell->verifyStats().uncorrectable == verified.uncorrectable,
                  QStringLiteral("%1: the verification found nothing to put right").arg(what));
        }
        // Before the checks below make their own. The Inspector's D4 revision check is a memory read (no disk) and runs
        // once more each time a write races its read, so it is not counted.
        const qint64 made = ScriviBridge::guiThreadCallCount() - calls
                            - endpoints.count(QStringLiteral("scrivi_get_project_revision"));
        ScriviBridge::guiCoreCallObserver() = nullptr;
        if (structural) {
            check(shell->dirtySceneCount() == 0, QStringLiteral("%1: no scene left dirty (the core wrote them)").arg(what));
        }
        std::printf("[EP-053 baseline] %s: guiThreadCoreCalls=%lld projectLoads=%d documentBuilds=%d (%s)\n", what,
                    qlonglong(made), shell->loadCount() - loads,
                    shell->sceneDocument().builds() - builds, qPrintable(endpoints.join(QStringLiteral(", "))));
        check(shell->sceneDocument().textMatchesDocument(), QStringLiteral("%1: every scene's text is its body").arg(what));
        // ✅ [SP-191]: nothing re-reads the project, and nothing rebuilds the document.
        check(shell->loadCount() == loads, QStringLiteral("%1: no project load").arg(what));
        check(shell->sceneDocument().builds() == builds, QStringLiteral("%1: no document build").arg(what));
        listMatchesDisk(QString::fromUtf8(what));
        headingsDrawnRight(QString::fromUtf8(what));
        return made;
    }
};

// ✅ [SP-204] / [I-0320]: Ctrl+Shift+Z at a branch point opens the chooser; these steps take the primary (the newest) —
// Return, as Apple's `structuralEditsUndoAndRedo` answers `onRedoFork`. branch_smoke tests the chooser itself.
void armBranchChooserAnswer(QObject* owner)
{
    auto* t = new QTimer(owner);
    t->setInterval(10);
    QObject::connect(t, &QTimer::timeout, [] {
        if (auto* menu = qobject_cast<QMenu*>(QApplication::activePopupWidget());
            menu != nullptr && menu->objectName() == QStringLiteral("branchChooser")) {
            QTest::keyClick(menu, Qt::Key_Return);
        }
    });
    t->start();
}

} // namespace

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    armBranchChooserAnswer(&app);
    if (argc < 2) {
        std::fprintf(stderr, "usage: structural_baseline_smoke <projectDir>\n");
        return 2;
    }
    Rig r;
    r.projectDir = QString::fromUtf8(argv[1]);
    r.appSupport = scrivi::linux_app::appSupportRoot();
    r.bridge.bootstrap(QStringLiteral("Baseline Tester"), r.appSupport);
    r.projectID = r.bridge.createProject(r.projectDir, r.appSupport, QStringLiteral("Baseline"), QStringLiteral("baseline"))
                      .value(QStringLiteral("projectID")).toString();
    if (r.projectID.isEmpty()) {
        std::printf("FAIL: no project\n");
        return 1;
    }
    // One chapter: "Alpha one. Alpha two." · "Beta body." · "Gamma body." · "## Delta\nDelta body."
    const QVariantMap first = r.bridge.openProject(r.projectDir, r.appSupport).value(QStringLiteral("scenes")).toList().at(0).toMap();
    auto save = [&](const QVariantMap& s, const QString& text) {
        r.bridge.saveScene(r.projectID, r.projectDir, r.appSupport, s.value(QStringLiteral("sceneID")).toString(),
                           s.value(QStringLiteral("metadataPath")).toString(), s.value(QStringLiteral("contentPath")).toString(),
                           text, 0, 0, 0.0);
    };
    save(first, QStringLiteral("Alpha one. Alpha two."));
    QVariantMap prev = first;
    for (const QString& body : {QStringLiteral("Beta body."), QStringLiteral("Gamma body."), QStringLiteral("## Delta\nDelta body.")}) {
        const QVariantMap made = r.bridge.createScene(r.projectDir, r.appSupport, r.projectID,
                                                      first.value(QStringLiteral("chapterID")).toString(),
                                                      prev.value(QStringLiteral("sceneID")).toString());
        save(made, body);
        prev = made;
    }
    // A TITLED chapter, as dumas's: a split must not carry its title onto the new chapter, or the new one's back onto it.
    r.bridge.renameChapter(r.projectDir, first.value(QStringLiteral("chapterMetadataPath")).toString(), QStringLiteral("The Abbé"));
    if (!titlesOn) {
        r.bridge.putProjectSettings(r.projectDir, QStringLiteral(R"({"showChapterTitles":false})"));
        std::printf("== titles OFF ==\n");
    }
    // ✅ [I-0344]: the load reads the Inspector's layout and the copy buffers on its worker — the UI thread's build read them
    // from disk (0.6 s, then 1.8 s waiting for the project lock, on dumas over a share).
    QStringList loadGuiReads;
    ScriviBridge::guiCoreCallObserver() = [&](const ScriviBridge::GuiCoreCall& c) {
        if (c.endpoint == QLatin1String("scrivi_get_inspector_layout") || c.endpoint == QLatin1String("scrivi_buffers_list")) {
            loadGuiReads.append(c.endpoint);
        }
    };
    if (!r.load()) {
        std::printf("FAIL: the project did not load, or its window never became active\n");
        return 1;
    }
    ScriviBridge::guiCoreCallObserver() = nullptr;
    check(loadGuiReads.isEmpty(), QStringLiteral("I-0344: the load reads no layout or buffers on the UI thread (%1)")
                                      .arg(loadGuiReads.join(QStringLiteral(", "))));
    armConfirmer(r.shell.get());

    // ✅ [I-0315]: the caret moving into the new scene writes NOTHING for the scene it left (the notes were not changed) —
    // [SP-197] the notes are read on a worker now. Before, the Inspector rewrote the outline and the to-do too.
    check(r.measured("split scene", [&] { r.caretAt(QStringLiteral("Alpha one. ")); r.shell->splitScene(); }) <= 2,
          QStringLiteral("split scene: at most 2 GUI-thread core calls ([I-0315]: no notes written on the scene switch)"));
    check(r.texts() == QStringList({QStringLiteral("Alpha one. "), QStringLiteral("Alpha two."), QStringLiteral("Beta body."),
                                    QStringLiteral("Gamma body."), QStringLiteral("## Delta\nDelta body.")}),
          QStringLiteral("split: the scenes on disk"));

    r.measured("merge scene", [&] { r.caretAt(QStringLiteral("Alpha two."), true); r.shell->mergeScene(); });
    check(r.texts().size() == 4, QStringLiteral("merge: four scenes on disk"));

    r.measured("split chapter", [&] { r.caretAt(QStringLiteral("Beta "), false); r.shell->splitChapter(); });
    check(r.chapterCount() == 2, QStringLiteral("split chapter: two chapters on disk"));

    r.measured("merge chapter", [&] {
        r.caretAt(QStringLiteral("body."), true);   // the start of chapter 2's first scene ("body." after the split)
        QTextCursor c = r.editor->textCursor();
        const int idx = r.shell->sceneDocument().sceneIndexForCaret(c.position());
        c.setPosition(r.shell->sceneDocument().segments().at(idx).bodyStart);
        r.editor->setTextCursor(c);
        r.shell->mergeChapter();
    });
    check(r.chapterCount() == 1, QStringLiteral("merge chapter: one chapter on disk"));

    r.measured("copy across scenes", [&] { r.select(QStringLiteral("one."), QStringLiteral("Beta")); r.control(Qt::Key_C); },
               /*structural=*/false);
    const QStringList beforePaste = r.texts();
    r.measured("structured paste", [&] { r.caretAt(QStringLiteral("Gamma ")); r.control(Qt::Key_V); });
    check(r.texts().size() == beforePaste.size() + 1, QStringLiteral("structured paste: one scene more on disk"));
    r.measured("undo of the paste", [&] { r.control(Qt::Key_Z); });
    check(r.texts() == beforePaste, QStringLiteral("undo of the paste: the manuscript as it was before the paste"));

    // ── [SP-191] Q3: each structural edit undoes and redoes in ONE step — the list the disk after each ─────────────────
    // (Starts from: chapter 1 [Alpha one. Alpha two. · Beta · Gamma body. · ## Delta] — whatever the above left — one chapter.)
    const auto roundTrip = [&](const QString& what, const std::function<void()>& op) {
        const QStringList before = r.state();
        check(r.landing(op), QStringLiteral("%1 landed").arg(what));
        const QStringList after = r.state();
        check(after != before, QStringLiteral("%1 changed the manuscript").arg(what));
        r.listMatchesDisk(what);
        r.headingsDrawnRight(what);
        check(r.landing([&] { r.control(Qt::Key_Z); }), QStringLiteral("%1: its undo landed").arg(what));
        check(r.state() == before, QStringLiteral("%1: undone in ONE step").arg(what));
        r.listMatchesDisk(what + QStringLiteral(", undone"));
        r.headingsDrawnRight(what + QStringLiteral(", undone"));
        check(r.landing([&] { r.control(Qt::Key_Z, Qt::ShiftModifier); }), QStringLiteral("%1: its redo landed").arg(what));
        check(r.state() == after, QStringLiteral("%1: redone exactly").arg(what));
        r.listMatchesDisk(what + QStringLiteral(", redone"));
        r.headingsDrawnRight(what + QStringLiteral(", redone"));
        check(r.landing([&] { r.control(Qt::Key_Z); }), QStringLiteral("%1: undone again").arg(what));
    };
    const QStringList start = r.state();
    roundTrip(QStringLiteral("split"), [&] { r.caretAt(QStringLiteral("Alpha one. ")); r.shell->splitScene(); });
    roundTrip(QStringLiteral("split at a scene's start"), [&] { r.caretAtSceneStart(1); r.shell->splitScene(); });
    roundTrip(QStringLiteral("merge"), [&] { r.caretAtSceneStart(1); r.shell->mergeScene(); });
    roundTrip(QStringLiteral("chapter split"), [&] { r.caretAt(QStringLiteral("Alpha ")); r.shell->splitChapter(); });
    roundTrip(QStringLiteral("chapter split at a scene's start"), [&] { r.caretAtSceneStart(1); r.shell->splitChapter(); });
    check(r.landing([&] { r.caretAtSceneStart(1); r.shell->splitChapter(); }), QStringLiteral("(a second chapter, kept)"));
    roundTrip(QStringLiteral("chapter merge"), [&] { r.caretAtSceneStart(1); r.shell->mergeChapter(); });
    check(r.landing([&] { r.control(Qt::Key_Z); }), QStringLiteral("(the kept chapter undone)"));
    check(r.state() == start, QStringLiteral("every scene kept its identity and text through all of it"));
    r.listMatchesDisk(QStringLiteral("the end of the round trips"));

    // ── [SP-191] Q7: ⌃↩ at a scene's start puts the new scene BEFORE it, the caret into it ─────────────────────────────
    {
        const QString second = r.shell->sceneDocument().segments().at(1).sceneID;
        check(r.landing([&] { r.caretAtSceneStart(1); r.shell->splitScene(); }), QStringLiteral("Q7: the split landed"));
        const QList<SceneSegment>& segs = r.shell->sceneDocument().segments();
        check(segs.size() == start.size() + 1 && segs.at(1).text.isEmpty() && segs.at(2).sceneID == second,
              QStringLiteral("Q7: a new, empty scene before it; the scene keeps its identity"));
        check(r.editor->textCursor().position() == segs.at(1).bodyStart, QStringLiteral("Q7: the caret is in the new scene"));
        check(r.landing([&] { r.control(Qt::Key_Z); }), QStringLiteral("(undone)"));
    }
    // ── [SP-191] Q8: ⌃⇧↩ at a scene's start is a relabel — no scene made, no text moved ───────────────────────────────
    {
        const QStringList texts = r.texts();
        check(r.landing([&] { r.caretAtSceneStart(1); r.shell->splitChapter(); }), QStringLiteral("Q8: the relabel landed"));
        check(r.texts() == texts && r.chapterCount() == 2, QStringLiteral("Q8: two chapters, the same scenes and texts"));
        check(r.landing([&] { r.control(Qt::Key_Z); }), QStringLiteral("(undone)"));
        r.caretAtSceneStart(0);
        r.shell->splitChapter();   // a chapter's first scene: nothing happens
        QTest::qWait(200);
        check(r.chapterCount() == 1 && !r.editor->isReadOnly(), QStringLiteral("Q8: at a chapter's first scene, nothing"));
    }
    // ── [SP-191] Q5: a repeat while the edit is in flight is ignored, not queued. ✅ [SP-196] v0.2 Q5: an Undo pressed
    //    meanwhile WAITS ITS TURN — it undoes the split once the split has landed ─────────────────────────────────────────
    {
        const int scenes = int(r.shell->sceneDocument().segments().size());
        int landed = 0;
        const auto counter = QObject::connect(r.shell.get(), &EditorShell::structuralEditFinished, [&](bool ok) { landed += ok; });
        r.caretAt(QStringLiteral("Alpha one. "));
        r.shell->splitScene();
        r.shell->splitScene();    // pressed again at once
        r.control(Qt::Key_Z);     // and Undo
        check(int(r.shell->sceneDocument().segments().size()) == scenes, QStringLiteral("Q5: the undo did not run ahead"));
        for (int i = 0; i < 300 && landed < 2; ++i) { QTest::qWait(50); }
        QTest::qWait(300);
        QObject::disconnect(counter);
        check(landed == 2 && int(r.shell->sceneDocument().segments().size()) == scenes,
              QStringLiteral("Q5: the split, then its undo (%1 landed)").arg(landed));
        r.listMatchesDisk(QStringLiteral("after Q5's undo"));
        check(r.landing([&] { r.control(Qt::Key_Z, Qt::ShiftModifier); }), QStringLiteral("(redone)"));
        check(int(r.shell->sceneDocument().segments().size()) == scenes + 1,
              QStringLiteral("Q5: ONE new scene to redo — the repeat was ignored"));
        check(r.landing([&] { r.control(Qt::Key_Z); }), QStringLiteral("(undone)"));
        r.listMatchesDisk(QStringLiteral("after Q5"));
    }

    // ── [SP-191] live pass: a scene that STARTS WITH A HEADING. The caret rests after the hidden `## `, so the edit anchors
    //    before it: the heading goes with its scene, and a paste's last part keeps its own line ───────────────────────────
    {
        const QStringList before = r.state();
        const int delta = int(r.shell->sceneDocument().segments().size()) - 1;
        const QString deltaID = r.shell->sceneDocument().segments().at(delta).sceneID;
        const QString deltaText = QStringLiteral("## Delta\nDelta body.");
        const auto caretAfterPrefix = [&] {
            QTextCursor c = r.editor->textCursor();
            c.setPosition(r.shell->sceneDocument().segments().at(r.shell->sceneDocument().sceneIndexForScene(deltaID)).bodyStart + 3);
            r.editor->setTextCursor(c);
            QApplication::processEvents();
        };
        check(r.landing([&] { caretAfterPrefix(); r.shell->splitScene(); }), QStringLiteral("heading: the split landed"));
        {
            const QList<SceneSegment>& segs = r.shell->sceneDocument().segments();
            check(segs.size() == before.size() + 1 && segs.at(delta).text.isEmpty() && segs.at(delta + 1).sceneID == deltaID &&
                      segs.at(delta + 1).text == deltaText,
                  QStringLiteral("heading: ⌃↩ puts a new scene BEFORE it — the `## ` stays with its heading"));
        }
        check(r.landing([&] { r.control(Qt::Key_Z); }), QStringLiteral("(undone)"));
        check(r.landing([&] { caretAfterPrefix(); r.shell->splitChapter(); }), QStringLiteral("heading: the chapter split landed"));
        {
            const QList<SceneSegment>& segs = r.shell->sceneDocument().segments();
            check(r.chapterCount() == 2 && segs.at(delta).sceneID == deltaID && segs.at(delta).text == deltaText &&
                      segs.at(delta - 1).text == QStringLiteral("Gamma body."),
                  QStringLiteral("heading: ⌃⇧↩ moves the whole scene, `## ` included, into the new chapter"));
        }
        check(r.landing([&] { r.control(Qt::Key_Z); }), QStringLiteral("(undone)"));
        r.select(QStringLiteral("Alpha two."), QStringLiteral("Beta"));
        r.control(Qt::Key_C);
        QApplication::processEvents();
        check(r.landing([&] { caretAfterPrefix(); r.control(Qt::Key_V); }), QStringLiteral("heading: the paste landed"));
        {
            const QList<SceneSegment>& segs = r.shell->sceneDocument().segments();
            const int at = r.shell->sceneDocument().sceneIndexForScene(deltaID);
            check(at == delta + 1 && segs.at(delta).text == QStringLiteral("Alpha two.") &&
                      segs.at(at).text == QStringLiteral("Beta\n") + deltaText,
                  QStringLiteral("heading: the pasted part keeps its own line — the heading stays a heading (got \"%1\")")
                      .arg(at >= 0 ? segs.at(at).text : QString()));
        }
        check(r.landing([&] { r.control(Qt::Key_Z); }), QStringLiteral("(undone)"));
        check(r.state() == before, QStringLiteral("heading: each undone exactly"));
        r.listMatchesDisk(QStringLiteral("after the heading cases"));
        r.headingsDrawnRight(QStringLiteral("after the heading cases"));
    }
    // ── [SP-191] rig pass: a chapter inserted BEFORE another renumbers it — and it must still be drawn as a heading ─────
    {
        check(r.landing([&] { r.caretAt(QStringLiteral("Gamma ")); r.shell->splitChapter(); }), QStringLiteral("(chapter 2)"));
        r.headingsDrawnRight(QStringLiteral("two chapters"));
        check(r.landing([&] { r.caretAt(QStringLiteral("Beta ")); r.shell->splitChapter(); }),
              QStringLiteral("a chapter inserted before chapter 2"));
        check(r.editor->document()->toPlainText().contains(QStringLiteral("Chapter 3")) == titlesOn,
              titlesOn ? QStringLiteral("(renumbered to 3)") : QStringLiteral("(no title drawn with titles off)"));
        r.headingsDrawnRight(QStringLiteral("after the insert"));
        check(r.landing([&] { r.control(Qt::Key_Z); }), QStringLiteral("(undone)"));
        r.headingsDrawnRight(QStringLiteral("after its undo"));
        check(r.landing([&] { r.control(Qt::Key_Z); }), QStringLiteral("(undone)"));
        r.headingsDrawnRight(QStringLiteral("one chapter again"));
    }

    // ── [SP-188] (design R4, §4.3): a cut, Backspace or Delete across scenes REMOVES THE STRUCTURE — one `rangeCut` on the
    //    worker, the delta applied, undone by a paste and redone by the cut. ⛔ It was [I-0270]'s "keep the scenes". ───────
    {
        const auto bodyEnd = [&](int i) {
            const SceneSegment& seg = r.shell->sceneDocument().segments().at(i);
            return seg.bodyStart + seg.bodyLength;
        };
        const auto selectPositions = [&](int a, int b) {
            QTextCursor c = r.editor->textCursor();
            c.setPosition(a);
            c.setPosition(b, QTextCursor::KeepAnchor);
            r.editor->setTextCursor(c);
            QApplication::processEvents();
        };
        const auto scenes = [&] { return int(r.shell->sceneDocument().segments().size()); };
        const QStringList before = r.state();
        const int n = scenes();
        const auto holding = [&](const QString& text) {
            return r.shell->sceneDocument().sceneIndexForCaret(int(r.editor->document()->find(text).selectionStart()));
        };
        const int ia = holding(QStringLiteral("Alpha two.")), ib = holding(QStringLiteral("Beta ")), ig = holding(QStringLiteral("Gamma "));
        const QString beta = r.shell->sceneDocument().segments().at(ib).sceneID;

        // Ctrl+X: joined directly, the scenes between gone; the measured path (no load, no build, list = disk).
        // The selection made FIRST, so the count starts at the key press. ✅ Traced 2026-10-22 (a temporary envelope print, in
        // a copy of the repo): both are the Scene Inspector's `scrivi_get_scene_notes` as the delta lands — none is the cut's.
        r.select(QStringLiteral("Alpha two."), QStringLiteral("Gamma "));
        QTest::qWait(200);
        check(r.measured("cut across scenes", [&] { r.control(Qt::Key_X); }) <= 2,
              QStringLiteral("cut across scenes: at most 2 GUI-thread core calls (the Inspector's notes reads)"));
        check(scenes() == n - (ig - ia) && r.shell->sceneDocument().segments().at(ia).text.endsWith(QStringLiteral("body."))
                  && r.texts().join(QString()).indexOf(QStringLiteral("Alpha two.")) < 0,
              QStringLiteral("cut: the ends joined, two scenes gone (got \"%1\", %2 scenes)")
                  .arg(r.shell->sceneDocument().segments().at(0).text).arg(scenes()));
        check(QApplication::clipboard()->text().startsWith(QStringLiteral("Alpha two.")), QStringLiteral("cut: other apps get the text"));
        // Q4: the clipboard's Range is the cut's — a paste elsewhere moves the scenes WITH their identity.
        check(r.landing([&] { r.caretAt(QStringLiteral("Delta body.")); r.control(Qt::Key_V); }), QStringLiteral("Q4: the paste landed"));
        check(r.shell->sceneDocument().sceneIndexForScene(beta) >= 0, QStringLiteral("Q4: the cut scene came back under its own ID"));
        r.listMatchesDisk(QStringLiteral("Q4: the paste of the cut"));
        check(r.landing([&] { r.control(Qt::Key_Z); }), QStringLiteral("(the paste undone)"));
        check(r.landing([&] { r.control(Qt::Key_Z); }), QStringLiteral("(the cut undone)"));
        check(r.state() == before, QStringLiteral("cut: undone exactly"));

        // Backspace and Delete: the same cut, the clipboard untouched.
        for (const Qt::Key key : {Qt::Key_Backspace, Qt::Key_Delete}) {
            QApplication::clipboard()->setText(QStringLiteral("kept"));
            roundTrip(key == Qt::Key_Backspace ? QStringLiteral("Backspace across scenes") : QStringLiteral("Delete across scenes"), [&] {
                r.select(QStringLiteral("Alpha two."), QStringLiteral("Gamma "));
                QTest::keyClick(r.editor, key);
            });
            check(QApplication::clipboard()->text() == QStringLiteral("kept"), QStringLiteral("Backspace / Delete leave the clipboard alone"));
        }

        // Q2: Backspace over exactly one scene separator merges the scenes.
        roundTrip(QStringLiteral("Backspace over a separator"), [&] {
            selectPositions(bodyEnd(0), r.shell->sceneDocument().segments().at(1).bodyStart);
            QTest::keyClick(r.editor, Qt::Key_Backspace);
        });
        check(r.landing([&] {
            selectPositions(bodyEnd(0), r.shell->sceneDocument().segments().at(1).bodyStart);
            QTest::keyClick(r.editor, Qt::Key_Backspace);
        }) && scenes() == n - 1, QStringLiteral("Q2: one scene fewer"));
        check(r.landing([&] { r.control(Qt::Key_Z); }), QStringLiteral("(undone)"));

        // Q5: through the separator after scene 2, scenes 1 and 2 go whole — none is left empty.
        check(r.landing([&] {
            selectPositions(r.shell->sceneDocument().segments().at(1).bodyStart, r.shell->sceneDocument().segments().at(3).bodyStart);
            QTest::keyClick(r.editor, Qt::Key_Backspace);
        }), QStringLiteral("Q5: the cut landed"));
        check(scenes() == n - 2 && r.texts().indexOf(QString()) < 0, QStringLiteral("Q5: two scenes gone whole, none left empty (%1)")
                                                                          .arg(r.texts().join(QStringLiteral(" | "))));
        r.listMatchesDisk(QStringLiteral("Q5"));
        check(r.landing([&] { r.control(Qt::Key_Z); }), QStringLiteral("(undone)"));
        check(r.state() == before, QStringLiteral("Q5: undone exactly"));

        // Q1: a whole chapter, from its title — the chapter goes; its undo brings it back.
        check(r.landing([&] { r.caretAt(QStringLiteral("Gamma "), true); r.shell->splitChapter(); }), QStringLiteral("(chapter 2)"));
        const QStringList twoChapters = r.state();
        check(r.landing([&] {
            selectPositions(bodyEnd(ig - 1), bodyEnd(scenes() - 1));
            QTest::keyClick(r.editor, Qt::Key_Backspace);
        }), QStringLiteral("Q1: the cut landed"));
        check(r.chapterCount() == 1 && scenes() == ig, QStringLiteral("Q1: the chapter and its scenes are gone (%1 scenes)").arg(scenes()));
        check(r.state().mid(0, ig) == twoChapters.mid(0, ig), QStringLiteral("Q1: the scenes before it untouched"));
        r.listMatchesDisk(QStringLiteral("Q1"));
        check(r.landing([&] { r.control(Qt::Key_Z); }), QStringLiteral("(undone)"));
        check(r.state() == twoChapters, QStringLiteral("Q1: undone exactly, chapter and all"));
        check(r.landing([&] { r.control(Qt::Key_Z); }), QStringLiteral("(chapter 2 undone)"));

        // Q6: Ctrl+V over a cross-scene selection — the cut, then the paste; two undo steps.
        r.select(QStringLiteral("one."), QStringLiteral("Beta"));
        r.control(Qt::Key_C);
        QApplication::processEvents();
        int landed = 0;
        const auto counter = QObject::connect(r.shell.get(), &EditorShell::structuralEditFinished, [&](bool) { ++landed; });
        r.select(QStringLiteral("Gamma "), QStringLiteral("Delta body"));
        r.control(Qt::Key_V);
        for (int i = 0; i < 300 && landed < 2; ++i) { QTest::qWait(50); }
        QObject::disconnect(counter);
        check(landed == 2, QStringLiteral("Q6: the cut and then the paste landed (%1)").arg(landed));
        r.listMatchesDisk(QStringLiteral("Q6"));
        check(r.landing([&] { r.control(Qt::Key_Z); }), QStringLiteral("(the paste undone)"));
        check(r.landing([&] { r.control(Qt::Key_Z); }), QStringLiteral("(the cut undone)"));
        check(r.state() == before, QStringLiteral("Q6: two undos restore it exactly"));
    }

    // ── [I-0318]: a cut of most of the document, then a paste at its end — the caret is never set past the end ─────────
    {
        const QStringList before = r.state();
        previousHandler = qInstallMessageHandler(catchWarnings);
        for (const bool backward : {false, true}) {
            const QString what = backward ? QStringLiteral("I-0318 (selected backward)") : QStringLiteral("I-0318");
            qtWarnings.clear();
            check(r.landing([&] {
                r.select(QStringLiteral("one."), QStringLiteral("Delta bo"));
                if (backward) {   // the anchor at the end, as a drag from the bottom up leaves it
                    QTextCursor c = r.editor->textCursor();
                    const int a = c.anchor(), f = c.position();
                    c.setPosition(f);
                    c.setPosition(a, QTextCursor::KeepAnchor);
                    r.editor->setTextCursor(c);
                }
                r.control(Qt::Key_X);
            }), QStringLiteral("%1: the cut landed").arg(what));
            check(r.landing([&] { r.editor->moveCursor(QTextCursor::End); r.control(Qt::Key_V); }),
                  QStringLiteral("%1: the paste at the end landed").arg(what));
            r.listMatchesDisk(what);
            check(r.landing([&] { r.control(Qt::Key_Z); }), QStringLiteral("(the paste undone)"));
            check(r.landing([&] { r.control(Qt::Key_Z); }), QStringLiteral("(the cut undone)"));
            check(r.state() == before, QStringLiteral("%1: two undos restore it exactly").arg(what));
            for (const QString& w : std::as_const(qtWarnings)) {
                check(!w.contains(QStringLiteral("out of range")), QStringLiteral("%1: %2").arg(what, w));
            }
        }
        qInstallMessageHandler(previousHandler);
    }

    r.shell->flushHistory();
    r.shell->saveDirtyScenes();
    // ── ✅ [SP-197] EP-052 AC8: a GATE — the caret, a selection and a scroll make NO file operation on the GUI thread ─────
    // (the real Inspector follows each one: its read, the notes included, runs on a worker). Over a share each is a round trip.
    {
        QList<ScriviBridge::GuiCoreCall> calls;
        ScriviBridge::guiCoreCallObserver() = [&](const ScriviBridge::GuiCoreCall& c) { calls.append(c); };
        const auto noFileOps = [&](const char* gesture, const std::function<void()>& act) {
            QTest::qWait(300);                 // the previous gesture's follow-ups land first
            calls.clear();
            act();
            QTest::qWait(500);                 // the Inspector's read lands, and its revision check runs
            qint64 ops = 0;
            QStringList who;
            for (const auto& c : calls) {
                ops += c.fileOps;
                if (c.fileOps > 0) { who.append(c.endpoint); }
            }
            check(ops == 0, QStringLiteral("SP-197: %1 makes no file operation on the GUI thread (%2)")
                                .arg(QString::fromUtf8(gesture), who.join(QStringLiteral(", "))));
        };
        const auto at = [&](int scene, int offset) {
            QTextCursor c = r.editor->textCursor();
            c.setPosition(r.shell->sceneDocument().segments().at(scene).bodyStart + offset);
            r.editor->setTextCursor(c);
            QApplication::processEvents();
        };
        noFileOps("a click in the same scene", [&] { at(0, 1); at(0, 3); });
        noFileOps("a click into another scene (the Inspector follows)", [&] { at(2, 1); });
        noFileOps("a drag-select across scenes", [&] {
            QTextCursor c = r.editor->textCursor();
            c.setPosition(r.shell->sceneDocument().segments().at(0).bodyStart + 1);
            c.setPosition(r.shell->sceneDocument().segments().at(1).bodyStart + 1, QTextCursor::KeepAnchor);
            r.editor->setTextCursor(c);
            QApplication::processEvents();
        });
        noFileOps("a scroll", [&] { r.editor->verticalScrollBar()->setValue(r.editor->verticalScrollBar()->maximum()); });
        ScriviBridge::guiCoreCallObserver() = nullptr;
    }
    // ── ✅ [SP-197] rig: scenes passed by while a read is out start NO read of their own ─────────────────────────────────
    // (On the rig every scrolled-past scene's read ran, each holding the project's disk lock, and a cut waited 10 minutes.)
    // No event is processed between the ten scene changes, so the first read cannot land before the last change.
    {
        std::atomic<int> reads{0};
        std::atomic<int> metrics{0};
        ScriviBridge::workerCoreCallObserver() = [&](const ScriviBridge::GuiCoreCall& c) {
            if (c.endpoint == QLatin1String("scrivi_load_scene_inspector")) { ++reads; }
            if (c.endpoint == QLatin1String("scrivi_get_project_metrics")) { ++metrics; }
        };
        auto* inspector = r.shell->findChild<SceneInspector*>();
        check(inspector != nullptr, QStringLiteral("SP-197 rig: the shell has an Inspector"));
        if (inspector != nullptr) {
            QTest::qWait(500);   // the earlier gestures' reads land first
            reads = 0;
            metrics = 0;
            const auto& segs = r.shell->sceneDocument().segments();
            for (int i = 0; i < 10; ++i) { inspector->setScene(segs.at(i % 2).sceneID); }
            QTest::qWait(1500);
            ScriviBridge::workerCoreCallObserver() = nullptr;
            check(reads.load() >= 1 && reads.load() <= 4,
                  QStringLiteral("SP-197 rig: ten scene changes make one read and one for the last (%1 reads)").arg(reads.load()));
            auto* cards = inspector->findChild<QWidget*>(QStringLiteral("worldbuildingCards"));   // [SP-233]: the card stack
            check(cards != nullptr && cards->isEnabled(), QStringLiteral("SP-197 rig: the last scene's read landed (cards enabled)"));
            // [I-0337]: the project's figures are read on their own once the cards fill, never with every scene's read.
            check(metrics.load() >= 1 && metrics.load() <= reads.load(),
                  QStringLiteral("I-0337: the project metrics are read after the cards (%1 metrics, %2 reads)")
                      .arg(metrics.load()).arg(reads.load()));
            auto* cue = inspector->findChild<QLabel*>(QStringLiteral("inspectorReadCue"));
            check(cue != nullptr && cue->isHidden(), QStringLiteral("I-0337: the read cue is gone once the read lands"));
        }
        ScriviBridge::workerCoreCallObserver() = nullptr;
    }
    // ── ✅ [SP-196] rig: a save asked for while a structural edit is out never goes behind it ───────────────────────────
    // (The autosave fired during an undo of a split, queued the removed scene after the undo, and held the queue for good.
    // A scene the edit REWRITES is worse: its old text, saved after the job, overwrites what the job wrote.)
    {
        QTextCursor c = r.editor->textCursor();
        c.setPosition(r.shell->sceneDocument().segments().at(0).bodyStart);
        r.editor->setTextCursor(c);
        QApplication::processEvents();
        QTest::keyClicks(r.editor, QStringLiteral("Pen "));   // scene 0 dirty, the caret still in it
        // The autosave's tick on every pass of the event loop while the split is out: after its job is queued too (it is
        // queued from a worker), which is when the rig's tick came.
        QTimer tick;
        QObject::connect(&tick, &QTimer::timeout, r.shell.get(), [&] { r.shell->saveDirtyScenes(); });
        check(r.landing([&] {
                  r.shell->splitScene();
                  tick.start(0);
              }),
              QStringLiteral("SP-196 rig: the split landed"));
        tick.stop();
        check(!r.shell->writesHeld(), QStringLiteral("SP-196 rig: the queue is not held"));
        r.listMatchesDisk(QStringLiteral("SP-196 rig: an autosave during a split"));
    }
    // ── [SP-188] AC11 / EP-052 v0.2: the main-thread inventory (on demand) ────────────────────────────────────────────────
    // ⚠️ A MEASUREMENT, not a gate: every GUI-thread core call each writer gesture makes, with its file operations (the cost
    // over a share, one network round trip each). The Mac's twin is `MainThreadInventoryTests`. Run with SCRIVI_INVENTORY=1.
    if (qEnvironmentVariableIsSet("SCRIVI_INVENTORY")) {
        QList<ScriviBridge::GuiCoreCall> calls;
        ScriviBridge::guiCoreCallObserver() = [&](const ScriviBridge::GuiCoreCall& c) { calls.append(c); };
        const auto measure = [&](const char* gesture, const std::function<void()>& act) {
            QTest::qWait(300);                 // the previous gesture's follow-ups land first
            calls.clear();
            act();
            QTest::qWait(300);                 // this gesture's debounced ones
            QStringList order;
            QHash<QString, std::array<qint64, 3>> by;   // calls, file ops, ms
            qint64 ops = 0;
            for (const auto& c : calls) {
                if (!by.contains(c.endpoint)) { order.append(c.endpoint); }
                auto& e = by[c.endpoint];
                e[0] += 1; e[1] += c.fileOps; e[2] += c.ms;
                ops += c.fileOps;
            }
            QStringList detail;
            for (const QString& k : order) {
                detail.append(QStringLiteral("%1×%2 (%3 ops, %4 ms)").arg(k).arg(by[k][0]).arg(by[k][1]).arg(by[k][2]));
            }
            std::printf("[INVENTORY] %s | calls %lld | file ops %lld | %s\n", gesture, qlonglong(calls.size()), qlonglong(ops), detail.isEmpty() ? "—" : qUtf8Printable(detail.join(QStringLiteral(", "))));
        };
        const auto at = [&](int scene, int offset) {
            QTextCursor c = r.editor->textCursor();
            c.setPosition(r.shell->sceneDocument().segments().at(scene).bodyStart + offset);
            r.editor->setTextCursor(c);
            QApplication::processEvents();
        };
        measure("click in the same scene", [&] { at(0, 1); at(0, 3); });
        measure("click into another scene (the Inspector follows)", [&] { at(2, 1); });
        measure("drag-select across scenes", [&] {
            QTextCursor c = r.editor->textCursor();
            c.setPosition(r.shell->sceneDocument().segments().at(0).bodyStart + 1);
            c.setPosition(r.shell->sceneDocument().segments().at(1).bodyStart + 1, QTextCursor::KeepAnchor);
            r.editor->setTextCursor(c);
            QApplication::processEvents();
        });
        measure("scroll", [&] { r.editor->verticalScrollBar()->setValue(r.editor->verticalScrollBar()->maximum()); });
        at(2, 1);
        measure("type a word", [&] { QTest::keyClicks(r.editor, QStringLiteral("quick ")); });
        measure("end a sentence", [&] { QTest::keyClicks(r.editor, QStringLiteral("Done. ")); });
        measure("autosave (the save timer)", [&] { r.shell->saveDirtyScenes(); });
        QTest::keyClicks(r.editor, QStringLiteral("again. "));
        measure("Ctrl+Z (typing)", [&] { r.shell->undo(); });
        measure("Ctrl+Shift+Z (typing)", [&] { r.shell->redo(); });
        measure("Ctrl+X across scenes (the GUI thread's part)", [&] {
            QTextCursor c = r.editor->textCursor();
            c.setPosition(r.shell->sceneDocument().segments().at(0).bodyStart + 1);
            c.setPosition(r.shell->sceneDocument().segments().at(1).bodyStart + 1, QTextCursor::KeepAnchor);
            r.editor->setTextCursor(c);
            r.landing([&] { r.control(Qt::Key_X); });
        });
        measure("Ctrl+Z of that cut (the GUI thread's part)", [&] { r.landing([&] { r.control(Qt::Key_Z); }); });
        ScriviBridge::guiCoreCallObserver() = nullptr;
    }
    r.shell->releaseProject();
    r.shell->hide();
    r.shell.reset();

    // ── [SP-188] Q3: a cut from inside bold — the survivor balanced by the core, its undo exact (a project of its own) ────
    {
        Rig b;
        b.projectDir = r.projectDir + QStringLiteral("-bold");
        b.appSupport = r.appSupport;
        b.bridge.bootstrap(QStringLiteral("Baseline Tester"), b.appSupport);
        b.projectID = b.bridge.createProject(b.projectDir, b.appSupport, QStringLiteral("Bold"), QStringLiteral("bold"))
                          .value(QStringLiteral("projectID")).toString();
        const QVariantMap s0 = b.bridge.openProject(b.projectDir, b.appSupport).value(QStringLiteral("scenes")).toList().at(0).toMap();
        const auto saveIn = [&](const QVariantMap& sc, const QString& text) {
            b.bridge.saveScene(b.projectID, b.projectDir, b.appSupport, sc.value(QStringLiteral("sceneID")).toString(),
                               sc.value(QStringLiteral("metadataPath")).toString(), sc.value(QStringLiteral("contentPath")).toString(),
                               text, 0, 0, 0.0);
        };
        saveIn(s0, QStringLiteral("**Alpha beta.**"));
        saveIn(b.bridge.createScene(b.projectDir, b.appSupport, b.projectID, s0.value(QStringLiteral("chapterID")).toString(),
                                    s0.value(QStringLiteral("sceneID")).toString()),
               QStringLiteral("Gamma delta."));
        check(b.load(), QStringLiteral("Q3: the bold project loaded"));
        armConfirmer(b.shell.get());   // an unexpected notice must fail the smoke, not hang it
        const QStringList before = b.state();
        check(b.landing([&] {
            QTextCursor c = b.editor->textCursor();
            const QList<SceneSegment>& segs = b.shell->sceneDocument().segments();
            c.setPosition(segs.at(0).bodyStart + 10);   // **Alpha be|ta.**
            c.setPosition(segs.at(1).bodyStart + 6, QTextCursor::KeepAnchor);   // Gamma |delta.
            b.editor->setTextCursor(c);
            b.control(Qt::Key_X);
        }), QStringLiteral("Q3: the cut landed"));
        check(b.texts() == QStringList({QStringLiteral("**Alpha be**delta.")}),
              QStringLiteral("Q3: the survivor balanced (got %1)").arg(b.texts().join(QStringLiteral(" | "))));
        b.listMatchesDisk(QStringLiteral("Q3"));
        // Q4: the clipboard's Range has NO join — a paste at the survivor itself is a plain paste, never an undo record
        // (with the join it would first put the plain join back: `**Alpha bedelta.`).
        check(b.landing([&] {
            QTextCursor c = b.editor->textCursor();
            const SceneSegment& seg = b.shell->sceneDocument().segments().at(0);
            c.setPosition(seg.bodyStart + seg.bodyLength);
            b.editor->setTextCursor(c);
            b.control(Qt::Key_V);
        }), QStringLiteral("Q4: the paste at the survivor landed"));
        // ... and its pieces are the copy's, balanced (`**ta.**`), not the stored `ta.**`.
        check(b.texts() == QStringList({QStringLiteral("**Alpha be**delta.**ta.**"), QStringLiteral("Gamma ")}),
              QStringLiteral("Q4: a plain paste of the balanced pieces (got %1)").arg(b.texts().join(QStringLiteral(" | "))));
        check(b.landing([&] { b.control(Qt::Key_Z); }), QStringLiteral("(the paste undone)"));
        check(b.landing([&] { b.control(Qt::Key_Z); }), QStringLiteral("(undone)"));
        check(b.state() == before, QStringLiteral("Q3: undone exactly"));
        b.listMatchesDisk(QStringLiteral("Q3, undone"));
        b.shell->flushHistory();
        b.shell->releaseProject();
        b.shell->hide();
        b.shell.reset();
    }
    // ── [I-0313] (Apple's): typing into the first of two EMPTY scenes stays in that scene (a project of its own) ────────
    {
        Rig e;
        e.projectDir = r.projectDir + QStringLiteral("-empty");
        e.appSupport = r.appSupport;
        e.bridge.bootstrap(QStringLiteral("Baseline Tester"), e.appSupport);
        e.projectID = e.bridge.createProject(e.projectDir, e.appSupport, QStringLiteral("Empty"), QStringLiteral("empty"))
                          .value(QStringLiteral("projectID")).toString();
        const QVariantMap s0 = e.bridge.openProject(e.projectDir, e.appSupport).value(QStringLiteral("scenes")).toList().at(0).toMap();
        const auto saveIn = [&](const QVariantMap& sc, const QString& text) {
            e.bridge.saveScene(e.projectID, e.projectDir, e.appSupport, sc.value(QStringLiteral("sceneID")).toString(),
                               sc.value(QStringLiteral("metadataPath")).toString(), sc.value(QStringLiteral("contentPath")).toString(),
                               text, 0, 0, 0.0);
        };
        saveIn(s0, QStringLiteral("Beta."));
        QVariantMap prev = s0;
        for (const QString& body : {QString(), QString(), QStringLiteral("Gamma.")}) {
            const QVariantMap made = e.bridge.createScene(e.projectDir, e.appSupport, e.projectID,
                                                          s0.value(QStringLiteral("chapterID")).toString(),
                                                          prev.value(QStringLiteral("sceneID")).toString());
            saveIn(made, body);
            prev = made;
        }
        check(e.load(), QStringLiteral("I-0313: the empty-scenes project loaded"));
        armConfirmer(e.shell.get());
        e.caretAtSceneStart(1);
        QTest::keyClicks(e.editor, QStringLiteral("Z"));
        QApplication::processEvents();
        check(e.texts() == QStringList({QStringLiteral("Beta."), QStringLiteral("Z"), QString(), QStringLiteral("Gamma.")}),
              QStringLiteral("I-0313: the Z is in the first empty scene (got %1)").arg(e.texts().join(QStringLiteral(" | "))));
        e.shell->flushHistory();
        e.shell->releaseProject();
        e.shell->hide();
        e.shell.reset();
    }
    // ── [SP-189] the background sync verification: the disk wins, silently; a scene typed into since is skipped ──────────
    {
        Rig v;
        v.projectDir = r.projectDir + QStringLiteral("-verify");
        v.appSupport = r.appSupport;
        v.bridge.bootstrap(QStringLiteral("Baseline Tester"), v.appSupport);
        v.projectID = v.bridge.createProject(v.projectDir, v.appSupport, QStringLiteral("Verify"), QStringLiteral("verify"))
                          .value(QStringLiteral("projectID")).toString();
        const QVariantMap v0 = v.bridge.openProject(v.projectDir, v.appSupport).value(QStringLiteral("scenes")).toList().at(0).toMap();
        v.bridge.saveScene(v.projectID, v.projectDir, v.appSupport, v0.value(QStringLiteral("sceneID")).toString(),
                           v0.value(QStringLiteral("metadataPath")).toString(), v0.value(QStringLiteral("contentPath")).toString(),
                           QStringLiteral("Alpha one. Alpha two."), 0, 0, 0.0);
        const QVariantMap v1 = v.bridge.createScene(v.projectDir, v.appSupport, v.projectID,
                                                    v0.value(QStringLiteral("chapterID")).toString(), v0.value(QStringLiteral("sceneID")).toString());
        v.bridge.saveScene(v.projectID, v.projectDir, v.appSupport, v1.value(QStringLiteral("sceneID")).toString(),
                           v1.value(QStringLiteral("metadataPath")).toString(), v1.value(QStringLiteral("contentPath")).toString(),
                           QStringLiteral("Gamma body."), 0, 0, 0.0);
        check(v.load(), QStringLiteral("SP-189: the project loaded"));
        armConfirmer(v.shell.get());
        auto& r = v;   // the checks below read as the rest of this file does
        const auto waitVerified = [&](int compared) {
            for (int i = 0; i < 200 && r.shell->verifyStats().compared < compared; ++i) { QTest::qWait(50); }
            return r.shell->verifyStats().compared >= compared;
        };
        const auto segOf = [&](const QString& marker) {
            const int at = int(r.editor->document()->find(marker).selectionStart());
            return r.shell->sceneDocument().segments().at(r.shell->sceneDocument().sceneIndexForCaret(at));
        };
        // a. The scene a split keeps is changed on disk behind the list: the verification puts the list right from the disk,
        //    and the caret stays in the new scene, at its start.
        const SceneSegment head = segOf(QStringLiteral("Gamma "));
        const QString headFile = r.projectDir + QLatin1Char('/') + head.contentPath;
        r.shell->beforeVerifyRead = [&] {
            QFile f(headFile);
            if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) { f.write("Gamma changed on disk "); }
        };
        const EditorShell::VerifyStats was = r.shell->verifyStats();
        check(r.landing([&] { r.caretAt(QStringLiteral("Gamma ")); r.shell->splitScene(); }), QStringLiteral("SP-189 a: the split landed"));
        const int tail = r.shell->sceneDocument().sceneIndexForCaret(r.editor->textCursor().position());
        const QString tailID = tail >= 0 ? r.shell->sceneDocument().segments().at(tail).sceneID : QString();
        check(waitVerified(was.compared + 1), QStringLiteral("SP-189 a: verified"));
        r.shell->beforeVerifyRead = nullptr;
        const int hi = r.shell->sceneDocument().sceneIndexForScene(head.sceneID);
        check(hi >= 0 && r.shell->sceneDocument().segments().at(hi).text == QStringLiteral("Gamma changed on disk "),
              QStringLiteral("SP-189 a: the disk's text is in the list"));
        check(r.shell->verifyStats().corrected == was.corrected + 1, QStringLiteral("SP-189 a: one scene put right"));
        check(r.shell->sceneDocument().textMatchesDocument(), QStringLiteral("SP-189 a: the document shows it"));
        const int ti = r.shell->sceneDocument().sceneIndexForScene(tailID);
        check(ti >= 0 && r.editor->textCursor().position() == r.shell->sceneDocument().segments().at(ti).bodyStart,
              QStringLiteral("SP-189 a: the caret is still at the new scene's start"));
        check(r.shell->dirtySceneCount() == 0, QStringLiteral("SP-189 a: nothing to save — the disk already has it"));
        r.listMatchesDisk(QStringLiteral("SP-189 a"));

        // b. Changed on disk AND typed into before the verification came back: the writer's text wins (Q2).
        const SceneSegment head2 = segOf(QStringLiteral("Alpha two."));
        const QString file2 = r.projectDir + QLatin1Char('/') + head2.contentPath;
        r.shell->beforeVerifyRead = [&] {
            QFile f(file2);
            if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) { f.write("Alpha changed on disk"); }
            QThread::msleep(800);   // the writer types meanwhile
        };
        const EditorShell::VerifyStats was2 = r.shell->verifyStats();
        check(r.landing([&] { r.caretAt(QStringLiteral("Alpha ")); r.shell->splitScene(); }), QStringLiteral("SP-189 b: the split landed"));
        r.caretAt(QStringLiteral("Alpha"));
        QTest::keyClicks(r.editor, QStringLiteral("Q"));
        check(waitVerified(was2.compared + 1), QStringLiteral("SP-189 b: verified"));
        r.shell->beforeVerifyRead = nullptr;
        check(r.shell->verifyStats().skipped == was2.skipped + 1, QStringLiteral("SP-189 b: the typed-into scene skipped"));
        check(r.shell->verifyStats().corrected == was2.corrected, QStringLiteral("SP-189 b: nothing overwritten"));
        const int bi = r.shell->sceneDocument().sceneIndexForScene(head2.sceneID);
        check(bi >= 0 && r.shell->sceneDocument().segments().at(bi).text.contains(QStringLiteral("AlphaQ")),
              QStringLiteral("SP-189 b: the writer's typing is kept"));
        r.listMatchesDisk(QStringLiteral("SP-189 b (saved)"));
        v.shell->flushHistory();
        v.shell->releaseProject();
        v.shell->hide();
        v.shell.reset();
    }
    // ── [I-0347] (Apple T-0573): a split keeps the caret at its height in the window (it jumped to the top line) ────────
    {
        Rig k;
        k.projectDir = r.projectDir + QStringLiteral("-height");
        k.appSupport = r.appSupport;
        k.bridge.bootstrap(QStringLiteral("Baseline Tester"), k.appSupport);
        k.projectID = k.bridge.createProject(k.projectDir, k.appSupport, QStringLiteral("Height"), QStringLiteral("height"))
                          .value(QStringLiteral("projectID")).toString();
        // As dumas: several scenes of long paragraphs that WRAP (the view scrolls by block and by line within it).
        const QVariantMap k0 = k.bridge.openProject(k.projectDir, k.appSupport).value(QStringLiteral("scenes")).toList().at(0).toMap();
        const QString sentence = QStringLiteral("She walked along the quay in the evening light, thinking of the letter. ");
        const auto body = [&](int scene) {
            QStringList paras;
            for (int i = 1; i <= 30; ++i) { paras.append(QStringLiteral("S%1P%2 ").arg(scene).arg(i) + sentence.repeated(8)); }
            return paras.join(QStringLiteral("\n\n"));
        };
        k.bridge.saveScene(k.projectID, k.projectDir, k.appSupport, k0.value(QStringLiteral("sceneID")).toString(),
                           k0.value(QStringLiteral("metadataPath")).toString(), k0.value(QStringLiteral("contentPath")).toString(),
                           body(1), 0, 0, 0.0);
        QVariantMap prevK = k0;
        for (int sc = 2; sc <= 5; ++sc) {
            const QVariantMap made = k.bridge.createScene(k.projectDir, k.appSupport, k.projectID,
                                                          k0.value(QStringLiteral("chapterID")).toString(),
                                                          prevK.value(QStringLiteral("sceneID")).toString());
            k.bridge.saveScene(k.projectID, k.projectDir, k.appSupport, made.value(QStringLiteral("sceneID")).toString(),
                               made.value(QStringLiteral("metadataPath")).toString(), made.value(QStringLiteral("contentPath")).toString(),
                               body(sc), 0, 0, 0.0);
            prevK = made;
        }
        check(k.load(), QStringLiteral("I-0347: the long project loaded"));
        armConfirmer(k.shell.get());
        k.caretAt(QStringLiteral("S3P15 She walked along the quay in the evening light, thinking"), false);   // mid-paragraph
        k.editor->ensureCursorVisible();
        QScrollBar* bar = k.editor->verticalScrollBar();
        // The caret's line about a third of the way down the window, as a writer mid-page has it.
        for (int i = 0; i < 400 && k.editor->cursorRect().top() < k.editor->viewport()->height() / 3 && bar->value() > 0; ++i) {
            bar->setValue(bar->value() - 1);
        }
        QApplication::processEvents();
        const int before = k.editor->cursorRect().top();
        check(before > k.editor->fontMetrics().lineSpacing() * 3, QStringLiteral("I-0347: the caret starts well below the top (%1 px)").arg(before));
        check(k.landing([&] { k.shell->splitScene(); }), QStringLiteral("I-0347: the split landed"));
        QApplication::processEvents();
        const int after = k.editor->cursorRect().top();
        check(std::abs(after - before) <= k.editor->fontMetrics().lineSpacing() * 2,
              QStringLiteral("I-0347: the caret keeps its height across the split (%1 px → %2 px)").arg(before).arg(after));
        k.shell->flushHistory();
        k.shell->releaseProject();
        k.shell->hide();
        k.shell.reset();
    }
    // ── [I-0348]: reopening puts the writer back where they were, in a long book of wrapped paragraphs ───────────────────
    {
        const QString dir = r.projectDir + QStringLiteral("-reopen");
        QString pid;
        {
            ScriviBridge b;
            b.bootstrap(QStringLiteral("Baseline Tester"), r.appSupport);
            pid = b.createProject(dir, r.appSupport, QStringLiteral("Reopen"), QStringLiteral("reopen")).value(QStringLiteral("projectID")).toString();
            const QVariantMap s0 = b.openProject(dir, r.appSupport).value(QStringLiteral("scenes")).toList().at(0).toMap();
            const QString sentence = QStringLiteral("She walked along the quay in the evening light, thinking of the letter. ");
            const auto body = [&](int scene) {
                QStringList paras;
                for (int i = 1; i <= 8; ++i) { paras.append(QStringLiteral("S%1P%2 ").arg(scene).arg(i) + sentence.repeated(8)); }
                return paras.join(QStringLiteral("\n\n"));
            };
            const auto save = [&](const QVariantMap& sc, int n) {
                b.saveScene(pid, dir, r.appSupport, sc.value(QStringLiteral("sceneID")).toString(),
                            sc.value(QStringLiteral("metadataPath")).toString(), sc.value(QStringLiteral("contentPath")).toString(),
                            body(n), 0, 0, 0.0);
            };
            save(s0, 1);
            QVariantMap prev = s0;
            for (int n = 2; n <= 40; ++n) {
                const QVariantMap made = b.createScene(dir, r.appSupport, pid, s0.value(QStringLiteral("chapterID")).toString(),
                                                       prev.value(QStringLiteral("sceneID")).toString());
                save(made, n);
                prev = made;
            }
        }
        QString left;   // the scene the writer left
        {
            Rig a;
            a.projectDir = dir;
            a.appSupport = r.appSupport;
            a.bridge.bootstrap(QStringLiteral("Baseline Tester"), a.appSupport);
            check(a.load(), QStringLiteral("I-0348: the long project loaded"));
            QScrollBar* bar = a.editor->verticalScrollBar();
            for (int v = 0; v <= bar->maximum(); v += std::max(1, bar->pageStep())) {   // a session reads through the book
                bar->setValue(v);
                QApplication::processEvents();
            }
            a.caretAt(QStringLiteral("S30P4 She walked"), false);
            a.editor->centerCursor();
            QApplication::processEvents();
            left = a.shell->sceneDocument().segments().at(
                       a.shell->sceneDocument().sceneIndexForCaret(a.editor->textCursor().position())).sceneID;
            a.shell->saveDirtyScenes();
            a.shell->stampWritingSurface();   // as quitting does (ScriviWindow::flushEditor)
            a.shell->flushHistory();
            a.shell->releaseProject();
            a.shell->hide();
            a.shell.reset();
        }
        Rig b;
        b.projectDir = dir;
        b.appSupport = r.appSupport;
        b.bridge.bootstrap(QStringLiteral("Baseline Tester"), b.appSupport);
        check(b.load(), QStringLiteral("I-0348: the long project reopened"));
        QApplication::processEvents();
        const auto& segs = b.shell->sceneDocument().segments();
        const int at = b.shell->sceneDocument().sceneIndexForCaret(b.editor->textCursor().position());
        check(at >= 0 && segs.at(at).sceneID == left, QStringLiteral("I-0348: the caret is back in the scene the writer left"));
        const QRect caret = b.editor->cursorRect();
        check(b.editor->viewport()->rect().contains(caret.center()),
              QStringLiteral("I-0348: and on screen (caret at y=%1, window 0–%2)").arg(caret.center().y()).arg(b.editor->viewport()->height()));
        const int mid = b.shell->sceneDocument().sceneIndexForCaret(
            b.editor->cursorForPosition(QPoint(10, b.editor->viewport()->height() / 2)).position());
        check(mid >= 0 && segs.at(mid).sceneID == left,
              QStringLiteral("I-0348: the window shows that scene (it shows scene %1 of %2)").arg(mid + 1).arg(segs.size()));
        // [I-0360] A new width (a panel, the scroll bar, full screen), once the whole book has been laid out: the place is held.
        const auto settle = [&] { for (int last = -1, i = 0; i < 400 && last != b.editor->verticalScrollBar()->maximum(); ++i) { last = b.editor->verticalScrollBar()->maximum(); QTest::qWait(30); } };
        settle();
        const int lineHeight = b.editor->fontMetrics().lineSpacing();
        int was = b.editor->cursorRect().top();
        for (const int width : {1100, 1400, 1200}) {
            b.shell->resize(width, 800);
            QApplication::processEvents();
            const int now = b.editor->cursorRect().top();
            check(std::abs(now - was) <= lineHeight * 2, QStringLiteral("I-0360: the caret keeps its height at %1 px wide (%2 px → %3 px)").arg(width).arg(was).arg(now));
            settle();
            was = b.editor->cursorRect().top();
        }
        b.editor->verticalScrollBar()->setValue(b.editor->verticalScrollBar()->value() - 200);   // read elsewhere, the caret off screen
        const auto topScene = [&] { return b.shell->sceneDocument().sceneIndexForCaret(b.editor->cursorForPosition(QPoint(0, 0)).position()); };
        const int read = topScene();
        b.shell->resize(1100, 800);
        QApplication::processEvents();
        check(topScene() == read, QStringLiteral("I-0360: a page read elsewhere stays (scene %1 → %2)").arg(read + 1).arg(topScene() + 1));
        b.shell->flushHistory();
        b.shell->releaseProject();
        b.shell->hide();
        b.shell.reset();
    }
    // c. The comparison itself: the same scenes in another order are put back in the disk's order; scenes the list does not
    //    know, a chapter gone and another chapter order are reported, never guessed at.
    {
        const auto seg = [](const QString& id, const QString& chapter) {
            SceneSegment s;
            s.sceneID = id;
            s.chapterID = chapter;
            s.metadataPath = QStringLiteral("manuscript/chapter-%1/%2.meta.json").arg(chapter, id);
            s.chapterMetadataPath = QStringLiteral("manuscript/chapter-%1/chapter.meta.json").arg(chapter);
            s.text = id;
            return s;
        };
        const QList<SceneSegment> now{seg(QStringLiteral("z"), QStringLiteral("A")), seg(QStringLiteral("a"), QStringLiteral("B")),
                                      seg(QStringLiteral("b"), QStringLiteral("B")), seg(QStringLiteral("c"), QStringLiteral("B"))};
        const auto chapter = [&](const QStringList& ids, bool present = true) {
            QStringList paths;
            for (const QString& id : ids) { paths.append(QStringLiteral("manuscript/chapter-B/%1.meta.json").arg(id)); }
            return QVariantMap{{QStringLiteral("chapterMetadataPath"), now[1].chapterMetadataPath},
                               {QStringLiteral("present"), present}, {QStringLiteral("scenes"), paths}};
        };
        RangeVerify::Request req;
        req.chapters = QStringList{now[1].chapterMetadataPath};
        const auto diskOf = [&](const QVariantMap& c, const QStringList& order = {}) {
            QVariantMap d;
            d.insert(QStringLiteral("chapters"), QVariantList{c});
            if (!order.isEmpty()) { d.insert(QStringLiteral("chapterOrder"), order); }
            return d;
        };
        RangeVerify::Outcome out = RangeVerify::compare(req, diskOf(chapter(QStringList{"c", "a", "b"})), now);
        QStringList got;
        for (const auto& sc : out.correction.scenes) { got.append(sc.sceneID + QLatin1Char('>') + sc.afterSceneID); }
        check(got == QStringList{"c>z", "a>c", "b>a"} && out.uncorrectable.isEmpty(),
              QStringLiteral("SP-189 c: a reordered chapter put back in the disk's order: ") + got.join(QLatin1Char(' ')));
        out = RangeVerify::compare(req, diskOf(chapter(QStringList{"a", "b", "c", "new"})), now);
        check(out.correction.scenes.isEmpty() && out.uncorrectable.size() == 1, QStringLiteral("SP-189 c: an unknown scene is reported"));
        out = RangeVerify::compare(req, diskOf(chapter(QStringList{}, false)), now);
        check(out.uncorrectable.size() == 1, QStringLiteral("SP-189 c: a chapter gone from disk is reported"));
        out = RangeVerify::compare(req, diskOf(chapter(QStringList{"a", "b", "c"}),
                                               QStringList{now[1].chapterMetadataPath, now[0].chapterMetadataPath}), now);
        check(out.uncorrectable == QStringList{QStringLiteral("the chapter order")}, QStringLiteral("SP-189 c: another chapter order is reported"));
        out = RangeVerify::compare(req, diskOf(chapter(QStringList{"a", "b", "c"})), now);
        check(out.correction.scenes.isEmpty() && out.uncorrectable.isEmpty(), QStringLiteral("SP-189 c: no difference, nothing to do"));
    }

    if (failures == 0) { std::printf("structural_baseline_smoke: all checks passed\n"); }
    return failures == 0 ? 0 : 1;
}
