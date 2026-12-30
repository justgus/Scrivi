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
//   EP-069 S4 (SP-287, T-0871, T-0872):
//   §15 Export Collection…: the menus, the dialog's title and defaults, the four combinations written; Import Collection…: the
//       preview's marks, Add copies instead, a new arch first, ghosted and named missing, one Undo and its Redo; what would be
//       left out; Associate a File… (a different file asked about, the same one making it whole); the three refusals
//
//   EP-069 S5 (SP-288, T-0874, T-0876):
//   §16 the Reader and reading state: the menu's commands (unread, begun, read, missing); a PDF read — its window, its pages,
//       the place written, the ribbon and its spoken fraction; Read again brings the same window; Reference never writes,
//       Continue Reading from Here does; Mark as Unread; a readable work — scrolled, reopened there, Find…, text size,
//       Restart; Mark as Read on a selection; a protected work's message and Open in Another App; another format handed to
//       the desktop; double-click, Return and the ribbon read. (The EPUB host: arcade_reader_smoke.)
//   §17 (SP-289) marks in the PDF and readable Readers: the golden words' locators are the Mac's (drawn-text offsets; PDF quads
//      with the origin at the bottom left, within the fixture's tolerances); the menu's commands with and without a selection;
//      a mark drawn and hit into its popup — note, kind, label, History, Delete; Undo and Redo; the side tabs; the Marks list
//      and its filter; a mark shows in the work's other window; Next Mark across pages; Copy
//
//   argv[1] = scratch dir. $XDG_DATA_HOME drives appSupportRoot; offscreen (set by the script).

#include "AppEnvironment.hpp"
#include "ArcadeSky.hpp"
#include "AppSupport.hpp"
#include "ArcadeAdd.hpp"
#include "ArcadeExchange.hpp"
#include "ArcadeInfo.hpp"
#include "ArcadeReader.hpp"
#include "ArcadeSurface.hpp"
#include "GroupPresenter.hpp"
#include "HallGround.hpp"
#include "HallSurface.hpp"
#include "KeepModel.hpp"
#include "KeepSettings.hpp"
#include "LandingWindow.hpp"
#include "ObjectDetailDialog.hpp"
#include "ReaderLinks.hpp"
#include "ScriviBridge.hpp"

#include <QAbstractScrollArea>
#include <QAccessible>
#include <QClipboard>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QListWidget>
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
#include <QMimeData>
#include <QMessageBox>
#include <QPageSize>
#include <QPainter>
#include <QPdfWriter>
#include <QPlainTextEdit>
#include <QAbstractButton>
#include <QPushButton>
#include <QScrollBar>
#include <QSettings>
#include <QStackedWidget>
#include <QTest>
#include <QTextBlock>
#include <QPdfDocument>
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
#include <QPdfLink>
#include <QPdfLinkModel>
#endif
#include <QTextDocument>
#include <QTextLayout>
#include <QWheelEvent>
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

QAbstractButton* button(QWidget* w, const QString& text)
{
    for (QAbstractButton* b : w->findChildren<QAbstractButton*>()) {
        if (b->text() == text) { return b; }
    }
    return nullptr;
}

void write(const QString& path, const QByteArray& text)
{
    QDir().mkpath(QFileInfo(path).path());
    QFile f(path);
    check(f.open(QIODevice::WriteOnly), QStringLiteral("could not open a file (line 141)"));
    f.write(text);
}

// A zip of stored entries, for packages the core must refuse (SP-287 Q8): the format by hand, no library.
QByteArray storedZip(const QList<QPair<QByteArray, QByteArray>>& entries)
{
    const auto le = [](QByteArray& b, quint32 v, int bytes) { for (int i = 0; i < bytes; ++i) { b.append(char((v >> (8 * i)) & 0xff)); } };
    const auto crc32 = [](const QByteArray& d) {
        quint32 c = 0xffffffffu;
        for (const char ch : d) {
            c ^= quint8(ch);
            for (int k = 0; k < 8; ++k) { c = (c >> 1) ^ (0xedb88320u & (0u - (c & 1u))); }
        }
        return ~c;
    };
    QByteArray out, central;
    for (const auto& [name, data] : entries) {
        const quint32 offset = quint32(out.size()), crc = crc32(data), size = quint32(data.size());
        le(out, 0x04034b50, 4); le(out, 20, 2); le(out, 0, 2); le(out, 0, 2); le(out, 0, 2); le(out, 0x21, 2);
        le(out, crc, 4); le(out, size, 4); le(out, size, 4); le(out, quint32(name.size()), 2); le(out, 0, 2);
        out += name + data;
        le(central, 0x02014b50, 4); le(central, 20, 2); le(central, 20, 2); le(central, 0, 2); le(central, 0, 2); le(central, 0, 2);
        le(central, 0x21, 2); le(central, crc, 4); le(central, size, 4); le(central, size, 4); le(central, quint32(name.size()), 2);
        le(central, 0, 2); le(central, 0, 2); le(central, 0, 2); le(central, 0, 2); le(central, 0, 4); le(central, offset, 4);
        central += name;
    }
    const quint32 at = quint32(out.size());
    out += central;
    le(out, 0x06054b50, 4); le(out, 0, 2); le(out, 0, 2); le(out, quint32(entries.size()), 2); le(out, quint32(entries.size()), 2);
    le(out, quint32(central.size()), 4); le(out, at, 4); le(out, 0, 2);
    return out;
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
    // Fourteen works overlap past the onset: a carousel, heard by its front alone (SP-286 Q4).
    check(arcade->presenter(collection()->id) != nullptr && arcade->presenter(collection()->id)->isCarousel(),
          QStringLiteral("§7 fourteen works in one arch are a carousel"));
    // … and the sky last (SP-291 Q8): one element, named by the core's description.
    check(names.size() == 2 + 1 + 1 + 1, QStringLiteral("§7 a child per cover and per Collection plate, a carousel's front alone, and the sky: %1").arg(names.size()));
    {
        QAccessibleInterface* sky = me != nullptr && me->childCount() > 0 ? me->child(me->childCount() - 1) : nullptr;
        check(sky != nullptr && sky->role() == QAccessible::Graphic && !sky->text(QAccessible::Name).isEmpty() &&
                  sky->text(QAccessible::Name) == arcade->ground()->skyDescription() && me->indexOfChild(sky) == me->childCount() - 1,
              QStringLiteral("§7 the sky is heard by its description: ") + (sky != nullptr ? sky->text(QAccessible::Name) : QString()));
    }
    check(names.contains(QStringLiteral("Marsh Books, a Collection of 14 works")), QStringLiteral("§7 the plate is named"));
    check(names.contains(QStringLiteral("The Grey Heron, by Arcade Tester")) || std::any_of(names.begin(), names.end(), [](const QString& n) {
              return n.startsWith(QStringLiteral("The Grey Heron"));
          }),
          QStringLiteral("§7 a cover is named by its title"));
    check(std::any_of(names.begin(), names.end(), [](const QString& n) { return n.endsWith(QStringLiteral(", in Marsh Books")); }),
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
    check(QTest::qWaitFor([&] { return archIDs() == before; }, 10000), QStringLiteral("waited in vain (line 446)"));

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
    if (QAbstractButton* undoNotice = button(arcade, QStringLiteral("Undo"))) { undoNotice->click(); }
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
    check(QTest::qWaitFor([&] { return collection()->members.contains(member) && !archIDs().contains(member); }, 10000), QStringLiteral("waited in vain (line 547)"));
    arcade->askMoveCopy = [](const QString&) { return 2; };
    arcade->drop(dragged, arcade->targetAt(dragged, QPointF(pdfArch.right() - 4, pdfArch.center().y())));
    check(QTest::qWaitFor([&] { return collection()->members.contains(member) && archIDs().indexOf(member) == archIDs().indexOf(pdfID) + 1; }, 10000),
          QStringLiteral("§10 Copy: it stays in the Collection and stands alone after the target"));
    undo->undo();
    check(QTest::qWaitFor([&] { return !archIDs().contains(member); }, 10000), QStringLiteral("waited in vain (line 553)"));

    const QString firstMember = collection()->members.value(0);
    arcade->drop({marshID, firstMember}, {Zone::Into, marshID, 3});
    check(QTest::qWaitFor([&] { return collection()->members.value(2) == firstMember; }, 10000) && undo->undoText() == QStringLiteral("Reorder"),
          QStringLiteral("§10 a reorder within its own Collection, asking nothing"));
    undo->undo();
    check(QTest::qWaitFor([&] { return collection()->members.value(0) == firstMember; }, 10000), QStringLiteral("waited in vain (line 560)"));

    arcade->askNewCollection = [](const QString& suggested) { return QPair<QString, QString>{suggested + QStringLiteral(" and More"), QString()}; };
    arcade->drop({pdfID, pdfID}, arcade->targetAt({pdfID, pdfID}, arcade->rectOf({heronID, heronID}).center()));
    check(QTest::qWaitFor([&] { return named(QStringLiteral("The Grey Heron and More")) != nullptr; }, 10000),
          QStringLiteral("§10 converging asks a name, suggested from the target's title"));
    undo->undo();
    check(QTest::qWaitFor([&] { return archIDs().contains(pdfID) && archIDs().contains(heronID); }, 10000), QStringLiteral("waited in vain (line 567)"));

    arcade->drop({marshID, QString()}, {Zone::End, QString(), int(arcade->arches().size())});
    check(QTest::qWaitFor([&] { return archIDs().last() == marshID; }, 10000), QStringLiteral("§10 a Collection's arch moves to the end"));
    undo->undo();
    check(QTest::qWaitFor([&] { return archIDs().last() != marshID; }, 10000), QStringLiteral("waited in vain (line 572)"));

    // I-0414: a chosen cover DRAGGED into a Collection takes every chosen work with it, in the selection's order, one Undo.
    {
        const int n = undo->index();
        const int size = int(collection()->members.size());
        arcade->select({pdfID, pdfID});
        arcade->select({heronID, heronID}, true);
        arcade->askMoveCopy = [](const QString&) { return 1; };
        arcade->drop({heronID, heronID}, {Zone::Into, marshID, 1});
        check(QTest::qWaitFor([&] { return collection()->members.contains(pdfID) && collection()->members.contains(heronID); }, 10000) &&
                  collection()->members.indexOf(pdfID) == 1 && collection()->members.indexOf(heronID) == 2 &&
                  !archIDs().contains(pdfID) && !archIDs().contains(heronID) && undo->index() == n + 1,
              QStringLiteral("§10 I-0414: a dragged selection goes into the Collection together, one Undo"));
        undo->undo();
        check(QTest::qWaitFor([&] { return int(collection()->members.size()) == size && archIDs().contains(pdfID) && archIDs().contains(heronID); }, 10000),
              QStringLiteral("§10 I-0414: and one Undo takes them all out"));

        // Onto a work standing alone: one Collection of it and every chosen work; a Collection's member is copied (Mac Q8).
        const QString m = collection()->members.value(3);
        arcade->select({pdfID, pdfID});
        arcade->select({marshID, m}, true);
        arcade->askNewCollection = [](const QString&) { return QPair<QString, QString>{QStringLiteral("Gathered"), QString()}; };
        arcade->drop({pdfID, pdfID}, {Zone::Onto, heronID, 0});
        check(QTest::qWaitFor([&] { return named(QStringLiteral("Gathered")) != nullptr; }, 10000) &&
                  named(QStringLiteral("Gathered"))->members == QStringList({heronID, pdfID, m}) && collection()->members.contains(m) &&
                  !archIDs().contains(pdfID) && !archIDs().contains(heronID) && undo->undoText() == QStringLiteral("New Collection"),
              QStringLiteral("§10 I-0414: a selection dropped onto a work: one Collection of all of them"));
        undo->undo();
        check(QTest::qWaitFor([&] { return named(QStringLiteral("Gathered")) == nullptr && archIDs().contains(pdfID); }, 10000), QStringLiteral("waited in vain (line 601)"));

        // Between arches: each an arch of its own there, side by side, in the selection's order; one Undo.
        const int n2 = undo->index();
        const QStringList start2 = archIDs();
        arcade->select({heronID, heronID});
        arcade->select({pdfID, pdfID}, true);
        arcade->drop({heronID, heronID}, {Zone::End, QString(), int(arcade->arches().size())});
        check(QTest::qWaitFor([&] { return archIDs().size() >= 2 && archIDs().mid(archIDs().size() - 2) == QStringList({heronID, pdfID}); }, 10000) &&
                  undo->index() == n2 + 1,
              QStringLiteral("§10 I-0414: a selection dropped between arches moves together: ") + archIDs().join(u','));
        undo->undo();
        check(QTest::qWaitFor([&] { return archIDs() == start2; }, 10000), QStringLiteral("§10 I-0414: one Undo puts them back where they were"));
        const QStringList before2 = archIDs();
        const QString m2 = collection()->members.value(4);
        arcade->select({pdfID, pdfID});
        arcade->select({marshID, m2}, true);
        arcade->askMoveCopy = [](const QString&) { return 1; };
        arcade->drop({pdfID, pdfID}, {Zone::Before, heronID, int(before2.indexOf(heronID))});
        check(QTest::qWaitFor([&] { return archIDs().indexOf(m2) >= 0 && archIDs().indexOf(m2) == archIDs().indexOf(heronID) - 1 &&
                                           archIDs().indexOf(pdfID) == archIDs().indexOf(m2) - 1 && !collection()->members.contains(m2); }, 10000) &&
                  undo->undoText() == QStringLiteral("Move to Its Own Arch"),
              QStringLiteral("§10 I-0414: with a Collection's member, Move: both stand before the target, it leaves the Collection"));
        undo->undo();
        check(QTest::qWaitFor([&] { return archIDs() == before2 && collection()->members.contains(m2); }, 10000),
              QStringLiteral("§10 I-0414: one Undo puts them back"));
    }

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
        QCheckBox* rest = nullptr;
        for (auto* c : pane->findChildren<QCheckBox*>()) { if (c->text() == QStringLiteral("Rest")) { rest = c; } }
        rest->setChecked(true);
        check(w.keep()->preference(QString::fromLatin1(KeepSettings::kArcadeRest)).toBool(), QStringLiteral("§12 Rest is written"));
        const int n = undo->index();
        auto* spacing = pane->findChild<QComboBox*>(QStringLiteral("arcadeSpacing"));
        spacing->setCurrentIndex(spacing->findData(QStringLiteral("spacious")));
        check(QTest::qWaitFor([&] { return arcade->spacing() == QStringLiteral("spacious"); }, 10000) && undo->index() == n,
              QStringLiteral("§12 Spacing changes the arches, not on the undo stack"));
        // SP-291 Q6: Settings ▸ Arcade ▸ Sky — the Mac's keys; coordinates refused outside ±90°, ±180°.
        auto* sky = pane->findChild<QGroupBox*>(QStringLiteral("arcadeSkySettings"));
        auto* mode = sky->findChild<QComboBox*>(QStringLiteral("arcadeSkyReferenceMode"));
        check(mode->currentData().toString() == QStringLiteral("none"), QStringLiteral("§12 the sky starts Simplified (no place)"));
        mode->setCurrentIndex(2);
        auto* lat = sky->findChild<QLineEdit*>(QStringLiteral("arcadeSkyLatitude"));
        auto* lon = sky->findChild<QLineEdit*>(QStringLiteral("arcadeSkyLongitude"));
        auto* use = sky->findChild<QPushButton*>(QStringLiteral("arcadeSkyUseCoordinates"));
        lat->setText(QStringLiteral("91")); lon->setText(QStringLiteral("10"));
        check(!use->isEnabled(), QStringLiteral("§12 a latitude past 90° is refused"));
        lat->setText(QStringLiteral("51.5")); lon->setText(QStringLiteral("\u22120.12"));
        use->click();
        const QJsonObject ref = QJsonDocument::fromJson(
            w.keep()->preference(QString::fromLatin1(KeepSettings::kArcadeSkyReference)).toString().toUtf8()).object();
        check(ref.value(QStringLiteral("latitude")).toDouble() == 51.5 && ref.value(QStringLiteral("longitude")).toDouble() == -0.12,
              QStringLiteral("§12 coordinates are kept under the Mac's key, a minus sign read as one"));
        auto* search = sky->findChild<QLineEdit*>(QStringLiteral("arcadeSkyPlaceSearch"));
        mode->setCurrentIndex(1);
        search->setText(QStringLiteral("Paris"));
        auto* places = sky->findChild<QListWidget*>(QStringLiteral("arcadeSkyPlaces"));
        check(places->count() > 0, QStringLiteral("§12 a place is found by its name"));
        if (places->count() > 0) { emit places->itemActivated(places->item(0)); }
        check(w.keep()->preference(QString::fromLatin1(KeepSettings::kArcadeSkyPlace)).toString() == QStringLiteral("Paris"),
              QStringLiteral("§12 the chosen place is kept by its name"));
        button(pane, QStringLiteral("Restore Arcade Defaults"))->click();
        check(w.keep()->preference(QString::fromLatin1(KeepSettings::kArcadeSkyReference)).toString().isEmpty() &&
                  mode->currentData().toString() == QStringLiteral("none"),
              QStringLiteral("§12 Restore Arcade Defaults returns the sky to Simplified"));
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
    {   // SP-314 live pass: Select Works, and New Collection… with nothing chosen — from the menu itself
        const auto choose = [&](const QString& name) {
            emit destinationMenu->aboutToShow();
            for (QAction* a : destinationMenu->actions()) { if (a->text() == name && a->isEnabled()) { a->trigger(); return true; } }
            return false;
        };
        const ArcadeSurface::Occurrence one{heronID, heronID}, two{pdfID, pdfID};
        check(choose(QStringLiteral("Select Works")), QStringLiteral("§13 Select Works"));
        arcade->select(two);
        check(arcade->selection().contains(one) && arcade->selection().contains(two), QStringLiteral("§13 a second work joins the first"));
        arcade->select(one);
        check(!arcade->selection().contains(one) && arcade->selection().contains(two), QStringLiteral("§13 and chosen again, leaves"));
        check(choose(QStringLiteral("Done Selecting")), QStringLiteral("§13 Done Selecting"));
        arcade->select(one);
        check(arcade->selection() == QList<ArcadeSurface::Occurrence>{one}, QStringLiteral("§13 one at a time again"));
        check(choose(QStringLiteral("Select Works")), QStringLiteral("§13 again"));
        arcade->select(one);
        check(choose(QStringLiteral("Done Selecting")) && arcade->selection().isEmpty(), QStringLiteral("§13 nothing chosen"));
        const auto asking = arcade->askNewCollection;
        arcade->askNewCollection = [](const QString&) { return QPair<QString, QString>{QStringLiteral("Empty Yet"), QString()}; };
        const auto count = arcade->arches().size();
        check(choose(QStringLiteral("New Collection…")) && QTest::qWaitFor([&] { return arcade->arches().size() == count + 1; }, 10000),
              QStringLiteral("§13 New Collection… with nothing chosen makes an empty one"));
        arcade->undoStack()->undo();
        check(QTest::qWaitFor([&] { return arcade->arches().size() == count; }, 10000), QStringLiteral("§13 undone"));
        arcade->askNewCollection = asking;
        arcade->select(one);
    }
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

    // ── §14 the Group presenter: a carousel (SP-286, T-0869) ───────────────────────────────────────────────────────────
    {
        GroupPresenter* ring = arcade->presenter(marshID);
        const QStringList members = collection()->members;
        const auto settled = [&] { return QTest::qWaitFor([&] { return !ring->isTurning(); }, 5000); };
        settled();
        // Earlier sections' arrow keys already turned it: its front is the one kept (or the first, when none is).
        const int start = int(members.indexOf(arcade->featuredOf(marshID).isEmpty() ? members.value(0) : arcade->featuredOf(marshID)));
        check(ring != nullptr && ring->isCarousel() && start >= 0 && ring->front() == members.value(start),
              QStringLiteral("§14 fourteen works are a carousel, its kept front in front"));
        const int entries = undo->index();
        const int next = start == 13 ? 12 : start + 1;
        arcade->setFocus();
        arcade->select({marshID, ring->front()});
        QTest::keyClick(arcade, start == 13 ? Qt::Key_Left : Qt::Key_Right);
        settled();
        check(ring->front() == members.value(next) && arcade->selection().value(0) == ArcadeSurface::Occurrence{marshID, members.value(next)},
              QStringLiteral("§14 an arrow turns the carousel and chooses its new front"));
        check(QTest::qWaitFor([&] { return arcade->featuredOf(marshID) == members.value(next); }, 5000) && undo->index() == entries,
              QStringLiteral("§14 the turn is kept, not on the Undo stack"));
        QTest::qWait(400);   // the write lands
        arcade->load();
        check(QTest::qWaitFor([&] { return arcade->featuredOf(marshID) == members.value(next); }, 10000) && (settled(), ring = arcade->presenter(marshID)) &&
                  ring->front() == members.value(next),
              QStringLiteral("§14 and read again: the front kept"));
        for (int guard = 0; guard < 14 && ring->frontIndex() > 0; ++guard) { QTest::keyClick(arcade, Qt::Key_Left); settled(); }
        check(ring->front() == members.value(0), QStringLiteral("§14 ← turns back to the first"));
        QTest::keyClick(arcade, Qt::Key_Left);
        check(arcade->selection().value(0).arch != marshID && ring->front() == members.value(0),
              QStringLiteral("§14 ← from its first goes on to the arch before, without turning"));

        // A click on a cover behind the front brings it round (the first one the point reaches).
        QString back;
        for (const QString& m : members) {
            const QPointF c = arcade->rectOf({marshID, m}).center();
            if (arcade->isBack({marshID, m}) && arcade->occurrenceAt(c).work == m) { back = m; QTest::mouseClick(arcade, Qt::LeftButton, {}, c.toPoint()); break; }
        }
        settled();
        check(!back.isEmpty() && ring->front() == back, QStringLiteral("§14 a click on a cover behind brings it to the front: ") + back);
        check(QTest::qWaitFor([&] { return arcade->featuredOf(marshID) == back; }, 5000), QStringLiteral("§14 and keeps it"));

        // A sideways scroll turns it, settling on a cover once it stops.
        const QString before = ring->front();
        const QPointF over = arcade->rectOf({marshID, before}).center();
        QWheelEvent wheel(over, arcade->mapToGlobal(over), QPoint(-120, 0), QPoint(-120, 0), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        QApplication::sendEvent(arcade, &wheel);
        check(QTest::qWaitFor([&] { return !ring->isTurning(); }, 5000) && ring->front() != before, QStringLiteral("§14 a sideways scroll turns it"));

        // Screen readers hear its front alone, and where it is.
        QAccessibleInterface* me = QAccessible::queryAccessibleInterface(arcade);
        QString value;
        int heard = 0;
        for (int i = 0; i < me->childCount(); ++i) {
            if (me->child(i)->text(QAccessible::Name).endsWith(QStringLiteral(", in Marsh Books"))) { ++heard; value = me->child(i)->text(QAccessible::Value); }
        }
        check(heard == 1 && value == QStringLiteral("%1 of 14").arg(members.indexOf(ring->front()) + 1),
              QStringLiteral("§14 one cover heard, saying where it is: ") + value);

        // A drop into a carousel goes after its front and comes to the front — one Undo.
        const QString front = ring->front();
        const ArcadeSurface::Target into = arcade->targetAt({pdfID, pdfID}, arcade->rectOf({marshID, front}).center());
        check(into.zone == ArcadeSurface::Zone::Into && into.index == members.indexOf(front) + 1, QStringLiteral("§14 a drop goes after the front"));
        const int n = undo->index();
        arcade->askMoveCopy = [](const QString&) { return 1; };
        arcade->drop({pdfID, pdfID}, into);
        check(QTest::qWaitFor([&] { return arcade->featuredOf(marshID) == pdfID && collection()->members.contains(pdfID); }, 10000) && undo->index() == n + 1,
              QStringLiteral("§14 the work dropped comes to the front, one Undo"));
        settled();
        check(ring->front() == pdfID, QStringLiteral("§14 the carousel turns to it"));
        undo->undo();
        check(QTest::qWaitFor([&] { return !collection()->members.contains(pdfID) && arcade->featuredOf(marshID) == front; }, 10000),
              QStringLiteral("§14 Undo takes it out and turns back"));

        // Find… turns a carousel to its match, for the Find only.
        const QString kept = arcade->featuredOf(marshID);
        const QString target = members.value(6) == kept ? members.value(7) : members.value(6);
        arcade->showFind();
        field->setText(arcade->work(target).value(QStringLiteral("title")).toString());
        check(QTest::qWaitFor([&] { return arcade->selection().value(0).work == target; }, 10000) && (settled(), ring->front() == target),
              QStringLiteral("§14 Find… turns the carousel to its match"));
        arcade->endFind();
        settled();
        check(ring->front() == kept && arcade->featuredOf(marshID) == kept, QStringLiteral("§14 and back to the front kept when Find ends"));

        // Reduce Motion: a turn is a cut.
        w.keep()->setPreference(QStringLiteral("reduceMotion"), true);
        arcade->select({marshID, ring->front()});
        QTest::keyClick(arcade, Qt::Key_Right);
        check(!ring->isTurning(), QStringLiteral("§14 under Reduce Motion a turn is a cut"));
        w.keep()->setPreference(QStringLiteral("reduceMotion"), QVariant());
    }

    // ── §15 Export Collection… and Import Collection… (SP-287, T-0871, T-0872) ─────────────────────────────────────────
    {
        const auto names = [&](const ArcadeSurface::Occurrence& o) {
            QMenu m;
            arcade->addCommands(&m, o);
            QStringList out;
            for (QAction* a : m.actions()) { out.append(a->text()); }
            return out;
        };
        const QStringList plateCmds = names({marshID, QString()}), coverCmds = names({heronID, heronID});
        check(plateCmds.contains(QStringLiteral("Export Collection…")) && plateCmds.contains(QStringLiteral("Import Collection…")) &&
                  coverCmds.contains(QStringLiteral("Import Collection…")) && !coverCmds.contains(QStringLiteral("Associate a File…")),
              QStringLiteral("§15 the menus: Export and Import Collection…; Associate a File… only for a missing work"));
        const QStringList destination15 = nextMenu([&] { menuButton->click(); });
        check(destination15.count(QStringLiteral("Export Collection…")) == 1 && destination15.count(QStringLiteral("Import Collection…")) == 1,
              QStringLiteral("§15 the destination menu has each once: ") + destination15.join(u','));

        {   // Q2: the title names a Collection given; defaults; with none given, a picker on the chosen work's Collection
            ArcadeExportDialog given(arcade, marshID, &w);
            check(given.windowTitle() == QStringLiteral("Export “Marsh Books”") && given.collection()->isHidden() &&
                      given.history()->currentText() == QStringLiteral("Current revision") &&
                      given.documents()->currentText() == QStringLiteral("References only") && given.leftOutText().isEmpty(),
                  QStringLiteral("§15 Export “Marsh Books”: no picker, Current revision and References only"));
            arcade->select({marshID, collection()->members.value(0)});
            ArcadeExportDialog asked(arcade, QString(), &w);
            check(asked.windowTitle() == QStringLiteral("Export Collection") && !asked.collection()->isHidden() &&
                      asked.collection()->currentData().toString() == marshID,
                  QStringLiteral("§15 with no Collection given, the picker, on the chosen work's"));
        }

        // Q2, Q3: the four combinations, each a package; the suffix added; with documents, larger.
        QString suggested15, target;
        arcade->askSavePath = [&](const QString& s) { suggested15 = s; return target; };
        QHash<QString, qint64> sizes;
        for (int h = 0; h < 2; ++h) {
            for (int d = 0; d < 2; ++d) {
                target = scratch + QStringLiteral("/out/marsh-%1%2").arg(h).arg(d);
                QDir().mkpath(scratch + QStringLiteral("/out"));
                whenModal<ArcadeExportDialog>([h, d](ArcadeExportDialog* dlg) {
                    dlg->history()->setCurrentIndex(h);
                    dlg->documents()->setCurrentIndex(d);
                    dlg->exportButton()->click();
                    return true;
                });
                arcade->exportCollection(marshID);
                const QString file = target + QStringLiteral(".inkwyncollection");
                sizes.insert(QStringLiteral("%1%2").arg(h).arg(d), QFileInfo(file).size());
                check(QFileInfo::exists(file) && arcade->notice() == QStringLiteral("Exported “marsh-%1%2.inkwyncollection”.").arg(h).arg(d),
                      QStringLiteral("§15 exported, History %1, documents %2: ").arg(h).arg(d) + arcade->notice());
            }
        }
        check(suggested15.endsWith(QStringLiteral("/Marsh Books.inkwyncollection")), QStringLiteral("§15 the file is named for the Collection: ") + suggested15);
        check(sizes.value("01") > sizes.value("00") && sizes.value("11") > sizes.value("10") && sizes.value("10") > sizes.value("00"),
              QStringLiteral("§15 documents and History each make it larger"));

        // Q5: the references-only package — each work already here; with copies, each without its document.
        const QString refs = scratch + QStringLiteral("/out/marsh-00.inkwyncollection");
        const int n = int(collection()->members.size()), arches0 = int(arcade->arches().size()), entries = undo->index();
        QStringList marks, copiedMarks;
        whenModal<ArcadeImportDialog>([&](ArcadeImportDialog* dlg) {
            for (int i = 0; i < n; ++i) { marks.append(dlg->rowText(i, 1)); }
            dlg->copies()->setChecked(true);
            for (int i = 0; i < n; ++i) { copiedMarks.append(dlg->rowText(i, 1)); }
            dlg->importButton()->click();
            return true;
        });
        arcade->importCollection(refs);
        check(QTest::qWaitFor([&] { return int(arcade->arches().size()) == arches0 + 1 && arcade->arches().first().id != marshID &&
                                           arcade->arches().first().collection; }, 15000) &&
                  undo->index() == entries + 1 && undo->undoText() == QStringLiteral("Import Collection"),
              QStringLiteral("§15 a new Collection's arch, first, one Undo"));
        check(marks.count(QStringLiteral("Already in the Arcade")) == n, QStringLiteral("§15 the preview: every work already in the Arcade"));
        check(copiedMarks.count(QStringLiteral("Document not included")) == n, QStringLiteral("§15 with copies: every one without its document"));
        const ArcadeSurface::Arch imported = arcade->arches().first();
        const QString copy0 = imported.members.value(0);
        check(imported.name == QStringLiteral("Marsh Books") && imported.members.size() == n &&
                  arcade->work(copy0).value(QStringLiteral("document")).toString() == QStringLiteral("missing") &&
                  arcade->nameOf({imported.id, copy0}).contains(QStringLiteral("document missing")) &&
                  !arcade->work(copy0).value(QStringLiteral("provenance")).toMap().isEmpty(),
              QStringLiteral("§15 independent copies, missing their documents, named so, with provenance: ") + arcade->nameOf({imported.id, copy0}));
        check(names({imported.id, copy0}).contains(QStringLiteral("Associate a File…")), QStringLiteral("§15 a missing work's menu has Associate a File…"));
        {
            ArcadeExportDialog d(arcade, imported.id, &w);
            d.documents()->setCurrentIndex(1);
            check(d.leftOutText() == QStringLiteral("%1 will be left out: the document is not here.").arg(n),
                  QStringLiteral("§15 with documents, what would be left out: ") + d.leftOutText());
        }

        // Q5: one Undo takes the Collection away; its works stay, standing alone. Redo brings it back.
        undo->undo();
        check(QTest::qWaitFor([&] { return int(arcade->arches().size()) == arches0 + n && archIDs().contains(copy0); }, 15000),
              QStringLiteral("§15 Undo: the Collection goes, its works stand alone"));
        undo->redo();
        check(QTest::qWaitFor([&] { return int(arcade->arches().size()) == arches0 + 1 && !archIDs().contains(copy0); }, 15000),
              QStringLiteral("§15 Redo: back in its Collection"));

        // Q6: Associate a File… — a different file asked about (Cancel changes nothing), the same one makes it whole.
        QString original;
        for (const QString& m : imported.members) {
            const QString from = arcade->work(arcade->work(m).value(QStringLiteral("provenance")).toMap().value(QStringLiteral("originalID")).toString())
                                     .value(QStringLiteral("source")).toMap().value(QStringLiteral("admittedFrom")).toString();
            if (from.endsWith(QStringLiteral("Book 2.md"))) { original = m; }
        }
        int askedUse = 0;
        arcade->askUseAnyway = [&](const QString&) { ++askedUse; return false; };
        arcade->associate(original, heron);
        check(QTest::qWaitFor([&] { return askedUse == 1; }, 10000) &&
                  arcade->work(original).value(QStringLiteral("document")).toString() == QStringLiteral("missing"),
              QStringLiteral("§15 a different file is asked about first; Cancel leaves it missing"));
        arcade->associate(original, shelf + QStringLiteral("/Book 2.md"));
        check(!original.isEmpty() && QTest::qWaitFor([&] { return arcade->work(original).value(QStringLiteral("document")).toString() != QStringLiteral("missing"); }, 10000) &&
                  askedUse == 1,
              QStringLiteral("§15 its very file makes it whole, asking nothing"));
        const QString other = imported.members.value(original == copy0 ? 1 : 0);
        arcade->askUseAnyway = [&](const QString&) { ++askedUse; return true; };
        arcade->associate(other, heron);
        check(QTest::qWaitFor([&] { return arcade->work(other).value(QStringLiteral("document")).toString() != QStringLiteral("missing"); }, 10000) &&
                  askedUse == 2,
              QStringLiteral("§15 Use It makes it whole with a different file"));

        // Q5: the refusals, in the writer's words; nothing added.
        const QString manifest = QStringLiteral(R"({"schema":"%1","exportedAt":"2026-12-15T00:00:00Z","history":false,"documents":false,)"
                                                R"("collection":{"collectionID":"collection_x","name":"X","members":[]},"works":[]})");
        write(scratch + QStringLiteral("/out/plain.inkwyncollection"), "not a zip at all");
        write(scratch + QStringLiteral("/out/later.inkwyncollection"),
              storedZip({{"collection.json", manifest.arg(QStringLiteral("scrivi.collection-package.v9")).toUtf8()}}));
        write(scratch + QStringLiteral("/out/stray.inkwyncollection"),
              storedZip({{"collection.json", manifest.arg(QStringLiteral("scrivi.collection-package.v1")).toUtf8()}, {"stray.txt", "x"}}));
        const int arches1 = int(arcade->arches().size());
        for (const auto& [file, words] : {std::pair{"plain", "This is not an Inkwyn Collection."},
                                          std::pair{"later", "This Collection was made by a later Inkwyn."},
                                          std::pair{"stray", "This Collection's contents are not safe to open."}}) {
            QString said;
            whenModal<QMessageBox>([&](QMessageBox* m) { said = m->text(); m->close(); return true; });
            arcade->importCollection(scratch + QStringLiteral("/out/%1.inkwyncollection").arg(QString::fromLatin1(file)));
            check(QTest::qWaitFor([&] { return !said.isEmpty(); }, 10000) && said.endsWith(QString::fromUtf8(words)) &&
                      int(arcade->arches().size()) == arches1,
                  QStringLiteral("§15 refused, nothing added: ") + said);
        }
    }

    // ── §16 the Reader and reading state (SP-288) ───────────────────────────────────────────────────────────────────────
    {
        const auto admit = [&](const QString& path) {
            const QString id = bridge.arcadeAdmit(appSupport, path, {}).value(QStringLiteral("work")).toMap().value(QStringLiteral("collectedID")).toString();
            arcade->load();
            check(QTest::qWaitFor([&] { return !arcade->work(id).isEmpty(); }, 10000), QStringLiteral("waited in vain (line 1009)"));
            return id;
        };
        const auto commands = [&](const ArcadeSurface::Occurrence& o) {
            QMenu m;
            arcade->addCommands(&m, o);
            QMap<QString, bool> out;
            for (QAction* a : m.actions()) { if (!a->isSeparator()) { out.insert(a->text(), a->isEnabled()); } }
            return out;
        };
        const auto readingOf = [&](const QString& id) { return arcade->work(id).value(QStringLiteral("reading")).toMap(); };
        const auto settle = [&] { QTest::qWait(700); ArcadeReader::waitForWrites(); QTest::qWait(300); };

        const QString bookPdf = scratch + QStringLiteral("/in/three.pdf");
        {
            QPdfWriter pdf(bookPdf);
            pdf.setTitle(QStringLiteral("Three Pages of Reeds"));
            QPainter g(&pdf);
            for (int i = 0; i < 3; ++i) {
                if (i > 0) { pdf.newPage(); }
                g.drawText(QRect(0, pdf.height() / 2, pdf.width(), 400), Qt::AlignCenter, QStringLiteral("Page %1 reedbed").arg(i + 1));
            }
        }
        QByteArray md = "# The Long Marsh\n\n";
        for (int i = 0; i < 300; ++i) { md += "The water stood still among the reeds, and the morning came up grey over line " + QByteArray::number(i) + ".\n\n"; }
        md += "A needleword hides here.\n\n";
        for (int i = 0; i < 100; ++i) { md += "More of the marsh, line " + QByteArray::number(i) + ".\n\n"; }
        write(scratch + QStringLiteral("/in/longmarsh.md"), md);
        const QString pdfID = admit(bookPdf), mdID = admit(scratch + QStringLiteral("/in/longmarsh.md"));
        const ArcadeSurface::Occurrence pdfAt{pdfID, pdfID}, mdAt{mdID, mdID};
        check(!pdfID.isEmpty() && !mdID.isEmpty(), QStringLiteral("§16 a PDF and a long readable work added"));

        QMap<QString, bool> c = commands(pdfAt);
        check(c.value(QStringLiteral("Read")) && c.value(QStringLiteral("Open for Reference")) && c.contains(QStringLiteral("Mark as Read")) &&
                  c.contains(QStringLiteral("Open in Another App")) && !c.contains(QStringLiteral("Restart")) && !c.contains(QStringLiteral("Resume")),
              QStringLiteral("§16 unread: Read, Open for Reference, Mark as Read, Open in Another App; no Restart: ") + c.keys().join(u','));
        check(!arcade->nameOf(pdfAt).contains(QStringLiteral("read")), QStringLiteral("§16 unread: no ribbon spoken: ") + arcade->nameOf(pdfAt));

        // A PDF read: its window, its pages, the place written, the ribbon.
        arcade->read(pdfID);
        check(QTest::qWaitFor([&] { return ArcadeReader::readingWindow(pdfID) != nullptr; }, 10000), QStringLiteral("§16 Read opens a Reading window"));
        ArcadeReader* r = ArcadeReader::readingWindow(pdfID);
        if (r != nullptr) {
            check(r->kind() == QStringLiteral("pdf") && r->windowTitle() == arcade->work(pdfID).value(QStringLiteral("title")).toString() + QStringLiteral(" — Reading") &&
                      QTest::qWaitFor([&] { return r->pageLabel() == QStringLiteral("Page 1 of 3"); }, 5000),
                  QStringLiteral("§16 the PDF opens at its first page, titled for the work and its mode: ") + r->windowTitle() + QStringLiteral(", ") + r->pageLabel());
            r->host()->turn(1);
            settle();
            check(QTest::qWaitFor([&] { return std::abs(readingOf(pdfID).value(QStringLiteral("fraction")).toDouble() - 0.5) < 1e-6; }, 10000) &&
                      readingOf(pdfID).value(QStringLiteral("position")).toMap().value(QStringLiteral("page")).toInt() == 1,
                  QStringLiteral("§16 Reading writes the place: page 2 of 3, half read"));
            check(arcade->nameOf(pdfAt).contains(QStringLiteral(", 50 % read")), QStringLiteral("§16 the ribbon is spoken: ") + arcade->nameOf(pdfAt));
            const int open = int(ArcadeReader::windows().size());
            arcade->read(pdfID);
            QTest::qWait(300);
            check(int(ArcadeReader::windows().size()) == open && ArcadeReader::readingWindow(pdfID) == r, QStringLiteral("§16 Read again brings the same window"));

            // Reference never writes; Continue Reading from Here does, once.
            arcade->read(pdfID, true);
            check(QTest::qWaitFor([&] { return int(ArcadeReader::windows().size()) == open + 1; }, 10000), QStringLiteral("§16 Open for Reference: a second window"));
            ArcadeReader* ref = ArcadeReader::windows().last();
            check(ref->mode() == ArcadeReader::Mode::Reference && ref->windowTitle().endsWith(QStringLiteral("— Reference")) &&
                      QTest::qWaitFor([&] { return ref->pageLabel() == QStringLiteral("Page 2 of 3"); }, 5000),
                  QStringLiteral("§16 it opens at the saved place, in Reference"));
            ref->host()->turn(1);
            settle();
            check(readingOf(pdfID).value(QStringLiteral("position")).toMap().value(QStringLiteral("page")).toInt() == 1,
                  QStringLiteral("§16 Reference never writes the place"));
            ref->modeButton()->click();   // Continue Reading from Here
            settle();
            check(ref->mode() == ArcadeReader::Mode::Reading && r->mode() == ArcadeReader::Mode::Reference &&
                      QTest::qWaitFor([&] { return readingOf(pdfID).value(QStringLiteral("status")).toString() == QStringLiteral("read"); }, 10000),
                  QStringLiteral("§16 Continue Reading from Here writes it — the last page: read — and the other window gives way"));
            check(arcade->nameOf(pdfAt).contains(QStringLiteral(", read")), QStringLiteral("§16 read, spoken: ") + arcade->nameOf(pdfAt));
            ref->close();
            r->close();
            settle();
        }
        c = commands(pdfAt);
        check(c.contains(QStringLiteral("Resume")) && c.contains(QStringLiteral("Restart")) && c.contains(QStringLiteral("Mark as Unread")),
              QStringLiteral("§16 begun and read: Resume, Restart, Mark as Unread: ") + c.keys().join(u','));
        arcade->markRead(pdfAt, false);
        settle();
        check(QTest::qWaitFor([&] { return readingOf(pdfID).value(QStringLiteral("status")).toString() == QStringLiteral("unread"); }, 10000) &&
                  !readingOf(pdfID).contains(QStringLiteral("position")) && !arcade->nameOf(pdfAt).contains(QStringLiteral("read")),
              QStringLiteral("§16 Mark as Unread clears the place and the ribbon"));

        // [SP-314] I-0445: Find… in the words as they are drawn, their markers passed over; on, back, and round.
        {
            const QString marked = scratch + QStringLiteral("/in/marked.md");
            write(marked, "# The *Marsh* Book\n\nThe heron stood **very** still in the _shallow_ reeds.\n\nIt stood *very still* again.\n");
            const QString markedID = admit(marked);
            arcade->read(markedID);
            check(QTest::qWaitFor([&] { return ArcadeReader::readingWindow(markedID) != nullptr; }, 10000), QStringLiteral("§16 a marked-up work opens"));
            if (ArcadeReader* m = ArcadeReader::readingWindow(markedID)) {
                auto* text = m->findChild<QPlainTextEdit*>(QStringLiteral("arcadeReaderText"));
                QTest::qWait(200);
                const auto finds = [&](const char* query, bool forward, const char* source) {
                    m->findText(QString::fromUtf8(query), forward);
                    const QString got = text->textCursor().selectedText();
                    check(got == QString::fromUtf8(source), QStringLiteral("§16 Find… “%1”: “%2”").arg(QString::fromUtf8(query), got));
                };
                finds("the marsh book", true, "The *Marsh* Book");
                finds("stood very still", true, "stood **very** still");
                finds("very still", true, "very still");
                finds("very still", true, "very** still");
                finds("very still", false, "very still");
                finds("very still", false, "very** still");
                m->close();
                settle();
            }
        }

        // A readable work: scrolled, reopened there, Find…, text size, Restart.
        arcade->read(mdID);
        check(QTest::qWaitFor([&] { return ArcadeReader::readingWindow(mdID) != nullptr; }, 10000), QStringLiteral("§16 a readable work opens"));
        r = ArcadeReader::readingWindow(mdID);
        if (r != nullptr) {
            auto* text = r->findChild<QPlainTextEdit*>(QStringLiteral("arcadeReaderText"));
            check(r->kind() == QStringLiteral("readable") && text != nullptr, QStringLiteral("§16 in the Hall reader's view"));
            QTest::qWait(200);
            text->verticalScrollBar()->setValue(text->verticalScrollBar()->maximum() / 2);
            QTest::qWait(100);
            r->close();
            settle();
            const int offset = readingOf(mdID).value(QStringLiteral("position")).toMap().value(QStringLiteral("offset")).toInt();
            const double f = readingOf(mdID).value(QStringLiteral("fraction")).toDouble();
            check(offset > 1000 && f > 0.25 && f < 0.75, QStringLiteral("§16 closing writes the offset and the fraction: %1, %2").arg(offset).arg(f));
            arcade->read(mdID);
            check(QTest::qWaitFor([&] { return ArcadeReader::readingWindow(mdID) != nullptr; }, 10000), QStringLiteral("waited in vain (line 1112)"));
            r = ArcadeReader::readingWindow(mdID);
            text = r->findChild<QPlainTextEdit*>(QStringLiteral("arcadeReaderText"));
            QTest::qWait(300);
            const int top = text->cursorForPosition(QPoint(0, 0)).position();
            check(std::abs(top - offset) < 200, QStringLiteral("§16 reopened at the place: %1 (kept %2)").arg(top).arg(offset));
            r->findText(QStringLiteral("needleword"), true);
            check(QTest::qWaitFor([&] { return text->textCursor().selectedText() == QStringLiteral("needleword"); }, 5000),
                  QStringLiteral("§16 Find… selects the match"));
            const int step = r->step();
            r->stepSize(1);
            check(r->step() == step + 1 && QSettings().value(QStringLiteral("arcade/reader/step/readable")).toInt() == step + 1,
                  QStringLiteral("§16 text size: a step larger, kept on this device for the format"));
            r->stepSize(-1);
            r->close();
            settle();
            arcade->read(mdID, false, true);   // Restart
            check(QTest::qWaitFor([&] { return ArcadeReader::readingWindow(mdID) != nullptr; }, 10000), QStringLiteral("waited in vain (line 1129)"));
            r = ArcadeReader::readingWindow(mdID);
            text = r->findChild<QPlainTextEdit*>(QStringLiteral("arcadeReaderText"));
            QTest::qWait(300);
            check(text->cursorForPosition(QPoint(0, 0)).position() == 0, QStringLiteral("§16 Restart opens at the beginning"));
            r->close();
            settle();
            check(readingOf(mdID).value(QStringLiteral("status")).toString() == QStringLiteral("reading") &&
                      readingOf(mdID).value(QStringLiteral("position")).toMap().value(QStringLiteral("offset")).toInt() < 50,
                  QStringLiteral("§16 and reads from there"));
        }

        // Mark as Read on a selection.
        arcade->select(pdfAt);
        arcade->select(mdAt, true);
        arcade->markRead(pdfAt, true);
        settle();
        check(QTest::qWaitFor([&] { return readingOf(pdfID).value(QStringLiteral("status")).toString() == QStringLiteral("read") &&
                                           readingOf(mdID).value(QStringLiteral("status")).toString() == QStringLiteral("read"); }, 10000),
              QStringLiteral("§16 Mark as Read acts on every chosen work"));

        // A protected work says why; Open in Another App hands it on. Another format goes to the desktop.
        const QString lockedPath = scratch + QStringLiteral("/in/locked.epub");
        write(lockedPath, storedZip({{"mimetype", "application/epub+zip"},
            {"META-INF/container.xml", "<?xml version=\"1.0\"?><container version=\"1.0\" xmlns=\"urn:oasis:names:tc:opendocument:xmlns:container\">"
                                       "<rootfiles><rootfile full-path=\"c.opf\" media-type=\"application/oebps-package+xml\"/></rootfiles></container>"},
            {"META-INF/rights.xml", "<rights/>"},
            {"c.opf", "<?xml version=\"1.0\"?><package xmlns=\"http://www.idpf.org/2007/opf\" version=\"3.0\"><metadata xmlns:dc=\"http://purl.org/dc/elements/1.1/\">"
                      "<dc:title>Locked Away</dc:title></metadata><manifest><item id=\"a\" href=\"a.xhtml\" media-type=\"application/xhtml+xml\"/></manifest>"
                      "<spine><itemref idref=\"a\"/></spine></package>"},
            {"a.xhtml", "<html xmlns=\"http://www.w3.org/1999/xhtml\"><body><p>x</p></body></html>"}}));
        const QString lockedID = admit(lockedPath);
        QStringList handed;
        arcade->openedExternally = [&](const QString& path) { handed.append(path); };
        int asked = 0;
        arcade->askProtected = [&](const QString&) { ++asked; return asked == 2; };
        const int windows = int(ArcadeReader::windows().size());
        arcade->read(lockedID);
        check(arcade->work(lockedID).value(QStringLiteral("protected")).toBool() && asked == 1 && handed.isEmpty() &&
                  int(ArcadeReader::windows().size()) == windows,
              QStringLiteral("§16 a protected work: the message, no window"));
        arcade->read(lockedID);
        check(asked == 2 && handed.size() == 1 && handed.value(0).endsWith(QStringLiteral(".epub")),
              QStringLiteral("§16 Open in Another App hands it to the desktop"));
        const QString picture = scratch + QStringLiteral("/in/plate.png");
        QDir().mkpath(scratch + QStringLiteral("/in"));
        QImage(40, 60, QImage::Format_RGB32).save(picture);
        const QString pictureID = admit(picture);
        check(!pictureID.isEmpty(), QStringLiteral("§16 an image is added"));
        if (!pictureID.isEmpty()) {
            arcade->read(pictureID);
            check(QTest::qWaitFor([&] { return handed.size() == 2; }, 10000) && handed.value(1).endsWith(QStringLiteral(".png")),
                  QStringLiteral("§16 another format opens in another app"));
        }

        // A missing document: Read and Open for Reference disabled.
        QString missingID;
        for (const auto& a : arcade->arches()) {
            for (const QString& m : a.members) { if (arcade->work(m).value(QStringLiteral("document")).toString() == QStringLiteral("missing")) { missingID = m; } }
            if (a.members.isEmpty() && arcade->work(a.id).value(QStringLiteral("document")).toString() == QStringLiteral("missing")) { missingID = a.id; }
        }
        check(!missingID.isEmpty(), QStringLiteral("§16 a work whose document is missing (from §15)"));
        if (!missingID.isEmpty()) {
            ArcadeSurface::Occurrence at;
            for (const auto& o : arcade->occurrences()) { if (o.work == missingID) { at = o; } }
            c = commands(at);
            check(c.contains(QStringLiteral("Read")) && !c.value(QStringLiteral("Read")) && !c.value(QStringLiteral("Open for Reference")),
                  QStringLiteral("§16 a missing document: Read and Open for Reference disabled"));
        }

        // Double-click, Return and the ribbon read.
        arcade->select(pdfAt);   // chosen: scrolled into view
        QTest::mouseDClick(arcade, Qt::LeftButton, Qt::NoModifier, arcade->rectOf(pdfAt).center().toPoint());
        check(QTest::qWaitFor([&] { return ArcadeReader::readingWindow(pdfID) != nullptr; }, 10000), QStringLiteral("§16 a double-click reads"));
        if (ArcadeReader* d = ArcadeReader::readingWindow(pdfID)) { d->close(); }
        settle();
        arcade->select(mdAt);
        arcade->setFocus();
        QTest::keyClick(arcade, Qt::Key_Return);
        check(QTest::qWaitFor([&] { return ArcadeReader::readingWindow(mdID) != nullptr; }, 10000), QStringLiteral("§16 Return reads"));
        if (ArcadeReader* d = ArcadeReader::readingWindow(mdID)) { d->close(); }
        settle();
        arcade->select(pdfAt);   // chosen: scrolled into view
        const QRectF cover = arcade->rectOf(pdfAt);
        QTest::mouseClick(arcade, Qt::LeftButton, Qt::NoModifier, QPoint(int(cover.center().x()), int(cover.top() + 3)));
        check(QTest::qWaitFor([&] { return ArcadeReader::readingWindow(pdfID) != nullptr; }, 10000), QStringLiteral("§16 a click on the ribbon resumes"));
        for (ArcadeReader* d : ArcadeReader::windows()) { d->close(); }
        settle();
        arcade->openedExternally = {};
        arcade->askProtected = {};
    }

    // ── §17 marks in the PDF and readable Readers (SP-289, T-0878, T-0879) ─────────────────────────────────────────────
    {
        QFile goldenFile(QStringLiteral(SCRIVI_READER_FIXTURES "/marks-golden.json"));
        check(goldenFile.open(QIODevice::ReadOnly), QStringLiteral("§17 the golden marks are readable"));
        const QJsonObject golden = QJsonDocument::fromJson(goldenFile.readAll()).object();
        const auto admitted = [&](const QString& path) {
            const QString id = bridge.arcadeAdmit(appSupport, path, {}).value(QStringLiteral("work")).toMap().value(QStringLiteral("collectedID")).toString();
            arcade->load();
            check(QTest::qWaitFor([&] { return !arcade->work(id).isEmpty(); }, 10000), QStringLiteral("waited in vain (line 1229)"));
            return id;
        };
        const auto opened = [&](const QString& id, bool reference) -> ArcadeReader* {
            const int before = int(ArcadeReader::windows().size());
            arcade->read(id, reference);
            if (!QTest::qWaitFor([&] { return int(ArcadeReader::windows().size()) == before + 1; }, 10000)) { return nullptr; }
            ArcadeReader* r = ArcadeReader::windows().last();
            r->resize(760, 900);
            QTest::qWait(400);
            return r;
        };
        const auto targetOf = [](ArcadeReader* r) {
            QVariantMap out;
            bool done = false;
            r->host()->target([&](const QVariantMap& t) { out = t; done = true; });
            check(QTest::qWaitFor([&] { return done; }, 5000), QStringLiteral("waited in vain (line 1245)"));
            return out;
        };
        const auto titles = [](ArcadeReader* r, const QVariantMap& t) {
            QMenu* m = r->markMenu(t);
            QStringList out;
            for (QAction* a : m->actions()) { if (!a->isSeparator()) { out.append(a->text()); } }
            delete m;
            return out;
        };
        const auto run = [](ArcadeReader* r, const QVariantMap& t, const QString& title) {
            QMenu* m = r->markMenu(t);
            for (QAction* a : m->actions()) { if (a->text() == title) { a->trigger(); } }
            delete m;
        };
        const auto kindOf = [](const QVariantMap& m) { return m.value(QStringLiteral("kind")).toString(); };

        // ── A readable work: the golden words, at the Mac's drawn offsets. ⚠️ Shown as `golden.md` itself: admitting a file
        // rewrites it through the import (its title becomes a heading), and the golden offsets are those of the file.
        const QString mdID = admitted(QStringLiteral(SCRIVI_READER_FIXTURES "/golden.md"));
        QFile goldenMd(QStringLiteral(SCRIVI_READER_FIXTURES "/golden.md"));
        QVariantMap mdOpened = bridge.arcadeOpen(appSupport, mdID);
        mdOpened.insert(QStringLiteral("text"), goldenMd.open(QIODevice::ReadOnly) ? QString::fromUtf8(goldenMd.readAll()) : QString());
        ArcadeReader* r = ArcadeReader::show(appSupport, arcade->work(mdID), mdOpened, ArcadeReader::Mode::Reference, {});
        r->resize(760, 900);
        QTest::qWait(400);
        check(r != nullptr && r->kind() == QStringLiteral("readable"), QStringLiteral("§17 the golden Markdown opens for reference"));
        if (r != nullptr) {
            auto* text = r->findChild<QPlainTextEdit*>(QStringLiteral("arcadeReaderText"));
            const QString source = text->toPlainText();
            const auto choose = [&](const QString& word) {
                const int at = int(source.indexOf(word));
                QTextCursor c(text->document());
                c.setPosition(std::max(at, 0));
                c.setPosition(std::max(at, 0) + int(word.size()), QTextCursor::KeepAnchor);
                text->setTextCursor(c);
                return at;
            };
            QVariantMap heronAt, marshAt;
            for (const QJsonValue& v : golden.value(QStringLiteral("readable")).toObject().value(QStringLiteral("words")).toArray()) {
                const QJsonObject w = v.toObject();
                const QString word = w.value(QStringLiteral("word")).toString();
                const int at = choose(word);
                const QVariantMap t = targetOf(r), loc = t.value(QStringLiteral("locator")).toMap();
                check(at >= 0 && loc.value(QStringLiteral("offset")).toInt() == w.value(QStringLiteral("offset")).toInt() &&
                          loc.value(QStringLiteral("length")).toInt() == w.value(QStringLiteral("length")).toInt() &&
                          t.value(QStringLiteral("excerpt")).toString() == word,
                      QStringLiteral("§17 golden “%1”: {%2, %3} (the Mac's {%4, %5})").arg(word).arg(loc.value(QStringLiteral("offset")).toInt())
                          .arg(loc.value(QStringLiteral("length")).toInt()).arg(w.value(QStringLiteral("offset")).toInt()).arg(w.value(QStringLiteral("length")).toInt()));
                if (word == QStringLiteral("heron")) { heronAt = t; }
                if (word == QStringLiteral("Marsh")) { marshAt = t; }
            }

            // The menu: a selection's commands; none: Add Bookmark.
            QStringList menu = titles(r, heronAt);
            check(menu.mid(0, 7) == QStringList{QStringLiteral("Highlight"), QStringLiteral("Add Note…"), QStringLiteral("Quotation"),
                                                QStringLiteral("Citation…"), QStringLiteral("Link to…"), QStringLiteral("Copy as Quotation"),
                                                QStringLiteral("Copy")} && menu.contains(QStringLiteral("Show Marks")),
                  QStringLiteral("§17 a selection's commands: ") + menu.join(u','));
            menu = titles(r, {});
            check(menu.value(0) == QStringLiteral("Add Bookmark") && !menu.contains(QStringLiteral("Highlight")), QStringLiteral("§17 none selected: ") + menu.join(u','));
            run(r, heronAt, QStringLiteral("Copy"));
            check(QGuiApplication::clipboard()->text() == QStringLiteral("heron"), QStringLiteral("§17 Copy copies the passage"));

            // Marks made and drawn over the source's words — inside the emphasis markers too.
            run(r, heronAt, QStringLiteral("Highlight"));
            run(r, heronAt, QStringLiteral("Highlight"));   // the same again: the one already there
            const QVariantMap marsh = r->make(QStringLiteral("quotation"), marshAt);
            check(r->marks().size() == 2, QStringLiteral("§17 a highlight and a quotation; the same highlight twice is one"));
            QStringList drawn;
            for (const auto& x : text->extraSelections()) { drawn.append(x.cursor.selectedText()); }
            drawn.sort();
            check(drawn == QStringList{QStringLiteral("Marsh"), QStringLiteral("heron")}, QStringLiteral("§17 drawn over their words: ") + drawn.join(u','));
            QVariantMap heron;
            for (const QVariant& m : r->marks()) { if (kindOf(m.toMap()) == QStringLiteral("highlight")) { heron = m.toMap(); } }

            // A click on it: its popup. A note written there is kept as it closes; Undo and Redo.
            QTextCursor plain(text->document());
            plain.setPosition(int(source.indexOf(QStringLiteral("heron"))) + 2);
            text->setTextCursor(plain);
            QTest::mouseClick(text->viewport(), Qt::LeftButton, Qt::NoModifier, text->cursorRect(plain).center());
            check(QTest::qWaitFor([&] { return r->popup() != nullptr; }, 5000), QStringLiteral("§17 a click on a marked passage opens its popup"));
            if (r->popup() != nullptr) {
                auto* note = r->popup()->findChild<QPlainTextEdit*>(QStringLiteral("arcadeMarkNote"));
                auto* kind = r->popup()->findChild<QComboBox*>(QStringLiteral("arcadeMarkKind"));
                check(kind != nullptr && kind->currentData().toString() == QStringLiteral("highlight") && note != nullptr,
                      QStringLiteral("§17 the popup shows its kind"));
                note->setPlainText(QStringLiteral("A tall bird"));
                r->popup()->close();
            }
            const QString heronID = heron.value(QStringLiteral("markID")).toString();
            check(r->mark(heronID).value(QStringLiteral("note")).toString() == QStringLiteral("A tall bird") &&
                      ArcadeReader::spoken(r->mark(heronID)) == QStringLiteral("Highlight: heron, with a note"),
                  QStringLiteral("§17 the note is kept, and spoken: ") + ArcadeReader::spoken(r->mark(heronID)));
            r->undoMark();
            check(r->mark(heronID).value(QStringLiteral("note")).toString().isEmpty(), QStringLiteral("§17 Undo takes the note back"));
            r->redoMark();
            check(r->mark(heronID).value(QStringLiteral("note")).toString() == QStringLiteral("A tall bird"), QStringLiteral("§17 Redo writes it again"));

            // The kind changed at once; a citation's label; History; Delete and Undo.
            r->inspect({heronID}, r->mapToGlobal(QPoint(40, 40)));
            if (auto* kind = r->popup() != nullptr ? r->popup()->findChild<QComboBox*>(QStringLiteral("arcadeMarkKind")) : nullptr) {
                kind->setCurrentIndex(kind->findData(QStringLiteral("citation")));
                auto* label = r->popup()->findChild<QLineEdit*>(QStringLiteral("arcadeMarkLabel"));
                check(kindOf(r->mark(heronID)) == QStringLiteral("citation") && label != nullptr && label->isVisibleTo(r->popup()),
                      QStringLiteral("§17 the kind changes at once; a citation offers its label"));
                label->setText(QStringLiteral("Golden, p. 1"));
                auto* history = r->popup()->findChild<QToolButton*>(QStringLiteral("arcadeMarkHistory"));
                history->click();
                auto* entries = r->popup()->findChild<QListWidget*>(QStringLiteral("arcadeMarkHistoryList"));
                check(entries->isVisibleTo(r->popup()) && entries->count() >= 3 && entries->item(0)->text().startsWith(QStringLiteral("Create")),
                      QStringLiteral("§17 History lists its changes: %1, the first %2").arg(entries->count()).arg(entries->item(0)->text()));
                r->popup()->close();
            }
            check(ArcadeReader::markName(r->mark(heronID)) == QStringLiteral("Golden, p. 1"), QStringLiteral("§17 a label names it"));
            r->inspect({heronID}, r->mapToGlobal(QPoint(40, 40)));
            if (auto* del = r->popup() != nullptr ? r->popup()->findChild<QPushButton*>(QStringLiteral("arcadeMarkDelete")) : nullptr) { del->click(); }
            check(r->mark(heronID).isEmpty() && r->marks().size() == 1 && text->extraSelections().size() == 1, QStringLiteral("§17 Delete takes it away, drawing and all"));
            r->undoMark();
            check(r->mark(heronID).value(QStringLiteral("label")).toString() == QStringLiteral("Golden, p. 1"), QStringLiteral("§17 Undo restores it as it was"));

            // The side tabs: one per mark here, spoken.
            QStringList tabs;
            for (QToolButton* b : r->tabs()->findChildren<QToolButton*>()) { tabs.append(b->accessibleName()); }
            tabs.sort();
            check(tabs == QStringList{QStringLiteral("Citation, 7 %: Golden, p. 1, with a note"), QStringLiteral("Quotation, 1 %: Marsh")},
                  QStringLiteral("§17 the side tabs: ") + tabs.join(u'|'));

            // Add Bookmark (Ctrl+D) at the drawn place shown; the Marks list and its filter.
            text->verticalScrollBar()->setValue(0);
            r->addBookmark();
            QVariantMap bookmark;
            for (const QVariant& m : r->marks()) { if (kindOf(m.toMap()) == QStringLiteral("bookmark")) { bookmark = m.toMap(); } }
            check(r->marks().size() == 3 && bookmark.value(QStringLiteral("locator")).toMap() == QVariantMap{{QStringLiteral("offset"), 0}},
                  QStringLiteral("§17 Add Bookmark: the drawn place at the top, offset 0"));
            r->showMarks();
            auto* list = r->marksList() != nullptr ? r->marksList()->findChild<QListWidget*>(QStringLiteral("arcadeMarksList")) : nullptr;
            QStringList rows;
            for (int i = 0; list != nullptr && i < list->count(); ++i) { rows.append(list->item(i)->data(Qt::AccessibleTextRole).toString()); }
            check(rows.size() == 3 && rows.value(0) == QStringLiteral("Quotation: Marsh") && rows.value(1).startsWith(QStringLiteral("Citation: Golden, p. 1")),
                  QStringLiteral("§17 the Marks list: every mark, through the work, spoken: ") + rows.join(u'|'));
            auto* filter = r->marksList()->findChild<QComboBox*>(QStringLiteral("arcadeMarksFilter"));
            filter->setCurrentIndex(filter->findData(QStringLiteral("quotation")));
            check(list->count() == 1 && list->item(0)->text() == QStringLiteral("Marsh"), QStringLiteral("§17 filtered to one kind"));
            // LA15 (SP-291 Q9): Return in the list goes to the mark and opens its popup — the click on a passage, by keyboard.
            list->setCurrentRow(0);
            emit list->itemActivated(list->item(0));
            check(QTest::qWaitFor([&] { return r->popup() != nullptr; }, 5000) && r->popup()->accessibleName().contains(QStringLiteral("Marsh")),
                  QStringLiteral("§17 Return in the Marks list opens the mark's popup: ") + (r->popup() ? r->popup()->accessibleName() : QString()));
            if (r->popup() != nullptr) { r->popup()->close(); }
            check(QTest::qWaitFor([&] { return r->popup() == nullptr || !r->popup()->isVisible(); }, 2000), QStringLiteral("waited in vain (line 1395)"));
            filter->setCurrentIndex(filter->findData(QStringLiteral("annotation")));
            check(!list->isVisibleTo(r->marksList()) && r->marksList()->findChild<QLabel*>(QStringLiteral("arcadeMarksEmpty"))->isVisibleTo(r->marksList()),
                  QStringLiteral("§17 none of a kind: the list says so"));

            // The work's other window shows a mark made in this one.
            ArcadeReader* other = opened(mdID, true);
            check(other != nullptr && other->marks().size() == 3, QStringLiteral("§17 the work's other window opens with its marks"));
            r->remove(marsh);
            check(other != nullptr && other->marks().size() == 2 && r->marks().size() == 2, QStringLiteral("§17 a change in one window shows in the other"));
            r->undoMark();
            if (other != nullptr) { other->close(); }
            r->close();
            QTest::qWait(300);
            ArcadeReader::waitForWrites();
        }

        // ── A PDF: the golden words by dragging, quads as the Mac keeps them.
        const QString pdfID = admitted(QStringLiteral(SCRIVI_READER_FIXTURES "/golden.pdf"));
        r = opened(pdfID, true);
        check(r != nullptr && r->kind() == QStringLiteral("pdf"), QStringLiteral("§17 the golden PDF opens for reference"));
        if (r != nullptr) {
            auto* area = qobject_cast<QAbstractScrollArea*>(r->host()->view());
            const QJsonObject pdf = golden.value(QStringLiteral("pdf")).toObject();
            const double tx = pdf.value(QStringLiteral("quadToleranceX")).toDouble(), ty = pdf.value(QStringLiteral("quadToleranceY")).toDouble();
            QVariantMap heronAt;
            for (const QJsonValue& v : pdf.value(QStringLiteral("words")).toArray()) {
                const QJsonObject w = v.toObject();
                const QJsonArray q = w.value(QStringLiteral("quads")).toArray().first().toArray();
                const double top = 792 - q[1].toDouble() - q[3].toDouble(), mid = top + q[3].toDouble() / 2;
                const QPoint from = r->pagePoint(QPointF(q[0].toDouble() + 1, mid)), to = r->pagePoint(QPointF(q[0].toDouble() + q[2].toDouble() - 1, mid));
                QTest::mousePress(area->viewport(), Qt::LeftButton, Qt::NoModifier, from);
                QTest::mouseMove(area->viewport(), to);
                QTest::mouseRelease(area->viewport(), Qt::LeftButton, Qt::NoModifier, to);
                const QVariantMap t = targetOf(r), loc = t.value(QStringLiteral("locator")).toMap();
                const QVariantList got = loc.value(QStringLiteral("quads")).toList().value(0).toList();
                bool near = got.size() == 4 && loc.value(QStringLiteral("quads")).toList().size() == 1;
                for (int i = 0; near && i < 4; ++i) { near = std::abs(got[i].toDouble() - q[i].toDouble()) <= (i % 2 == 0 ? tx : ty); }
                QStringList shown;
                for (const QVariant& x : got) { shown.append(QString::number(x.toDouble(), 'f', 2)); }
                check(t.value(QStringLiteral("excerpt")).toString() == w.value(QStringLiteral("word")).toString() && near &&
                          loc.value(QStringLiteral("page")).toInt() == w.value(QStringLiteral("page")).toInt(),
                      QStringLiteral("§17 golden PDF “%1”: “%2” [%3]").arg(w.value(QStringLiteral("word")).toString(), t.value(QStringLiteral("excerpt")).toString(), shown.join(u',')));
                if (w.value(QStringLiteral("word")).toString() == QStringLiteral("heron")) { heronAt = t; }
            }
            r->host()->view()->setFocus();
            QTest::keyClick(r->host()->view(), Qt::Key_C, Qt::ControlModifier);
            check(QGuiApplication::clipboard()->text().contains(QStringLiteral("lantern")), QStringLiteral("§17 Ctrl+C copies the PDF's selection"));
            const QVariantMap made = r->make(QStringLiteral("highlight"), heronAt);
            check(!made.isEmpty() && r->marks().size() == 1, QStringLiteral("§17 a highlight on the PDF"));
            const QJsonArray q = pdf.value(QStringLiteral("words")).toArray().first().toObject().value(QStringLiteral("quads")).toArray().first().toArray();
            const QPoint centre = r->pagePoint(QPointF(q[0].toDouble() + q[2].toDouble() / 2, 792 - q[1].toDouble() - q[3].toDouble() / 2));
            QTest::mouseClick(area->viewport(), Qt::LeftButton, Qt::NoModifier, centre);
            check(QTest::qWaitFor([&] { return r->popup() != nullptr; }, 5000), QStringLiteral("§17 a click on the PDF's mark opens its popup"));
            if (r->popup() != nullptr) { r->popup()->close(); }
            r->close();
            QTest::qWait(300);
        }

        // Next Mark across pages.
        const QString pagesPath = scratch + QStringLiteral("/in/marked-pages.pdf");
        {
            QPdfWriter pdf(pagesPath);
            QPainter g(&pdf);
            for (int i = 0; i < 3; ++i) {
                if (i > 0) { pdf.newPage(); }
                g.drawText(QRect(0, pdf.height() / 2, pdf.width(), 400), Qt::AlignCenter, QStringLiteral("Sheet %1").arg(i + 1));
            }
        }
        r = opened(admitted(pagesPath), true);
        if (r != nullptr) {
            r->host()->turn(2);
            check(QTest::qWaitFor([&] { return r->pageLabel() == QStringLiteral("Page 3 of 3"); }, 5000), QStringLiteral("waited in vain (line 1467)"));
            r->addBookmark();
            r->host()->turn(-2);
            check(QTest::qWaitFor([&] { return r->pageLabel() == QStringLiteral("Page 1 of 3"); }, 5000), QStringLiteral("waited in vain (line 1470)"));
            r->stepMark(1);
            check(QTest::qWaitFor([&] { return r->pageLabel() == QStringLiteral("Page 3 of 3"); }, 5000) && r->marks().size() == 1,
                  QStringLiteral("§17 Next Mark goes to the bookmark on page 3: ") + r->pageLabel());
            r->close();
            QTest::qWait(300);
        }

        // ── §18 links (SP-290). The readable reader: the core's drawn text, link syntax and anchors hidden; links underlined
        // and followed, out to the browser (caught here, never opened) and in by scrolling (Q4, Q5).
        QList<QUrl> opened18;
        const auto realOpen = ReaderLinks::openExternal();
        ReaderLinks::openExternal() = [&](const QUrl& url) { opened18.append(url); return true; };
        r = ArcadeReader::show(appSupport, arcade->work(mdID), mdOpened, ArcadeReader::Mode::Reference, {});
        r->resize(760, 500);
        QTest::qWait(400);
        if (r != nullptr) {
            auto* text = r->findChild<QPlainTextEdit*>(QStringLiteral("arcadeReaderText"));
            auto* links = r->findChild<ReaderLinks*>();
            const QString source = text->toPlainText();
            const auto xAt = [&](int at) { QTextCursor c(text->document()); c.setPosition(at); return text->cursorRect(c).left(); };
            const int syntax = int(source.indexOf(QStringLiteral("](https://example.com/map)"))), after = syntax + 26;
            const int anchor = int(source.indexOf(QStringLiteral("<a id=\"cafe\"></a>")));
            check(syntax > 0 && xAt(syntax) == xAt(after) && anchor > 0 && xAt(anchor) == xAt(anchor + 17),
                  QStringLiteral("§18 a link's brackets and target, and an anchor, are drawn with no width (%1 %2)").arg(xAt(syntax)).arg(xAt(after)));
            const int words = int(source.indexOf(QStringLiteral("old map")));
            bool underlined = false;
            const QTextBlock line = text->document()->findBlock(words);
            for (const auto& f : line.layout()->formats()) {
                if (f.start <= words - line.position() && words - line.position() < f.start + f.length && f.format.fontUnderline()) { underlined = true; }
            }
            check(links != nullptr && underlined, QStringLiteral("§18 a link is underlined"));
            const auto clickOn = [&](int at) {
                QTextCursor c(text->document());
                c.setPosition(at);
                QTest::mouseClick(text->viewport(), Qt::LeftButton, Qt::NoModifier, text->cursorRect(c).center() + QPoint(3, 0));
            };
            clickOn(words + 2);
            check(QTest::qWaitFor([&] { return !opened18.isEmpty(); }, 3000) && opened18.value(0) == QUrl(QStringLiteral("https://example.com/map")),
                  QStringLiteral("§18 a click on an outside link opens it in the browser"));
            QTextCursor from(text->document());
            from.setPosition(words);
            const QPoint dragFrom = text->cursorRect(from).center();
            QTest::mousePress(text->viewport(), Qt::LeftButton, Qt::NoModifier, dragFrom);
            QTest::mouseMove(text->viewport(), dragFrom + QPoint(40, 0));
            QTest::mouseRelease(text->viewport(), Qt::LeftButton, Qt::NoModifier, dragFrom + QPoint(40, 0));
            QTest::qWait(100);
            check(opened18.size() == 1, QStringLiteral("§18 a drag over a link selects; it is not followed"));
            {   // LA15 (SP-291 Q9): Return at the caret follows the link there
                QTextCursor caret(text->document());
                caret.setPosition(words + 2);
                text->setTextCursor(caret);
                text->setFocus();
                QTest::keyClick(text, Qt::Key_Return);
                check(QTest::qWaitFor([&] { return opened18.size() == 2; }, 3000), QStringLiteral("§18 Return on a link follows it"));
            }
            text->verticalScrollBar()->setValue(0);
            clickOn(int(source.indexOf(QStringLiteral("the notes"))) + 2);
            const int list = int(source.indexOf(QStringLiteral("- a list item")));
            check(QTest::qWaitFor([&] { return text->textCursor().position() == list; }, 3000),
                  QStringLiteral("§18 an inside link goes to its anchor (%1, the anchor's next drawn unit %2)").arg(text->textCursor().position()).arg(list));
            check(links != nullptr && !links->follow(-1), QStringLiteral("§18 no link: nothing followed"));
            r->close();
            QTest::qWait(300);
        }

        // A PDF's links (Q6): on Qt 6.6 and later a click follows; on Qt 6.4 they are not offered.
        const QString linkedPath = scratch + QStringLiteral("/in/linked.pdf");
        {
            QPdfWriter pdf(linkedPath);
            pdf.setPageSize(QPageSize(QPageSize::Letter));
            pdf.setResolution(72);
            QTextDocument d;
            d.setPageSize(QSizeF(612, 792));
            d.setHtml(QStringLiteral("<p style='font-size:40pt'>See <a href='https://example.com/pdf'>this link</a> now.</p>"));
            d.print(&pdf);
        }
        r = opened(admitted(linkedPath), true);
        if (r != nullptr) {
            auto* area = qobject_cast<QAbstractScrollArea*>(r->host()->view());
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
            QPdfDocument probe;
            probe.load(linkedPath);
            QPdfLinkModel model;
            model.setDocument(&probe);
            model.setPage(0);
            QRectF at;
            for (int i = 0; i < model.rowCount({}); ++i) {
                const auto l = model.data(model.index(i), int(QPdfLinkModel::Role::Link)).value<QPdfLink>();
                if (l.url() == QUrl(QStringLiteral("https://example.com/pdf")) && !l.rectangles().isEmpty()) { at = l.rectangles().first(); }
            }
            check(!at.isNull(), QStringLiteral("§18 the test PDF carries its link"));
            QTest::mouseClick(area->viewport(), Qt::LeftButton, Qt::NoModifier, r->pagePoint(at.center()));
            check(QTest::qWaitFor([&] { return opened18.size() == 3; }, 3000) && opened18.value(2) == QUrl(QStringLiteral("https://example.com/pdf")),
                  QStringLiteral("§18 a click on a PDF's link opens it (Qt 6.6+)"));
#else
            Q_UNUSED(area);
            std::printf("  §18 PDF links: not offered on Qt %s (Q6), skipped\n", qVersion());
#endif
            r->close();
            QTest::qWait(300);
        }
        ReaderLinks::openExternal() = realOpen;
        ArcadeReader::waitForWrites();

        // §18 a mark linked into a project (SP-290 Q7–Q9): Link to… (a scene cannot cite; the same link twice is refused),
        // the picker, Copy as Quotation, the passage in the cited object's Sources with its note, Open in Reader, Unlink.
        const QString linksPath = scratch + QStringLiteral("/links.inkwyn");
        const QString linksID = bridge.createProject(linksPath, appSupport, QStringLiteral("Links"), QStringLiteral("links"))
                                    .value(QStringLiteral("projectID")).toString();
        const QString sceneID = bridge.openProject(linksPath, appSupport).value(QStringLiteral("scenes")).toList().value(0).toMap()
                                    .value(QStringLiteral("sceneID")).toString();
        const QString annalsID = bridge.createObject(linksPath, QStringLiteral("source"), QStringLiteral("Annals"), QString(), QString())
                                     .value(QStringLiteral("objectID")).toString();
        const QString quoteID = bridge.arcadeMarkApply(appSupport, {{"op", "create"}, {"collectedID", mdID}, {"kind", "quotation"},
            {"locator", QVariantMap{{"offset", 2}, {"length", 5}}}, {"fraction", 0.1}, {"excerpt", QStringLiteral("Marsh")}})
                                    .value(QStringLiteral("mark")).toMap().value(QStringLiteral("markID")).toString();
        check(!linksID.isEmpty() && !sceneID.isEmpty() && !annalsID.isEmpty() && !quoteID.isEmpty(),
              QStringLiteral("§18 fixture: a project with a scene and a source, and a quotation"));
        const auto realProjects = ArcadeReader::keepProjects();
        ArcadeReader::keepProjects() = [&] { return QList<ArcadeReader::LinkProject>{{linksID, QStringLiteral("Links"), linksPath}}; };
        ArcadeReader* lr = ArcadeReader::show(appSupport, arcade->work(mdID), mdOpened, ArcadeReader::Mode::Reference, {});
        QTest::qWait(300);
        check(lr->link(quoteID, linksPath, annalsID, QStringLiteral("cites")).isEmpty(), QStringLiteral("§18 Link to… a source"));
        check(lr->link(quoteID, linksPath, annalsID, QStringLiteral("cites")) == QStringLiteral("Already linked so."),
              QStringLiteral("§18 the same link twice is refused"));
        const QVariantList linked = lr->links(quoteID);
        check(linked.size() == 1 && linked.value(0).toMap().value(QStringLiteral("otherDisplayName")).toString() == QStringLiteral("Annals"),
              QStringLiteral("§18 the mark's links name the source"));

        lr->linkTo(quoteID);
        auto* targets = lr->linkPicker() != nullptr ? lr->linkPicker()->findChild<QListWidget*>(QStringLiteral("arcadeLinkTargets")) : nullptr;
        check(targets != nullptr && QTest::qWaitFor([&] { return !targets->findItems(QStringLiteral("Annals"), Qt::MatchContains).isEmpty(); }, 5000),
              QStringLiteral("§18 the picker lists the Keep's project's source"));
        if (targets != nullptr) {   // a scene with "cites": warned, and not committed
            auto* relation = lr->linkPicker()->findChild<QComboBox*>(QStringLiteral("arcadeLinkRelation"));
            auto* commit = lr->linkPicker()->findChild<QPushButton*>(QStringLiteral("arcadeLinkCommit"));
            for (int i = 0; i < targets->count(); ++i) {
                if (targets->item(i)->data(Qt::UserRole).toString() == sceneID) { targets->setCurrentRow(i); }
            }
            relation->setCurrentIndex(relation->findData(QStringLiteral("cites")));
            check(targets->currentItem() != nullptr && targets->currentItem()->data(Qt::UserRole).toString() == sceneID && commit != nullptr &&
                      !commit->isEnabled() && lr->linkPicker()->findChild<QLabel*>(QStringLiteral("arcadeLinkWarning"))->isVisibleTo(lr->linkPicker()),
                  QStringLiteral("§18 the picker: a scene cannot cite"));
        }
        if (lr->linkPicker() != nullptr) { lr->linkPicker()->close(); }

        lr->copyQuotation(quoteID);
        const QMimeData* copied = QGuiApplication::clipboard()->mimeData();
        check(copied != nullptr && copied->text().contains(QStringLiteral("Marsh")) && copied->hasFormat(QStringLiteral("text/markdown")),
              QStringLiteral("§18 Copy as Quotation: text and Markdown"));

        {   // The project's side: the Annals' Sources lists the passage; Edit Note…; Open in Reader.
            ScriviBridge pb;
            pb.bootstrap(QStringLiteral("Arcade Tester"), appSupport);
            pb.openProject(linksPath, appSupport);
            ObjectDetailDialog detail(&pb, linksPath, linksID, {QStringLiteral("source"), annalsID, QString(), QStringLiteral("Annals"), false});
            detail.setAppSupportRoot(appSupport);
            detail.show();
            auto* sources = detail.findChild<QListWidget*>(QStringLiteral("detailSources"));
            check(sources != nullptr && QTest::qWaitFor([&] { return sources->count() == 1; }, 5000) &&
                      sources->item(0)->text().startsWith(QStringLiteral("❝ ")),
                  QStringLiteral("§18 the cited passage is in the object's Sources"));
            if (sources != nullptr && sources->count() == 1) {
                detail.editNote(sources->item(0)->data(Qt::UserRole).toString(),
                                [](const QString&, const QString&) { return std::optional<QString>(QStringLiteral(" p. 12 ")); });
                check(QTest::qWaitFor([&] { return sources->count() == 1 && sources->item(0)->text().endsWith(QStringLiteral("\np. 12")); }, 5000),
                      QStringLiteral("§18 Edit Note… keeps the note, shown under the citation"));
            }
            ArcadeReader* opened = nullptr;
            bool answered = false;
            ArcadeReader::openMark(appSupport, quoteID, &detail, [&](ArcadeReader* w) { opened = w; answered = true; });
            check(QTest::qWaitFor([&] { return answered; }, 5000) && opened != nullptr && opened->kind() == QStringLiteral("readable"),
                  QStringLiteral("§18 Open in Reader opens the passage's work"));
            if (opened != nullptr) { opened->close(); }
        }

        check(lr->unlink(lr->links(quoteID).value(0).toMap()) && lr->links(quoteID).isEmpty(), QStringLiteral("§18 Unlink"));
        ArcadeReader::keepProjects() = realProjects;
        lr->close();
        QTest::qWait(300);
        ArcadeReader::waitForWrites();
    }

    // ── §19 the sky painted, and its render study (SP-291, T-0887) ────────────────────────────────────────────────────────
    {
        const QVariantMap newYork{{"latitude", 40.7128}, {"longitude", -74.006}};
        const QVariantMap scene{{"illumination", 1.0}, {"shadow", 1.0}};
        const auto skyAt = [&](const QString& instant, const QVariantMap& ref, bool constellations = false) {
            return bridge.arcadeSky({{"instant", instant}, {"reference", ref}, {"stars", true}, {"constellations", constellations},
                                     {"scene", scene}});
        };
        // The study's tile, as the Mac's `linuxSkyStudy` draws it (ScriviInteropTests): the sky, three lit arches, their covers.
        const auto tile = [&](QPainter& g, const QVariantMap& sky, bool constellations, QSizeF size) {
            const ArcadeSky::Light light = ArcadeSky::Light::from(sky);
            ArcadeSky::draw(g, sky, light, ArcadeSky::prominence(QStringLiteral("normal")), constellations, std::nullopt, size);
            const QColor covers[] = {QColor::fromRgbF(0.62f, 0.18f, 0.16f), QColor::fromRgbF(0.16f, 0.24f, 0.46f),
                                     QColor::fromRgbF(0.80f, 0.62f, 0.24f)};
            for (int i = 0; i < 3; ++i) {
                const QRectF r(40 + 120 * i, 132, 100, 130);
                const QPainterPath arch = ArcadeSky::archPath(r, 10, 40);
                ArcadeSky::drawStone(g, arch, light, ArcadeSky::silhouette(arch, g.device()->devicePixelRatioF()));
                const QColor c = covers[i];
                g.fillRect(QRectF(r.left() + 16, r.top() + 28, r.width() - 32, 70),
                           QColor::fromRgbF(c.redF() * light.cover.redF(), c.greenF() * light.cover.greenF(), c.blueF() * light.cover.blueF()));
            }
        };

        const QVariantMap noon = skyAt(QStringLiteral("2026-06-21T17:00:00Z"), newYork);
        const QVariantMap midnight = skyAt(QStringLiteral("2026-12-24T05:00:00Z"), newYork);
        check(noon.value(QStringLiteral("scene")).toMap().contains(QStringLiteral("lighting")) &&
                  noon.value(QStringLiteral("bodies")).toList().value(0).toMap().contains(QStringLiteral("x")),
              QStringLiteral("§19 the core's scene: the light and the places"));
        QImage day(420, 270, QImage::Format_ARGB32_Premultiplied), night(420, 270, QImage::Format_ARGB32_Premultiplied);
        for (auto& [img, sky] : {std::pair<QImage*, const QVariantMap*>{&day, &noon}, {&night, &midnight}}) {
            img->fill(Qt::transparent);
            QPainter g(img);
            g.setRenderHint(QPainter::Antialiasing);
            tile(g, *sky, false, QSizeF(420, 270));
        }
        check(day.pixelColor(210, 10).blueF() > 0.6 && night.pixelColor(210, 10).lightnessF() < 0.2,
              QStringLiteral("§19 the sky drawn: a blue noon, a dark midnight (%1, %2)")
                  .arg(day.pixelColor(210, 10).name(), night.pixelColor(210, 10).name()));
        check(ArcadeSky::Light::from(noon).stoneLit != ArcadeSky::Light::from(midnight).stoneLit &&
                  ArcadeSky::Light::from(midnight).skyDark,
              QStringLiteral("§19 the stone lit by the sky; the Weave dark under a night sky"));

        // Q3: the render study, laid out as the Mac's half (four rows of three, 2×), light and dark around the same skies.
        const QString renders = qEnvironmentVariable("ARCADE_RENDER_DIR");
        if (!renders.isEmpty()) {
            const QVariantMap longyearbyen{{"latitude", 78.2232}, {"longitude", 15.6267}};
            const QList<std::tuple<QString, QString, QVariantMap, bool>> hours{
                {"pre-dawn", "2026-03-20T10:00:00Z", newYork, false}, {"civil dawn", "2026-03-20T10:45:00Z", newYork, false},
                {"morning", "2026-03-20T13:30:00Z", newYork, false}, {"noon", "2026-06-21T17:00:00Z", newYork, false},
                {"evening", "2026-06-21T23:00:00Z", newYork, false}, {"dusk", "2026-06-22T01:10:00Z", newYork, false},
                {"night, full Moon up", "2026-12-24T05:00:00Z", newYork, false}, {"night, Moon down", "2026-05-16T04:00:00Z", newYork, false},
                {"daytime crescent", "2026-05-20T21:30:00Z", newYork, false}, {"polar noon, December", "2026-12-21T11:00:00Z", longyearbyen, false},
                {"night, constellations", "2026-05-16T04:00:00Z", newYork, true}};
            QList<QPair<QString, QVariantMap>> skies;
            for (const auto& [name, instant, ref, lines] : hours) {
                const QVariantMap s = skyAt(instant, ref, lines);
                skies.append({name + QStringLiteral(" — ") + s.value(QStringLiteral("twilight")).toString(), s});
            }
            // D-01: the hand-made sky of two suns and three moons (the Mac's `ArcadeSkyStudy.multiBodyJSON`), placed in the view.
            const auto body = [](const char* id, const char* kind, double alt, double az, double d, double k, double limb) {
                return QVariantMap{{"id", id}, {"kind", kind}, {"altitude", alt}, {"azimuth", az}, {"angularDiameter", d},
                                   {"illuminatedFraction", k}, {"brightLimbAngle", limb}, {"x", std::remainder(az - 180, 360.0) / 240},
                                   {"y", alt / 90}};
            };
            skies.append({QStringLiteral("two suns, three moons (D-01)"),
                          QVariantMap{{"twilight", "day"},
                                      {"bodies", QVariantList{body("sun-a", "sun", 38, 150, 0.53, 1, 0), body("sun-b", "sun", 12, 232, 0.3, 1, 0),
                                                              body("moon-a", "moon", 52, 200, 0.9, 0.62, 250),
                                                              body("moon-b", "moon", 25, 110, 0.5, 0.18, 110),
                                                              body("moon-c", "moon", 8, 265, 0.3, 0.95, 300)}}}});
            QFont font = app.font();
            font.setPixelSize(11);
            const int labelH = QFontMetrics(font).height(), pad = 16, gap = 10, cw = 420, ch = 270;
            for (const bool dark : {false, true}) {
                const QSize logical(pad * 2 + 3 * cw + 2 * gap, pad * 2 + 4 * (labelH + 3 + ch) + 3 * gap);
                QImage img(logical * 2, QImage::Format_ARGB32_Premultiplied);
                img.setDevicePixelRatio(2);
                img.fill(dark ? QColor::fromRgbF(0.1f, 0.1f, 0.1f) : QColor(Qt::white));
                QPainter g(&img);
                g.setRenderHint(QPainter::Antialiasing);
                g.setFont(font);
                for (int i = 0; i < skies.size(); ++i) {
                    const QPoint at(pad + (i % 3) * (cw + gap), pad + (i / 3) * (labelH + 3 + ch + gap));
                    g.setPen(dark ? Qt::white : Qt::black);
                    g.drawText(QRect(at, QSize(cw, labelH)), Qt::AlignLeft | Qt::AlignVCenter, skies[i].first);
                    g.save();
                    g.translate(at + QPoint(0, labelH + 3));
                    g.setClipRect(QRect(0, 0, cw, ch));
                    tile(g, skies[i].second, i == 10, QSizeF(cw, ch));
                    g.restore();
                }
                g.end();
                img.save(renders + QStringLiteral("/linux-sky-hours-%1.png").arg(dark ? QStringLiteral("dark") : QStringLiteral("light")));
            }
        }
    }

    // ── §20 the sky as the Arcade's Ground (SP-291, T-0888) ──────────────────────────────────────────────────────────────
    {
        HallGround* ground = arcade->ground();
        const auto key = [](const char* k) { return QString::fromLatin1(k); };
        check(ground->sky().contains(QStringLiteral("scene")) && ground->light() == ArcadeSky::Light::from(ground->sky()),
              QStringLiteral("§20 the Arcade shows a sky, and its stone takes the sky's light"));
        {   // I-0421: the destination's name takes the sky's palette, so it can be read on a night sky. Opposite sides of the
            // Earth at this instant: one is night unless both are at dusk or dawn.
            auto* name = w.findChild<QToolButton*>();
            for (const char* place : {"{\"latitude\":0,\"longitude\":0}", "{\"latitude\":0,\"longitude\":180}"}) {
                w.keep()->setPreference(QString::fromLatin1(KeepSettings::kArcadeSkyReference), QString::fromLatin1(place));
                const QColor want = ground->light().skyDark ? QColor(Qt::white) : QColor(Qt::black);
                check(name != nullptr && name->palette().color(QPalette::ButtonText) == want && name->palette().color(QPalette::WindowText) == want,
                      QStringLiteral("§20 the Arcade's name over the sky at %1 is %2, as the sky is %3")
                          .arg(QString::fromLatin1(place), want.name(), ground->light().skyDark ? "dark" : "light"));
            }
            w.keep()->setPreference(QString::fromLatin1(KeepSettings::kArcadeSkyReference), {});
        }
        w.keep()->setPreference(key(KeepSettings::kArcadeSkyConstellations), true);
        check(!ground->sky().value(QStringLiteral("constellations")).toList().isEmpty(),
              QStringLiteral("§20 Show Constellations asks for the sky again, with its lines"));
        w.keep()->setPreference(key(KeepSettings::kArcadeSkyConstellations), {});
        w.keep()->setPreference(key(KeepSettings::kArcadeSkyShadow), QStringLiteral("off"));
        w.keep()->setPreference(key(KeepSettings::kArcadeSkyIllumination), QStringLiteral("off"));
        check(ground->light().shadowOpacity == 0 && ground->light().cover == QColor(Qt::white),
              QStringLiteral("§20 Shadow and Illumination Off: no shadow, the covers untinted"));
        w.keep()->setPreference(key(KeepSettings::kArcadeSkyShadow), {});
        w.keep()->setPreference(key(KeepSettings::kArcadeSkyIllumination), {});
        w.keep()->setPreference(key(KeepSettings::kArcadeSkyReference), QStringLiteral("{\"latitude\":95,\"longitude\":0}"));
        check(ground->sky().contains(QStringLiteral("scene")), QStringLiteral("§20 a place the core refuses leaves the sky shown"));
        w.keep()->setPreference(key(KeepSettings::kArcadeSkyReference), {});

        // The Awakening (SP-291 Q5): a launch's first showing rises from midnight to now in 2 s; a key ends it, then now's sky.
        HallGround::forgetArrival();
        struct GroundView : QWidget {   // paints its Ground, as the Arcade does
            HallGround* ground = nullptr;
            void paintEvent(QPaintEvent*) override { QPainter g(this); if (ground != nullptr) { ground->paint(g); } }
        };
        GroundView viewport;   // a window of its own, first shown: the Ground looks again once it is painted
        viewport.resize(640, 400);
        HallGround fresh(&viewport, HallGround::kArcadeKeys);
        fresh.setKeep(w.keep());
        viewport.ground = &fresh;
        viewport.show();
        check(QTest::qWaitFor([&] { return fresh.rising(); }, 3000), QStringLiteral("§20 the first showing rises"));
        QTest::qWait(300);
        const QVariantMap partway = fresh.sky();
        QTest::keyClick(&viewport, Qt::Key_Shift);
        check(QTest::qWaitFor([&] { return !fresh.rising(); }, 1000) && fresh.sky() != partway,
              QStringLiteral("§20 a key ends the rise, on now's sky"));
        check(fresh.light() == ArcadeSky::Light::from(fresh.sky()), QStringLiteral("§20 the stone takes the light when the rise ends"));
        viewport.hide();
        HallGround twice(&viewport, HallGround::kArcadeKeys);
        twice.setKeep(w.keep());
        viewport.ground = &twice;
        viewport.show();
        QTest::qWait(200);
        check(!twice.rising() && twice.sky().contains(QStringLiteral("scene")), QStringLiteral("§20 once per launch: the next showing does not rise"));
    }

    if (failures == 0) { std::printf("arcade-ok\n"); }
    return failures == 0 ? 0 : 1;
}
