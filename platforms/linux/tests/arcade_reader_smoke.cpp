// arcade_reader_smoke — EP-069 S5 (SP-288, T-0875): the EPUB Reader on Qt WebEngine, offscreen (Q9).
//
//   §1 a reflowable book: it opens at its first page, paginated; the book's own <script> never ran and the Reader's did;
//      nothing reached the network (a local server the book points at hears nothing)
//   §2 pages: turning on, into the next chapter and back; the place {href, progression} and the whole-book fraction
//   §3 Reading writes the place, closing writes it; reopened, it starts there; Reference never writes
//   §4 Find… across chapters: the match selected and shown; text size re-paginates and keeps the chapter; wider than tall,
//      two columns: fewer pages
//   §5 a fixed layout: one page, no text size
//   §6 (SP-289, T-0878/T-0879) marks in an EPUB: the golden words' range CFIs are the Mac's; a highlight drawn (CSS highlights,
//      or the script's boxes where the engine has none — Qt 6.4's), hit by a click into its popup; a bookmark at the first
//      visible CFI; a mark in another chapter gone to; Undo
//
//   argv[1] = scratch dir. $XDG_DATA_HOME drives appSupportRoot; offscreen (set by the script).

#include "AppSupport.hpp"
#include "ArcadeEpub.hpp"
#include "ArcadeReader.hpp"
#include "ScriviBridge.hpp"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QFrame>
#include <QJsonObject>
#include <QLabel>
#include <QPushButton>
#include <QTcpServer>
#include <QTest>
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

void write(const QString& path, const QByteArray& text)
{
    QDir().mkpath(QFileInfo(path).path());
    QFile f(path);
    check(f.open(QIODevice::WriteOnly), QStringLiteral("could not open a file (line 54)"));
    f.write(text);
}

// A zip of stored entries (arcade_smoke's): an EPUB by hand, no library.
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

QByteArray chapter(const QByteArray& head, const QByteArray& body)
{
    return "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n<html xmlns=\"http://www.w3.org/1999/xhtml\"><head><title>c</title>"
           + head + "</head><body>" + body + "</body></html>";
}

QByteArray epub(const QByteArray& title, bool fixed, const QList<QPair<QByteArray, QByteArray>>& chapters)
{
    QByteArray manifest, spine;
    for (int i = 0; i < chapters.size(); ++i) {
        manifest += "<item id=\"c" + QByteArray::number(i) + "\" href=\"" + chapters.at(i).first + "\" media-type=\"application/xhtml+xml\"/>";
        spine += "<itemref idref=\"c" + QByteArray::number(i) + "\"/>";
    }
    const QByteArray opf = "<?xml version=\"1.0\"?><package xmlns=\"http://www.idpf.org/2007/opf\" version=\"3.0\" unique-identifier=\"id\">"
        "<metadata xmlns:dc=\"http://purl.org/dc/elements/1.1/\"><dc:title>" + title + "</dc:title><dc:identifier id=\"id\">urn:x:"
        + title + "</dc:identifier><dc:language>en</dc:language>"
        + (fixed ? QByteArray("<meta property=\"rendition:layout\">pre-paginated</meta>") : QByteArray()) + "</metadata>"
        "<manifest>" + manifest + "</manifest><spine>" + spine + "</spine></package>";
    QList<QPair<QByteArray, QByteArray>> entries{
        {"mimetype", "application/epub+zip"},
        {"META-INF/container.xml", "<?xml version=\"1.0\"?><container version=\"1.0\" xmlns=\"urn:oasis:names:tc:opendocument:xmlns:container\">"
                                   "<rootfiles><rootfile full-path=\"OEBPS/content.opf\" media-type=\"application/oebps-package+xml\"/></rootfiles></container>"},
        {"OEBPS/content.opf", opf}};
    for (const auto& c : chapters) { entries.append({"OEBPS/" + c.first, c.second}); }
    return storedZip(entries);
}

QByteArray paragraphs(int n, const QByteArray& word)
{
    QByteArray out;
    for (int i = 0; i < n; ++i) {
        out += "<p>" + word + " " + QByteArray::number(i) + ": the reeds bent over the water and the light moved slowly along the bank, "
               "where the old boat lay with its painter trailing in the current.</p>";
    }
    return out;
}

QVariant evaluate(ArcadeEpubHost* h, const QString& code)
{
    QVariant out;
    bool done = false;
    h->evaluate(code, [&](const QVariant& v) { out = v; done = true; });
    check(QTest::qWaitFor([&] { return done; }, 10000), QStringLiteral("waited in vain (line 130)"));
    return out;
}

} // namespace

int main(int argc, char** argv)
{
    QCoreApplication::setAttribute(Qt::AA_ShareOpenGLContexts);
    QApplication app(argc, argv);
    QApplication::setOrganizationName(QStringLiteral("CaposoftArcadeReaderSmoke"));
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    if (argc < 2) {
        std::fprintf(stderr, "usage: arcade_reader_smoke <scratchDir>\n");
        return 2;
    }
    const QString scratch = QString::fromUtf8(argv[1]);
    QDir().mkpath(scratch);
    const QString appSupport = scrivi::linux_app::appSupportRoot();
    QDir().mkpath(appSupport);
    ScriviBridge bridge;
    bridge.bootstrap(QStringLiteral("Reader Tester"), appSupport);

    // The book points at a server of ours: Q4 says it must never hear from it.
    QTcpServer server;
    server.listen(QHostAddress::LocalHost);
    int connections = 0;
    QObject::connect(&server, &QTcpServer::newConnection, [&] { ++connections; });
    const QByteArray remote = "http://127.0.0.1:" + QByteArray::number(server.serverPort());

    const QString bookPath = scratch + QStringLiteral("/in/marsh.epub");
    write(bookPath, epub("Marsh Notes", false, {
        {"ch1.xhtml", chapter("<style>p{font-size:18px}</style><script>document.documentElement.setAttribute('data-book','ran');</script>",
                              "<h1>One</h1><img src=\"" + remote + "/x.png\" alt=\"r\"/><link rel=\"stylesheet\" href=\"" + remote
                                  + "/s.css\"/><p><a id=\"toc\" href=\"ch2.xhtml#far\">to the heron</a></p>" + paragraphs(60, "first"))},
        {"ch2.xhtml", chapter("", "<h1>Two</h1>" + paragraphs(30, "second") + "<p id=\"far\">heronsong at last</p>" + paragraphs(10, "after"))}}));
    const QString fixedPath = scratch + QStringLiteral("/in/plates.epub");
    write(fixedPath, epub("Plates", true, {
        {"p1.xhtml", chapter("<meta name=\"viewport\" content=\"width=600, height=800\"/>", "<h1>Plate</h1>")}}));

    const QString bookID = bridge.arcadeAdmit(appSupport, bookPath, {}).value(QStringLiteral("work")).toMap().value(QStringLiteral("collectedID")).toString();
    const QString fixedID = bridge.arcadeAdmit(appSupport, fixedPath, {}).value(QStringLiteral("work")).toMap().value(QStringLiteral("collectedID")).toString();
    check(!bookID.isEmpty() && !fixedID.isEmpty(), QStringLiteral("the two books are added"));

    int saves = 0;
    const auto open = [&](const QString& id, ArcadeReader::Mode mode) -> ArcadeReader* {
        const QVariantMap opened = bridge.arcadeOpen(appSupport, id);
        if (opened.value(QStringLiteral("kind")).toString() != QLatin1String("epub")) { return nullptr; }
        auto* r = ArcadeReader::show(appSupport, bridge.arcadeGet(appSupport, id).value(QStringLiteral("work")).toMap(), opened, mode,
                                     [&] { ++saves; });
        r->resize(700, 900);
        return r;
    };
    const auto settled = [](ArcadeEpubHost* h) { return QTest::qWaitFor([h] { return !h->busy() && h->pages() >= 1; }, 20000) && !h->busy(); };
    const auto reading = [&](const QString& id) {
        return bridge.arcadeGet(appSupport, id).value(QStringLiteral("work")).toMap().value(QStringLiteral("reading")).toMap();
    };

    // ── §1 a reflowable book ────────────────────────────────────────────────────────────────────────────────────────────
    ArcadeReader* r = open(bookID, ArcadeReader::Mode::Reading);
    auto* h = r != nullptr ? qobject_cast<ArcadeEpubHost*>(r->host()) : nullptr;
    check(h != nullptr, QStringLiteral("§1 an EPUB opens in the EPUB host"));
    if (h == nullptr) { return 1; }
    check(settled(h) && h->chapter() == 0 && h->page() == 0, QStringLiteral("§1 it opens at the first page"));
    QTest::qWait(300);
    check(h->pages() > 2, QStringLiteral("§1 the chapter is paginated: %1 pages").arg(h->pages()));
    check(evaluate(h, QStringLiteral("typeof window.inkwyn")).toString() == QStringLiteral("object"), QStringLiteral("§1 the Reader's script runs"));
    check(evaluate(h, QStringLiteral("document.documentElement.getAttribute('data-book')")).toString().isEmpty(),
          QStringLiteral("§1 the book's own script never ran"));
    QTest::qWait(1000);
    check(connections == 0, QStringLiteral("§1 nothing reached the network: %1 connections").arg(connections));
    check(r->windowTitle() == QStringLiteral("Marsh Notes — Reading"), QStringLiteral("§1 the window is titled for the work and its mode: ") + r->windowTitle());
    // §1 a link inside the book, clicked (SP-290 live pass: following one crashed the app): into the next chapter, at its target.
    evaluate(h, QStringLiteral("document.getElementById('toc').click()"));
    check(QTest::qWaitFor([&] { return h->chapter() == 1 && !h->busy(); }, 10000) && h->page() > 0,
          QStringLiteral("§1 a clicked link goes to its chapter and target: chapter %1, page %2").arg(h->chapter()).arg(h->page()));
    h->follow(r->place().value(QStringLiteral("href")).toString().replace(QStringLiteral("ch2"), QStringLiteral("ch1")), {});
    check(QTest::qWaitFor([&] { return h->chapter() == 0 && h->page() == 0 && !h->busy(); }, 10000), QStringLiteral("waited in vain (line 207)"));

    // ── §2 pages ────────────────────────────────────────────────────────────────────────────────────────────────────────
    const int first = h->pages();
    h->turn(1);
    check(QTest::qWaitFor([&] { return h->page() == 1 && r->place().value(QStringLiteral("progression")).toDouble() > 0; }, 5000),
          QStringLiteral("§2 a page on"));
    check(r->place().value(QStringLiteral("href")).toString().endsWith(QStringLiteral("ch1.xhtml")) &&
              std::abs(r->place().value(QStringLiteral("progression")).toDouble() - 1.0 / first) < 1e-6,
          QStringLiteral("§2 the place is {href, progression}: %1 %2 of %3").arg(r->place().value(QStringLiteral("href")).toString()).arg(r->place().value(QStringLiteral("progression")).toDouble()).arg(first));
    // The last turn crosses into the next chapter (its page 0), which the check below covers.
    for (int i = 1; i < first; ++i) {
        h->turn(1);
        check(QTest::qWaitFor([&] { return !h->busy() && (i + 1 < first ? h->page() == i + 1 : h->chapter() == 1); }, 3000),
              QStringLiteral("§2 page %1 of %2").arg(i + 1).arg(first));
    }
    check(QTest::qWaitFor([&] { return h->chapter() == 1 && !h->busy(); }, 10000) && h->page() == 0 && h->pages() > 1,
          QStringLiteral("§2 past the chapter's last page: the next chapter's first, paginated (%1 pages)").arg(h->pages()));
    h->turn(-1);
    check(QTest::qWaitFor([&] { return h->chapter() == 0 && !h->busy(); }, 10000) && h->page() == h->pages() - 1,
          QStringLiteral("§2 back: the chapter before, at its last page"));
    h->turn(1);
    check(QTest::qWaitFor([&] { return h->chapter() == 1 && !h->busy(); }, 10000), QStringLiteral("waited in vain (line 224)"));
    check(r->fraction() > 0.5 && r->fraction() < 1, QStringLiteral("§2 the fraction weighs each chapter by its size: %1").arg(r->fraction()));

    // ── §3 the place written ────────────────────────────────────────────────────────────────────────────────────────────
    r->close();
    ArcadeReader::waitForWrites();
    QVariantMap kept = reading(bookID);
    check(kept.value(QStringLiteral("status")).toString() == QStringLiteral("reading") &&
              kept.value(QStringLiteral("position")).toMap().value(QStringLiteral("href")).toString().endsWith(QStringLiteral("ch2.xhtml")),
          QStringLiteral("§3 closing writes the place: the second chapter (status %1, %2)")
              .arg(kept.value(QStringLiteral("status")).toString(), kept.value(QStringLiteral("position")).toMap().value(QStringLiteral("href")).toString()));
    r = open(bookID, ArcadeReader::Mode::Reading);
    h = qobject_cast<ArcadeEpubHost*>(r->host());
    check(settled(h) && h->chapter() == 1 && h->page() == 0, QStringLiteral("§3 reopened, it starts where it was left"));
    r->close();
    ArcadeReader::waitForWrites();
    const int savesBefore = saves;
    r = open(bookID, ArcadeReader::Mode::Reference);
    h = qobject_cast<ArcadeEpubHost*>(r->host());
    settled(h);
    h->turn(-1);
    check(QTest::qWaitFor([&] { return h->chapter() == 0 && !h->busy(); }, 10000), QStringLiteral("waited in vain (line 245)"));
    QTest::qWait(900);
    r->close();
    ArcadeReader::waitForWrites();
    check(saves == savesBefore && reading(bookID).value(QStringLiteral("position")).toMap().value(QStringLiteral("href")).toString().endsWith(QStringLiteral("ch2.xhtml")),
          QStringLiteral("§3 Reference never writes"));

    // §3 two turns faster than the page answers: onto the chapter's last page, then past it. SP-288 CI (Qt 6.4): the first
    // turn's late answer, landing after the second had begun the next chapter, reported the book's LAST page and saved it read.
    bridge.arcadeSetReading(appSupport, bookID, {{QStringLiteral("status"), QStringLiteral("reading")}});
    r = open(bookID, ArcadeReader::Mode::Reading);
    h = qobject_cast<ArcadeEpubHost*>(r->host());
    settled(h);
    h->follow(r->place().value(QStringLiteral("href")).toString().replace(QStringLiteral("ch2"), QStringLiteral("ch1")), {});   // back to the start
    check(QTest::qWaitFor([&] { return h->chapter() == 0 && h->page() == 0 && !h->busy(); }, 10000), QStringLiteral("waited in vain (line 259)"));
    bool sawEnd = false;
    QObject::connect(h, &ArcadeReaderHost::moved, h, [&](const QVariantMap&, double, bool atEnd, const QString&) { sawEnd = sawEnd || atEnd; });
    for (int i = 0; i < h->pages() - 2; ++i) { h->turn(1); check(QTest::qWaitFor([&] { return h->page() == i + 1; }, 3000), QStringLiteral("waited in vain (line 262)")); QTest::qWait(200); }
    h->turn(1);
    h->turn(1);   // no events between: the first turn's answer is still on its way
    check(QTest::qWaitFor([&] { return h->chapter() == 1 && !h->busy(); }, 10000), QStringLiteral("waited in vain (line 265)"));
    QTest::qWait(500);
    check(h->chapter() == 1 && h->page() == 0 && !sawEnd, QStringLiteral("§3 quick turns never report the book's end (chapter %1, page %2, end %3)")
                                                             .arg(h->chapter()).arg(h->page()).arg(sawEnd));
    r->close();
    ArcadeReader::waitForWrites();
    check(reading(bookID).value(QStringLiteral("status")).toString() == QStringLiteral("reading"),
          QStringLiteral("§3 ...and the work is still being read: ") + reading(bookID).value(QStringLiteral("status")).toString());

    // ── §4 Find…, text size, two columns ────────────────────────────────────────────────────────────────────────────────
    bridge.arcadeSetReading(appSupport, bookID, {{QStringLiteral("status"), QStringLiteral("unread")}});
    r = open(bookID, ArcadeReader::Mode::Reading);
    h = qobject_cast<ArcadeEpubHost*>(r->host());
    check(settled(h) && h->chapter() == 0, QStringLiteral("§4 unread: it opens at the beginning"));
    r->findText(QStringLiteral("heronsong"), true);
    check(QTest::qWaitFor([&] { return h->chapter() == 1 && !h->busy(); }, 10000) &&
              QTest::qWaitFor([&] { return evaluate(h, QStringLiteral("getSelection().toString()")).toString() == QStringLiteral("heronsong"); }, 5000),
          QStringLiteral("§4 Find… crosses into the chapter that holds it, the match selected"));
    const int matchPage = h->page();
    check(evaluate(h, QStringLiteral("inkwyn.pageOf(getSelection().getRangeAt(0).getBoundingClientRect())")).toInt() == matchPage && matchPage > 0,
          QStringLiteral("§4 and its page is shown: %1").arg(matchPage));
    const int before = h->pages();
    r->stepSize(2);
    check(QTest::qWaitFor([&] { return !h->busy() && h->pages() > before; }, 10000) && h->chapter() == 1,
          QStringLiteral("§4 larger text: more pages (%1 → %2), the same chapter").arg(before).arg(h->pages()));
    r->stepSize(-2);
    check(QTest::qWaitFor([&] { return !h->busy() && h->pages() == before; }, 10000), QStringLiteral("waited in vain (line 291)"));
    // [SP-314] I-0451: a size changed while the last one is still being laid out is laid out too.
    r->stepSize(1);
    check(QTest::qWaitFor([&] { return !h->busy() && h->pages() > before; }, 10000), QStringLiteral("§4 one size larger: more pages"));
    const int oneLarger = h->pages();
    r->stepSize(-1);
    check(QTest::qWaitFor([&] { return !h->busy() && h->pages() == before; }, 10000), QStringLiteral("§4 and back"));
    r->stepSize(2);
    r->stepSize(-1);
    check(h->busy() && QTest::qWaitFor([&] { return !h->busy() && h->pages() == oneLarger; }, 10000),
          QStringLiteral("§4 two size changes at once: the last one is shown (%1, not %2)").arg(oneLarger).arg(h->pages()));
    r->stepSize(-1);
    check(QTest::qWaitFor([&] { return !h->busy() && h->pages() == before; }, 10000), QStringLiteral("§4 and back again"));
    r->resize(1600, 800);
    check(QTest::qWaitFor([&] { return !h->busy() && h->pages() < before; }, 10000),
          QStringLiteral("§4 wider than tall: two columns, fewer pages (%1 → %2)").arg(before).arg(h->pages()));
    r->close();
    ArcadeReader::waitForWrites();

    // ── §5 a fixed layout ───────────────────────────────────────────────────────────────────────────────────────────────
    r = open(fixedID, ArcadeReader::Mode::Reading);
    h = r != nullptr ? qobject_cast<ArcadeEpubHost*>(r->host()) : nullptr;
    check(h != nullptr && settled(h) && h->pages() == 1 && !h->offersSize(), QStringLiteral("§5 a fixed layout: one page, never reflowed"));
    if (r != nullptr) {
        bool sizeShown = false;
        for (QToolButton* b : r->findChildren<QToolButton*>()) { sizeShown = sizeShown || (b->toolTip() == QStringLiteral("Larger Text") && b->isVisible()); }
        check(!sizeShown, QStringLiteral("§5 no text size offered"));
        r->close();
    }
    ArcadeReader::waitForWrites();
    check(connections == 0, QStringLiteral("§5 still nothing reached the network"));

    // ── §6 marks in an EPUB (SP-289) ────────────────────────────────────────────────────────────────────────────────────
    {
        QFile goldenFile(QStringLiteral(SCRIVI_READER_FIXTURES "/marks-golden.json"));
        check(goldenFile.open(QIODevice::ReadOnly), QStringLiteral("§6 the golden marks are readable"));
        const QJsonArray words = QJsonDocument::fromJson(goldenFile.readAll()).object().value(QStringLiteral("epub")).toObject().value(QStringLiteral("words")).toArray();
        const QString goldenID = bridge.arcadeAdmit(appSupport, QStringLiteral(SCRIVI_READER_FIXTURES "/golden.epub"), {})
                                     .value(QStringLiteral("work")).toMap().value(QStringLiteral("collectedID")).toString();
        check(!goldenID.isEmpty() && words.size() == 3, QStringLiteral("§6 the golden EPUB is added; three golden words"));
        r = open(goldenID, ArcadeReader::Mode::Reference);
        h = r != nullptr ? qobject_cast<ArcadeEpubHost*>(r->host()) : nullptr;
        check(h != nullptr && settled(h), QStringLiteral("§6 it opens"));
        const auto target = [&] {
            QVariantMap out;
            bool done = false;
            h->target([&](const QVariantMap& t) { out = t; done = true; });
            check(QTest::qWaitFor([&] { return done; }, 5000), QStringLiteral("waited in vain (line 326)"));
            return out;
        };
        QVariantMap heron;
        for (const QJsonValue& v : words) {
            const QJsonObject w = v.toObject();
            const QString href = w.value(QStringLiteral("href")).toString();
            h->goTo({{QStringLiteral("locator"), QVariantMap{{QStringLiteral("href"), href}}}});
            check(QTest::qWaitFor([&] { return !h->busy() && r->place().value(QStringLiteral("href")).toString() == href; }, 10000), QStringLiteral("waited in vain (line 334)"));
            settled(h);
            evaluate(h, QStringLiteral("(() => { const r = inkwyn.matches('%1')[0]; getSelection().removeAllRanges(); getSelection().addRange(r); return 1; })()")
                            .arg(w.value(QStringLiteral("word")).toString()));
            const QVariantMap t = target();
            const QVariantMap at = t.value(QStringLiteral("locator")).toMap();
            check(at.value(QStringLiteral("href")).toString() == href && at.value(QStringLiteral("cfi")).toString() == w.value(QStringLiteral("cfi")).toString() &&
                      t.value(QStringLiteral("excerpt")).toString().compare(w.value(QStringLiteral("word")).toString(), Qt::CaseInsensitive) == 0,
                  QStringLiteral("§6 golden “%1”: %2 (the Mac's %3)").arg(w.value(QStringLiteral("word")).toString(), at.value(QStringLiteral("cfi")).toString(),
                                                                       w.value(QStringLiteral("cfi")).toString()));
            if (w.value(QStringLiteral("word")).toString() == QStringLiteral("heron")) { heron = t; }
        }

        // A highlight on “heron”, drawn and hit.
        h->goTo({{QStringLiteral("locator"), QVariantMap{{QStringLiteral("href"), QStringLiteral("OEBPS/ch1.xhtml")}}}});
        check(QTest::qWaitFor([&] { return !h->busy() && h->chapter() == 0; }, 10000), QStringLiteral("waited in vain (line 349)"));
        const QVariantMap made = r->make(QStringLiteral("highlight"), heron);
        check(!made.isEmpty() && r->marks().size() == 1, QStringLiteral("§6 a highlight is made"));
        check(QTest::qWaitFor([&] { return evaluate(h, QStringLiteral("inkwyn.marks.length")).toInt() == 1; }, 5000),
              QStringLiteral("§6 the script holds it"));
        const bool native = evaluate(h, QStringLiteral("!!(window.CSS && CSS.highlights && window.Highlight)")).toBool();
        std::printf("§6 the engine %s CSS highlights\n", native ? "has" : "lacks");
        check(native ? evaluate(h, QStringLiteral("CSS.highlights.has('inkwyn-highlight')")).toBool()
                     : evaluate(h, QStringLiteral("!!inkwyn.boxes && inkwyn.boxes.children.length > 0")).toBool(),
              QStringLiteral("§6 it is drawn"));
        // Q4: the fallback's boxes sit on the words, whichever engine this is.
        check(evaluate(h, QStringLiteral("(() => { const had = inkwyn.boxes; inkwyn.drawBoxes(); const b = inkwyn.boxes.firstChild.getBoundingClientRect(),"
                                         " r = inkwyn.marks[0].r.getClientRects()[0], ok = Math.abs(b.left - r.left) < 1 && Math.abs(b.top - r.top) < 1 &&"
                                         " Math.abs(b.width - r.width) < 1 && inkwyn.boxes.parentNode === document.documentElement;"
                                         " if (!had) { inkwyn.boxes.remove(); inkwyn.boxes = null; } return ok; })()")).toBool(),
              QStringLiteral("§6 the fallback's boxes lie over the marked words, outside <body>"));
        evaluate(h, QStringLiteral("getSelection().removeAllRanges()"));
        const QVariantList box = evaluate(h, QStringLiteral("inkwyn.box(inkwyn.marks[0].r)")).toList();
        if (box.size() == 4) {
            h->hitAt(QPoint(int(box[0].toDouble() + box[2].toDouble() / 2), int(box[1].toDouble() + box[3].toDouble() / 2)));
            check(QTest::qWaitFor([&] { return r->popup() != nullptr; }, 5000), QStringLiteral("§6 a click on it opens its popup"));
            if (r->popup() != nullptr) { r->popup()->close(); }
            h->hitAt(QPoint(2, 2));
            QTest::qWait(300);
            check(r->popup() == nullptr, QStringLiteral("§6 the margin holds no mark"));
        }

        // A bookmark; a mark in another chapter gone to; Undo.
        h->goTo({{QStringLiteral("locator"), QVariantMap{{QStringLiteral("href"), QStringLiteral("OEBPS/ch2.xhtml")}}}});
        check(QTest::qWaitFor([&] { return !h->busy() && h->chapter() == 1; }, 10000), QStringLiteral("waited in vain (line 378)"));
        r->addBookmark();
        check(QTest::qWaitFor([&] { return r->marks().size() == 2; }, 5000), QStringLiteral("§6 Add Bookmark"));
        QVariantMap bookmark;
        for (const QVariant& m : r->marks()) { if (m.toMap().value(QStringLiteral("kind")).toString() == QStringLiteral("bookmark")) { bookmark = m.toMap(); } }
        check(bookmark.value(QStringLiteral("locator")).toMap().value(QStringLiteral("cfi")).toString().startsWith(QStringLiteral("epubcfi(/6/4!")) &&
                  bookmark.value(QStringLiteral("locator")).toMap().value(QStringLiteral("href")).toString() == QStringLiteral("OEBPS/ch2.xhtml"),
              QStringLiteral("§6 at the first visible CFI of the chapter shown: ") + bookmark.value(QStringLiteral("locator")).toMap().value(QStringLiteral("cfi")).toString());
        r->goTo(made);
        check(QTest::qWaitFor([&] { return !h->busy() && h->chapter() == 0; }, 10000), QStringLiteral("§6 a mark in another chapter: there"));
        r->undoMark();
        r->undoMark();
        check(r->marks().isEmpty() && QTest::qWaitFor([&] { return evaluate(h, QStringLiteral("inkwyn.marks.length")).toInt() == 0; }, 5000),
              QStringLiteral("§6 Undo takes both away, and the drawing with them"));
        r->redoMark();
        check(r->marks().size() == 1, QStringLiteral("§6 Redo brings one back"));
        if (r != nullptr) { r->close(); }
        ArcadeReader::waitForWrites();
        check(connections == 0, QStringLiteral("§6 still nothing reached the network"));
    }

    // ── §7 notes in a popup, Back, the whole book's pages (SP-291: I-0423, I-0422) ───────────────────────────────────────
    {
        const QByteArray ops = " xmlns:epub=\"http://www.idpf.org/2007/ops\"";
        const QString notesPath = scratch + QStringLiteral("/in/heron-notes.epub");
        write(notesPath, epub("Heron Notes", false, {
            {"a.xhtml", chapter("", "<h1>A</h1><p>A claim<sup><a id=\"r1\" href=\"n1.xhtml#n1\">1</a></sup>, a marked one <a id=\"r2\""
                                    + ops + " epub:type=\"noteref\" href=\"b.xhtml#aside\">see</a>, and a plain link <a id=\"plain\""
                                    " href=\"b.xhtml#far\">onward</a>.</p>" + paragraphs(40, "alpha"))},
            {"b.xhtml", chapter("", "<h1>B</h1>" + paragraphs(20, "beta") + "<p id=\"far\">far mark</p><aside" + ops
                                    + " epub:type=\"footnote\" id=\"aside\"><p>Asides are kept.</p></aside>")},
            {"n1.xhtml", chapter("", "<p> </p><p><sup><a id=\"n1\" href=\"a.xhtml#r1\">1</a></sup>  Herons nest in reeds.</p>")}}));
        const QString notesID = bridge.arcadeAdmit(appSupport, notesPath, {}).value(QStringLiteral("work")).toMap().value(QStringLiteral("collectedID")).toString();
        r = open(notesID, ArcadeReader::Mode::Reference);
        h = r != nullptr ? qobject_cast<ArcadeEpubHost*>(r->host()) : nullptr;
        check(h != nullptr && settled(h), QStringLiteral("§7 the book of notes opens"));
        if (h == nullptr) { return 1; }
        check(QTest::qWaitFor([&] { return h->counted() && r->pageLabel().startsWith(QStringLiteral("Page 1 of ")); }, 30000),
              QStringLiteral("§7 I-0422: the whole book's pages, counted: ") + r->pageLabel());
        const int total = r->pageLabel().section(QLatin1Char(' '), 3).toInt();
        check(total >= h->pages() + 2, QStringLiteral("§7 every chapter counted: %1 pages in all, %2 in the first").arg(total).arg(h->pages()));
        h->turn(1);
        check(QTest::qWaitFor([&] { return r->pageLabel() == QStringLiteral("Page 2 of %1").arg(total); }, 5000),
              QStringLiteral("§7 a turn is a page on: ") + r->pageLabel());
        h->turn(-1);
        check(QTest::qWaitFor([&] { return h->page() == 0 && !h->busy(); }, 5000), QStringLiteral("waited in vain (line 423)"));

        const auto popupText = [&] {
            QLabel* words = h->notePopup() != nullptr ? h->notePopup()->findChild<QLabel*>(QStringLiteral("arcadeReaderNoteText")) : nullptr;
            return words != nullptr && h->notePopup()->isVisible() ? words->text() : QString();
        };
        evaluate(h, QStringLiteral("document.getElementById('r1').click()"));
        check(QTest::qWaitFor([&] { return popupText() == QStringLiteral("1 Herons nest in reeds."); }, 5000) && h->chapter() == 0 && h->page() == 0,
              QStringLiteral("§7 I-0423: a superscript's note opens in a popup, the page unmoved: ") + popupText());
        if (h->notePopup() != nullptr) { h->notePopup()->close(); }
        evaluate(h, QStringLiteral("document.getElementById('r2').click()"));
        check(QTest::qWaitFor([&] { return popupText() == QStringLiteral("Asides are kept."); }, 5000) && h->chapter() == 0,
              QStringLiteral("§7 a link the book marks as a note: its aside in the popup: ") + popupText());
        auto* back = r->findChild<QPushButton*>(QStringLiteral("arcadeReaderBack"));
        check(back != nullptr && !back->isVisible(), QStringLiteral("§7 no Back before a link is followed"));
        auto* goToNote = h->notePopup() != nullptr ? h->notePopup()->findChild<QPushButton*>(QStringLiteral("arcadeReaderGoToNote")) : nullptr;
        check(goToNote != nullptr, QStringLiteral("§7 the popup offers Go to Note"));
        if (goToNote == nullptr) { return 1; }
        goToNote->click();
        check(QTest::qWaitFor([&] { return h->chapter() == 1 && !h->busy() && h->page() > 0; }, 10000),
              QStringLiteral("§7 Go to Note: the note's own page (chapter %1, page %2)").arg(h->chapter()).arg(h->page()));
        check(back->isVisible() && back->text() == QStringLiteral("Back to Page 1"), QStringLiteral("§7 and Back, to the page it left: ") + back->text());
        back->click();
        check(QTest::qWaitFor([&] { return h->chapter() == 0 && h->page() == 0 && !h->busy(); }, 10000) && !back->isVisible(),
              QStringLiteral("§7 Back returns there, and goes"));
        evaluate(h, QStringLiteral("document.getElementById('plain').click()"));
        check(QTest::qWaitFor([&] { return h->chapter() == 1 && !h->busy() && h->page() > 0; }, 10000) && h->notePopup() == nullptr && back->isVisible(),
              QStringLiteral("§7 a plain link is followed, not shown in a popup, and Back is offered"));
        back->click();
        check(QTest::qWaitFor([&] { return h->chapter() == 0 && h->page() == 0 && !h->busy(); }, 10000), QStringLiteral("§7 Back from a followed link"));
        // A note's own number leads back to the text: followed, never a popup of the text's paragraph (I-0423, live pass).
        h->follow(r->place().value(QStringLiteral("href")).toString().replace(QStringLiteral("a.xhtml"), QStringLiteral("n1.xhtml")), {});
        check(QTest::qWaitFor([&] { return h->chapter() == 2 && !h->busy(); }, 10000), QStringLiteral("§7 to the note's own chapter"));
        evaluate(h, QStringLiteral("document.getElementById('n1').click()"));
        check(QTest::qWaitFor([&] { return h->chapter() == 0 && !h->busy(); }, 10000) && h->notePopup() == nullptr,
              QStringLiteral("§7 a note's number back to the text is followed, not shown (chapter %1)").arg(h->chapter()));
        r->close();
        ArcadeReader::waitForWrites();
    }

    if (failures == 0) { std::printf("reader-ok\n"); }
    return failures == 0 ? 0 : 1;
}
