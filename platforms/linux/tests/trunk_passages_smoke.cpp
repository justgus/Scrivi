// trunk_passages_smoke.cpp — EP-070 S2 (SP-305, T-0943–T-0946): passages, scenes and chapters to the Trunk while writing.
//
// A REAL `EditorShell` on a real project; the commands through the real right-click and Navigator menus; the manuscript read back
// FROM DISK, the Trunk through `trunk_list`. Covers Q8's list: one scene, across scenes and chapters, whole rows, the only scene, a
// failed cut, Undo and Redo, a refused undo, text that moved, a Trunk that cannot be written, and closing while an entry is saved.
// ⚠️ NOT covered (live pass only): the Edit menu's two items, Orca, a large history.
//
//   argv[1] = folder for the projects; $XDG_DATA_HOME drives appSupportRoot; Qt offscreen (set by the script).

#include "AppSupport.hpp"
#include "EditorShell.hpp"
#include "HistoryCapture.hpp"
#include "ManuscriptEditor.hpp"
#include "ScriviBridge.hpp"

#include <QApplication>
#include <QClipboard>
#include <QContextMenuEvent>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QProcess>
#include <QTest>
#include <QTextCursor>
#include <QTextDocument>
#include <QTimer>
#include <QTreeView>

#include <cstdio>
#include <functional>
#include <memory>

namespace {

int failures = 0;

void check(bool cond, const QString& what)
{
    if (!cond) {
        std::printf("FAIL: %s\n", qUtf8Printable(what));
        ++failures;
    }
}

QStringList notices;
void armNoticeCatcher(QObject* owner)
{
    auto* t = new QTimer(owner);
    t->setInterval(20);
    QObject::connect(t, &QTimer::timeout, [] {
        if (auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
            notices.append(box->text());
            box->accept();
        }
    });
    t->start();
}

struct Scene { QString sceneID; QString chapterID; QString chapterTitle; QString text; QString contentPath; };

struct Rig {
    ScriviBridge bridge;
    QString projectDir;
    QString appSupport;
    QString projectID;
    std::unique_ptr<EditorShell> shell;
    ManuscriptEditor* editor = nullptr;

    bool load()
    {
        shell = std::make_unique<EditorShell>();
        QEventLoop loop;
        bool ok = false;
        QObject::connect(shell.get(), &EditorShell::loadFinished, &loop, [&](bool r) { ok = r; loop.quit(); });
        shell->load(projectDir, appSupport, QStringLiteral("Passages"));
        QTimer::singleShot(60000, &loop, &QEventLoop::quit);
        loop.exec();
        editor = shell->findChild<ManuscriptEditor*>();
        if (!ok || editor == nullptr) {
            return false;
        }
        shell->show();
        shell->activateWindow();
        check(QTest::qWaitForWindowActive(shell.get()), QStringLiteral("the window became active"));
        editor->setFocus();
        QApplication::processEvents();
        return true;
    }
    void close()
    {
        shell->flushHistory();
        shell->saveDirtyScenes();
        shell->releaseProject();
        shell->hide();
        shell.reset();
        editor = nullptr;
    }
    // The manuscript as the core reads it from disk, in reading order.
    QList<Scene> manuscript()
    {
        if (shell != nullptr) {
            shell->saveDirtyScenes();
        }
        QList<Scene> out;
        QStringList ids;
        for (const QVariant& v : bridge.openProject(projectDir, appSupport).value(QStringLiteral("scenes")).toList()) {
            const QVariantMap s = v.toMap();
            out.append({s.value(QStringLiteral("sceneID")).toString(), s.value(QStringLiteral("chapterID")).toString(),
                        s.value(QStringLiteral("chapterTitle")).toString(), {},
                        s.value(QStringLiteral("contentPath")).toString()});
            ids.append(out.last().sceneID);
        }
        const QHash<QString, QString> texts = bridge.readSceneTexts(projectDir, ids);
        for (Scene& s : out) {
            s.text = texts.value(s.sceneID);
        }
        return out;
    }
    QStringList texts()
    {
        QStringList t;
        for (const Scene& s : manuscript()) {
            t.append(s.text);
        }
        return t;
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
    void type(const QString& text) { QTest::keyClicks(editor, text); QApplication::processEvents(); }
    void control(Qt::Key k, Qt::KeyboardModifiers extra = Qt::NoModifier)
    {
        const QString text(QChar(char16_t(k - Qt::Key_A + 1)));
        QTest::sendKeyEvent(QTest::Press, editor, k, text, Qt::ControlModifier | extra);
        QTest::sendKeyEvent(QTest::Release, editor, k, text, Qt::ControlModifier | extra);
        settle();
    }
    // `act` starts a structural edit (a structured paste, or an undo/redo across one): wait for it to LAND, timed. ✅ [SP-191]:
    // it reloads nothing — the project is never re-read.
    bool landing(const std::function<void()>& act)
    {
        QEventLoop loop;
        bool ok = false;
        bool done = false;
        QObject::connect(shell.get(), &EditorShell::structuralEditFinished, &loop, [&](bool r) {
            ok = r;
            done = true;
            loop.quit();
        });
        QTimer::singleShot(30000, &loop, &QEventLoop::quit);
        const int loads = shell->loadCount();
        act();
        if (!done) {   // ⚠️ the edit can land inside `act`'s own wait — a quit before exec() is lost
            loop.exec();
        }
        settle();
        check(shell->loadCount() == loads, QStringLiteral("[SP-191] the structural edit reloaded nothing"));
        return ok;
    }
    void undo() { control(Qt::Key_Z); }
    void redo() { control(Qt::Key_Z, Qt::ShiftModifier); }
    // Everything the shell has running has landed: the entry's write, its cut, the entry following an undo.
    void quiet()
    {
        check(QTest::qWaitFor([this] { return !shell->backgroundWorkInProgress(); }, 30000), QStringLiteral("the work landed"));
        settle();
    }
    // The right-click menu as the menu key opens it.
    QMenu* menu()
    {
        QContextMenuEvent e(QContextMenuEvent::Keyboard, QPoint(5, 5), QPoint(5, 5));
        QApplication::sendEvent(editor->viewport(), &e);
        return editor->findChild<QMenu*>(QStringLiteral("manuscriptMenu"));
    }
    void choose(const QString& item)
    {
        QMenu* m = menu();
        check(m != nullptr, QStringLiteral("the right-click menu opened"));
        if (m == nullptr) { return; }
        for (QAction* a : m->actions()) {
            if (a->text() == item) {
                check(a->isEnabled(), QStringLiteral("\"%1\" is available").arg(item));
                a->trigger();
            }
        }
        m->close();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    }
    void toTrunk(bool setAside)
    {
        choose(setAside ? QStringLiteral("Set Aside to the Trunk") : QStringLiteral("Send a Copy to the Trunk"));
        quiet();
    }
    QVariantList entries() { return bridge.trunkList(appSupport).value(QStringLiteral("entries")).toList(); }
    static void settle() { QTest::qWait(60); }
};

const QString A = QStringLiteral("Alpha one. Alpha two.");
const QString B = QStringLiteral("Bravo one. Bravo two.");
const QString C = QStringLiteral("Charlie one. Charlie two.");
const QString D = QStringLiteral("Delta one. Delta two.");
const QString kCasket = QStringLiteral("The Black Casket");

QString shown(const QStringList& l) { return QStringLiteral("[\"%1\"]").arg(l.join(QStringLiteral("\", \""))); }
QString textOf(const QVariantList& entries) { return entries.isEmpty() ? QString() : entries.last().toMap().value(QStringLiteral("text")).toString(); }
QVariantMap from(const QVariantList& entries) { return entries.isEmpty() ? QVariantMap() : entries.last().toMap().value(QStringLiteral("provenance")).toMap(); }

// The Navigator row's menu (modal): its items recorded, `item` chosen when named.
QStringList rowMenu(EditorShell* shell, const QString& row, const QString& item)
{
    QStringList items;
    for (QTreeView* tree : shell->findChildren<QTreeView*>()) {
        if (tree->contextMenuPolicy() != Qt::CustomContextMenu) { continue; }
        tree->expandAll();
        const QModelIndexList hits = tree->model()->match(tree->model()->index(0, 0), Qt::DisplayRole, row, 1, Qt::MatchContains | Qt::MatchRecursive);
        if (hits.isEmpty()) { continue; }
        tree->scrollTo(hits.first());
        QTimer::singleShot(150, tree, [&items, item] {
            auto* m = qobject_cast<QMenu*>(QApplication::activePopupWidget());
            if (m == nullptr) { return; }
            QAction* chosen = nullptr;
            for (QAction* a : m->actions()) {
                items.append(a->text());
                if (a->text() == item) { chosen = a; }
            }
            if (chosen != nullptr) { m->setActiveAction(chosen); QTest::keyClick(m, Qt::Key_Return); } else { m->close(); }
        });
        emit tree->customContextMenuRequested(tree->visualRect(hits.first()).center());
        return items;
    }
    return items;
}

void write(const QString& path, const QByteArray& bytes)
{
    QFile f(path);
    check(f.open(QIODevice::WriteOnly) && f.write(bytes) == bytes.size(), QStringLiteral("wrote %1").arg(path));
}
QByteArray read(const QString& path)
{
    QFile f(path);
    check(f.open(QIODevice::ReadOnly), QStringLiteral("read %1").arg(path));
    return f.readAll();
}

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

}  // namespace

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    if (argc < 2) {
        std::fprintf(stderr, "usage: trunk_passages_smoke <folder>\n");
        return 2;
    }
    armNoticeCatcher(&app);
    armBranchChooserAnswer(&app);

    Rig rig;
    rig.projectDir = QString::fromUtf8(argv[1]) + QStringLiteral("/passages.inkwyn");
    rig.appSupport = scrivi::linux_app::appSupportRoot();
    rig.bridge.bootstrap(QStringLiteral("Scrivi"), rig.appSupport);
    rig.projectID = rig.bridge.createProject(rig.projectDir, rig.appSupport, QStringLiteral("Passages"),
                                             QStringLiteral("passages")).value(QStringLiteral("projectID")).toString();
    // Chapter 1 [A, B] · chapter 2 "The Black Casket" [C] · chapter 3 [D], on disk before the first open.
    {
        auto scenes = [&] { return rig.bridge.openProject(rig.projectDir, rig.appSupport).value(QStringLiteral("scenes")).toList(); };
        const QVariantMap first = scenes().first().toMap();
        rig.bridge.createScene(rig.projectDir, rig.appSupport, rig.projectID, first.value(QStringLiteral("chapterID")).toString(),
                               first.value(QStringLiteral("sceneID")).toString());
        rig.bridge.createChapter(rig.projectDir, rig.appSupport, rig.projectID);
        rig.bridge.createChapter(rig.projectDir, rig.appSupport, rig.projectID);
        const QVariantList all = scenes();
        const QStringList seeds{A, B, C, D};
        for (int i = 0; i < all.size() && i < 4; ++i) {
            const QVariantMap s = all.at(i).toMap();
            rig.bridge.saveScene(rig.projectID, rig.projectDir, rig.appSupport, s.value(QStringLiteral("sceneID")).toString(),
                                 s.value(QStringLiteral("metadataPath")).toString(),
                                 s.value(QStringLiteral("contentPath")).toString(), seeds.at(i), 0, 0, 0.0);
        }
        rig.bridge.renameChapter(rig.projectDir, all.at(2).toMap().value(QStringLiteral("chapterMetadataPath")).toString(), kCasket);
        rig.bridge.closeProject(rig.projectDir);
    }
    const QStringList base{A, B, C, D};
    check(rig.load(), QStringLiteral("project loaded"));
    check(rig.texts() == base, QStringLiteral("the seeds: %1").arg(shown(rig.texts())));

    // ── §1 the right-click menu; [I-0427]: its Cut across a scene break is the structural cut ─────────────────────────
    rig.caretAt(QStringLiteral("Alpha one."));
    {
        QMenu* m = rig.menu();
        QStringList items, off;
        for (QAction* a : m != nullptr ? m->actions() : QList<QAction*>()) {
            if (a->isSeparator()) { continue; }
            items.append(a->text());
            if (!a->isEnabled()) { off.append(a->text()); }
        }
        check(items == QStringList{QStringLiteral("Cut"), QStringLiteral("Copy"), QStringLiteral("Paste"), QStringLiteral("Select All"),
                                   QStringLiteral("Set Aside to the Trunk"), QStringLiteral("Send a Copy to the Trunk")},
              QStringLiteral("§1 the menu: %1").arg(shown(items)));
        check(off.contains(QStringLiteral("Cut")) && off.contains(QStringLiteral("Set Aside to the Trunk")),
              QStringLiteral("§1 nothing selected: %1 are dimmed").arg(shown(off)));
        if (m != nullptr) { m->close(); }
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    }
    rig.select(QStringLiteral("Alpha two."), QStringLiteral("Bravo one."));
    check(rig.landing([&] { rig.choose(QStringLiteral("Cut")); }), QStringLiteral("§1 Cut landed"));
    check(rig.texts() == QStringList{QStringLiteral("Alpha one.  Bravo two."), C, D}, QStringLiteral("§1 Cut: %1").arg(shown(rig.texts())));
    check(rig.landing([&] { rig.undo(); }) && rig.texts() == base, QStringLiteral("§1 its undo: %1").arg(shown(rig.texts())));
    check(rig.entries().isEmpty(), QStringLiteral("§1 a Cut is nothing to the Trunk"));

    // ── §2 a passage within one scene ─────────────────────────────────────────────────────────────────────────────────
    QApplication::clipboard()->setText(QStringLiteral("mine"));
    rig.select(QStringLiteral("Alpha two."), QStringLiteral("Alpha two."));
    rig.toTrunk(false);
    check(rig.texts() == base, QStringLiteral("§2 Send a Copy leaves the manuscript"));
    QVariantList e = rig.entries();
    check(e.size() == 1 && textOf(e) == QStringLiteral("Alpha two."), QStringLiteral("§2 the copy: \"%1\"").arg(textOf(e)));
    check(from(e).value(QStringLiteral("offsetUtf8")).toInt() == 11 && from(e).value(QStringLiteral("length")).toInt() == 10
              && !from(e).contains(QStringLiteral("scenes")) && from(e).value(QStringLiteral("workTitle")).toString() == QStringLiteral("Passages")
              && from(e).value(QStringLiteral("sceneTitle")).toString() == QStringLiteral("Opening Scene"),
          QStringLiteral("§2 where it came from: %1").arg(QString::fromUtf8(QJsonDocument(QJsonObject::fromVariantMap(e.last().toMap())).toJson(QJsonDocument::Compact))));
    rig.toTrunk(true);
    e = rig.entries();
    check(e.size() == 2 && rig.texts().first() == QStringLiteral("Alpha one. "), QStringLiteral("§2 Set Aside: %1").arg(shown(rig.texts())));
    check(QApplication::clipboard()->text() == QStringLiteral("mine"), QStringLiteral("§2 the clipboard is untouched"));
    rig.undo();
    rig.quiet();
    check(rig.texts() == base && rig.entries().size() == 1, QStringLiteral("§2 ONE undo: the text back, the entry out"));
    rig.redo();
    rig.quiet();
    check(rig.texts().first() == QStringLiteral("Alpha one. ") && rig.entries().size() == 2, QStringLiteral("§2 redo: both again"));
    rig.undo();
    rig.redo();
    rig.undo();
    rig.quiet();
    check(rig.texts() == base && rig.entries().size() == 1, QStringLiteral("§2 undo, redo, undo quickly: the entry ends where the text does"));

    // ── §3 across scenes and chapters ─────────────────────────────────────────────────────────────────────────────────
    rig.select(QStringLiteral("Bravo two."), QStringLiteral("Charlie one."));
    rig.toTrunk(false);
    e = rig.entries();
    check(textOf(e) == QStringLiteral("Bravo two.\n\n# The Black Casket\n\nCharlie one."), QStringLiteral("§3 the copy: \"%1\"").arg(textOf(e)));
    check(from(e).value(QStringLiteral("scenes")).toList().size() == 2 && rig.texts() == base, QStringLiteral("§3 two spans, the manuscript as it was"));
    rig.select(QStringLiteral("Alpha two."), QStringLiteral("Delta one."));
    rig.toTrunk(true);
    e = rig.entries();
    check(e.size() == 3 && from(e).value(QStringLiteral("scenes")).toList().size() == 4 && rig.texts() == QStringList{QStringLiteral("Alpha one.  Delta two.")},
          QStringLiteral("§3 four scenes set aside as one: %1").arg(shown(rig.texts())));
    check(rig.landing([&] { rig.undo(); }), QStringLiteral("§3 the undo landed"));
    rig.quiet();
    QList<Scene> m = rig.manuscript();
    check(rig.texts() == base && m.size() == 4 && m.at(2).chapterTitle == kCasket && rig.entries().size() == 2,
          QStringLiteral("§3 ONE undo: scenes, chapters and titles back, the entry out: %1").arg(shown(rig.texts())));
    check(rig.landing([&] { rig.redo(); }), QStringLiteral("§3 the redo landed"));
    rig.quiet();
    check(rig.texts().size() == 1 && rig.entries().size() == 3, QStringLiteral("§3 redo: set aside again"));

    // A refused undo: the file changed under it. The entry stays in, as the text stays out (Q4).
    m = rig.manuscript();
    const QString file = QDir(rig.projectDir).filePath(m.first().contentPath);
    const QByteArray good = read(file);
    write(file, "Changed elsewhere.");
    notices.clear();
    check(!rig.landing([&] { rig.undo(); }), QStringLiteral("§3 an undo the disk refuses"));
    rig.quiet();
    check(rig.entries().size() == 3 && !notices.isEmpty(), QStringLiteral("§3 … leaves the entry in the Trunk, and says so (%1 entries)").arg(rig.entries().size()));
    write(file, good);
    check(rig.landing([&] { rig.undo(); }), QStringLiteral("§3 undone once it can be"));
    rig.quiet();
    check(rig.texts() == base && rig.entries().size() == 2, QStringLiteral("§3 … and the entry goes with it: %1").arg(shown(rig.texts())));

    // ── §4 what fails leaves nothing behind (AC3) ─────────────────────────────────────────────────────────────────────
    m = rig.manuscript();
    const QString second = QDir(rig.projectDir).filePath(m.at(1).contentPath);
    write(second, "Changed elsewhere.");
    rig.select(QStringLiteral("Alpha two."), QStringLiteral("Bravo one."));
    rig.toTrunk(true);
    write(second, B.toUtf8());
    check(rig.entries().size() == 2 && rig.shell->sceneDocument().segments().size() == 4,
          QStringLiteral("§4 a cut the disk refuses: the entry is taken back (%1)").arg(rig.entries().size()));
    check(rig.texts() == base, QStringLiteral("§4 … the manuscript whole: %1").arg(shown(rig.texts())));

    rig.select(QStringLiteral("Alpha two."), QStringLiteral("Alpha two."));
    rig.shell->sendSelectionToTrunk(true);
    rig.caretAt(QStringLiteral("Delta one."));   // before the entry is saved
    rig.quiet();
    check(rig.texts() == base && rig.entries().size() == 2, QStringLiteral("§4 the selection moved: no cut, no entry"));

    const QString world = QDir(rig.appSupport).filePath(QStringLiteral("Trunk.inkwynworld"));
    check(QDir().rename(world, world + QStringLiteral(".away")), QStringLiteral("§4 the Trunk moved away"));
    write(world, "not a world");
    notices.clear();
    rig.select(QStringLiteral("Alpha two."), QStringLiteral("Alpha two."));
    rig.toTrunk(true);
    check(rig.texts() == base && notices.join(u' ').contains(QStringLiteral("could not be put in the Trunk")),
          QStringLiteral("§4 a Trunk that cannot be written: nothing is cut, and it says so (%1)").arg(shown(notices)));
    QFile::remove(world);
    check(QDir().rename(world + QStringLiteral(".away"), world), QStringLiteral("§4 and back"));

    // ── §5 the Navigator's rows ───────────────────────────────────────────────────────────────────────────────────────
    const QStringList both{QStringLiteral("Set Aside to the Trunk"), QStringLiteral("Send a Copy to the Trunk")};
    QStringList items = rowMenu(rig.shell.get(), QStringLiteral("Delta one"), both.at(1));
    rig.quiet();
    check(items.contains(both.at(0)) && items.contains(both.at(1)), QStringLiteral("§5 a scene row's menu: %1").arg(shown(items)));
    e = rig.entries();
    check(e.size() == 3 && textOf(e).endsWith(D) && rig.texts() == base, QStringLiteral("§5 the last scene copied: \"%1\"").arg(textOf(e)));
    items = rowMenu(rig.shell.get(), kCasket, both.at(0));
    rig.quiet();
    e = rig.entries();
    check(items.contains(both.at(0)) && textOf(e) == QStringLiteral("# The Black Casket\n\n") + C, QStringLiteral("§5 a chapter: \"%1\"").arg(textOf(e)));
    check(rig.texts() == QStringList{A, B, D}, QStringLiteral("§5 the chapter leaves the manuscript: %1").arg(shown(rig.texts())));
    check(rig.landing([&] { rig.undo(); }), QStringLiteral("§5 its undo landed"));
    rig.quiet();
    check(rig.texts() == base && rig.manuscript().at(2).chapterTitle == kCasket && rig.entries().size() == 3, QStringLiteral("§5 ONE undo brings it back, titled"));
    for (const int i : {0, 3}) {   // the first scene, and the last
        const QString id = rig.manuscript().at(i).sceneID;
        rig.shell->sendScenesToTrunk({id}, true);
        rig.quiet();
        QStringList left = base;
        left.removeAt(i);
        check(rig.texts() == left && textOf(rig.entries()).endsWith(base.at(i)), QStringLiteral("§5 scene %1 set aside: %2").arg(i + 1).arg(shown(rig.texts())));
        check(rig.landing([&] { rig.undo(); }), QStringLiteral("§5 scene %1's undo landed").arg(i + 1));
        rig.quiet();
        check(rig.texts() == base && rig.entries().size() == 3, QStringLiteral("§5 and back"));
    }

    // AC5: a chapter takes ALL its scenes, while the Navigator shows only one of them.
    auto* search = rig.shell->findChild<QLineEdit*>(QStringLiteral("navigatorSearch"));
    check(search != nullptr, QStringLiteral("§5 the Navigator's search"));
    if (search != nullptr) {
        search->setText(QStringLiteral("Bravo"));
        QTest::qWait(600);
        items = rowMenu(rig.shell.get(), QStringLiteral("Chapter 1"), both.at(0));
        rig.quiet();
        check(items.contains(both.at(0)) && rig.texts() == QStringList{C, D} && textOf(rig.entries()).endsWith(A + QStringLiteral("\n\n") + B),
              QStringLiteral("§5 a filtered chapter goes whole: %1 / \"%2\"").arg(shown(rig.texts()), textOf(rig.entries())));
        // [I-0428]: the chapter after it keeps its own title — it must not look as if scenes of the chapter were left behind.
        check(rig.manuscript().first().chapterTitle == kCasket && rig.manuscript().first().text == C,
              QStringLiteral("§5 the next chapter keeps its title: \"%1\"").arg(rig.manuscript().first().chapterTitle));
        search->clear();
        QTest::qWait(600);
        check(rig.landing([&] { rig.undo(); }), QStringLiteral("§5 its undo landed"));
        rig.quiet();
        check(rig.texts() == base && rig.manuscript().at(2).chapterTitle == kCasket && rig.entries().size() == 3,
              QStringLiteral("§5 and back: %1").arg(shown(rig.texts())));

        // The same with the keyboard in the search field, as when the writer has just typed there.
        search->setFocus();
        QTest::keyClicks(search, QStringLiteral("Charlie"));
        QTest::qWait(600);
        check(rig.shell->focusWidget() == search, QStringLiteral("§5 precondition: the search field has the keyboard"));
        rowMenu(rig.shell.get(), kCasket, both.at(0));
        check(rig.shell->backgroundWorkInProgress() && rig.shell->focusWidget() == rig.editor,
              QStringLiteral("§5 the manuscript takes the keyboard at once, so Ctrl+Z is its own"));
        rig.quiet();
        check(rig.texts() == QStringList{A, B, D} && rig.manuscript().at(2).chapterTitle != kCasket,
              QStringLiteral("§5 a middle chapter goes with its title: \"%1\"").arg(rig.manuscript().at(2).chapterTitle));
        search->clear();
        QTest::qWait(600);
        check(rig.landing([&] { rig.undo(); }), QStringLiteral("§5 its undo landed"));
        rig.quiet();
        check(rig.texts() == base && rig.manuscript().at(2).chapterTitle == kCasket && rig.entries().size() == 3,
              QStringLiteral("§5 and back: %1").arg(shown(rig.texts())));
    }

    // ── §6 a close waits for the entry and its cut ────────────────────────────────────────────────────────────────────
    rig.select(QStringLiteral("Delta two."), QStringLiteral("Delta two."));
    rig.shell->sendSelectionToTrunk(true);
    check(rig.shell->backgroundWorkInProgress(), QStringLiteral("§6 a close would wait"));
    bool closed = false;
    rig.shell->whenBackgroundWorkDone([&] { QTimer::singleShot(0, &app, [&] { rig.close(); closed = true; }); });   // as ScriviWindow does
    check(QTest::qWaitFor([&] { return closed; }, 30000), QStringLiteral("§6 closed"));
    check(rig.texts().last() == QStringLiteral("Delta one. ") && rig.entries().size() == 4, QStringLiteral("§6 both are kept: %1").arg(shown(rig.texts())));

    // ── §7 the only scene (Q5) ────────────────────────────────────────────────────────────────────────────────────────
    Rig one;
    one.projectDir = QString::fromUtf8(argv[1]) + QStringLiteral("/one.inkwyn");
    one.appSupport = rig.appSupport;
    one.bridge.bootstrap(QStringLiteral("Scrivi"), one.appSupport);
    one.projectID = one.bridge.createProject(one.projectDir, one.appSupport, QStringLiteral("One"), QStringLiteral("one"))
                        .value(QStringLiteral("projectID")).toString();
    one.bridge.closeProject(one.projectDir);
    check(one.load(), QStringLiteral("§7 loaded"));
    one.type(QStringLiteral("Only this"));
    const QString id = one.manuscript().first().sceneID;
    notices.clear();
    one.shell->sendScenesToTrunk({id}, true);
    one.quiet();
    check(notices.size() == 1 && one.texts() == QStringList{QStringLiteral("Only this")} && one.entries().size() == 4,
          QStringLiteral("§7 Set Aside is refused, and says why: %1").arg(shown(notices)));
    one.shell->sendScenesToTrunk({id}, false);
    one.quiet();
    check(one.entries().size() == 5 && textOf(one.entries()).endsWith(QStringLiteral("Only this")), QStringLiteral("§7 a copy is sent: \"%1\"").arg(textOf(one.entries())));
    one.close();

    // ── §8 [I-0430] a whole heading or list item takes its hidden mark (SP-306, T-0947) ───────────────────────────────
    const QString marked = QStringLiteral("One.\n\n## The Inn\n\n- salt");
    write(one.projectDir + QLatin1Char('/') + one.manuscript().first().contentPath, marked.toUtf8());
    check(one.load() && one.texts() == QStringList{marked}, QStringLiteral("§8 loaded: %1").arg(shown(one.texts())));
    const QString inn = QStringLiteral("The Inn"), salt = QStringLiteral("salt"), buffer = QStringLiteral("4");
    const QString noInn = QStringLiteral("One.\n\n\n\n- salt"), noSalt = QStringLiteral("One.\n\n## The Inn\n\n");
    const auto key = [&](Qt::Key k) { QTest::keyClick(one.editor, k); Rig::settle(); };
    const auto expect = [&](const QString& what, const QString& text) {
        check(one.texts() == QStringList{text}, QStringLiteral("§8 %1: %2").arg(what, shown(one.texts())));
    };
    const QList<std::pair<QString, std::function<void()>>> cuts{
        {QStringLiteral("Ctrl+X"), [&] { one.control(Qt::Key_X); }},
        {QStringLiteral("Cut"), [&] { one.choose(QStringLiteral("Cut")); Rig::settle(); }},
        {QStringLiteral("Backspace"), [&] { key(Qt::Key_Backspace); }},
        {QStringLiteral("Delete"), [&] { key(Qt::Key_Delete); }},
        {QStringLiteral("a buffer"), [&] { one.shell->cutIntoBuffer(buffer); Rig::settle(); }}};
    for (const auto& [how, cut] : cuts) {
        for (const auto& [word, left] : {std::pair(inn, noInn), std::pair(salt, noSalt)}) {
            one.select(word, word);
            cut();
            expect(how + QStringLiteral(" of ") + word, left);
            one.undo();
            expect(how + QStringLiteral(", undone"), marked);
        }
    }
    one.select(QStringLiteral("The"), QStringLiteral("The"));
    key(Qt::Key_Backspace);
    expect(QStringLiteral("part of a heading leaves the mark"), QStringLiteral("One.\n\n##  Inn\n\n- salt"));
    one.undo();
    one.select(inn, inn);
    one.control(Qt::Key_C);
    one.caretAt(QStringLiteral("One."));
    one.control(Qt::Key_V);
    expect(QStringLiteral("pasted inside a line, the words alone"), QStringLiteral("One.The Inn\n\n## The Inn\n\n- salt"));
    one.undo();
    one.select(inn, inn);
    one.control(Qt::Key_V);
    expect(QStringLiteral("pasted over itself"), marked);
    one.select(salt, salt);
    one.control(Qt::Key_X);
    one.select(inn, inn);
    one.control(Qt::Key_X);
    one.control(Qt::Key_V);
    expect(QStringLiteral("cut and pasted at a paragraph's start, a heading again"), noSalt);
    one.select(inn, inn);
    one.type(QStringLiteral("Rest"));
    expect(QStringLiteral("typed over, the mark stays"), QStringLiteral("One.\n\n## Rest\n\n"));
    one.select(QStringLiteral("## Rest"), QStringLiteral("## Rest"));   // [I-0436]: as a triple click selects it
    one.type(QStringLiteral("Rest"));
    expect(QStringLiteral("typed over the whole line, the mark stays"), QStringLiteral("One.\n\n## Rest\n\n"));
    one.select(QStringLiteral("Rest"), QStringLiteral("Rest"));
    one.toTrunk(true);
    check(textOf(one.entries()) == QStringLiteral("## Rest"), QStringLiteral("§8 the Trunk takes the mark: \"%1\"").arg(textOf(one.entries())));
    expect(QStringLiteral("set aside"), QStringLiteral("One.\n\n\n\n"));
    one.close();

    // ── §9 closed and opened again: the entry still follows its cut (SP-306, T-0949) ──────────────────────────────────
    for (const bool across : {false, true}) {
        const QString how = across ? QStringLiteral("across chapters") : QStringLiteral("within a scene");
        Rig work;
        work.projectDir = QString::fromUtf8(argv[1]) + (across ? QStringLiteral("/later2.inkwyn") : QStringLiteral("/later1.inkwyn"));
        work.appSupport = rig.appSupport;
        work.bridge.bootstrap(QStringLiteral("Scrivi"), work.appSupport);
        work.projectID = work.bridge.createProject(work.projectDir, work.appSupport, QStringLiteral("Later"), QStringLiteral("later"))
                             .value(QStringLiteral("projectID")).toString();
        check(work.load(), QStringLiteral("§9 loaded"));
        work.type(QStringLiteral("Alpha one Alpha two"));
        work.caretAt(QStringLiteral("Alpha one "));
        check(work.landing([&] { work.shell->splitChapter(); }), QStringLiteral("§9 a second chapter"));
        const QStringList whole = work.texts();
        const int had = work.entries().size();
        work.select(across ? QStringLiteral("one") : QStringLiteral("two"), QStringLiteral("two"));
        work.toTrunk(true);
        const QStringList cut = work.texts();
        check(cut != whole && work.entries().size() == had + 1, QStringLiteral("§9 %1: set aside: %2").arg(how, shown(cut)));
        work.close();

        // A copy of the work, history and all: its undo never takes the original's entry.
        Rig twin;
        twin.projectDir = work.projectDir + QStringLiteral("-copy.inkwyn");
        twin.appSupport = work.appSupport;
        twin.bridge.bootstrap(QStringLiteral("Scrivi"), twin.appSupport);
        check(QProcess::execute(QStringLiteral("cp"), {QStringLiteral("-R"), work.projectDir, twin.projectDir}) == 0, QStringLiteral("§9 copied"));
        const auto step = [&](Rig& r, bool undo) {
            const auto act = [&] { if (undo) { r.undo(); } else { r.redo(); } };
            if (across) { check(r.landing(act), QStringLiteral("§9 %1: the step landed").arg(how)); } else { act(); }
            r.quiet();
        };
        check(twin.load(), QStringLiteral("§9 the copy loaded"));
        step(twin, true);
        check(twin.texts() == whole && twin.entries().size() == had + 1, QStringLiteral("§9 %1: a copy's undo leaves the entry: %2, %3 of %4 entries").arg(how, shown(twin.texts())).arg(twin.entries().size()).arg(had + 1));
        twin.close();

        check(work.load(), QStringLiteral("§9 opened again"));
        step(work, true);
        check(work.texts() == whole && work.entries().size() == had, QStringLiteral("§9 %1: Undo takes the entry out: %2").arg(how, shown(work.texts())));
        work.close();
        check(work.load(), QStringLiteral("§9 and again"));
        step(work, false);
        check(work.texts() == cut && work.entries().size() == had + 1, QStringLiteral("§9 %1: Redo puts it back: %2").arg(how, shown(work.texts())));
        work.close();
    }

    if (failures > 0) {
        std::printf("%d check(s) failed\n", failures);
        return 1;
    }
    std::printf("passages-ok\n");
    return 0;
}
