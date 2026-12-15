// EP-069 S5 (SP-288) — the Reader window (T-0874) with its PDF and readable hosts, and the Arcade's reading commands (T-0876).
// Rulings: docs/Sprints/Sprint-SP-288.md (Q5–Q8). The EPUB host is ArcadeEpub.cpp (T-0875).
#include "ArcadeReader.hpp"

#include "ArcadeEpub.hpp"
#include "ArcadeSurface.hpp"
#include "HallDialogs.hpp"
#include "ManuscriptLayout.hpp"
#include "ManuscriptPresenter.hpp"
#include "ManuscriptTypography.hpp"
#include "ScriviBridge.hpp"

#include <QApplication>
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
        connect(view_->pageNavigator(), &QPdfPageNavigator::currentPageChanged, this, [this] { report(); });
    }

    QWidget* view() override { return view_; }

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

protected:
    bool eventFilter(QObject* o, QEvent* e) override
    {
        if (e->type() == QEvent::Resize && o == view_) { QTimer::singleShot(0, this, [this] { fit(); }); }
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
    void go(int page)
    {
        const int p = std::clamp(page, 0, std::max(doc_->pageCount() - 1, 0));
        view_->pageNavigator()->jump(p, QPointF(), view_->zoomFactor());
        report();
    }

    // Q5: 1× is the page fitted to the window; the other steps scale that.
    void fit()
    {
        if (doc_->pageCount() == 0) { return; }
        if (scale_ == 1.0) { view_->setZoomMode(QPdfView::ZoomMode::FitInView); return; }
        const QSizeF pt = doc_->pagePointSize(view_->pageNavigator()->currentPage());
        const double res = view_->logicalDpiX() / 72.0;
        const QSize area = view_->viewport()->size();
        const double f = std::min(area.width() / std::max(pt.width() * res, 1.0), area.height() / std::max(pt.height() * res, 1.0));
        view_->setZoomMode(QPdfView::ZoomMode::Custom);
        view_->setZoomFactor(f * scale_);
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
    double scale_ = 1.0;
    int wheel_ = 0;
};

// ---- The readable formats (Q6): the Linux Hall reader's view — `text.md` in the manuscript's presenter, scrolling ----------

class TextHost : public ArcadeReaderHost
{
public:
    TextHost(const QString& text, const QString& title, QObject* parent) : ArcadeReaderHost(parent)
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
        connect(view_->verticalScrollBar(), &QScrollBar::valueChanged, this, [this] { report(); });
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
        const QTextDocument::FindFlags flags = forward ? QTextDocument::FindFlags() : QTextDocument::FindBackward;
        QTextCursor from = view_->textCursor();
        if (!from.hasSelection()) { from = view_->cursorForPosition(QPoint(0, 0)); }
        QTextCursor hit = doc_->find(query, from, flags);
        if (hit.isNull()) {   // round to the other end
            QTextCursor edge(doc_);
            edge.movePosition(forward ? QTextCursor::Start : QTextCursor::End);
            hit = doc_->find(query, edge, flags);
        }
        if (hit.isNull()) { done(false); return; }
        view_->setTextCursor(hit);   // the match shown selected
        view_->ensureCursorVisible();
        done(true);
    }

private:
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
    double scale_ = 1.0;
};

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
    row->addWidget(modeLabel_);
    row->addWidget(modeButton_);
    row->addStretch(1);
    row->addWidget(footer_);
    row->addStretch(1);
    row->addWidget(smaller_);
    row->addWidget(larger_);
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
        layout->addWidget(host_->view(), 1);
        host_->view()->setParent(this);
        connect(host_, &ArcadeReaderHost::moved, this, &ArcadeReader::moved);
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
    else { host_->view()->setFocus(); }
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
    QSettings().setValue(QStringLiteral("arcade/reader/size/") + kind_, size());
    if (readingWindows().value(workID_) == this) { readingWindows().remove(workID_); }
    allWindows().removeAll(QPointer<ArcadeReader>(this));
    QWidget::closeEvent(event);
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
