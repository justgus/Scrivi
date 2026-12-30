// EP-069 S5 (SP-288) — the Reader window (T-0874) with its PDF and readable hosts, and the Arcade's reading commands (T-0876).
// Rulings: docs/Sprints/Sprint-SP-288.md (Q5–Q8). The EPUB host is ArcadeEpub.cpp (T-0875).
#include "ArcadeReader.hpp"

#include "AsyncCall.hpp"

#include "ArcadeEpub.hpp"
#include "ArcadeSurface.hpp"
#include "HallDialogs.hpp"
#include "ManuscriptLayout.hpp"
#include "ManuscriptPresenter.hpp"
#include "ReaderLinks.hpp"
#include "ManuscriptTypography.hpp"
#include "ObjectKindScope.hpp"
#include "ScriviBridge.hpp"

#include <QAbstractScrollArea>
#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QCursor>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QMimeData>
#include <QSet>
#include <QFrame>
#include <QJsonDocument>
#include <QJsonObject>
#include <QListWidget>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QScreen>
#include <QDateTime>
#include <QLocale>
#include <QCloseEvent>
#include <QDesktopServices>
#include <QEvent>
#include <QFile>
#include <QHBoxLayout>
#include <QHash>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPdfDocument>
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
#include <QPdfLink>
#include <QPdfLinkModel>
#endif
#include <QPdfPageNavigator>
#include <QPdfSelection>
#include <QPdfView>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QSettings>
#include <QShortcut>
#include <QThreadPool>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>
#include <QtConcurrent>

#include <algorithm>
#include <cmath>
#include <optional>

namespace {

QHash<QString, QPointer<ArcadeReader>>& readingWindows()
{
    static QHash<QString, QPointer<ArcadeReader>> w;
    return w;
}

QList<QPointer<ArcadeReader>>& allWindows()
{
    static QList<QPointer<ArcadeReader>> w;
    return w;
}

// One worker: reading state's writes land in the order they were made (the Mac's `readingSave` chain). Owned by the
// application, whose end waits for the last write.
QThreadPool* writes()
{
    static QPointer<QThreadPool> pool;
    if (pool.isNull()) {
        pool = new QThreadPool(qApp);
        pool->setMaxThreadCount(1);
    }
    return pool.data();
}

QString stepKey(const QString& kind) { return QStringLiteral("arcade/reader/step/") + kind; }

// SP-289: the Mac's fills (ArcadeMarks.swift `css`), one table for the EPUB's CSS and the Qt views' colours.
struct Fill { const char* kind; int r, g, b; double a; };
constexpr Fill kFills[] = {{"highlight", 255, 204, 0, 0.38}, {"annotation", 255, 149, 0, 0.32},
                           {"quotation", 0, 122, 255, 0.24}, {"citation", 52, 199, 89, 0.28}};

QColor fillColor(const QString& kind)
{
    for (const Fill& f : kFills) {
        if (kind == QLatin1String(f.kind)) { return QColor(f.r, f.g, f.b, int(std::lround(f.a * 255))); }
    }
    return Qt::transparent;   // a bookmark is not drawn on the text
}

bool noted(const QVariantMap& m) { return !m.value(QStringLiteral("note")).toString().isEmpty(); }

// ---- PDF (Q5): one page at a time, zoom over the fitted page, Find… to the page --------------------------------------------

class PdfHost : public ArcadeReaderHost
{
public:
    PdfHost(const QString& path, QObject* parent) : ArcadeReaderHost(parent)
    {
        doc_ = new QPdfDocument(this);
        view_ = new QPdfView(nullptr);
        view_->setObjectName(QStringLiteral("arcadeReaderPdf"));
        view_->setPageMode(QPdfView::PageMode::SinglePage);
        view_->setDocument(doc_);
        view_->installEventFilter(this);
        view_->viewport()->installEventFilter(this);
        doc_->load(path);
        connect(view_->pageNavigator(), &QPdfPageNavigator::currentPageChanged, this, [this] { sel_.reset(); report(); overlay_->update(); });
        // SP-289 Q3: Qt's PDF view draws no selection and no marks; this layer over its page draws both.
        overlay_ = new Overlay(this, view_->viewport());
        for (QScrollBar* b : {view_->horizontalScrollBar(), view_->verticalScrollBar()}) {
            connect(b, &QScrollBar::valueChanged, overlay_, [this] { overlay_->update(); });
        }
        connect(view_, &QPdfView::zoomFactorChanged, overlay_, [this] { overlay_->update(); });
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
        links_ = new QPdfLinkModel(this);   // SP-290 Q6: the page's links (Qt 6.6+; on 6.4 a PDF's links are not offered)
        links_->setDocument(doc_);
        connect(view_->pageNavigator(), &QPdfPageNavigator::currentPageChanged, links_, [this] {
            links_->setPage(view_->pageNavigator()->currentPage());
        });
        view_->viewport()->setMouseTracking(true);
#endif
    }

    QWidget* view() override { return view_; }

    // SP-290 Q6: the link under viewport point `at` followed — inside to its page, outside to the browser. False: none there,
    // or Qt older than 6.6.
    bool followLink(const QPoint& at)
    {
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
        const QPdfLink link = linkAt(at);
        if (link.url().isEmpty() && link.page() < 0) { return false; }
        if (!link.url().isEmpty()) { return ReaderLinks::openOutside(link.url()); }
        go(link.page());
        return true;
#else
        Q_UNUSED(at);
        return false;
#endif
    }

#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
    // The current page's link under viewport point `at`: its URL (outside) or its page (inside, >= 0). ⚠️ `QPdfLink::isValid()`
    // is false for a web link (Qt 6.10, measured SP-290), so "none" is an empty URL and a negative page.
    [[nodiscard]] QPdfLink linkAt(const QPoint& at) const
    {
        if (!pageRect().contains(at)) { return {}; }
        links_->setPage(view_->pageNavigator()->currentPage());
        const QPointF on = toPage(at);
        for (int i = 0; i < links_->rowCount({}); ++i) {
            const auto link = links_->data(links_->index(i), int(QPdfLinkModel::Role::Link)).value<QPdfLink>();
            for (const QRectF& r : link.rectangles()) {
                if (r.contains(on)) { return link; }
            }
        }
        return {};
    }
#endif

    void start(const QVariantMap& at) override
    {
        if (doc_->status() != QPdfDocument::Status::Ready || doc_->pageCount() == 0) {
            emit failed(QObject::tr("This PDF could not be shown."));
            return;
        }
        go(at.value(QStringLiteral("page"), 0).toInt());
        report();
    }

    void setScale(double scale) override
    {
        scale_ = scale;
        fit();
    }

    void find(const QString& query, bool forward, const std::function<void(bool)>& done) override
    {
        // shortcut: the match's page, not the match marked (Qt 6.4's QPdfView has no search model); 6.6+ could mark it.
        const int n = doc_->pageCount(), here = view_->pageNavigator()->currentPage();
        for (int step = 1; step <= n; ++step) {
            const int p = ((here + (forward ? step : -step)) % n + n) % n;
            const QSizeF size = doc_->pagePointSize(p);
            if (doc_->getSelection(p, QPointF(0, 0), QPointF(size.width(), size.height())).text().contains(query, Qt::CaseInsensitive)) {
                go(p);
                done(true);
                return;
            }
        }
        done(false);
    }

    void turn(int by) override { go(view_->pageNavigator()->currentPage() + by); }

    [[nodiscard]] int pageCount() const { return doc_->pageCount(); }

    // ── SP-289 (T-0878) marks: {page, quads}, each quad [minX, minY, width, height] in page points with the origin at the
    // bottom left (PDFKit's, so a mark lands on the same words on the Mac); Qt measures from the top left (Q3).
    void target(const std::function<void(const QVariantMap&)>& done) override
    {
        if (!sel_ || sel_->text().trimmed().isEmpty()) { done({}); return; }
        const double h = doc_->pagePointSize(selPage_).height();
        QVariantList quads;
        for (const QPolygonF& poly : sel_->bounds()) {
            const QRectF b = poly.boundingRect();
            if (!b.isEmpty()) { quads.append(QVariant(QVariantList{b.x(), h - b.y() - b.height(), b.width(), b.height()})); }   // ⚠️ one item: append(QList) would splice
        }
        if (quads.isEmpty()) { done({}); return; }
        const int n = doc_->pageCount();
        done({{QStringLiteral("locator"), QVariantMap{{QStringLiteral("page"), selPage_}, {QStringLiteral("quads"), quads}}},
              {QStringLiteral("fraction"), n > 1 ? double(selPage_) / double(n - 1) : 0.0},
              {QStringLiteral("excerpt"), sel_->text().simplified()}});
    }

    void drawMarks(const QVariantList& marks) override
    {
        drawn_.clear();
        for (const QVariant& v : marks) {
            const QVariantMap m = v.toMap(), at = m.value(QStringLiteral("locator")).toMap();
            if (m.value(QStringLiteral("kind")).toString() == QLatin1String("bookmark") || !at.contains(QStringLiteral("page"))) { continue; }
            Drawn d{m.value(QStringLiteral("markID")).toString(), at.value(QStringLiteral("page")).toInt(),
                    fillColor(m.value(QStringLiteral("kind")).toString()), noted(m), {}};
            const double h = doc_->pagePointSize(d.page).height();
            for (const QVariant& q : at.value(QStringLiteral("quads")).toList()) {
                const QVariantList x = q.toList();
                if (x.size() == 4) { d.rects.append(QRectF(x[0].toDouble(), h - x[1].toDouble() - x[3].toDouble(), x[2].toDouble(), x[3].toDouble())); }
            }
            drawn_.append(d);
        }
        overlay_->update();
    }

    void goTo(const QVariantMap& mark) override { go(mark.value(QStringLiteral("locator")).toMap().value(QStringLiteral("page")).toInt()); }

    // Tests: a drag across the page, in its own points (top-left origin), as the mouse would make it.
    void select(const QPointF& from, const QPointF& to)
    {
        selPage_ = view_->pageNavigator()->currentPage();
        sel_ = doc_->getSelection(selPage_, from, to);
        // Qt takes in the space beside a word it starts or ends on; the Mac's selection does not — the same characters, trimmed.
        const QString t = sel_->text();
        qsizetype lead = 0, trail = 0;
        while (lead < t.size() && t.at(lead).isSpace()) { ++lead; }
        while (trail < t.size() - lead && t.at(t.size() - 1 - trail).isSpace()) { ++trail; }
        if ((lead > 0 || trail > 0) && lead + trail < t.size()) {
            sel_ = doc_->getSelectionAtIndex(selPage_, sel_->startIndex() + int(lead), int(t.size() - lead - trail));
        }
        overlay_->update();
    }
    [[nodiscard]] QPoint viewportPoint(const QPointF& onPage) const { return (pageRect().topLeft() + onPage * scaleToView()).toPoint(); }

protected:
    bool eventFilter(QObject* o, QEvent* e) override
    {
        if (e->type() == QEvent::Resize && o == view_) { QTimer::singleShot(0, this, [this] { fit(); }); }
        if (o == view_->viewport()) {
            if (e->type() == QEvent::Resize) { overlay_->setGeometry(view_->viewport()->rect()); }
            if (mouse(e)) { return true; }
        }
        if (e->type() == QEvent::KeyPress && o == view_ && static_cast<QKeyEvent*>(e)->matches(QKeySequence::Copy)) {
            if (sel_) { QGuiApplication::clipboard()->setText(sel_->text()); }
            return true;
        }
        if (e->type() == QEvent::KeyPress && o == view_) {
            switch (static_cast<QKeyEvent*>(e)->key()) {
            case Qt::Key_Right: case Qt::Key_PageDown: case Qt::Key_Space: case Qt::Key_Down: turn(1); return true;
            case Qt::Key_Left: case Qt::Key_PageUp: case Qt::Key_Up: turn(-1); return true;
            case Qt::Key_Home: go(0); return true;
            case Qt::Key_End: go(doc_->pageCount() - 1); return true;
            default: break;
            }
        }
        if (e->type() == QEvent::Wheel && o == view_->viewport()) {   // a page turns per notch, as the Mac's paged reader
            wheel_ += static_cast<QWheelEvent*>(e)->angleDelta().y();
            if (std::abs(wheel_) >= 120) { turn(wheel_ < 0 ? 1 : -1); wheel_ = 0; }
            return true;
        }
        return ArcadeReaderHost::eventFilter(o, e);
    }

private:
    struct Drawn { QString id; int page = 0; QColor fill; bool noted = false; QList<QRectF> rects; };   // rects: top-left points

    class Overlay : public QWidget
    {
    public:
        Overlay(PdfHost* host, QWidget* viewport) : QWidget(viewport), host_(host)
        {
            setAttribute(Qt::WA_TransparentForMouseEvents);
            setAttribute(Qt::WA_NoSystemBackground);
            setGeometry(viewport->rect());
            show();
        }
    protected:
        void paintEvent(QPaintEvent*) override { QPainter p(this); host_->paint(p); }
    private:
        PdfHost* host_;
    };

    void go(int page)
    {
        const int p = std::clamp(page, 0, std::max(doc_->pageCount() - 1, 0));
        view_->pageNavigator()->jump(p, QPointF(), view_->zoomFactor());
        report();
    }

    // Q5: 1× is the page fitted to the window; the other steps scale that. SP-289: always a zoom of ours (never FitInView,
    // whose factor Qt keeps to itself), so a point on the page can be found on the screen for the selection and the marks.
    void fit()
    {
        if (doc_->pageCount() == 0) { return; }
        const QSizeF pt = doc_->pagePointSize(view_->pageNavigator()->currentPage());
        const QSize area = view_->viewport()->size().shrunkBy(view_->documentMargins()) - QSize(1, 1);
        const double f = std::min(area.width() / std::max(pt.width() * res(), 1.0), area.height() / std::max(pt.height() * res(), 1.0));
        view_->setZoomMode(QPdfView::ZoomMode::Custom);
        view_->setZoomFactor(std::max(f, 0.05) * scale_);
    }

    // ⚠️ As QPdfView lays out one page (Qt 6.4–6.10, qpdfview.cpp): its size at the screen's logical DPI times the zoom,
    // centred across the wider of the viewport and the page with its margins, at the top margin; less the scrolling.
    [[nodiscard]] static double res() { return QGuiApplication::primaryScreen()->logicalDotsPerInch() / 72.0; }
    [[nodiscard]] double scaleToView() const { return res() * view_->zoomFactor(); }
    [[nodiscard]] QRectF pageRect() const
    {
        const QSize size = (doc_->pagePointSize(view_->pageNavigator()->currentPage()) * scaleToView()).toSize();
        const QMargins m = view_->documentMargins();
        const int x = (std::max(size.width() + m.left() + m.right(), view_->viewport()->width()) - size.width()) / 2;
        return QRectF(QPointF(x - view_->horizontalScrollBar()->value(), m.top() - view_->verticalScrollBar()->value()), QSizeF(size));
    }
    [[nodiscard]] QPointF toPage(const QPoint& p) const { return (QPointF(p) - pageRect().topLeft()) / scaleToView(); }
    [[nodiscard]] QRectF toView(const QRectF& r) const
    {
        const double k = scaleToView();
        return QRectF(pageRect().topLeft() + r.topLeft() * k, r.size() * k);
    }

    void paint(QPainter& p) const
    {
        const int page = view_->pageNavigator()->currentPage();
        for (const Drawn& d : drawn_) {
            if (d.page != page) { continue; }
            for (const QRectF& r : d.rects) {
                const QRectF v = toView(r);
                p.fillRect(v, d.fill);
                if (d.noted) {   // the Mac's: a mark with a note is underlined
                    p.setPen(QPen(QColor(d.fill.red(), d.fill.green(), d.fill.blue()), 1.5, Qt::DotLine));
                    p.drawLine(v.bottomLeft(), v.bottomRight());
                }
            }
        }
        if (sel_ && selPage_ == page) {
            QColor c = view_->palette().color(QPalette::Highlight);
            c.setAlpha(90);
            for (const QPolygonF& poly : sel_->bounds()) { p.fillRect(toView(poly.boundingRect()), c); }
        }
    }

    // Q3: a drag selects (no double- or triple-click: Qt finds no word); a click without one opens the marks under it.
    bool mouse(QEvent* e)
    {
        if (e->type() != QEvent::MouseButtonPress && e->type() != QEvent::MouseMove && e->type() != QEvent::MouseButtonRelease) { return false; }
        const auto* m = static_cast<QMouseEvent*>(e);
        const QPoint at = m->position().toPoint();
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
        if (e->type() == QEvent::MouseMove && m->buttons() == Qt::NoButton) {   // Q6: the pointing hand over a link
            const QPdfLink link = linkAt(at);
            const bool on = !link.url().isEmpty() || link.page() >= 0;
            view_->viewport()->setCursor(on ? Qt::PointingHandCursor : Qt::ArrowCursor);
            return false;
        }
#endif
        if (e->type() == QEvent::MouseButtonPress) {
            if (m->button() != Qt::LeftButton) { return false; }
            pressAt_ = at;
            dragging_ = pageRect().contains(at);
            from_ = toPage(at);
            view_->setFocus();
            return dragging_;
        }
        if (!dragging_) { return false; }
        if (e->type() == QEvent::MouseMove) {
            select(from_, toPage(at));
            return true;
        }
        dragging_ = false;
        if ((at - pressAt_).manhattanLength() >= 4) { select(from_, toPage(at)); return true; }
        sel_.reset();
        overlay_->update();
        if (followLink(at)) { return true; }   // Q5: a link wins over a mark
        const QPointF on = toPage(at);
        QStringList ids;
        for (const Drawn& d : drawn_) {
            if (d.page != view_->pageNavigator()->currentPage() || ids.contains(d.id)) { continue; }
            if (std::any_of(d.rects.cbegin(), d.rects.cend(), [&](const QRectF& r) { return r.contains(on); })) { ids.append(d.id); }
        }
        if (!ids.isEmpty()) { emit marksHit(ids, view_->viewport()->mapToGlobal(at)); }
        return true;
    }

    void report()
    {
        const int n = doc_->pageCount(), i = view_->pageNavigator()->currentPage();
        if (n == 0) { return; }
        emit moved({{QStringLiteral("page"), i}}, n > 1 ? double(i) / double(n - 1) : 1.0, i == n - 1,
                   QObject::tr("Page %1 of %2").arg(i + 1).arg(n));
    }

    QPdfDocument* doc_ = nullptr;
    QPdfView* view_ = nullptr;
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
    QPdfLinkModel* links_ = nullptr;
#endif
    double scale_ = 1.0;
    int wheel_ = 0;
    Overlay* overlay_ = nullptr;
    QList<Drawn> drawn_;
    std::optional<QPdfSelection> sel_;
    int selPage_ = 0;
    QPoint pressAt_;
    QPointF from_;
    bool dragging_ = false;
};

// ---- The readable formats (Q6): the Linux Hall reader's view — `text.md` in the manuscript's presenter, scrolling ----------

class TextHost : public ArcadeReaderHost
{
public:
    TextHost(const QString& text, const QString& title, QObject* parent)
        : ArcadeReaderHost(parent), drawnText_(ScriviBridge::readerText(text))
    {
        // As HallReader: a plain-text document laid out by `ManuscriptLayout`, drawn by the presenter, every marker hidden.
        doc_ = new QTextDocument(this);
        doc_->setDocumentLayout(new ManuscriptLayout(doc_));
        doc_->setPlainText(text);
        doc_->setUndoRedoEnabled(false);
        doc_->setDocumentMargin(40);
        view_ = new QPlainTextEdit(nullptr);
        view_->setObjectName(QStringLiteral("arcadeReaderText"));
        view_->setAccessibleName(QObject::tr("%1, the text").arg(title));
        view_->setDocument(doc_);
        view_->setReadOnly(true);
        view_->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
        view_->setFrameShape(QFrame::NoFrame);
        presenter_ = new ManuscriptPresenter(&ScriviBridge::analyzeMarkdown, this);
        presenter_->setHintsEnabled(false, 0, 0);
        presenter_->setReaderText(&drawnText_);   // SP-290 Q4: what the core draws, and nothing else
        connect(view_->verticalScrollBar(), &QScrollBar::valueChanged, this, [this] { report(); });
        view_->viewport()->installEventFilter(this);
        view_->installEventFilter(this);   // LA15: Return on a link follows it
        links_ = new ReaderLinks(view_, &drawnText_, [this](int source) { scrollTo(source); report(); }, this);   // Q5
    }

    ~TextHost() override
    {
        delete presenter_;   // it detaches from the document: before the view and the document go
        delete view_;
    }

    QWidget* view() override { return view_; }

    void start(const QVariantMap& at) override
    {
        applyFont();
        presenter_->attach(doc_);
        const int to = std::clamp(at.value(QStringLiteral("offset"), 0).toInt(), 0, std::max(doc_->characterCount() - 1, 0));
        // ⚠️ After the presenter's first highlight (the next turn of the event loop), which changes every line's height.
        QTimer::singleShot(0, this, [this, to] { scrollTo(to); report(); });
    }

    void setScale(double scale) override
    {
        if (scale_ == scale) { return; }
        const int at = top();
        scale_ = scale;
        applyFont();
        QTimer::singleShot(0, this, [this, at] { scrollTo(at); report(); });   // Q6: the size changes the lines, never the place
    }

    void find(const QString& query, bool forward, const std::function<void(bool)>& done) override
    {
        // [SP-314] I-0445: in the words as they are drawn, not in `text.md` with its markers — the Spyglass's own Find.
        const QTextCursor c = view_->textCursor();
        const int from = c.hasSelection() ? drawnText_.drawnAt(forward ? c.selectionEnd() : c.selectionStart(), forward) : drawnText_.drawnAt(top(), false);
        const int hit = drawnText_.find(query, from, forward);
        if (hit < 0) { done(false); return; }
        QTextCursor found(doc_);
        found.setPosition(drawnText_.sourceAt(hit, false));
        found.setPosition(drawnText_.sourceAt(hit + int(query.size()), true), QTextCursor::KeepAnchor);
        view_->setTextCursor(found);   // the match shown selected
        view_->ensureCursorVisible();
        done(true);
    }

    // ── SP-289 (T-0878, Q2): a mark's {offset, length} counts in the text the Mac's reader draws (`scrivi_reader_text`),
    // not in `text.md`, which this view shows with its markers hidden; every position crosses through the segments.
    void target(const std::function<void(const QVariantMap&)>& done) override
    {
        const QTextCursor c = view_->textCursor();
        if (!c.hasSelection() || c.selectedText().trimmed().isEmpty()) { done({}); return; }
        const int s = drawnText_.drawnAt(c.selectionStart(), false), e = drawnText_.drawnAt(c.selectionEnd(), true);
        if (e <= s) { done({}); return; }
        done({{QStringLiteral("locator"), QVariantMap{{QStringLiteral("offset"), s}, {QStringLiteral("length"), e - s}}},
              {QStringLiteral("fraction"), double(s) / double(std::max<qsizetype>(drawnText_.text.size(), 1))},
              {QStringLiteral("excerpt"), drawnText_.text.mid(s, e - s)}});
    }

    void bookmark(const std::function<void(const QVariantMap&)>& done) override
    {
        done({{QStringLiteral("offset"), drawnText_.drawnAt(top(), false)}});   // the Mac's: the drawn place shown
    }

    void drawMarks(const QVariantList& marks) override
    {
        drawn_.clear();
        QList<QTextEdit::ExtraSelection> out;
        for (const QVariant& v : marks) {
            const QVariantMap m = v.toMap(), at = m.value(QStringLiteral("locator")).toMap();
            const QString kind = m.value(QStringLiteral("kind")).toString();
            if (kind == QLatin1String("bookmark") || !at.contains(QStringLiteral("length"))) { continue; }
            const int o = at.value(QStringLiteral("offset")).toInt(), l = at.value(QStringLiteral("length")).toInt();
            drawn_.append({m.value(QStringLiteral("markID")).toString(), o, l});
            QTextEdit::ExtraSelection x;
            x.cursor = QTextCursor(doc_);
            x.cursor.setPosition(std::clamp(drawnText_.sourceAt(o, false), 0, doc_->characterCount() - 1));
            x.cursor.setPosition(std::clamp(drawnText_.sourceAt(o + l, true), 0, doc_->characterCount() - 1), QTextCursor::KeepAnchor);
            x.format.setBackground(fillColor(kind));
            if (noted(m)) { x.format.setUnderlineStyle(QTextCharFormat::DotLine); }
            out.append(x);
        }
        view_->setExtraSelections(out);
    }

    void goTo(const QVariantMap& mark) override
    {
        scrollTo(drawnText_.sourceAt(mark.value(QStringLiteral("locator")).toMap().value(QStringLiteral("offset")).toInt(), false));
        report();
    }

    // Tests: a selection over source positions, as the mouse would make it.
    [[nodiscard]] QPlainTextEdit* edit() const { return view_; }

protected:
    // Q6: a click (no selection made) on a marked passage opens its marks.
    bool eventFilter(QObject* o, QEvent* e) override
    {
        if (o == view_ && e->type() == QEvent::KeyPress) {   // LA15 (SP-291 Q9): a link followed from the keyboard, at the caret
            const int key = static_cast<QKeyEvent*>(e)->key();
            if (key == Qt::Key_Return || key == Qt::Key_Enter) {
                const int link = links_->linkAt(view_->cursorRect().center());
                if (link >= 0) { return links_->follow(link); }
            }
        }
        if (o == view_->viewport() && e->type() == QEvent::MouseButtonPress) { pressAt_ = static_cast<QMouseEvent*>(e)->position().toPoint(); }
        if (o == view_->viewport() && e->type() == QEvent::MouseButtonRelease && static_cast<QMouseEvent*>(e)->button() == Qt::LeftButton) {
            const QPoint at = static_cast<QMouseEvent*>(e)->position().toPoint();
            if ((at - pressAt_).manhattanLength() < 4) {
                QPointer<TextHost> self(this);
                QTimer::singleShot(0, this, [self, at] { if (!self.isNull()) { self->hit(at); } });   // after the view's own click
            }
        }
        return ArcadeReaderHost::eventFilter(o, e);
    }

private:
    void hit(const QPoint& at)
    {
        if (view_->textCursor().hasSelection() || links_->linkAt(at) >= 0) { return; }   // Q5: a link wins over a mark
        const int d = drawnText_.drawnAt(view_->cursorForPosition(at).position(), false);
        QStringList ids;
        for (const auto& m : std::as_const(drawn_)) {
            if (d >= m.offset && d < m.offset + m.length && !ids.contains(m.id)) { ids.append(m.id); }
        }
        if (!ids.isEmpty()) { emit marksHit(ids, view_->viewport()->mapToGlobal(at)); }
    }

    void applyFont()
    {
        const ManuscriptTypography d;
        const ManuscriptTypography t(d.faceName, d.size * scale_, d.indent, d.indentEm);
        view_->setFont(t.bodyFont());
        doc_->setDefaultFont(t.bodyFont());
        presenter_->setParagraphs(t.indent, t.indentEm);
    }

    [[nodiscard]] int top() const { return view_->cursorForPosition(QPoint(0, 0)).position(); }

    void scrollTo(int at)
    {
        if (at <= 0) { view_->verticalScrollBar()->setValue(0); return; }
        view_->verticalScrollBar()->setValue(view_->verticalScrollBar()->maximum());   // then back until it shows: it rests on top
        QTextCursor c(doc_);
        c.setPosition(at);
        view_->setTextCursor(c);
        view_->ensureCursorVisible();
    }

    void report()
    {
        const int length = std::max(doc_->characterCount() - 1, 1), at = top();
        const QScrollBar* s = view_->verticalScrollBar();
        const bool end = s->value() >= s->maximum();
        const double f = end ? 1.0 : std::clamp(double(at) / length, 0.0, 1.0);
        emit moved({{QStringLiteral("offset"), at}}, f, end, QObject::tr("%1 %").arg(int(std::lround(f * 100))));
    }

    QTextDocument* doc_ = nullptr;
    QPlainTextEdit* view_ = nullptr;
    ManuscriptPresenter* presenter_ = nullptr;
    ReaderLinks* links_ = nullptr;
    double scale_ = 1.0;
    ScriviBridge::ReaderText drawnText_;
    struct Span { QString id; int offset = 0, length = 0; };
    QList<Span> drawn_;
    QPoint pressAt_;
};

// ---- SP-289 Q7: the side tabs — the Mac's `ArcadeSideTabs`: the work's length down the window's right edge; one tab per slice
// of 28 px, the core's clustering (`scrivi_cluster_positions`, positions scaled to a million) deciding which marks share one.

class MarkTab : public QToolButton
{
public:
    MarkTab(QWidget* parent, QVariantList members) : QToolButton(parent), members_(std::move(members)) { setCursor(Qt::PointingHandCursor); }
protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        if (members_.size() == 1) {   // a 12×22 tab in its kind's colour, rounded on the side it comes from
            const QRectF r(width() - 12, (height() - 22) / 2.0, 12, 22);
            QPainterPath path;
            path.addRoundedRect(r.adjusted(0, 0, 4, 0), 4, 4);
            p.setClipRect(r);
            p.fillPath(path, ArcadeReader::kindColor(members_.first().toMap().value(QStringLiteral("kind")).toString()));
            return;
        }
        QFont f = font();
        f.setBold(true);
        f.setPointSizeF(f.pointSizeF() * 0.8);
        p.setFont(f);
        const QString n = QString::number(members_.size());
        const int w = QFontMetrics(f).horizontalAdvance(n) + 10, h = QFontMetrics(f).height() + 4;
        const QRectF r(width() - w, (height() - h) / 2.0, w, h);
        QColor c = palette().color(QPalette::WindowText);
        c.setAlpha(64);
        p.setPen(Qt::NoPen);
        p.setBrush(c);
        p.drawRoundedRect(r, h / 2.0, h / 2.0);
        p.setPen(palette().color(QPalette::WindowText));
        p.drawText(r, Qt::AlignCenter, n);
    }
private:
    QVariantList members_;
};

class MarkTabs : public QWidget
{
public:
    static constexpr int kPitch = 28;
    static constexpr double kScale = 1000000;
    explicit MarkTabs(ArcadeReader* reader) : QWidget(reader), reader_(reader)
    {
        setObjectName(QStringLiteral("arcadeReaderTabs"));
        setFixedWidth(kPitch);
        setAccessibleName(QObject::tr("Marks"));
    }
    void rebuild()
    {
        qDeleteAll(findChildren<QToolButton*>(QString(), Qt::FindDirectChildrenOnly));
        const QVariantList marks = reader_->marks();
        const double inset = kPitch / 2.0, usable = std::max(height() - kPitch, 1);
        QList<qint64> at;
        for (const QVariant& m : marks) { at.append(std::llround(m.toMap().value(QStringLiteral("fraction")).toDouble() * kScale)); }
        for (const ScriviBridge::PositionCluster& c : ScriviBridge::clusterPositions(at, 0, qint64(kScale), std::max(height() / kPitch, 1))) {
            QVariantList members;
            for (int i : c.members) { members.append(marks.value(i)); }
            if (members.isEmpty()) { continue; }
            auto* b = new MarkTab(this, members);
            b->setGeometry(0, int(inset + usable * double(c.anchor) / kScale - kPitch / 2.0), kPitch, kPitch);
            b->setAccessibleName(ArcadeReader::tabSpoken(members));
            b->setToolTip(members.size() == 1 ? ArcadeReader::markName(members.first().toMap()) : QObject::tr("%1 marks").arg(members.size()));
            QPointer<ArcadeReader> r(reader_);
            QObject::connect(b, &QToolButton::clicked, b, [r, b, members] {
                if (r.isNull()) { return; }
                if (members.size() == 1) { r->goTo(members.first().toMap()); return; }
                QMenu menu(b);   // a cluster: its marks, to choose one
                for (const QVariant& v : members) {
                    const QVariantMap m = v.toMap();
                    QAction* a = menu.addAction(ArcadeReader::markName(m), [r, m] { if (!r.isNull()) { r->goTo(m); } });
                    a->setIcon(swatch(ArcadeReader::kindColor(m.value(QStringLiteral("kind")).toString())));
                }
                menu.exec(b->mapToGlobal(QPoint(0, b->height())));
            });
            b->show();
        }
        update();
    }
    static QIcon swatch(const QColor& c)
    {
        QPixmap px(12, 12);
        px.fill(c);
        return QIcon(px);
    }
protected:
    void resizeEvent(QResizeEvent*) override { rebuild(); }
    void paintEvent(QPaintEvent*) override   // where the page shown is
    {
        QPainter p(this);
        QColor c = palette().color(QPalette::WindowText);
        c.setAlpha(128);
        const double y = kPitch / 2.0 + std::max(height() - kPitch, 1) * std::clamp(reader_->fraction(), 0.0, 1.0);
        p.fillRect(QRectF(width() - 10, y - 1, 10, 2), c);
    }
private:
    ArcadeReader* reader_;
};

// Q6: the popup a mark opens in. What was written in it is kept as it closes — one Undo for the writing.
class MarkPopup : public QFrame
{
public:
    explicit MarkPopup(QWidget* parent) : QFrame(parent, Qt::Popup) { setAttribute(Qt::WA_DeleteOnClose); setFrameShape(QFrame::StyledPanel); }
    std::function<void()> closing;
protected:
    void hideEvent(QHideEvent* e) override
    {
        if (auto c = std::exchange(closing, {})) { c(); }
        QFrame::hideEvent(e);
    }
};

const QStringList& kinds()
{
    static const QStringList k{QStringLiteral("bookmark"), QStringLiteral("highlight"), QStringLiteral("annotation"),
                               QStringLiteral("quotation"), QStringLiteral("citation")};
    return k;
}

QByteArray canonical(const QVariantMap& m) { return QJsonDocument(QJsonObject::fromVariantMap(m)).toJson(QJsonDocument::Compact); }

} // namespace

// ---- The window ------------------------------------------------------------------------------------------------------------

ArcadeReader* ArcadeReader::show(const QString& appSupportRoot, const QVariantMap& work, const QVariantMap& opened, Mode mode,
                                 const std::function<void()>& saved)
{
    auto* r = new ArcadeReader(appSupportRoot, work, opened, mode, saved);
    if (mode == Mode::Reading) { readingWindows().insert(r->workID(), r); }
    allWindows().append(r);
    r->QWidget::show();
    if (r->host_ != nullptr) {
        // Where it opens: the saved place, or the beginning for a work unread (Q7).
        const QVariantMap reading = opened.value(QStringLiteral("reading")).toMap();
        const bool unread = reading.value(QStringLiteral("status"), QStringLiteral("unread")).toString() == QLatin1String("unread");
        r->host_->start(unread ? QVariantMap() : reading.value(QStringLiteral("position")).toMap());
    }
    return r;
}

ArcadeReader* ArcadeReader::readingWindow(const QString& collectedID) { return readingWindows().value(collectedID).data(); }

QList<ArcadeReader*> ArcadeReader::windows()
{
    QList<ArcadeReader*> out;
    for (const QPointer<ArcadeReader>& w : std::as_const(allWindows())) {
        if (!w.isNull()) { out.append(w.data()); }
    }
    return out;
}

void ArcadeReader::queue(const std::function<QVariantMap()>& work, const std::function<void(const QVariantMap&)>& done)
{
    QPointer<QObject> app(qApp);
    (void)QtConcurrent::run(writes(), [work, done, app] {
        const QVariantMap r = work();
        if (!app.isNull() && done) { QMetaObject::invokeMethod(app.data(), [done, r] { done(r); }, Qt::QueuedConnection); }
    });
}

void ArcadeReader::waitForWrites()
{
    writes()->waitForDone();
    QCoreApplication::processEvents();   // their `done`s
}

ArcadeReader::ArcadeReader(QString appSupportRoot, const QVariantMap& work, const QVariantMap& opened, Mode mode,
                           std::function<void()> saved)
    : QWidget(nullptr, Qt::Window), appSupportRoot_(std::move(appSupportRoot)),
      workID_(work.value(QStringLiteral("collectedID")).toString()), title_(work.value(QStringLiteral("title")).toString()),
      kind_(opened.value(QStringLiteral("kind")).toString()), mode_(mode), saved_(std::move(saved))
{
    setAttribute(Qt::WA_DeleteOnClose);
    setObjectName(QStringLiteral("arcadeReader"));
    const QVariantMap reading = opened.value(QStringLiteral("reading")).toMap();
    fraction_ = reading.value(QStringLiteral("fraction"), 0).toDouble();
    step_ = std::clamp(QSettings().value(stepKey(kind_), kind_ == QLatin1String("pdf") ? 1 : 2).toInt(), 0, 4);

    if (kind_ == QLatin1String("pdf")) { host_ = new PdfHost(opened.value(QStringLiteral("path")).toString(), this); }
    else if (kind_ == QLatin1String("readable")) { host_ = new TextHost(opened.value(QStringLiteral("text")).toString(), title_, this); }
    else if (kind_ == QLatin1String("epub")) { host_ = new ArcadeEpubHost(opened.value(QStringLiteral("epub")).toMap(), this); }
    if (host_ != nullptr) { host_->view()->setAccessibleName(tr("%1, the text").arg(title_)); }   // LA15: every reading view named

    // The toolbar: the mode and its one way across, the place, the size or zoom, Find….
    auto* bar = new QWidget(this);
    auto* row = new QHBoxLayout(bar);
    row->setContentsMargins(10, 6, 10, 6);
    modeLabel_ = new QLabel(bar);
    modeButton_ = new QPushButton(bar);
    modeButton_->setObjectName(QStringLiteral("arcadeReaderMode"));
    connect(modeButton_, &QPushButton::clicked, this, [this] { mode_ == Mode::Reading ? toReference() : continueReadingFromHere(); });
    footer_ = new QLabel(bar);
    footer_->setObjectName(QStringLiteral("arcadeReaderPlace"));
    const bool pdf = kind_ == QLatin1String("pdf");
    smaller_ = new QToolButton(bar);
    smaller_->setText(QStringLiteral("−"));
    smaller_->setToolTip(pdf ? tr("Zoom Out") : tr("Smaller Text"));
    smaller_->setAccessibleName(smaller_->toolTip());
    larger_ = new QToolButton(bar);
    larger_->setText(QStringLiteral("+"));
    larger_->setToolTip(pdf ? tr("Zoom In") : tr("Larger Text"));
    larger_->setAccessibleName(larger_->toolTip());
    connect(smaller_, &QToolButton::clicked, this, [this] { stepSize(-1); });
    connect(larger_, &QToolButton::clicked, this, [this] { stepSize(1); });
    auto* findButton = new QToolButton(bar);
    findButton->setText(tr("Find…"));
    connect(findButton, &QToolButton::clicked, this, &ArcadeReader::showFind);
    marksButton_ = new QToolButton(bar);   // SP-289 Q5: the selection's commands, or Add Bookmark; the marks
    marksButton_->setObjectName(QStringLiteral("arcadeReaderMarks"));
    marksButton_->setText(tr("Marks"));
    marksButton_->setAccessibleName(tr("Marks"));
    connect(marksButton_, &QToolButton::clicked, this, [this] { popMenu(marksButton_->mapToGlobal(QPoint(0, marksButton_->height()))); });
    backButton_ = new QPushButton(bar);
    backButton_->setObjectName(QStringLiteral("arcadeReaderBack"));
    backButton_->hide();
    row->addWidget(modeLabel_);
    row->addWidget(modeButton_);
    row->addWidget(backButton_);
    row->addStretch(1);
    row->addWidget(footer_);
    row->addStretch(1);
    row->addWidget(smaller_);
    row->addWidget(larger_);
    row->addWidget(marksButton_);
    row->addWidget(findButton);

    findBar_ = new QWidget(this);
    auto* findRow = new QHBoxLayout(findBar_);
    findRow->setContentsMargins(10, 0, 10, 6);
    findField_ = new QLineEdit(findBar_);
    findField_->setPlaceholderText(tr("Find in this work"));
    findField_->setAccessibleName(tr("Find in this work"));
    notFound_ = new QLabel(tr("Not found"), findBar_);
    notFound_->hide();
    findRow->addWidget(findField_, 1);
    findRow->addWidget(notFound_);
    findBar_->hide();
    connect(findField_, &QLineEdit::returnPressed, this, [this] { find(true); });

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(bar);
    layout->addWidget(findBar_);
    if (host_ != nullptr) {
        auto* body = new QHBoxLayout;
        body->setContentsMargins(0, 0, 0, 0);
        body->setSpacing(0);
        host_->view()->setParent(this);
        tabs_ = new MarkTabs(this);
        body->addWidget(host_->view(), 1);
        body->addWidget(tabs_);
        layout->addLayout(body, 1);
        QWidget* view = host_->view();
        view->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(view, &QWidget::customContextMenuRequested, this, [this, view](const QPoint& at) {
            auto* area = qobject_cast<QAbstractScrollArea*>(view);   // a scroll area tells it in its viewport's coordinates
            popMenu(area != nullptr ? area->viewport()->mapToGlobal(at) : view->mapToGlobal(at));
        });
        connect(host_, &ArcadeReaderHost::marksHit, this, &ArcadeReader::inspect);
        connect(host_, &ArcadeReaderHost::moved, this, &ArcadeReader::moved);
        connect(host_, &ArcadeReaderHost::backChanged, this, [this](const QString& label) {
            backButton_->setText(label);
            backButton_->setVisible(!label.isEmpty());
        });
        connect(backButton_, &QPushButton::clicked, host_, &ArcadeReaderHost::back);
        connect(host_, &ArcadeReaderHost::failed, this, [this](const QString& why) { failure_ = why; footer_->setText(why); });
        host_->setScale(scale());
    }

    auto key = [this](const QKeySequence& k, auto fn) { connect(new QShortcut(k, this), &QShortcut::activated, this, fn); };
    key(QKeySequence::Find, [this] { showFind(); });
    key(QKeySequence(Qt::CTRL | Qt::Key_G), [this] { find(true); });
    key(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_G), [this] { find(false); });
    key(QKeySequence(Qt::CTRL | Qt::Key_Equal), [this] { stepSize(1); });
    key(QKeySequence(Qt::CTRL | Qt::Key_Plus), [this] { stepSize(1); });
    key(QKeySequence(Qt::CTRL | Qt::Key_Minus), [this] { stepSize(-1); });
    key(QKeySequence::Close, [this] { close(); });
    // SP-289 Q5: the Mac's Marks menu, ⌘ as Ctrl and ⌥ as Alt.
    key(QKeySequence(Qt::CTRL | Qt::Key_D), [this] { addBookmark(); });
    key(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_H), [this] { markSelection(QStringLiteral("highlight")); });
    key(QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_N), [this] { markSelection(QStringLiteral("annotation"), true); });
    key(QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_Down), [this] { stepMark(1); });
    key(QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_Up), [this] { stepMark(-1); });
    key(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_M), [this] { showMarks(); });
    key(QKeySequence::Undo, [this] { undoMark(); });
    key(QKeySequence::Redo, [this] { redoMark(); });
    auto* escape = new QShortcut(QKeySequence(Qt::Key_Escape), findBar_);
    escape->setContext(Qt::WidgetWithChildrenShortcut);
    connect(escape, &QShortcut::activated, this, [this] { findBar_->hide(); if (host_ != nullptr) { host_->view()->setFocus(); } });

    pending_.setSingleShot(true);
    pending_.setInterval(600);   // the Mac's: the place is written once the pages settle
    connect(&pending_, &QTimer::timeout, this, &ArcadeReader::save);

    // Its size and place on this device (Q7).
    resize(QSettings().value(QStringLiteral("arcade/reader/size/") + kind_, QSize(760, 900)).toSize());
    refresh();
    if (host_ == nullptr) { failure_ = tr("Inkwyn cannot show this work."); footer_->setText(failure_); }
    else { host_->view()->setFocus(); reloadMarks(); }
}

QString ArcadeReader::pageLabel() const { return label_; }

double ArcadeReader::scale() const { return kind_ == QLatin1String("pdf") ? kZoomScales[step_] : kTextScales[step_]; }

void ArcadeReader::refresh()
{
    setWindowTitle(title_ + QStringLiteral(" — ") + (mode_ == Mode::Reading ? tr("Reading") : tr("Reference")));
    modeLabel_->setText(mode_ == Mode::Reading ? tr("Reading") : tr("Reference"));
    modeButton_->setText(mode_ == Mode::Reading ? tr("Switch to Reference") : tr("Continue Reading from Here"));
    const bool sized = host_ != nullptr && host_->offersSize();
    smaller_->setVisible(sized);
    larger_->setVisible(sized);
    smaller_->setEnabled(step_ > 0);
    larger_->setEnabled(step_ < 4);
}

void ArcadeReader::moved(const QVariantMap& locator, double fraction, bool atEnd, const QString& label)
{
    place_ = locator;
    fraction_ = fraction;
    atEnd_ = atEnd;
    label_ = label;
    footer_->setText(label);
    if (tabs_ != nullptr) { tabs_->update(); }
    if (mode_ != Mode::Reading) { return; }   // Q7: Reference never writes
    dirty_ = true;
    pending_.start();
}

void ArcadeReader::save()
{
    if (!dirty_ || place_.isEmpty()) { return; }
    dirty_ = false;
    QVariantMap options{{QStringLiteral("position"), place_}, {QStringLiteral("fraction"), fraction_}};
    if (atEnd_) { options.insert(QStringLiteral("status"), QStringLiteral("read")); }   // the last page reached in Reading
    const QString root = appSupportRoot_, id = workID_;
    queue([root, id, options] {
        ScriviBridge b;
        return b.arcadeSetReading(root, id, options);
    }, [done = saved_](const QVariantMap&) { if (done) { done(); } });
}

void ArcadeReader::flush()
{
    pending_.stop();
    save();
}

void ArcadeReader::toReference()
{
    if (mode_ == Mode::Reference) { return; }
    flush();
    mode_ = Mode::Reference;
    if (readingWindows().value(workID_) == this) { readingWindows().remove(workID_); }
    refresh();
}

void ArcadeReader::continueReadingFromHere()
{
    if (mode_ == Mode::Reading) { return; }
    // One Reading window per work: an older one gives way to this, its place written first.
    if (ArcadeReader* other = readingWindow(workID_); other != nullptr && other != this) { other->toReference(); }
    mode_ = Mode::Reading;
    readingWindows().insert(workID_, this);
    dirty_ = true;
    save();
    refresh();
}

void ArcadeReader::stepSize(int by)
{
    if (host_ == nullptr || !host_->offersSize()) { return; }
    const int next = std::clamp(step_ + by, 0, 4);
    if (next == step_) { return; }
    step_ = next;
    QSettings().setValue(stepKey(kind_), step_);
    host_->setScale(scale());
    refresh();
}

void ArcadeReader::showFind()
{
    findBar_->show();
    findField_->setFocus();
    findField_->selectAll();
}

void ArcadeReader::find(bool forward)
{
    const QString q = findField_->text().trimmed();
    if (q.isEmpty()) { showFind(); return; }
    findText(q, forward);
}

void ArcadeReader::findText(const QString& query, bool forward)
{
    if (host_ == nullptr) { return; }
    findField_->setText(query);
    QPointer<ArcadeReader> self(this);
    host_->find(query, forward, [self](bool found) {
        if (self.isNull()) { return; }
        self->notFound_->setVisible(!found);
        if (!found) { QTimer::singleShot(2000, self.data(), [self] { if (!self.isNull()) { self->notFound_->hide(); } }); }
    });
}

void ArcadeReader::closeEvent(QCloseEvent* event)
{
    flush();
    // SP-288 CI (Qt 6.4): the place is written; the view torn down after this must not move it — an EPUB view shrinking to
    // nothing reports its last page, which marked the book read, and reached this window half-destroyed.
    if (host_ != nullptr) { disconnect(host_, nullptr, this, nullptr); }
    QSettings().setValue(QStringLiteral("arcade/reader/size/") + kind_, size());
    if (readingWindows().value(workID_) == this) { readingWindows().remove(workID_); }
    allWindows().removeAll(QPointer<ArcadeReader>(this));
    QWidget::closeEvent(event);
}

// ---- SP-289 (T-0879): the Reader's marks — the Mac's `ArcadeReaderSession` marks commands (ArcadeMarks.swift) ----------------

QString ArcadeReader::kindTitle(const QString& kind)
{
    if (kind == QLatin1String("bookmark")) { return tr("Bookmark"); }
    if (kind == QLatin1String("highlight")) { return tr("Highlight"); }
    if (kind == QLatin1String("annotation")) { return tr("Annotation"); }
    if (kind == QLatin1String("quotation")) { return tr("Quotation"); }
    if (kind == QLatin1String("citation")) { return tr("Citation"); }
    return kind;
}

QString ArcadeReader::markName(const QVariantMap& m)
{
    const QString label = m.value(QStringLiteral("label")).toString(), excerpt = m.value(QStringLiteral("excerpt")).toString();
    if (!label.isEmpty()) { return label; }
    if (!excerpt.isEmpty()) { return excerpt.size() > 60 ? excerpt.left(60) + QStringLiteral("…") : excerpt; }
    return kindTitle(m.value(QStringLiteral("kind")).toString());
}

QString ArcadeReader::spoken(const QVariantMap& m)
{
    return kindTitle(m.value(QStringLiteral("kind")).toString()) + QStringLiteral(": ") + markName(m) + (noted(m) ? tr(", with a note") : QString());
}

// Q7: "Highlight, 42 %: …"; a cluster "3 marks, 40 to 44 %".
QString ArcadeReader::tabSpoken(const QVariantList& members)
{
    const auto pct = [](const QVariant& m) { return int(std::lround(m.toMap().value(QStringLiteral("fraction")).toDouble() * 100)); };
    if (members.size() == 1) {
        const QVariantMap m = members.first().toMap();
        return tr("%1, %2 %: %3").arg(kindTitle(m.value(QStringLiteral("kind")).toString())).arg(pct(m)).arg(markName(m))
               + (noted(m) ? tr(", with a note") : QString());
    }
    int lo = 100, hi = 0;
    for (const QVariant& m : members) { lo = std::min(lo, pct(m)); hi = std::max(hi, pct(m)); }
    return tr("%1 marks, ").arg(members.size()) + (lo == hi ? tr("%1 %").arg(lo) : tr("%1 to %2 %").arg(lo).arg(hi));
}

QColor ArcadeReader::kindColor(const QString& kind)   // the Mac's system colours
{
    if (kind == QLatin1String("bookmark")) { return QColor(255, 59, 48); }
    if (kind == QLatin1String("highlight")) { return QColor(255, 204, 0); }
    if (kind == QLatin1String("annotation")) { return QColor(255, 149, 0); }
    if (kind == QLatin1String("quotation")) { return QColor(0, 122, 255); }
    if (kind == QLatin1String("citation")) { return QColor(52, 199, 89); }
    return Qt::gray;
}

QString ArcadeReader::kindFill(const QString& kind)
{
    for (const Fill& f : kFills) {
        if (kind == QLatin1String(f.kind)) { return QStringLiteral("rgba(%1,%2,%3,%4)").arg(f.r).arg(f.g).arg(f.b).arg(f.a); }
    }
    return QStringLiteral("transparent");
}

QVariantMap ArcadeReader::mark(const QString& markID) const
{
    for (const QVariant& v : marks_) {
        if (v.toMap().value(QStringLiteral("markID")).toString() == markID) { return v.toMap(); }
    }
    return {};
}

QPoint ArcadeReader::pagePoint(const QPointF& onPage) const
{
    return kind_ == QLatin1String("pdf") && host_ != nullptr ? static_cast<PdfHost*>(host_)->viewportPoint(onPage) : QPoint();
}

void ArcadeReader::reloadMarks()
{
    ScriviBridge b;
    const QVariantList marks = b.arcadeMarks(appSupportRoot_, workID_).value(QStringLiteral("marks")).toList();
    QList<ArcadeReader*> showing = windows();
    if (!showing.contains(this)) { showing.append(this); }   // still being made: not yet among the windows
    for (ArcadeReader* w : std::as_const(showing)) {   // Q6: a mark made in one window shows in the work's other
        if (w->workID_ != workID_ || w->host_ == nullptr) { continue; }
        w->marks_ = marks;
        w->host_->drawMarks(marks);
        static_cast<MarkTabs*>(w->tabs_)->rebuild();
        w->refreshList();
    }
}

QVariantMap ArcadeReader::apply(const QVariantMap& op)
{
    ScriviBridge b;
    const QVariantMap r = b.arcadeMarkApply(appSupportRoot_, op);
    if (b.lastCallFailed()) {
        footer_->setText(tr("The mark could not be saved: %1").arg(HallText::reason(r.value(QStringLiteral("errorDetail")).toString(),
                                                                                     r.value(QStringLiteral("errorMessage")).toString())));
        return {};
    }
    return r;
}

// One op, its inverse on this window's Undo (the Mac's per-Reader undo manager); a new change ends the Redo.
void ArcadeReader::perform(const QVariantMap& op)
{
    const QVariantMap r = apply(op);
    if (r.isEmpty()) { return; }
    undo_.append(r.value(QStringLiteral("inverse")).toMap());
    redo_.clear();
    reloadMarks();
}

QVariantMap ArcadeReader::make(const QString& kind, const QVariantMap& t, bool open)
{
    const QVariantMap at = t.value(QStringLiteral("locator")).toMap();
    if (at.isEmpty()) { return {}; }
    const QPoint where = rect().contains(mapFromGlobal(QCursor::pos())) ? QCursor::pos() : mapToGlobal(rect().center());
    // the same kind on the same passage again: the one already there, not a second (the Mac's)
    for (const QVariant& v : std::as_const(marks_)) {
        const QVariantMap m = v.toMap();
        if (m.value(QStringLiteral("kind")).toString() == kind && canonical(m.value(QStringLiteral("locator")).toMap()) == canonical(at)) {
            if (open) { inspect({m.value(QStringLiteral("markID")).toString()}, where); }
            return m;
        }
    }
    QVariantMap op{{QStringLiteral("op"), QStringLiteral("create")}, {QStringLiteral("collectedID"), workID_}, {QStringLiteral("kind"), kind},
                   {QStringLiteral("locator"), at}, {QStringLiteral("fraction"), t.value(QStringLiteral("fraction"), fraction_)}};
    if (!t.value(QStringLiteral("excerpt")).toString().isEmpty()) { op.insert(QStringLiteral("excerpt"), t.value(QStringLiteral("excerpt"))); }
    const QVariantMap r = apply(op);
    if (r.isEmpty()) { return {}; }
    undo_.append(r.value(QStringLiteral("inverse")).toMap());
    redo_.clear();
    reloadMarks();
    const QVariantMap m = r.value(QStringLiteral("mark")).toMap();
    if (open) { inspect({m.value(QStringLiteral("markID")).toString()}, where); }
    return m;
}

void ArcadeReader::markSelection(const QString& kind, bool open)
{
    if (host_ == nullptr) { return; }
    QPointer<ArcadeReader> self(this);
    host_->target([self, kind, open](const QVariantMap& t) { if (!self.isNull() && !t.isEmpty()) { self->make(kind, t, open); } });
}

// Ctrl+D: the place shown now.
void ArcadeReader::addBookmark()
{
    if (host_ == nullptr) { return; }
    QPointer<ArcadeReader> self(this);
    host_->bookmark([self](const QVariantMap& at) {
        if (self.isNull()) { return; }
        const QVariantMap place = at.isEmpty() ? self->place_ : at;
        if (place.isEmpty()) { return; }
        self->perform({{QStringLiteral("op"), QStringLiteral("create")}, {QStringLiteral("collectedID"), self->workID_},
                       {QStringLiteral("kind"), QStringLiteral("bookmark")}, {QStringLiteral("locator"), place},
                       {QStringLiteral("fraction"), self->fraction_}});
    });
}

void ArcadeReader::update(const QVariantMap& m, const QString& kind, const QString& note, const QString& label)
{
    QVariantMap op{{QStringLiteral("op"), QStringLiteral("update")}, {QStringLiteral("markID"), m.value(QStringLiteral("markID"))}};
    if (!kind.isEmpty() && kind != m.value(QStringLiteral("kind")).toString()) { op.insert(QStringLiteral("kind"), kind); }
    if (note != m.value(QStringLiteral("note")).toString()) { op.insert(QStringLiteral("note"), note); }
    if (m.value(QStringLiteral("kind")).toString() == QLatin1String("citation") && label != m.value(QStringLiteral("label")).toString()) {
        op.insert(QStringLiteral("label"), label);
    }
    if (op.size() > 2) { perform(op); }
}

void ArcadeReader::remove(const QVariantMap& m)
{
    perform({{QStringLiteral("op"), QStringLiteral("delete")}, {QStringLiteral("markID"), m.value(QStringLiteral("markID"))}});
}

void ArcadeReader::undoMark()
{
    if (undo_.isEmpty()) { return; }
    const QVariantMap r = apply(undo_.takeLast());
    if (!r.isEmpty()) { redo_.append(r.value(QStringLiteral("inverse")).toMap()); }
    reloadMarks();
}

void ArcadeReader::redoMark()
{
    if (redo_.isEmpty()) { return; }
    const QVariantMap r = apply(redo_.takeLast());
    if (!r.isEmpty()) { undo_.append(r.value(QStringLiteral("inverse")).toMap()); }
    reloadMarks();
}

void ArcadeReader::goTo(const QVariantMap& m)
{
    cursor_ = m.value(QStringLiteral("markID")).toString();
    if (host_ != nullptr) { host_->goTo(m); }
}

// Ctrl+Alt+↓ / ↑: the next or previous mark through the work — from the last one gone to, else from the place shown.
void ArcadeReader::stepMark(int by)
{
    if (marks_.isEmpty()) { return; }
    int at = -1;
    for (int i = 0; i < marks_.size(); ++i) {
        if (marks_.at(i).toMap().value(QStringLiteral("markID")).toString() == cursor_) { at = i; }
    }
    const auto f = [this](int i) { return marks_.at(i).toMap().value(QStringLiteral("fraction")).toDouble(); };
    int next = -1;
    if (at >= 0) {
        next = at + by >= 0 && at + by < marks_.size() ? at + by : -1;
    } else if (by > 0) {
        for (int i = 0; i < marks_.size() && next < 0; ++i) { if (f(i) >= fraction_ - 1e-9) { next = i; } }
    } else {
        for (int i = int(marks_.size()) - 1; i >= 0 && next < 0; --i) { if (f(i) < fraction_ - 1e-9) { next = i; } }
    }
    if (next >= 0) { goTo(marks_.at(next).toMap()); }
}

void ArcadeReader::popMenu(const QPoint& global)
{
    if (host_ == nullptr) { return; }
    QPointer<ArcadeReader> self(this);
    host_->target([self, global](const QVariantMap& t) {
        if (self.isNull()) { return; }
        QMenu* m = self->markMenu(t);
        m->setAttribute(Qt::WA_DeleteOnClose);
        m->popup(global);
    });
}

QMenu* ArcadeReader::markMenu(const QVariantMap& t)
{
    auto* menu = new QMenu(this);
    menu->setObjectName(QStringLiteral("arcadeMarkMenu"));
    const auto add = [&](const QString& title, const QKeySequence& shown, std::function<void()> run) {
        QAction* a = menu->addAction(title, this, std::move(run));
        a->setShortcut(shown);
        a->setShortcutContext(Qt::WidgetShortcut);   // shown only: the window's own shortcuts run them
        return a;
    };
    if (!t.isEmpty()) {
        add(tr("Highlight"), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_H), [this, t] { make(QStringLiteral("highlight"), t); });
        add(tr("Add Note…"), QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_N), [this, t] { make(QStringLiteral("annotation"), t, true); });
        add(tr("Quotation"), {}, [this, t] { make(QStringLiteral("quotation"), t); });
        add(tr("Citation…"), {}, [this, t] { make(QStringLiteral("citation"), t, true); });
        menu->addSeparator();
        // SP-290 Q7 (the Mac's SP-273 Q7): the passage kept as a quotation, then linked or copied as one
        add(tr("Link to…"), {}, [this, t] { linkTo(make(QStringLiteral("quotation"), t).value(QStringLiteral("markID")).toString()); });
        add(tr("Copy as Quotation"), {}, [this, t] { copyQuotation(make(QStringLiteral("quotation"), t).value(QStringLiteral("markID")).toString()); });
        add(tr("Copy"), {}, [t] { QGuiApplication::clipboard()->setText(t.value(QStringLiteral("excerpt")).toString()); });
    } else {
        add(tr("Add Bookmark"), QKeySequence(Qt::CTRL | Qt::Key_D), [this] { addBookmark(); });
    }
    menu->addSeparator();
    add(tr("Next Mark"), QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_Down), [this] { stepMark(1); })->setEnabled(!marks_.isEmpty());
    add(tr("Previous Mark"), QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_Up), [this] { stepMark(-1); })->setEnabled(!marks_.isEmpty());
    add(tr("Show Marks"), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_M), [this] { showMarks(); });
    return menu;
}

void ArcadeReader::inspect(const QStringList& ids, const QPoint& global)
{
    if (ids.size() > 1) {   // several marks there: which one
        QMenu choose(this);
        for (const QString& id : ids) {
            const QVariantMap m = mark(id);
            if (m.isEmpty()) { continue; }
            choose.addAction(MarkTabs::swatch(kindColor(m.value(QStringLiteral("kind")).toString())), markName(m),
                             this, [this, id, global] { inspect({id}, global); });
        }
        choose.exec(global);
        return;
    }
    const QVariantMap m = mark(ids.value(0));
    if (m.isEmpty()) { return; }
    if (!popup_.isNull()) { popup_->close(); }
    const QString id = m.value(QStringLiteral("markID")).toString();
    auto* p = new MarkPopup(this);
    p->setObjectName(QStringLiteral("arcadeMarkPopup"));
    p->setAccessibleName(spoken(m));
    auto* form = new QFormLayout(p);
    auto* kind = new QComboBox(p);
    kind->setObjectName(QStringLiteral("arcadeMarkKind"));
    kind->setAccessibleName(tr("Kind"));
    for (const QString& k : kinds()) { kind->addItem(MarkTabs::swatch(kindColor(k)), kindTitle(k), k); }
    kind->setCurrentIndex(int(kinds().indexOf(m.value(QStringLiteral("kind")).toString())));
    form->addRow(tr("Kind"), kind);
    auto* label = new QLineEdit(m.value(QStringLiteral("label")).toString(), p);
    label->setObjectName(QStringLiteral("arcadeMarkLabel"));
    label->setAccessibleName(tr("Label"));
    label->setPlaceholderText(tr("Author, Title, page"));
    form->addRow(tr("Label"), label);
    auto* note = new QPlainTextEdit(m.value(QStringLiteral("note")).toString(), p);
    note->setObjectName(QStringLiteral("arcadeMarkNote"));
    note->setAccessibleName(tr("Note"));
    note->setTabChangesFocus(true);
    note->setMinimumSize(300, 90);
    form->addRow(tr("Note"), note);
    const QString excerpt = m.value(QStringLiteral("excerpt")).toString();
    if (!excerpt.isEmpty()) {
        auto* text = new QLabel(excerpt, p);
        text->setWordWrap(true);
        text->setTextInteractionFlags(Qt::TextSelectableByMouse);
        form->addRow(text);
    }
    auto* buttons = new QHBoxLayout;
    auto* copy = new QPushButton(tr("Copy Excerpt"), p);
    copy->setObjectName(QStringLiteral("arcadeMarkCopy"));
    copy->setEnabled(!excerpt.isEmpty());
    auto* history = new QToolButton(p);
    history->setObjectName(QStringLiteral("arcadeMarkHistory"));
    history->setText(tr("History"));
    history->setCheckable(true);
    auto* del = new QPushButton(tr("Delete"), p);
    del->setObjectName(QStringLiteral("arcadeMarkDelete"));
    auto* quote = new QPushButton(tr("Copy as Quotation"), p);   // SP-290 Q7
    quote->setObjectName(QStringLiteral("arcadeMarkQuotation"));
    quote->setEnabled(!excerpt.isEmpty());
    buttons->addWidget(copy);
    buttons->addWidget(quote);
    buttons->addWidget(history);
    buttons->addStretch(1);
    buttons->addWidget(del);
    form->addRow(buttons);
    // SP-290 Q7 (the Mac's SP-273 Q5): its links, in every project on the Keep; choosing one goes there; Unlink; Link to….
    auto* linksBox = new QWidget(p);
    linksBox->setObjectName(QStringLiteral("arcadeMarkLinks"));
    linksBox->setAccessibleName(tr("Links"));
    auto* linksLayout = new QVBoxLayout(linksBox);
    linksLayout->setContentsMargins(0, 0, 0, 0);
    form->addRow(tr("Links"), linksBox);
    auto* entries = new QListWidget(p);
    entries->setObjectName(QStringLiteral("arcadeMarkHistoryList"));
    entries->setAccessibleName(tr("History"));
    entries->hide();
    form->addRow(entries);
    const auto citation = [kind] { return kind->currentData().toString() == QLatin1String("citation"); };
    label->setVisible(citation());
    form->labelForField(label)->setVisible(citation());

    QPointer<ArcadeReader> self(this);
    connect(kind, &QComboBox::currentIndexChanged, p, [self, id, kind, label, form] {   // a kind changes at once (the Mac's)
        if (self.isNull()) { return; }
        const QVariantMap now = self->mark(id);
        self->update(now, kind->currentData().toString(), now.value(QStringLiteral("note")).toString(), now.value(QStringLiteral("label")).toString());
        const bool c = kind->currentData().toString() == QLatin1String("citation");
        label->setVisible(c);
        form->labelForField(label)->setVisible(c);
    });
    connect(copy, &QPushButton::clicked, p, [excerpt] { QGuiApplication::clipboard()->setText(excerpt); });
    connect(quote, &QPushButton::clicked, p, [self, id] { if (!self.isNull()) { self->copyQuotation(id); } });
    auto fillLinks = std::make_shared<std::function<void()>>();
    *fillLinks = [self, id, linksBox, linksLayout, p, fillLinks] {
        while (QLayoutItem* item = linksLayout->takeAt(0)) { delete item->widget(); delete item; }
        if (self.isNull()) { return; }
        const QVariantList all = self->links(id);
        if (all.isEmpty()) {
            auto* none = new QLabel(tr("Not linked to a project."), linksBox);
            none->setEnabled(false);
            linksLayout->addWidget(none);
        }
        for (const QVariant& v : all) {
            const QVariantMap l = v.toMap();
            auto* row = new QWidget(linksBox);
            auto* h = new QHBoxLayout(row);
            h->setContentsMargins(0, 0, 0, 0);
            const QString label = l.value(QStringLiteral("label")).toString();
            auto* go = new QPushButton(label.left(1).toUpper() + label.mid(1) + QLatin1Char(' ') + l.value(QStringLiteral("otherDisplayName")).toString()
                                           + QStringLiteral(" — ") + l.value(QStringLiteral("projectTitle")).toString(), row);
            go->setObjectName(QStringLiteral("arcadeMarkLinkFollow"));
            go->setFlat(true);
            go->setToolTip(tr("Opens it in its project"));
            auto* unlink = new QPushButton(tr("Unlink"), row);
            unlink->setObjectName(QStringLiteral("arcadeMarkUnlink"));
            h->addWidget(go, 1);
            h->addWidget(unlink);
            linksLayout->addWidget(row);
            QObject::connect(go, &QPushButton::clicked, p, [p, l] { p->close(); ArcadeReader::openLinked()(l); });
            QObject::connect(unlink, &QPushButton::clicked, p, [self, l, fillLinks] {
                if (!self.isNull() && self->unlink(l)) { (*fillLinks)(); }
            });
        }
        auto* linkTo = new QPushButton(tr("Link to…"), linksBox);
        linkTo->setObjectName(QStringLiteral("arcadeMarkLinkTo"));
        linksLayout->addWidget(linkTo);
        QObject::connect(linkTo, &QPushButton::clicked, p, [self, id, p] {
            p->close();   // what was written is kept as it closes
            if (!self.isNull()) { self->linkTo(id); }
        });
    };
    (*fillLinks)();
    connect(history, &QToolButton::toggled, p, [self, id, entries](bool on) {
        entries->setVisible(on);
        if (!on || self.isNull() || entries->count() > 0) { return; }
        ScriviBridge b;
        for (const QVariant& v : b.arcadeHistory(self->appSupportRoot_, id).value(QStringLiteral("entries")).toList()) {
            const QVariantMap e = v.toMap(), changes = e.value(QStringLiteral("changes")).toMap();
            const QVariantMap project = changes.value(QStringLiteral("project")).toMap();
            const QString name = project.value(QStringLiteral("after"), project.value(QStringLiteral("before"))).toString(), op = e.value(QStringLiteral("op")).toString();
            QString title = op.left(1).toUpper() + op.mid(1);
            if (op == QLatin1String("link") && !name.isEmpty()) { title = tr("Linked into %1").arg(name); }
            if (op == QLatin1String("unlink") && !name.isEmpty()) { title = tr("Unlinked from %1").arg(name); }
            const QDateTime at = QDateTime::fromString(e.value(QStringLiteral("at")).toString(), Qt::ISODateWithMs);
            entries->addItem(title + QStringLiteral(" — ") + QLocale().toString(at.toLocalTime(), QLocale::ShortFormat));
        }
        if (entries->count() == 0) { entries->addItem(tr("No history")); }
    });
    auto deleted = std::make_shared<bool>(false);
    connect(del, &QPushButton::clicked, p, [self, id, deleted, p] {
        *deleted = true;
        if (!self.isNull()) { self->remove(self->mark(id)); }
        p->close();
    });
    p->closing = [self, id, note, label, deleted] {
        if (*deleted || self.isNull()) { return; }
        const QVariantMap now = self->mark(id);
        if (!now.isEmpty()) { self->update(now, QString(), note->toPlainText(), label->text()); }
    };
    popup_ = p;
    p->adjustSize();
    p->move(global);
    p->show();
    if (citation() && label->text().isEmpty()) { label->setFocus(); }
    else if (kind->currentData().toString() == QLatin1String("annotation") && note->toPlainText().isEmpty()) { note->setFocus(); }
}

// Q7: the Marks list — every mark of the work, a kind to show only it; Return or a double-click goes there.
void ArcadeReader::showMarks()
{
    if (list_.isNull()) {
        auto* w = new QWidget(this, Qt::Tool);
        w->setObjectName(QStringLiteral("arcadeMarksWindow"));
        w->setWindowTitle(tr("Marks — %1").arg(title_));
        auto* col = new QVBoxLayout(w);
        auto* filter = new QComboBox(w);
        filter->setObjectName(QStringLiteral("arcadeMarksFilter"));
        filter->setAccessibleName(tr("Show"));
        filter->addItem(tr("All Marks"), QString());
        for (const QString& k : kinds()) { filter->addItem(MarkTabs::swatch(kindColor(k)), kindTitle(k), k); }
        auto* rows = new QListWidget(w);
        rows->setObjectName(QStringLiteral("arcadeMarksList"));
        rows->setAccessibleName(tr("Marks"));
        auto* empty = new QLabel(tr("Select a passage to highlight it, or press Ctrl+D to bookmark the page."), w);
        empty->setObjectName(QStringLiteral("arcadeMarksEmpty"));
        empty->setWordWrap(true);
        empty->setAlignment(Qt::AlignCenter);
        col->addWidget(filter);
        col->addWidget(rows, 1);
        col->addWidget(empty, 1);
        connect(filter, &QComboBox::currentIndexChanged, this, &ArcadeReader::refreshList);
        // LA15 (SP-291 Q9): Return (or a double-click) goes to the mark and opens its popup — the click on a passage, by keyboard.
        connect(rows, &QListWidget::itemActivated, this, [this, rows](QListWidgetItem* i) {
            const QString id = i->data(Qt::UserRole).toString();
            goTo(mark(id));
            inspect({id}, rows->viewport()->mapToGlobal(rows->visualItemRect(i).center()));
        });
        w->resize(320, 420);
        list_ = w;
    }
    refreshList();
    list_->show();
    list_->raise();
    list_->activateWindow();
}

// ── SP-290 (T-0883): links ───────────────────────────────────────────────────────────────────────────────────────────

std::function<QList<ArcadeReader::LinkProject>()>& ArcadeReader::keepProjects()
{
    static std::function<QList<LinkProject>()> projects = [] { return QList<LinkProject>(); };
    return projects;
}

std::function<void(const QVariantMap&)>& ArcadeReader::openLinked()
{
    static std::function<void(const QVariantMap&)> open = [](const QVariantMap&) {};
    return open;
}

QVariantList ArcadeReader::links(const QString& markID) const
{
    if (markID.isEmpty()) { return {}; }
    QStringList paths;
    for (const LinkProject& pr : keepProjects()()) { paths.append(pr.path); }
    if (paths.isEmpty()) { return {}; }
    ScriviBridge b;
    QVariantList out;
    QSet<QString> seen;   // one project can arrive by two spellings of its path
    for (const QVariant& v : b.arcadeMarkLinks(appSupportRoot_, markID, paths).value(QStringLiteral("links")).toList()) {
        const QVariantMap l = v.toMap();
        if (!seen.contains(l.value(QStringLiteral("projectID")).toString() + QLatin1Char('/') + l.value(QStringLiteral("edgeID")).toString())) {
            seen.insert(l.value(QStringLiteral("projectID")).toString() + QLatin1Char('/') + l.value(QStringLiteral("edgeID")).toString());
            out.append(l);
        }
    }
    return out;
}

QString ArcadeReader::link(const QString& markID, const QString& projectPath, const QString& fromID, const QString& type)
{
    ScriviBridge b;
    const QVariantMap r = b.arcadeLink(projectPath, appSupportRoot_, {{QStringLiteral("op"), QStringLiteral("create")},
                                                                      {QStringLiteral("markID"), markID},
                                                                      {QStringLiteral("fromID"), fromID},
                                                                      {QStringLiteral("relationTypeCode"), type},
                                                                      {QStringLiteral("note"), QString()}});
    if (!b.lastCallFailed()) {
        if (!list_.isNull()) { refreshList(); }
        return {};
    }
    // "A scene cannot cite" is the picker's to say before it gets here, as on the Mac (ArcadeMarks.swift `citesScene`).
    if (r.value(QStringLiteral("errorDetail")).toString() == QLatin1String("duplicateEdge")) { return tr("Already linked so."); }
    return HallText::reason(r.value(QStringLiteral("errorDetail")).toString(), r.value(QStringLiteral("errorMessage")).toString());
}

bool ArcadeReader::unlink(const QVariantMap& link)
{
    ScriviBridge b;
    b.arcadeLink(link.value(QStringLiteral("projectPath")).toString(), appSupportRoot_,
                 {{QStringLiteral("op"), QStringLiteral("delete")}, {QStringLiteral("edgeID"), link.value(QStringLiteral("edgeID"))}});
    if (b.lastCallFailed()) { return false; }
    if (!list_.isNull()) { refreshList(); }
    return true;
}

void ArcadeReader::copyQuotation(const QString& markID)
{
    if (markID.isEmpty()) { return; }
    ScriviBridge b;
    const QVariantMap q = b.arcadeQuotation(appSupportRoot_, markID);
    if (b.lastCallFailed()) { return; }
    auto* data = new QMimeData;
    data->setText(q.value(QStringLiteral("text")).toString());
    data->setData(QStringLiteral("text/markdown"), q.value(QStringLiteral("markdown")).toString().toUtf8());
    QGuiApplication::clipboard()->setMimeData(data);
}

namespace {

// SP-290 Q7 (the Mac's ArcadeLinkPicker): a project on the Keep, one of its scenes or objects, a relation.
class LinkPicker : public QDialog
{
public:
    LinkPicker(ArcadeReader* reader, const QVariantMap& mark) : QDialog(reader), reader_(reader), mark_(mark)
    {
        setObjectName(QStringLiteral("arcadeLinkPicker"));
        setWindowTitle(tr("Link to"));
        setMinimumSize(380, 460);
        auto* form = new QFormLayout(this);
        projects_ = new QComboBox(this);
        projects_->setObjectName(QStringLiteral("arcadeLinkProject"));
        projects_->setAccessibleName(tr("Project"));
        for (const ArcadeReader::LinkProject& pr : ArcadeReader::keepProjects()()) { projects_->addItem(pr.title, pr.path); }
        find_ = new QLineEdit(this);
        find_->setObjectName(QStringLiteral("arcadeLinkFind"));
        find_->setPlaceholderText(tr("Find"));
        find_->setAccessibleName(tr("Find"));
        targets_ = new QListWidget(this);
        targets_->setObjectName(QStringLiteral("arcadeLinkTargets"));
        targets_->setAccessibleName(tr("Scenes and objects"));
        relation_ = new QComboBox(this);
        relation_->setObjectName(QStringLiteral("arcadeLinkRelation"));
        relation_->setAccessibleName(tr("Relation"));
        warning_ = new QLabel(this);
        warning_->setObjectName(QStringLiteral("arcadeLinkWarning"));
        warning_->setWordWrap(true);
        warning_->hide();
        auto* buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
        commit_ = buttons->addButton(tr("Link"), QDialogButtonBox::AcceptRole);
        commit_->setObjectName(QStringLiteral("arcadeLinkCommit"));
        commit_->setDefault(true);
        if (projects_->count() == 0) {
            form->addRow(new QLabel(tr("There is no project on the Keep to link this passage into."), this));
            projects_->hide();
            find_->hide();
            targets_->hide();
            relation_->hide();
        } else {
            form->addRow(tr("Project"), projects_);
            form->addRow(find_);
            form->addRow(targets_);
            form->addRow(tr("Relation"), relation_);
        }
        form->addRow(warning_);
        form->addRow(buttons);
        connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
        connect(commit_, &QPushButton::clicked, this, [this] { commit(); });
        connect(projects_, &QComboBox::currentIndexChanged, this, [this] { load(); });
        connect(find_, &QLineEdit::textChanged, this, [this] { filter(); });
        connect(targets_, &QListWidget::currentItemChanged, this, [this] { check(); });
        connect(relation_, &QComboBox::currentIndexChanged, this, [this] { check(); });
        load();
    }

    void commit()
    {
        const QListWidgetItem* t = targets_->currentItem();
        if (t == nullptr || relation_->currentData().toString().isEmpty()) { return; }
        const QString failure = reader_->link(mark_.value(QStringLiteral("markID")).toString(), projects_->currentData().toString(),
                                              t->data(Qt::UserRole).toString(), relation_->currentData().toString());
        if (failure.isEmpty()) { accept(); return; }
        warning_->setText(failure);
        warning_->show();
    }

private:
    void load()
    {
        targets_->clear();
        relation_->clear();
        warning_->hide();
        const QString path = projects_->currentData().toString();
        if (path.isEmpty()) { check(); return; }
        ScriviBridge b;
        b.bootstrap(QStringLiteral("Scrivi"), reader_->appSupportRoot());   // objects and relation types need an identity (idempotent)
        int n = 0;
        for (const QVariant& v : b.listScenes(path).value(QStringLiteral("scenes")).toList()) {
            const QVariantMap sc = v.toMap();
            ++n;
            const QString title = sc.value(QStringLiteral("title")).toString().trimmed();
            add(title.isEmpty() ? tr("Scene %1").arg(n) : title, sc.value(QStringLiteral("sceneID")).toString(), QString());
        }
        // The core's kinds whose home is "any": Arcade kinds and sources are not offered (derived, never listed).
        QSet<QString> kinds;
        for (const ObjectKindScope::KindInfo& k : ObjectKindScope::kinds(&b)) { kinds.insert(k.kind); }
        QList<QVariantMap> objects;
        for (const QVariant& v : b.listObjects(path, QString()).value(QStringLiteral("objects")).toList()) {
            if (kinds.contains(v.toMap().value(QStringLiteral("kind")).toString())) { objects.append(v.toMap()); }
        }
        std::sort(objects.begin(), objects.end(), [](const QVariantMap& a, const QVariantMap& c) {
            return a.value(QStringLiteral("displayName")).toString().localeAwareCompare(c.value(QStringLiteral("displayName")).toString()) < 0;
        });
        for (const QVariantMap& o : objects) {
            add(o.value(QStringLiteral("displayName")).toString(), o.value(QStringLiteral("objectID")).toString(), o.value(QStringLiteral("kind")).toString());
        }
        const QString preferred = mark_.value(QStringLiteral("kind")).toString() == QLatin1String("citation") ? QStringLiteral("cites") : QStringLiteral("quotes");
        for (const QVariant& v : b.listRelationTypes(path).value(QStringLiteral("types")).toList()) {
            relation_->addItem(v.toMap().value(QStringLiteral("forwardLabel")).toString(), v.toMap().value(QStringLiteral("code")));
        }
        relation_->setCurrentIndex(std::max(relation_->findData(preferred), 0));
        filter();
        check();
    }

    void add(const QString& name, const QString& id, const QString& kind)
    {
        auto* i = new QListWidgetItem(name + QStringLiteral("  ·  ") + (kind.isEmpty() ? tr("scene") : kind), targets_);
        i->setData(Qt::UserRole, id);
        i->setData(Qt::UserRole + 1, kind);
        i->setData(Qt::UserRole + 2, name);
    }

    void filter()
    {
        for (int i = 0; i < targets_->count(); ++i) {
            QListWidgetItem* item = targets_->item(i);
            item->setHidden(!find_->text().isEmpty() && !item->data(Qt::UserRole + 2).toString().contains(find_->text(), Qt::CaseInsensitive));
        }
    }

    void check()
    {
        const QListWidgetItem* t = targets_->currentItem();
        const bool citesScene = t != nullptr && relation_->currentData().toString() == QLatin1String("cites") && t->data(Qt::UserRole + 1).toString().isEmpty();
        warning_->setVisible(citesScene);
        if (citesScene) { warning_->setText(tr("A scene cannot cite: a citation documents an object.")); }
        commit_->setEnabled(t != nullptr && !relation_->currentData().toString().isEmpty() && !citesScene);
    }

    ArcadeReader* reader_;
    QVariantMap mark_;
    QComboBox* projects_ = nullptr;
    QLineEdit* find_ = nullptr;
    QListWidget* targets_ = nullptr;
    QComboBox* relation_ = nullptr;
    QLabel* warning_ = nullptr;
    QPushButton* commit_ = nullptr;
};

} // namespace

void ArcadeReader::openMark(const QString& appSupportRoot, const QString& markID, QWidget* parent,
                            const std::function<void(ArcadeReader*)>& done)
{
    QPointer<QWidget> owner(parent);
    AsyncCall::run<QVariantMap>(parent, [appSupportRoot, markID]() -> QVariantMap {
        ScriviBridge b;
        const QVariantMap m = b.arcadeMark(appSupportRoot, markID);
        if (b.lastCallFailed()) { return {{QStringLiteral("failed"), true}}; }
        const QString collectedID = m.value(QStringLiteral("work")).toMap().value(QStringLiteral("collectedID")).toString();
        QVariantMap opened = b.arcadeOpen(appSupportRoot, collectedID);
        if (b.lastCallFailed()) { opened.insert(QStringLiteral("failed"), true); return opened; }
        if (opened.value(QStringLiteral("kind")).toString() == QLatin1String("readable")) {
            QFile f(opened.value(QStringLiteral("path")).toString());   // boundary-ok: the text.md path scrivi_arcade_open handed us to show (as the Mac's ArcadeReaderView)
            opened.insert(QStringLiteral("text"), f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString());
        }
        opened.insert(QStringLiteral("work"), b.arcadeGet(appSupportRoot, collectedID).value(QStringLiteral("work")));
        opened.insert(QStringLiteral("mark"), m.value(QStringLiteral("mark")));
        return opened;
    }, [appSupportRoot, owner, done](const QVariantMap& opened) {
        const QString kind = opened.value(QStringLiteral("kind")).toString();
        if (opened.value(QStringLiteral("failed")).toBool() || kind == QLatin1String("external")) {
            if (!owner.isNull()) {
                QMessageBox::warning(owner, tr("Open in Reader"), tr("The passage could not be opened: %1").arg(
                    HallText::reason(opened.value(QStringLiteral("errorDetail")).toString(), opened.value(QStringLiteral("errorMessage")).toString())));
            }
            if (done) { done(nullptr); }
            return;
        }
        ArcadeReader* r = show(appSupportRoot, opened.value(QStringLiteral("work")).toMap(), opened, Mode::Reference, {});
        const QVariantMap mark = opened.value(QStringLiteral("mark")).toMap();
        QTimer::singleShot(0, r, [r, mark] { r->goTo(mark); });   // after the host's own start
        if (done) { done(r); }
    }, [done] { if (done) { done(nullptr); } });
}

void ArcadeReader::linkTo(const QString& markID)
{
    const QVariantMap m = mark(markID);
    if (m.isEmpty()) { return; }
    if (!picker_.isNull()) { picker_->close(); }
    auto* d = new LinkPicker(this, m);
    d->setAttribute(Qt::WA_DeleteOnClose);
    picker_ = d;
    d->open();
}

void ArcadeReader::refreshList()
{
    if (list_.isNull()) { return; }
    auto* filter = list_->findChild<QComboBox*>(QStringLiteral("arcadeMarksFilter"));
    auto* rows = list_->findChild<QListWidget*>(QStringLiteral("arcadeMarksList"));
    auto* empty = list_->findChild<QLabel*>(QStringLiteral("arcadeMarksEmpty"));
    const QString only = filter->currentData().toString();
    rows->clear();
    for (const QVariant& v : std::as_const(marks_)) {
        const QVariantMap m = v.toMap();
        if (!only.isEmpty() && m.value(QStringLiteral("kind")).toString() != only) { continue; }
        // SP-290 Q7: a linked mark shows the link glyph. shortcut: each mark's links read here, on the UI thread, across every
        // project on the Keep; fine for a Reader's marks, move off the UI thread if a work's marks reach the hundreds.
        const bool linked = !links(m.value(QStringLiteral("markID")).toString()).isEmpty();
        auto* i = new QListWidgetItem(MarkTabs::swatch(kindColor(m.value(QStringLiteral("kind")).toString())),
                                      markName(m) + (linked ? QStringLiteral("  🔗") : QString()), rows);
        i->setData(Qt::UserRole, m.value(QStringLiteral("markID")));
        i->setData(Qt::UserRole + 1, linked);
        i->setData(Qt::AccessibleTextRole, linked ? spoken(m) + tr(", linked") : spoken(m));
        i->setToolTip(m.value(QStringLiteral("note")).toString());
    }
    rows->setVisible(rows->count() > 0);
    empty->setVisible(rows->count() == 0);
    if (!only.isEmpty() && rows->count() == 0) { empty->setText(tr("No %1 marks.").arg(kindTitle(only).toLower())); }
    else { empty->setText(tr("Select a passage to highlight it, or press Ctrl+D to bookmark the page.")); }
}

// ---- The Arcade's side (T-0876, Q8) ----------------------------------------------------------------------------------------

namespace {

QVariantMap readingOf(const QVariantMap& w) { return w.value(QStringLiteral("reading")).toMap(); }
QString statusOf(const QVariantMap& w) { return readingOf(w).value(QStringLiteral("status"), QStringLiteral("unread")).toString(); }

} // namespace

bool ArcadeSurface::isRead(const QVariantMap& work) { return statusOf(work) == QLatin1String("read"); }

bool ArcadeSurface::started(const QVariantMap& work)
{
    return statusOf(work) != QLatin1String("unread") && readingOf(work).contains(QStringLiteral("position"));
}

double ArcadeSurface::readFraction(const QVariantMap& work)
{
    if (statusOf(work) == QLatin1String("unread")) { return -1; }
    if (isRead(work)) { return 1; }
    return std::clamp(readingOf(work).value(QStringLiteral("fraction"), 0).toDouble(), 0.0, 1.0);
}

void ArcadeSurface::read(const QString& collectedID, bool reference, bool restart)
{
    const QVariantMap w = works_.value(collectedID);
    if (w.isEmpty() || w.value(QStringLiteral("document")).toString() == QLatin1String("missing")) { return; }   // disabled
    if (w.value(QStringLiteral("protected")).toBool()) { refuse(w); return; }
    if (!reference && !restart) {
        if (ArcadeReader* open = ArcadeReader::readingWindow(collectedID)) {   // one Reading window per work
            open->raise();
            open->activateWindow();
            return;
        }
    }
    const QString root = appSupportRoot_;
    QPointer<ArcadeSurface> self(this);
    // On the readers' one worker, so a closing window's last place is written before this opens (the Mac awaits it).
    ArcadeReader::queue([root, collectedID, restart] {
        ScriviBridge b;
        if (restart) {   // from the beginning, and reading
            b.arcadeSetReading(root, collectedID, {{QStringLiteral("status"), QStringLiteral("unread")}});
            b.arcadeSetReading(root, collectedID, {{QStringLiteral("fraction"), 0}, {QStringLiteral("status"), QStringLiteral("reading")}});
        }
        QVariantMap opened = b.arcadeOpen(root, collectedID);
        if (b.lastCallFailed()) { opened.insert(QStringLiteral("failed"), true); return opened; }
        if (opened.value(QStringLiteral("kind")).toString() == QLatin1String("readable")) {
            QFile f(opened.value(QStringLiteral("path")).toString());   // boundary-ok: the text.md path scrivi_arcade_open handed us to show (as the Mac's ArcadeReaderView)
            opened.insert(QStringLiteral("text"), f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString());
        }
        opened.insert(QStringLiteral("work"), b.arcadeGet(root, collectedID).value(QStringLiteral("work")));
        return opened;
    }, [self, w, reference](const QVariantMap& opened) {
        if (self.isNull()) { return; }
        if (opened.value(QStringLiteral("failed")).toBool()) {
            if (opened.value(QStringLiteral("errorDetail")).toString() == QLatin1String("protected")) { self->refuse(w); return; }
            QMessageBox::warning(self, tr("Read"), tr("“%1” could not be opened: %2").arg(w.value(QStringLiteral("title")).toString(),
                HallText::reason(opened.value(QStringLiteral("errorDetail")).toString(), opened.value(QStringLiteral("errorMessage")).toString())));
            return;
        }
        self->load();   // Last Accessed, and a restart's ribbon
        if (opened.value(QStringLiteral("kind")).toString() == QLatin1String("external")) {   // Q8: not shown inside Inkwyn
            self->openExternally(opened.value(QStringLiteral("path")).toString());
            return;
        }
        QPointer<ArcadeSurface> arcade = self;
        ArcadeReader::show(self->appSupportRoot_, opened.value(QStringLiteral("work")).toMap(), opened,
                           reference ? ArcadeReader::Mode::Reference : ArcadeReader::Mode::Reading,
                           [arcade] { if (!arcade.isNull()) { arcade->load(); } });
    });
}

void ArcadeSurface::markRead(const Occurrence& o, bool read)
{
    QStringList ids;
    for (const Occurrence& x : actedOn(o)) {
        if (!x.work.isEmpty() && !ids.contains(x.work)) { ids.append(x.work); }
    }
    const QString root = appSupportRoot_;
    QPointer<ArcadeSurface> self(this);
    for (const QString& id : std::as_const(ids)) {
        const QVariantMap options = read ? QVariantMap{{QStringLiteral("fraction"), 1}, {QStringLiteral("status"), QStringLiteral("read")}}
                                         : QVariantMap{{QStringLiteral("status"), QStringLiteral("unread")}};
        ArcadeReader::queue([root, id, options] { ScriviBridge b; return b.arcadeSetReading(root, id, options); },
                            [self, last = id == ids.last()](const QVariantMap&) { if (last && !self.isNull()) { self->load(); } });
    }
}

void ArcadeSurface::openElsewhere(const QString& collectedID)
{
    const QString path = works_.value(collectedID).value(QStringLiteral("originalPath")).toString();
    if (!path.isEmpty()) { openExternally(path); }
}

void ArcadeSurface::openExternally(const QString& path)
{
    if (openedExternally) { openedExternally(path); return; }   // tests
    QDesktopServices::openUrl(QUrl::fromLocalFile(path));
}

void ArcadeSurface::refuse(const QVariantMap& w)
{
    const QString title = w.value(QStringLiteral("title")).toString();
    bool elsewhere = false;
    if (askProtected) { elsewhere = askProtected(title); }
    else {
        QMessageBox box(QMessageBox::Information, tr("“%1” is protected by its publisher").arg(title),
                        tr("Protected — Inkwyn keeps it but cannot open it."), QMessageBox::NoButton, this);
        QPushButton* other = box.addButton(tr("Open in Another App"), QMessageBox::ActionRole);
        box.addButton(QMessageBox::Ok);
        box.exec();
        elsewhere = box.clickedButton() == other;
    }
    if (elsewhere) { openElsewhere(w.value(QStringLiteral("collectedID")).toString()); }
}
