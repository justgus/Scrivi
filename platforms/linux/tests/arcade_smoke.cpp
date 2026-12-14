// arcade_smoke — EP-069 S1 (SP-284, T-0861–T-0863): the Arcade on Linux, offscreen, through the real LandingWindow (Q8).
//
//   §1 the empty Arcade: its own page with the invitation; Add a Story shown, Begin and Tell hidden; the Ground's Weave empty
//   §2 Add a Work… one file: the preview (nothing written), the title edited, Add; then Add Again offered for the same file
//   §3 a PDF (Q2): Qt PDF reads its title and pages, renders its first page; added with that cover
//   §4 a folder (Q6): expanded in natural order, hidden files skipped; the bulk dialog reads each; into a new Collection
//   §5 the arches: one per work standing alone and one per Collection, covers inside their arch, rows inside the width;
//      many covers overlap past the widest (Q3); keys move the choice; the Weave holds the works shown
//   §6 Get Info… (Q7): fields filled, a contributor added, one update saved; the History in words; Generate Another
//   §7 AT-SPI (Q5): each cover and each Collection's plate a named child
//   §8 the destination menu: the Arcade's commands
//   EP-069 S2 (SP-285, T-0864–T-0867):
//   §9  the Arcade's own Undo and its commands (Q1, Q2): Move Earlier / Later, Move to Collection, Stand Alone, Remove from
//       Collection, New Collection… from the chosen works, Rename / Describe, Remove from the Arcade and its notice's Undo,
//       Delete Collection; each one Undo, then Redo; the bulk add's placement undone
//   §10 dragging (Q3, Q4): the zones; Move and Copy out of a Collection, Cancel; a reorder within; converging names a
//       Collection; a Collection's arch to the end
//   §11 Organize… (Q6) by a key and a spacing, one Undo; Find… (Q5): what does not match recedes, the match chosen, stepping
//   §12 Settings ▸ Arcade (Q7): the Weave and Rest written; Spacing not on the undo stack; Restore Arcade Defaults
//   §13 the menus: the destination menu's and a cover's arranging commands
//
//   argv[1] = scratch dir. $XDG_DATA_HOME drives appSupportRoot; offscreen (set by the script).

#include "AppEnvironment.hpp"
#include "AppSupport.hpp"
#include "ArcadeAdd.hpp"
#include "ArcadeInfo.hpp"
#include "ArcadeSurface.hpp"
#include "HallGround.hpp"
#include "HallSurface.hpp"
#include "KeepModel.hpp"
#include "KeepSettings.hpp"
#include "LandingWindow.hpp"
#include "ScriviBridge.hpp"

#include <QAccessible>
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QGroupBox>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QPageSize>
#include <QPainter>
#include <QPdfWriter>
#include <QPushButton>
#include <QStackedWidget>
#include <QTest>
#include <QTimer>
#include <QToolButton>
#include <QUndoStack>

#include <cstdio>
#include <functional>

namespace {

int failures = 0;

void check(bool cond, const QString& what)
{
    if (!cond) {
        std::printf("FAIL: %s\n", qUtf8Printable(what));
        ++failures;
    }
}

// Polls for the next modal of type T and runs `step` on it until it returns true.
template <class T>
void whenModal(std::function<bool(T*)> step)
{
    auto* t = new QTimer;
    t->setInterval(50);
    QObject::connect(t, &QTimer::timeout, [t, step] {
        if (auto* d = qobject_cast<T*>(QApplication::activeModalWidget()); d != nullptr && step(d)) {
            t->stop();
            t->deleteLater();
        }
    });
    t->start();
}

QPushButton* button(QWidget* w, const QString& text)
{
    for (QPushButton* b : w->findChildren<QPushButton*>()) {
        if (b->text() == text) { return b; }
    }
    return nullptr;
}

void write(const QString& path, const QByteArray& text)
{
    QDir().mkpath(QFileInfo(path).path());
    QFile f(path);
    f.open(QIODevice::WriteOnly);
    f.write(text);
}

QStringList nextMenu(const std::function<void()>& open)
{
    QStringList names;
    QTimer::singleShot(150, [&] {
        if (auto* m = qobject_cast<QMenu*>(QApplication::activePopupWidget())) {
            for (QAction* a : m->actions()) { names.append(a->text()); }
            m->close();
        }
    });
    open();
    return names;
}

} // namespace

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    QApplication::setOrganizationName(QStringLiteral("CaposoftArcadeSmoke"));
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    if (argc < 2) {
        std::fprintf(stderr, "usage: arcade_smoke <scratchDir>\n");
        return 2;
    }
    const QString scratch = QString::fromUtf8(argv[1]);
    QDir().mkpath(scratch);
    const QString appSupport = scrivi::linux_app::appSupportRoot();
    QDir().mkpath(appSupport);
    ScriviBridge bridge;
    bridge.bootstrap(QStringLiteral("Arcade Tester"), appSupport);

    AppEnvironment env(appSupport);
    LandingWindow w(&env, scratch);
    env.setLandingWindow(&w);
    w.resize(1100, 760);
    w.show();
    ArcadeSurface* arcade = w.arcade();
    auto* stack = w.findChild<QStackedWidget*>();

    // ── §1 the empty Arcade ─────────────────────────────────────────────────────────────────────────────────────────────
    w.setDestination(LandingWindow::Destination::Arcade);
    check(QTest::qWaitFor([&] { return arcade->isLoaded(); }, 10000) && arcade->isEmpty(), QStringLiteral("§1 the Arcade is read, empty"));
    check(stack->currentWidget() == arcade, QStringLiteral("§1 the empty Arcade is its own page, with its invitation"));
    check(button(&w, QStringLiteral("Add a Story")) != nullptr && button(&w, QStringLiteral("Add a Story"))->isVisible() &&
              !button(&w, QStringLiteral("Begin a Story"))->isVisible() && !button(&w, QStringLiteral("Tell a Story"))->isVisible(),
          QStringLiteral("§1 Add a Story is shown, Begin and Tell are not"));
    check(!arcade->ground()->weave().contains(QStringLiteral("paths")), QStringLiteral("§1 no works, no Weave"));

    // ── §2 one file ─────────────────────────────────────────────────────────────────────────────────────────────────────
    const QString heron = scratch + QStringLiteral("/in/heron.md");
    write(heron, "# The Heron\n\nIt stood in the marsh all morning.\n");
    QString previewTitle;
    bool wroteBeforeAdd = true;
    whenModal<ArcadeAdd::AdmitDialog>([&](ArcadeAdd::AdmitDialog* d) {
        if (!d->previewed()) { return false; }
        previewTitle = d->preview().value(QStringLiteral("title")).toString();
        wroteBeforeAdd = !ScriviBridge().arcadeList(appSupport).value(QStringLiteral("works")).toList().isEmpty();
        d->titleField()->setText(QStringLiteral("The Grey Heron"));
        d->addButton()->click();
        return true;
    });
    w.addToArcade({heron});
    check(!previewTitle.isEmpty() && !wroteBeforeAdd, QStringLiteral("§2 the preview reads the file and writes nothing"));
    check(QTest::qWaitFor([&] { return arcade->arches().size() == 1; }, 10000), QStringLiteral("§2 one work, one arch"));
    const QString heronID = arcade->arches().value(0).id;
    check(arcade->work(heronID).value(QStringLiteral("title")).toString() == QStringLiteral("The Grey Heron"),
          QStringLiteral("§2 the edited title is kept"));
    check(stack->currentWidget() == arcade && !arcade->isEmpty(), QStringLiteral("§2 the Arcade shows it"));
    QString again;
    whenModal<ArcadeAdd::AdmitDialog>([&](ArcadeAdd::AdmitDialog* d) {
        if (!d->previewed()) { return false; }
        again = d->addButton()->text();
        d->reject();
        return true;
    });
    w.addToArcade({heron});
    check(again == QStringLiteral("Add Again"), QStringLiteral("§2 the same file again offers Add Again: ") + again);
    check(arcade->arches().size() == 1, QStringLiteral("§2 Cancel adds nothing"));

    // ── §3 a PDF ────────────────────────────────────────────────────────────────────────────────────────────────────────
    const QString pdfPath = scratch + QStringLiteral("/in/fieldguide.pdf");
    {
        QPdfWriter pdf(pdfPath);
        pdf.setTitle(QStringLiteral("A Field Guide to Marsh Birds"));
        pdf.setPageSize(QPageSize(QPageSize::A5));
        QPainter g(&pdf);
        g.fillRect(QRect(0, 0, pdf.width(), pdf.height() / 3), QColor(30, 90, 140));
        g.drawText(QRect(0, pdf.height() / 2, pdf.width(), 400), Qt::AlignCenter, QStringLiteral("Marsh Birds"));
    }
    const std::optional<ArcadeAdd::Pdf> facts = ArcadeAdd::readPdf(pdfPath);
    check(facts && facts->facts.value(QStringLiteral("title")).toString() == QStringLiteral("A Field Guide to Marsh Birds") &&
              facts->facts.value(QStringLiteral("pages")).toInt() == 1 && !facts->facts.value(QStringLiteral("encrypted")).toBool(),
          QStringLiteral("§3 Qt PDF reads the PDF's title and pages"));
    check(facts && QImage(facts->coverPath).width() == 1200, QStringLiteral("§3 its first page is rendered for the cover"));
    if (facts) { QFile::remove(facts->coverPath); }
    check(!ArcadeAdd::readPdf(heron), QStringLiteral("§3 a file that is not a PDF is not read as one"));
    whenModal<ArcadeAdd::AdmitDialog>([&](ArcadeAdd::AdmitDialog* d) {
        if (!d->previewed()) { return false; }
        d->addButton()->click();
        return true;
    });
    w.addToArcade({pdfPath});
    check(QTest::qWaitFor([&] { return arcade->arches().size() == 2; }, 10000), QStringLiteral("§3 the PDF is added"));
    QString pdfID;
    for (const auto& a : arcade->arches()) { if (a.id != heronID) { pdfID = a.id; } }
    const QVariantMap pdfWork = arcade->work(pdfID);
    check(pdfWork.value(QStringLiteral("title")).toString() == QStringLiteral("A Field Guide to Marsh Birds") &&
              pdfWork.value(QStringLiteral("format")).toString() == QStringLiteral("pdf"),
          QStringLiteral("§3 its title is the PDF's own"));
    check(!pdfWork.value(QStringLiteral("coverPath")).toString().isEmpty() &&
              std::abs(ArcadeSurface::aspect(pdfWork) - 148.0 / 210.0) < 0.02,
          QStringLiteral("§3 its cover is its first page, in its own proportions"));
    check(QTest::qWaitFor([&] { return arcade->coverReady(pdfID) && arcade->coverReady(heronID); }, 10000),
          QStringLiteral("§3 each cover is decoded (or its design made) once, off the UI thread"));

    // ── §4 a folder ─────────────────────────────────────────────────────────────────────────────────────────────────────
    const QString shelf = scratch + QStringLiteral("/Marsh Books");
    write(shelf + QStringLiteral("/Book 10.md"), "# Book Ten\n\nTen.\n");
    write(shelf + QStringLiteral("/Book 2.md"), "# Book Two\n\nTwo.\n");
    write(shelf + QStringLiteral("/.hidden.md"), "# Hidden\n");
    write(shelf + QStringLiteral("/later/Book 3.txt"), "Book Three\n\nThree.\n");
    const QStringList files = ArcadeAdd::expand({shelf});
    check(files.size() == 3 && files.value(0).endsWith(QStringLiteral("Book 2.md")) && files.value(1).endsWith(QStringLiteral("Book 10.md")),
          QStringLiteral("§4 a folder: every file inside, hidden skipped, numbers counted as numbers: ") + files.join(u','));
    QString suggested;
    int read = -1;
    whenModal<ArcadeAdd::BulkDialog>([&](ArcadeAdd::BulkDialog* d) {
        if (d->read() < d->count()) { return false; }
        read = d->read();
        suggested = d->nameField()->text();
        d->target()->setCurrentIndex(1);   // a new Collection
        d->addButton()->click();
        return true;
    });
    w.addToArcade({shelf});
    check(read == 3 && suggested == QStringLiteral("Marsh Books"), QStringLiteral("§4 each file is read; the Collection is named for the folder"));
    const auto collection = [&]() -> const ArcadeSurface::Arch* {
        for (const auto& a : arcade->arches()) { if (a.collection) { return &a; } }
        return nullptr;
    };
    check(QTest::qWaitFor([&] { return collection() != nullptr && collection()->members.size() == 3; }, 15000),
          QStringLiteral("§4 the three are one new Collection"));
    check(arcade->arches().size() == 3, QStringLiteral("§4 they do not also stand alone"));

    // ── §5 the arches ───────────────────────────────────────────────────────────────────────────────────────────────────
    const QList<ArcadeSurface::Placed> placed = arcade->layout();
    bool inside = placed.size() == arcade->arches().size();
    for (const auto& p : placed) {
        inside = inside && p.rect.contains(p.plate) && p.rect.right() <= arcade->width();
        for (const auto& c : p.covers) { inside = inside && p.rect.contains(c.second); }
    }
    check(inside, QStringLiteral("§5 an arch per work alone and per Collection; covers and plates inside, rows inside the width"));
    // Q3: past the widest, covers overlap evenly — eleven more into the Collection.
    QVariantList ops;
    for (int i = 0; i < 11; ++i) {
        const QString f = scratch + QStringLiteral("/many/w%1.md").arg(i);
        write(f, QByteArray("# Work ") + QByteArray::number(i) + "\n");
        const QString id = bridge.arcadeAdmit(appSupport, f, {}).value(QStringLiteral("work")).toMap().value(QStringLiteral("collectedID")).toString();
        ops.append(QVariantMap{{"op", "collection"}, {"collectionOp", QVariantMap{{"op", "add"}, {"collection", collection()->id}, {"work", id}}}});
        ops.append(QVariantMap{{"op", "unstand"}, {"work", id}});
    }
    bridge.arcadeArrange(appSupport, {{"op", "batch"}, {"ops", ops}});
    arcade->load();
    check(QTest::qWaitFor([&] { return collection() != nullptr && collection()->members.size() == 14; }, 10000), QStringLiteral("§5 14 in it"));
    for (const auto& p : arcade->layout()) {
        if (p.arch != collection()->id) { continue; }
        const QRectF a = p.covers.value(0).second, b = p.covers.value(1).second, last = p.covers.last().second;
        check(b.left() < a.right() && std::abs((b.left() - a.left()) - (p.covers.value(2).second.left() - b.left())) < 0.01 &&
                  last.right() <= p.rect.right() - 21.9,
              QStringLiteral("§5 many covers overlap evenly, the last whole, inside the arch (Q3)"));
    }
    check(QTest::qWaitFor([&] { return arcade->ground()->weave().contains(QStringLiteral("paths")); }, 10000), QStringLiteral("§5 the Weave holds the works shown"));
    arcade->setFocus();
    QTest::keyClick(arcade, Qt::Key_Right);
    const auto first = arcade->selection().value(0);
    QTest::keyClick(arcade, Qt::Key_Right);
    check(arcade->selection().size() == 1 && arcade->selection().first() == arcade->occurrences().value(1) && first == arcade->occurrences().value(0),
          QStringLiteral("§5 arrows move the choice"));
    QTest::keyClick(arcade, Qt::Key_Right, Qt::ShiftModifier);
    check(arcade->selection().size() == 2, QStringLiteral("§5 Shift adds to it"));

    // ── §6 Get Info… ────────────────────────────────────────────────────────────────────────────────────────────────────
    bool filled = false, nothing = false, onlyChanged = false;
    whenModal<ArcadeInfoDialog>([&](ArcadeInfoDialog* d) {   // through the window, as the menu and Ctrl+I open it
        filled = d->field(QStringLiteral("title"))->text() == QStringLiteral("The Grey Heron");
        nothing = d->patch().isEmpty();
        d->field(QStringLiteral("subtitle"))->setText(QStringLiteral("A Morning"));
        d->field(QStringLiteral("subjects"))->setText(QStringLiteral("birds, marsh"));
        d->addContributor(QStringLiteral("Ada Reed"), QStringLiteral("editor"));
        const QVariantMap p = d->patch();
        onlyChanged = p.value(QStringLiteral("subtitle")).toString() == QStringLiteral("A Morning") &&
                      p.value(QStringLiteral("subjects")).toStringList() == QStringList{QStringLiteral("birds"), QStringLiteral("marsh")} &&
                      p.value(QStringLiteral("contributors")).toList().last().toMap().value(QStringLiteral("role")).toString() == QStringLiteral("editor") &&
                      !p.contains(QStringLiteral("title"));
        d->saveButton()->click();
        return true;
    });
    w.arcadeInfo(heronID);
    check(filled, QStringLiteral("§6 the fields are filled"));
    check(nothing, QStringLiteral("§6 nothing changed, nothing to write"));
    check(onlyChanged, QStringLiteral("§6 only what changed is in the update"));
    check(QTest::qWaitFor([&] { return arcade->work(heronID).value(QStringLiteral("subtitle")).toString() == QStringLiteral("A Morning"); }, 10000),
          QStringLiteral("§6 the change is written and the Arcade reads it again"));
    {
        ArcadeInfoDialog d(appSupport, arcade->work(heronID), &w);
        QObject::connect(&d, &ArcadeInfoDialog::changed, arcade, &ArcadeSurface::load);
        check(QTest::qWaitFor([&] { return d.historyLines().size() == 2; }, 10000) &&
                  d.historyLines().value(0).endsWith(QStringLiteral("Changed contributors, subjects and subtitle")) &&
                  d.historyLines().value(1).endsWith(QStringLiteral("Added to the Arcade")),
              QStringLiteral("§6 the History in words, newest first: ") + d.historyLines().join(QStringLiteral(" | ")));
        const QString seed = arcade->work(heronID).value(QStringLiteral("cover")).toMap().value(QStringLiteral("seed")).toString();
        d.generateButton()->click();
        check(QTest::qWaitFor([&] { return d.historyLines().size() == 3; }, 10000) &&
                  d.historyLines().value(0).endsWith(QStringLiteral("Cover changed")),
              QStringLiteral("§6 Generate Another changes the cover and its History"));
        check(QTest::qWaitFor([&] { return arcade->work(heronID).value(QStringLiteral("cover")).toMap().value(QStringLiteral("seed")).toString() != seed; }, 10000),
              QStringLiteral("§6 the Arcade shows the new cover"));
        d.field(QStringLiteral("title"))->setText(QStringLiteral("  "));
        check(!d.saveButton()->isEnabled(), QStringLiteral("§6 a title is required"));
    }

    // ── §7 AT-SPI ───────────────────────────────────────────────────────────────────────────────────────────────────────
    QAccessibleInterface* me = QAccessible::queryAccessibleInterface(arcade);
    QStringList names;
    for (int i = 0; me != nullptr && i < me->childCount(); ++i) { names.append(me->child(i)->text(QAccessible::Name)); }
    check(names.size() == 2 + 1 + 14, QStringLiteral("§7 a child per cover and per Collection plate: %1").arg(names.size()));
    check(names.contains(QStringLiteral("Marsh Books, a Collection of 14 works")), QStringLiteral("§7 the plate is named"));
    check(names.contains(QStringLiteral("The Grey Heron, by Arcade Tester")) || std::any_of(names.begin(), names.end(), [](const QString& n) {
              return n.startsWith(QStringLiteral("The Grey Heron"));
          }),
          QStringLiteral("§7 a cover is named by its title"));
    check(std::any_of(names.begin(), names.end(), [](const QString& n) { return n.startsWith(QStringLiteral("Book 2")) && n.endsWith(QStringLiteral(", in Marsh Books")); }),
          QStringLiteral("§7 a cover in a Collection says so: ") + names.join(QStringLiteral(" | ")));

    // ── §8 the destination menu ─────────────────────────────────────────────────────────────────────────────────────────
    auto* menuButton = w.findChild<QToolButton*>();
    const QStringList menu = nextMenu([&] { menuButton->click(); });
    check(menu.contains(QStringLiteral("Get Info…")) && menu.contains(QStringLiteral("Add a Work…")) && menu.contains(QStringLiteral("Add a Folder…")),
          QStringLiteral("§8 the Arcade's commands are in its menu: ") + menu.join(u','));

    // ── §9 the Arcade's own Undo and its commands ───────────────────────────────────────────────────────────────────────
    QUndoStack* undo = arcade->undoStack();
    check(w.shownUndoStack() == undo && undo->index() == 1 && undo->undoText() == QStringLiteral("New Collection"),
          QStringLiteral("§9 the Arcade has its own Undo; §4's folder into a new Collection is its one entry"));
    const auto archIDs = [&] { QStringList ids; for (const auto& a : arcade->arches()) { ids.append(a.id); } return ids; };
    const auto settle = [&](int entries) {   // `entries` done (QUndoStack::count() also holds those undone); then the write lands
        const bool ok = QTest::qWaitFor([&] { return undo->index() == entries; }, 10000);
        QTest::qWait(400);
        return ok;
    };
    const QString marshID = collection()->id;
    const QStringList before = archIDs();
    arcade->nudge({pdfID, pdfID}, before.indexOf(pdfID) > 0 ? -1 : 1);
    settle(2);
    check(QTest::qWaitFor([&] { return archIDs() != before; }, 10000) && undo->undoText() == QString::fromLatin1(
              before.indexOf(pdfID) > 0 ? "Move Earlier" : "Move Later"), QStringLiteral("§9 Move Earlier / Later moves the arch, one Undo"));
    undo->undo();
    check(QTest::qWaitFor([&] { return archIDs() == before; }, 10000), QStringLiteral("§9 Undo puts it back"));
    undo->redo();
    check(QTest::qWaitFor([&] { return archIDs() != before; }, 10000), QStringLiteral("§9 Redo moves it again"));
    undo->undo();
    QTest::qWaitFor([&] { return archIDs() == before; }, 10000);

    arcade->sendTo({heronID, heronID}, marshID, false);
    check(QTest::qWaitFor([&] { return collection()->members.contains(heronID) && !archIDs().contains(heronID); }, 10000),
          QStringLiteral("§9 Move to Collection: it joins, and no longer stands alone"));
    arcade->standAlone({marshID, heronID});
    check(QTest::qWaitFor([&] { return archIDs().contains(heronID) && collection()->members.contains(heronID); }, 10000),
          QStringLiteral("§9 Stand Alone: an arch of its own, still in the Collection"));
    arcade->removeFromCollection({marshID, heronID});
    check(QTest::qWaitFor([&] { return !collection()->members.contains(heronID) && archIDs().contains(heronID); }, 10000),
          QStringLiteral("§9 Remove from Collection: it stays collected, standing alone"));
    const int afterThree = undo->index();
    undo->undo(); undo->undo(); undo->undo();
    check(QTest::qWaitFor([&] { return archIDs() == before && collection()->members.size() == 14; }, 10000) && afterThree >= 4,
          QStringLiteral("§9 three Undos, three gestures undone"));

    arcade->askNewCollection = [](const QString&) { return QPair<QString, QString>{QStringLiteral("Field Notes"), QStringLiteral("Kept close")}; };
    arcade->select({heronID, heronID});
    arcade->select({pdfID, pdfID}, true);
    arcade->newCollection(arcade->selection(), false, true);
    const auto named = [&](const QString& n) -> const ArcadeSurface::Arch* {
        for (const auto& a : arcade->arches()) { if (a.collection && a.name == n) { return &a; } }
        return nullptr;
    };
    check(QTest::qWaitFor([&] { return named(QStringLiteral("Field Notes")) && named(QStringLiteral("Field Notes"))->members.size() == 2
                                       && !archIDs().contains(heronID) && !archIDs().contains(pdfID); }, 10000),
          QStringLiteral("§9 New Collection… from the chosen works: named, described, they move in"));
    check(named(QStringLiteral("Field Notes")) && named(QStringLiteral("Field Notes"))->description == QStringLiteral("Kept close"),
          QStringLiteral("§9 its description is kept"));
    arcade->askText = [](const QString&, const QString&, bool multiline, bool& ok) { ok = true; return multiline ? QStringLiteral("Marsh field notes") : QStringLiteral("Notebooks"); };
    const QString notesID = named(QStringLiteral("Field Notes"))->id;
    arcade->editCollection(notesID, false);
    arcade->editCollection(notesID, true);
    check(QTest::qWaitFor([&] { return named(QStringLiteral("Notebooks")) && named(QStringLiteral("Notebooks"))->description == QStringLiteral("Marsh field notes"); }, 10000),
          QStringLiteral("§9 Rename… and Describe…"));
    undo->undo(); undo->undo(); undo->undo();
    check(QTest::qWaitFor([&] { return archIDs() == before; }, 10000), QStringLiteral("§9 undone, the two stand alone again"));

    const int heronAt = archIDs().indexOf(heronID);
    arcade->remove({heronID, heronID});
    check(QTest::qWaitFor([&] { return !archIDs().contains(heronID) && arcade->work(heronID).isEmpty(); }, 10000),
          QStringLiteral("§9 Remove from the Arcade asks nothing"));
    check(QTest::qWaitFor([&] { return arcade->notice() == QStringLiteral("Removed from the Arcade."); }, 5000),
          QStringLiteral("§9 its notice says so: ") + arcade->notice());
    if (QPushButton* undoNotice = button(arcade, QStringLiteral("Undo"))) { undoNotice->click(); }
    check(QTest::qWaitFor([&] { return archIDs().indexOf(heronID) == heronAt && !arcade->work(heronID).isEmpty(); }, 10000),
          QStringLiteral("§9 the notice's Undo puts it back where it was"));
    check(arcade->notice().isEmpty(), QStringLiteral("§9 and the notice goes"));

    // The bulk add's placement is undoable (SP-284 Q6); adding is not.
    const QString pond = scratch + QStringLiteral("/Pond");
    write(pond + QStringLiteral("/Frog.md"), "# Frog\n");
    write(pond + QStringLiteral("/Newt.md"), "# Newt\n");
    whenModal<ArcadeAdd::BulkDialog>([&](ArcadeAdd::BulkDialog* d) {
        if (d->read() < d->count()) { return false; }
        d->target()->setCurrentIndex(1);
        d->addButton()->click();
        return true;
    });
    const int beforePond = undo->index();
    w.addToArcade({pond});
    check(QTest::qWaitFor([&] { return named(QStringLiteral("Pond")) != nullptr; }, 15000) && undo->index() == beforePond + 1
              && undo->undoText() == QStringLiteral("New Collection"),
          QStringLiteral("§9 the bulk add's Collection is one Undo"));
    undo->undo();
    check(QTest::qWaitFor([&] { return named(QStringLiteral("Pond")) == nullptr && archIDs().size() == before.size() + 2; }, 10000),
          QStringLiteral("§9 undone: no Collection, the two works stand alone"));

    // ── §10 dragging ────────────────────────────────────────────────────────────────────────────────────────────────────
    using Zone = ArcadeSurface::Zone;
    const QString member = collection()->members.value(1);
    const ArcadeSurface::Occurrence dragged{marshID, member};
    double dy = 0;   // layout() is before scrolling; targetAt takes the screen's points
    QRectF pdfArch;
    for (const auto& p : arcade->layout()) {
        if (p.arch == pdfID) { dy = arcade->rectOf({pdfID, pdfID}).top() - p.covers.value(0).second.top(); pdfArch = p.rect.translated(0, dy); }
    }
    check(arcade->targetAt(dragged, QPointF(pdfArch.left() + 4, pdfArch.center().y())).zone == Zone::Before &&
              arcade->targetAt(dragged, QPointF(pdfArch.right() - 4, pdfArch.center().y())).zone == Zone::After &&
              arcade->targetAt(dragged, pdfArch.center()).zone == Zone::None,
          QStringLiteral("§10 a member: before or after an arch at its edges, nothing onto a work standing alone"));
    check(arcade->targetAt({pdfID, pdfID}, arcade->rectOf({heronID, heronID}).center()).zone == Zone::Onto,
          QStringLiteral("§10 a work standing alone onto another: converging"));
    check(arcade->targetAt({pdfID, pdfID}, arcade->rectOf({marshID, collection()->members.value(5)}).center()).zone == Zone::Into,
          QStringLiteral("§10 into a Collection among its members"));
    const double lowest = [&] { double b = 0; for (const auto& p : arcade->layout()) { b = std::max(b, p.rect.bottom()); } return b; }();
    check(arcade->targetAt({pdfID, pdfID}, QPointF(arcade->width() / 2.0, lowest + dy + 10)).zone == Zone::End,
          QStringLiteral("§10 below every arch: an arch of its own at the end"));

    int asked = 0;
    arcade->askMoveCopy = [&](const QString&) { ++asked; return 0; };
    const int entries = undo->index();
    arcade->drop(dragged, arcade->targetAt(dragged, QPointF(pdfArch.left() + 4, pdfArch.center().y())));
    QTest::qWait(300);
    check(asked == 1 && undo->index() == entries && collection()->members.contains(member), QStringLiteral("§10 out of a Collection asks Move / Copy / Cancel; Cancel changes nothing"));
    arcade->askMoveCopy = [](const QString&) { return 1; };
    arcade->drop(dragged, arcade->targetAt(dragged, QPointF(pdfArch.left() + 4, pdfArch.center().y())));
    check(QTest::qWaitFor([&] { return !collection()->members.contains(member) && archIDs().indexOf(member) == archIDs().indexOf(pdfID) - 1; }, 10000)
              && undo->undoText() == QStringLiteral("Move to Its Own Arch"),
          QStringLiteral("§10 Move: out of the Collection, an arch of its own before the target"));
    undo->undo();
    QTest::qWaitFor([&] { return collection()->members.contains(member) && !archIDs().contains(member); }, 10000);
    arcade->askMoveCopy = [](const QString&) { return 2; };
    arcade->drop(dragged, arcade->targetAt(dragged, QPointF(pdfArch.right() - 4, pdfArch.center().y())));
    check(QTest::qWaitFor([&] { return collection()->members.contains(member) && archIDs().indexOf(member) == archIDs().indexOf(pdfID) + 1; }, 10000),
          QStringLiteral("§10 Copy: it stays in the Collection and stands alone after the target"));
    undo->undo();
    QTest::qWaitFor([&] { return !archIDs().contains(member); }, 10000);

    const QString firstMember = collection()->members.value(0);
    arcade->drop({marshID, firstMember}, {Zone::Into, marshID, 3});
    check(QTest::qWaitFor([&] { return collection()->members.value(2) == firstMember; }, 10000) && undo->undoText() == QStringLiteral("Reorder"),
          QStringLiteral("§10 a reorder within its own Collection, asking nothing"));
    undo->undo();
    QTest::qWaitFor([&] { return collection()->members.value(0) == firstMember; }, 10000);

    arcade->askNewCollection = [](const QString& suggested) { return QPair<QString, QString>{suggested + QStringLiteral(" and More"), QString()}; };
    arcade->drop({pdfID, pdfID}, arcade->targetAt({pdfID, pdfID}, arcade->rectOf({heronID, heronID}).center()));
    check(QTest::qWaitFor([&] { return named(QStringLiteral("The Grey Heron and More")) != nullptr; }, 10000),
          QStringLiteral("§10 converging asks a name, suggested from the target's title"));
    undo->undo();
    QTest::qWaitFor([&] { return archIDs().contains(pdfID) && archIDs().contains(heronID); }, 10000);

    arcade->drop({marshID, QString()}, {Zone::End, QString(), int(arcade->arches().size())});
    check(QTest::qWaitFor([&] { return archIDs().last() == marshID; }, 10000), QStringLiteral("§10 a Collection's arch moves to the end"));
    undo->undo();
    QTest::qWaitFor([&] { return archIDs().last() != marshID; }, 10000);

    // ── §11 Organize… and Find… ─────────────────────────────────────────────────────────────────────────────────────────
    const QStringList unorganized = archIDs();
    arcade->askOrganize = [](QVariantMap& c) { c.insert(QStringLiteral("key"), QStringLiteral("title")); c.insert(QStringLiteral("ascending"), true);
                                                c.insert(QStringLiteral("spacing"), QStringLiteral("compact")); return true; };
    arcade->organizeShown();
    const auto sortName = [&](const ArcadeSurface::Arch& a) { return (a.collection ? a.name : arcade->work(a.id).value(QStringLiteral("title")).toString()).toLower(); };
    check(QTest::qWaitFor([&] {
              if (arcade->spacing() != QStringLiteral("compact")) { return false; }
              for (int i = 1; i < arcade->arches().size(); ++i) { if (sortName(arcade->arches().at(i - 1)) > sortName(arcade->arches().at(i))) { return false; } }
              return true;
          }, 10000) && undo->undoText() == QStringLiteral("Organize"),
          QStringLiteral("§11 Organize… by Title, A to Z, and Compact — one Undo"));
    undo->undo();
    check(QTest::qWaitFor([&] { return archIDs() == unorganized && arcade->spacing() == QStringLiteral("balanced"); }, 10000),
          QStringLiteral("§11 undone: the order and the spacing back"));
    for (const char* key : {"manual", "author", "added", "accessed", "size"}) {
        const int n = undo->index();
        arcade->organize(QString::fromLatin1(key), false, QStringLiteral("balanced"));
        check(settle(n + 1) && undo->undoText() == QStringLiteral("Organize"), QStringLiteral("§11 Organize… by ") + QString::fromLatin1(key));
    }

    // Ctrl+F by real key presses, after the destination menu has been shown (it keeps its items, and the Arcade's Find… names
    // Ctrl+F): the live pass found Ctrl+F dead in the Arcade, then in the Hall too — two live actions for one key fire neither.
    w.activateWindow();
    check(QTest::qWaitForWindowActive(&w), QStringLiteral("§11 the window is active, so its shortcuts are live"));
    QMenu* destinationMenu = menuButton->menu();   // §8's button
    // As the user goes: open the destination menu where you are, choose the next destination from it, press Ctrl+F there.
    const auto go = [&](LandingWindow::Destination to) {
        emit destinationMenu->aboutToShow();   // built for the destination being left
        w.setDestination(to);
    };
    const auto ctrlF = [&](QWidget* on) { on->setFocus(); QTest::keyClick(on, Qt::Key_F, Qt::ControlModifier); };
    w.hall()->askFolder = [] {};   // this profile has no editions folder: the Hall's first-visit question goes unasked
    go(LandingWindow::Destination::Hall);   // from the Arcade: its Find… (Ctrl+F) is still in the menu
    ctrlF(w.hall());
    check(w.hall()->finding(), QStringLiteral("§11 Ctrl+F opens the Hall's find bar, arriving from the Arcade"));
    w.hall()->endFind();
    go(LandingWindow::Destination::Arcade);
    ctrlF(arcade);
    check(arcade->finding(), QStringLiteral("§11 Ctrl+F opens the Arcade's find bar, arriving from the Hall"));
    arcade->endFind();
    emit destinationMenu->aboutToShow();   // and after opening the menu in the Arcade itself
    ctrlF(arcade);
    check(arcade->finding(), QStringLiteral("§11 Ctrl+F opens the Arcade's find bar"));
    auto* field = arcade->findChild<QLineEdit*>(QStringLiteral("arcadeFindField"));
    const QRect bar = arcade->findChild<QWidget*>(QStringLiteral("arcadeFindBar"))->geometry();
    check(bar.top() >= 0 && bar.bottom() < 56 && bar.left() >= 72, QStringLiteral("§11 the find bar is at the top, above the arches, clear of the menu"));
    field->setText(QStringLiteral("heron"));
    check(QTest::qWaitFor([&] { return arcade->matches().size() == 1; }, 10000) && arcade->selection().value(0) == ArcadeSurface::Occurrence{heronID, heronID},
          QStringLiteral("§11 Find…: the match is chosen"));
    check(!arcade->recedes({heronID, heronID}) && arcade->recedes({pdfID, pdfID}) && arcade->recedes({marshID, QString()}),
          QStringLiteral("§11 what does not match recedes"));
    field->setText(QStringLiteral("marsh"));
    check(QTest::qWaitFor([&] { return arcade->matches().size() >= 2; }, 10000), QStringLiteral("§11 several match"));
    const auto firstMatch = arcade->selection().value(0);
    QTest::keyClick(field, Qt::Key_G, Qt::ControlModifier);
    check(arcade->selection().value(0) == arcade->matches().value(1) && arcade->selection().value(0) != firstMatch, QStringLiteral("§11 Ctrl+G steps to the next"));
    QTest::keyClick(field, Qt::Key_G, Qt::ControlModifier | Qt::ShiftModifier);
    check(arcade->selection().value(0) == firstMatch, QStringLiteral("§11 Ctrl+Shift+G steps back"));
    QTest::keyClick(field, Qt::Key_Escape);
    check(!arcade->finding() && !arcade->recedes({pdfID, pdfID}), QStringLiteral("§11 Escape ends Find…; nothing recedes"));

    // ── §12 Settings ▸ Arcade ───────────────────────────────────────────────────────────────────────────────────────────
    {
        QWidget* pane = arcade->settingsPane(nullptr);
        auto* activity = pane->findChild<QGroupBox*>(QStringLiteral("arcadeWeaveSettings"))->findChildren<QComboBox*>().value(0);
        activity->setCurrentIndex(activity->findData(QStringLiteral("lively")));
        check(w.keep()->preference(QString::fromLatin1(KeepSettings::kArcadeWeaveActivity)).toString() == QStringLiteral("lively"),
              QStringLiteral("§12 the Weave's Activity is written under the Mac's key"));
        auto* rest = pane->findChild<QCheckBox*>();
        rest->setChecked(true);
        check(w.keep()->preference(QString::fromLatin1(KeepSettings::kArcadeRest)).toBool(), QStringLiteral("§12 Rest is written"));
        const int n = undo->index();
        auto* spacing = pane->findChild<QComboBox*>(QStringLiteral("arcadeSpacing"));
        spacing->setCurrentIndex(spacing->findData(QStringLiteral("spacious")));
        check(QTest::qWaitFor([&] { return arcade->spacing() == QStringLiteral("spacious"); }, 10000) && undo->index() == n,
              QStringLiteral("§12 Spacing changes the arches, not on the undo stack"));
        button(pane, QStringLiteral("Restore Arcade Defaults"))->click();
        check(QTest::qWaitFor([&] { return arcade->spacing() == QStringLiteral("balanced"); }, 10000) &&
                  !w.keep()->preference(QString::fromLatin1(KeepSettings::kArcadeWeaveActivity)).isValid() &&
                  !w.keep()->preference(QString::fromLatin1(KeepSettings::kArcadeRest)).toBool() && !rest->isChecked() &&
                  spacing->currentData().toString() == QStringLiteral("balanced"),
              QStringLiteral("§12 Restore Arcade Defaults resets only these"));
        delete pane;
    }

    // ── §13 the menus ───────────────────────────────────────────────────────────────────────────────────────────────────
    arcade->select({heronID, heronID});
    const QStringList destination = nextMenu([&] { menuButton->click(); });
    check(std::any_of(destination.begin(), destination.end(), [](const QString& t) { return t.startsWith(QStringLiteral("Undo")); }) &&
              destination.contains(QStringLiteral("New Collection…")) && destination.contains(QStringLiteral("Organize…")) &&
              destination.contains(QStringLiteral("Find…")),
          QStringLiteral("§13 the destination menu: Undo, New Collection…, Organize…, Find…: ") + destination.join(u','));
    QMenu cover;
    arcade->addCommands(&cover, {heronID, heronID});
    QStringList coverNames;
    for (QAction* a : cover.actions()) { coverNames.append(a->text()); }
    check(coverNames.contains(QStringLiteral("Move to Collection")) && coverNames.contains(QStringLiteral("Copy to Collection")) &&
              coverNames.contains(QStringLiteral("Move Earlier")) && coverNames.contains(QStringLiteral("Remove from the Arcade")),
          QStringLiteral("§13 a cover's menu: ") + coverNames.join(u','));
    QMenu plate;
    arcade->addCommands(&plate, {marshID, QString()});
    QStringList plateNames;
    for (QAction* a : plate.actions()) { plateNames.append(a->text()); }
    check(plateNames.contains(QStringLiteral("Rename…")) && plateNames.contains(QStringLiteral("Describe…")) &&
              plateNames.contains(QStringLiteral("Delete Collection")),
          QStringLiteral("§13 a plate's menu: ") + plateNames.join(u','));
    arcade->deleteCollection(marshID);
    check(QTest::qWaitFor([&] { return collection() == nullptr && arcade->notice() == QStringLiteral("Collection deleted."); }, 10000) &&
              archIDs().size() == before.size() + 2 + 13,
          QStringLiteral("§13 Delete Collection asks nothing; its works stand alone"));
    undo->undo();
    check(QTest::qWaitFor([&] { return collection() != nullptr && collection()->members.size() == 14; }, 10000), QStringLiteral("§13 and one Undo brings it back"));

    if (failures == 0) { std::printf("arcade-ok\n"); }
    return failures == 0 ? 0 : 1;
}
