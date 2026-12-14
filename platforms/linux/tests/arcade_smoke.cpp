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
//
//   argv[1] = scratch dir. $XDG_DATA_HOME drives appSupportRoot; offscreen (set by the script).

#include "AppEnvironment.hpp"
#include "AppSupport.hpp"
#include "ArcadeAdd.hpp"
#include "ArcadeInfo.hpp"
#include "ArcadeSurface.hpp"
#include "HallGround.hpp"
#include "LandingWindow.hpp"
#include "ScriviBridge.hpp"

#include <QAccessible>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QLineEdit>
#include <QMenu>
#include <QPageSize>
#include <QPainter>
#include <QPdfWriter>
#include <QPushButton>
#include <QStackedWidget>
#include <QTest>
#include <QTimer>
#include <QToolButton>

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

    if (failures == 0) { std::printf("arcade-ok\n"); }
    return failures == 0 ? 0 : 1;
}
