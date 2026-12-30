// EP-069 S5 (SP-288, T-0875) — the EPUB Reader on Qt WebEngine. Rulings: docs/Sprints/Sprint-SP-288.md (Q2–Q4).
#include "ArcadeEpub.hpp"
#include <QMouseEvent>

#include <QTimer>

#include "ScriviBridge.hpp"

#include <QDesktopServices>
#include <QFrame>
#include <QLabel>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QUrlQuery>
#include <QVBoxLayout>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QRegularExpression>
#include <QWebEnginePage>
#include <QWebEngineProfile>
#include <QWebEngineScript>
#include <QWebEngineScriptCollection>
#include <QWebEngineSettings>
#include <QWebEngineUrlRequestInfo>
#include <QWebEngineUrlRequestInterceptor>
#include <QWebEngineView>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>
#include <memory>

namespace {

// Q4: only the book's own files (and data: / blob:) load; everything else — the network above all — is refused.
class BookOnly : public QWebEngineUrlRequestInterceptor
{
public:
    BookOnly(QString root, QObject* parent) : QWebEngineUrlRequestInterceptor(parent), root_(std::move(root)) {}
    void interceptRequest(QWebEngineUrlRequestInfo& info) override
    {
        const QUrl u = info.requestUrl();
        const QString scheme = u.scheme().toLower();
        const bool book = scheme == QLatin1String("file") && inside(QDir::cleanPath(u.toLocalFile()));
        if (!book && scheme != QLatin1String("data") && scheme != QLatin1String("blob")) { info.block(true); }
    }
    [[nodiscard]] bool inside(const QString& path) const { return path.startsWith(root_ + QLatin1Char('/')); }

private:
    QString root_;
};

QString jsString(const QString& s)
{
    const QByteArray a = QJsonDocument(QJsonArray{s}).toJson(QJsonDocument::Compact);   // ["…"]
    return QString::fromUtf8(a.mid(1, a.size() - 2));
}

QString readerScript()
{
    QFile f(QStringLiteral(":/reader/inkwyn-reader.js"));   // boundary-ok: the Reader's script compiled into the app (a Qt resource), not a package
    return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
}

void bookSettings(QWebEngineSettings* s)
{
    s->setAttribute(QWebEngineSettings::JavascriptEnabled, false);   // the book's own scripts (its world only)
    s->setAttribute(QWebEngineSettings::LocalContentCanAccessRemoteUrls, false);
    s->setAttribute(QWebEngineSettings::LocalContentCanAccessFileUrls, true);
    s->setAttribute(QWebEngineSettings::PluginsEnabled, false);
    s->setAttribute(QWebEngineSettings::ShowScrollBars, false);
    s->setAttribute(QWebEngineSettings::JavascriptCanOpenWindows, false);
}

} // namespace

// The book's page: links inside it move within it; a link out opens in the browser only because the writer clicked it;
// nothing opens a window.
class ReaderPage : public QWebEnginePage
{
public:
    ReaderPage(QWebEngineProfile* profile, ArcadeEpubHost* host, QString root)
        : QWebEnginePage(profile, host), host_(host), root_(std::move(root)) {}

protected:
    bool acceptNavigationRequest(const QUrl& url, NavigationType type, bool isMainFrame) override
    {
        if (url.isLocalFile() && url.query().startsWith(QLatin1String("inkwyn-note="))) {   // SP-291 (I-0423): the script's request — shown, never loaded
            QMetaObject::invokeMethod(host_, [h = QPointer<ArcadeEpubHost>(host_), url] { if (h) { h->showNote(url); } }, Qt::QueuedConnection);
            return false;
        }
        if (url.isLocalFile()) {
            const QString path = QDir::cleanPath(url.toLocalFile());
            if (!path.startsWith(root_ + QLatin1Char('/'))) { return false; }
            if (type != NavigationTypeLinkClicked || !isMainFrame) { return true; }
            return host_->followClicked(path.mid(root_.size() + 1), url.fragment());
        }
        const QString scheme = url.scheme().toLower();
        if (type == NavigationTypeLinkClicked
            && (scheme == QLatin1String("http") || scheme == QLatin1String("https") || scheme == QLatin1String("mailto"))) {
            QDesktopServices::openUrl(url);
        }
        return false;
    }
    QWebEnginePage* createWindow(WebWindowType) override { return nullptr; }

private:
    ArcadeEpubHost* host_;
    QString root_;
};

ArcadeEpubHost::ArcadeEpubHost(const QVariantMap& epub, QObject* parent)
    : ArcadeReaderHost(parent), root_(QDir::cleanPath(epub.value(QStringLiteral("root")).toString())),
      fixed_(epub.value(QStringLiteral("layout")).toString() == QLatin1String("fixed"))
{
    for (const QVariant& s : epub.value(QStringLiteral("spine")).toList()) {
        hrefs_.append(s.toMap().value(QStringLiteral("href")).toString());
        bytes_.append(s.toMap().value(QStringLiteral("bytes")).toLongLong());
    }
    profile_ = new QWebEngineProfile(this);   // no storage name: off the record
    profile_->setUrlRequestInterceptor(new BookOnly(root_, profile_));
    profile_->setHttpCacheType(QWebEngineProfile::MemoryHttpCache);
    profile_->setPersistentCookiesPolicy(QWebEngineProfile::NoPersistentCookies);
    QWebEngineScript script;
    script.setName(QStringLiteral("inkwyn-reader"));
    script.setWorldId(QWebEngineScript::ApplicationWorld);
    script.setInjectionPoint(QWebEngineScript::DocumentReady);   // the Mac's atDocumentEnd
    script.setRunsOnSubFrames(false);
    script.setSourceCode(readerScript());
    profile_->scripts()->insert(script);

    page_view_ = new ReaderPage(profile_, this, root_);
    bookSettings(page_view_->settings());
    view_ = new QWebEngineView(static_cast<QWidget*>(nullptr));
    view_->setObjectName(QStringLiteral("arcadeReaderEpub"));
    view_->setPage(page_view_);
    view_->setContextMenuPolicy(Qt::NoContextMenu);   // the Reader window offers its marks' commands instead (SP-289 Q5)
    view_->installEventFilter(this);
    connect(page_view_, &QWebEnginePage::loadFinished, this, [this](bool ok) {
        if (auto done = std::exchange(loaded_, {})) { done(ok); }
    });
    resizing_.setSingleShot(true);
    resizing_.setInterval(250);
    connect(&resizing_, &QTimer::timeout, this, &ArcadeEpubHost::relayout);
}

ArcadeEpubHost::~ArcadeEpubHost()
{
    // ⚠️ The page before its profile ("Release of profile requested but WebEnginePage still not deleted").
    if (view_ != nullptr) { view_->setPage(nullptr); }
    delete page_view_;
    page_view_ = nullptr;
    if (counter_ != nullptr) { counter_->setPage(nullptr); }
    delete counterPage_;
    delete counter_;
}

QWidget* ArcadeEpubHost::view() { return view_.data(); }

void ArcadeEpubHost::evaluate(const QString& code, const std::function<void(const QVariant&)>& done)
{
    if (page_view_ == nullptr) { return; }
    page_view_->runJavaScript(code, QWebEngineScript::ApplicationWorld, [done](const QVariant& v) { if (done) { done(v); } });
}

void ArcadeEpubHost::start(const QVariantMap& at)
{
    if (hrefs_.isEmpty()) { emit failed(tr("This book has nothing to show.")); return; }
    if (readerScript().isEmpty()) { emit failed(tr("This book cannot be shown safely on this device.")); return; }
    const QString href = at.value(QStringLiteral("href")).toString();
    const int i = std::max(int(hrefs_.indexOf(href)), 0);
    load(i, href.isEmpty() ? 0 : at.value(QStringLiteral("progression"), 0).toDouble(), false, {}, {});
}

// Opens spine item `index` and shows the page at `progression` (or its last page, or a fragment's).
void ArcadeEpubHost::load(int index, double progression, bool last, const QString& fragment, const std::function<void(bool)>& then)
{
    if (index < 0 || index >= hrefs_.size()) { if (then) { then(false); } return; }
    arm(index, progression, last, fragment, then);
    page_view_->load(QUrl::fromLocalFile(root_ + QLatin1Char('/') + hrefs_.at(index)));
}

// Ready for chapter `index` to finish loading: whoever starts the load (load(), or the engine following a clicked link).
void ArcadeEpubHost::arm(int index, double progression, bool last, const QString& fragment, const std::function<void(bool)>& then)
{
    busy_ = true;
    chapter_ = index;
    lastFind_ = {};
    const int generation = ++generation_;
    loaded_ = [this, generation, progression, last, fragment, then](bool ok) {
        if (generation != generation_) { return; }   // another load overtook this one
        if (!ok) { busy_ = false; emit failed(tr("This chapter could not be shown.")); if (then) { then(false); } return; }
        laidOut([this, generation, progression, last, fragment, then](int pages) {
            if (generation != generation_) { return; }
            pages_ = pages;
            // The chapter's spine step, as CFIs write it (the package's spine its third child): the Mac's `spineStep`.
            evaluate(QStringLiteral("inkwyn.watch('/6/%1')").arg(2 * (chapter_ + 1)), {});
            applyMarks();
            auto finish = [this, then](int p) {
                show(p, [this, then] {
                    if (!again() && (countedSize_ != view_->size() || countedScale_ != scale_)) { count(); }
                    if (then) { then(true); }
                });
            };
            if (last) { finish(pages_ - 1); }
            else if (!fragment.isEmpty()) {
                evaluate(QStringLiteral("inkwyn.fragmentPage(%1)").arg(jsString(fragment)),
                         [this, finish](const QVariant& v) { finish(std::clamp(v.toInt(), 0, pages_ - 1)); });
            } else { finish(pageAt(progression)); }
        });
    };
}

void ArcadeEpubHost::laidOut(const std::function<void(int)>& then, int tries)
{
    const bool dark = view_->palette().color(QPalette::Window).lightness() < 128;
    // ⚠️ No answer means the Reader's script is not in the page yet (seen on CI's Qt 6.4 after a chapter change): ask again
    // shortly rather than call the chapter one page, which made its first page the book's last and the work "read".
    const int generation = generation_;
    evaluate(QStringLiteral("typeof inkwyn === 'object' ? inkwyn.layout(%1, %2, %3) : null")
                 .arg(scale_).arg(dark ? "true" : "false").arg(fixed_ ? "true" : "false"),
             [this, then, tries, generation](const QVariant& v) {
                 if (generation != generation_) { return; }
                 if (!v.isValid() && tries < 40) {
                     QTimer::singleShot(50, this, [this, then, tries, generation] { if (generation == generation_) { laidOut(then, tries + 1); } });
                     return;
                 }
                 then(std::max(v.toInt(), 1));
             });
    if (filtered_ == nullptr && view_->focusProxy() != nullptr) {   // the keys and the wheel reach the render widget
        filtered_ = view_->focusProxy();
        filtered_->installEventFilter(this);
    }
}

int ArcadeEpubHost::pageAt(double progression) const
{
    return std::clamp(int(std::floor(progression * pages_ + 1e-6)), 0, pages_ - 1);
}

void ArcadeEpubHost::show(int page, const std::function<void()>& then)
{
    page_ = std::clamp(page, 0, pages_ - 1);
    // SP-288 CI (Qt 6.4): a turn past a chapter's last page can start the next chapter's load before this answer comes back;
    // reporting then paired the NEW chapter with the OLD page — the book's last page — and the work was saved as read.
    const int generation = generation_;
    evaluate(QStringLiteral("inkwyn.go(%1)").arg(page_), [this, then, generation](const QVariant&) {
        if (generation != generation_) { return; }   // a load overtook this page; it reports its own
        report();
        if (then) { then(); }
    });
}

void ArcadeEpubHost::turn(int by)
{
    if (busy_) { return; }
    if (by > 0) {
        if (page_ < pages_ - 1) { show(page_ + 1); }
        else if (chapter_ < hrefs_.size() - 1) { load(chapter_ + 1, 0, false, {}, {}); }
    } else {
        if (page_ > 0) { show(page_ - 1); }
        else if (chapter_ > 0) { load(chapter_ - 1, 0, true, {}, {}); }
    }
}

void ArcadeEpubHost::setScale(double scale)
{
    if (scale_ == scale) { return; }
    scale_ = scale;
    relayout();
}

// The size or the text size changed: the same place, re-paginated.
void ArcadeEpubHost::relayout()
{
    // [SP-314] I-0451: a size changed while a page is being laid out is not dropped: `again()` lays it out.
    if (busy_) { stale_ = true; return; }
    if (page_view_->url().isEmpty()) { return; }
    busy_ = true;
    laidOut([this](int pages) {
        // Read now, not before: a match or a note can have been shown while this was laid out, and the old place would undo it.
        const double progression = double(page_) / double(pages_);
        pages_ = pages;
        applyMarks();   // the fallback's boxes move with the text
        show(pageAt(progression), [this] {
            if (again()) { return; }
            if (countedSize_ != view_->size() || countedScale_ != scale_) { count(); }
        });
    });
}

// A layout has ended: whether the size changed under it, and it starts again.
bool ArcadeEpubHost::again()
{
    busy_ = false;
    if (!std::exchange(stale_, false)) { return false; }
    relayout();
    return true;
}

// Q3: the whole-book fraction, each chapter weighed by its size.
double ArcadeEpubHost::fractionThrough(double through) const
{
    qint64 total = 0, before = 0;
    for (int i = 0; i < bytes_.size(); ++i) {
        total += bytes_.at(i);
        if (i < chapter_) { before += bytes_.at(i); }
    }
    return std::min((double(before) + through * double(bytes_.value(chapter_))) / double(std::max<qint64>(total, 1)), 1.0);
}

void ArcadeEpubHost::report()
{
    emit moved({{QStringLiteral("href"), hrefs_.value(chapter_)}, {QStringLiteral("progression"), double(page_) / double(pages_)}},
               fractionThrough(double(page_ + 1) / double(pages_)), chapter_ == hrefs_.size() - 1 && page_ == pages_ - 1, label());
}

// Never loads: loading from inside the engine's navigation check traps Chromium, and refusing a link to load it here
// leaves the refused navigation's loadFinished(false) to land on the new chapter (both the SP-290 live pass's crash).
bool ArcadeEpubHost::followClicked(const QString& href, const QString& fragment)
{
    const int i = int(hrefs_.indexOf(href));
    if (i < 0) { return false; }
    remember();
    if (i == chapter_ && !fragment.isEmpty()) {
        QMetaObject::invokeMethod(this, [this, href, fragment] { follow(href, fragment); }, Qt::QueuedConnection);
        return false;
    }
    arm(i, 0, false, fragment, {});
    return true;
}

void ArcadeEpubHost::follow(const QString& href, const QString& fragment)
{
    const int i = int(hrefs_.indexOf(href));
    if (i < 0) { return; }
    if (i == chapter_ && !fragment.isEmpty()) {
        evaluate(QStringLiteral("inkwyn.fragmentPage(%1)").arg(jsString(fragment)), [this](const QVariant& v) { show(v.toInt()); });
    } else {
        load(i, 0, false, fragment, {});
    }
}

// ---- Find… (Q9 of SP-271): this chapter from the page shown, then the others in order, round to here -----------------------

void ArcadeEpubHost::find(const QString& query, bool forward, const std::function<void(bool)>& done)
{
    if (busy_) { done(false); return; }
    evaluate(QStringLiteral("inkwyn.matchPages(%1)").arg(jsString(query)), [this, query, forward, done](const QVariant& v) {
        QList<int> here;
        for (const QVariant& p : v.toList()) { here.append(p.toInt()); }
        int index = -1;
        if (lastFind_.query == query && lastFind_.chapter == chapter_) { index = lastFind_.index + (forward ? 1 : -1); }
        else if (forward) { for (int i = 0; i < here.size(); ++i) { if (here.at(i) >= page_) { index = i; break; } } }
        else { for (int i = int(here.size()) - 1; i >= 0; --i) { if (here.at(i) <= page_) { index = i; break; } } }
        if (index >= 0 && index < here.size()) { selectMatch(query, index, done); return; }
        findFrom(query, forward, 1, done);
    });
}

void ArcadeEpubHost::findFrom(const QString& query, bool forward, int step, const std::function<void(bool)>& done)
{
    const int n = int(hrefs_.size());
    for (; step <= n; ++step) {
        const int i = ((chapter_ + (forward ? step : -step)) % n + n) % n;
        if (!chapterContains(i, query)) { continue; }
        load(i, 0, false, {}, [this, query, forward, step, done](bool ok) {
            if (!ok) { findFrom(query, forward, step + 1, done); return; }
            evaluate(QStringLiteral("inkwyn.matchPages(%1)").arg(jsString(query)), [this, query, forward, step, done](const QVariant& v) {
                const int count = int(v.toList().size());
                if (count == 0) { findFrom(query, forward, step + 1, done); return; }
                selectMatch(query, forward ? 0 : count - 1, done);
            });
        });
        return;
    }
    done(false);
}

void ArcadeEpubHost::selectMatch(const QString& query, int n, const std::function<void(bool)>& done)
{
    evaluate(QStringLiteral("inkwyn.select(%1, %2)").arg(jsString(query)).arg(n), [this, query, n, done](const QVariant& v) {
        const int p = v.isValid() ? v.toInt() : -1;
        if (p < 0) { done(false); return; }
        lastFind_ = {query, chapter_, n};
        show(p, [done] { done(true); });
    });
}

// Whether a chapter's text holds `query` — read from the unpacked file, its markup dropped, without loading it.
bool ArcadeEpubHost::chapterContains(int index, const QString& query) const
{
    QFile f(root_ + QLatin1Char('/') + hrefs_.value(index));   // boundary-ok: the book's own chapter (shown by the Reader anyway), read only to find text (SP-271 Q9, as the Mac)
    if (!f.open(QIODevice::ReadOnly)) { return false; }
    static const QRegularExpression tags(QStringLiteral("<[^>]*>"));
    QString text = QString::fromUtf8(f.readAll()).replace(tags, QStringLiteral(" "));
    text.replace(QStringLiteral("&amp;"), QStringLiteral("&")).replace(QStringLiteral("&nbsp;"), QStringLiteral(" "))
        .replace(QStringLiteral("&#160;"), QStringLiteral(" "));
    return text.contains(query, Qt::CaseInsensitive);
}

// ---- Turning: the keys, and the wheel a page per notch (the Mac's paged reader) ------------------------------------------

// ── SP-289 (T-0878): marks ────────────────────────────────────────────────────────────────────────────────────────────────

void ArcadeEpubHost::target(const std::function<void(const QVariantMap&)>& done)
{
    if (busy_) { done({}); return; }
    const QString href = hrefs_.value(chapter_);
    evaluate(QStringLiteral("inkwyn.selectionInfo()"), [this, href, done](const QVariant& v) {
        const QVariantMap d = v.toMap();
        const QString cfi = d.value(QStringLiteral("cfi")).toString();
        if (cfi.isEmpty() || href != hrefs_.value(chapter_)) { done({}); return; }
        const int page = d.value(QStringLiteral("page"), page_).toInt();
        done({{QStringLiteral("locator"), QVariantMap{{QStringLiteral("href"), href}, {QStringLiteral("cfi"), cfi}}},
              {QStringLiteral("fraction"), fractionThrough(double(page) / double(pages_))},
              {QStringLiteral("excerpt"), d.value(QStringLiteral("text")).toString()}});
    });
}

void ArcadeEpubHost::bookmark(const std::function<void(const QVariantMap&)>& done)
{
    const QString href = hrefs_.value(chapter_);
    const double progression = double(page_) / double(pages_);
    evaluate(QStringLiteral("inkwyn.firstVisibleCfi()"), [href, progression, done](const QVariant& v) {
        QVariantMap at{{QStringLiteral("href"), href}, {QStringLiteral("progression"), progression}};
        if (!v.toString().isEmpty()) { at.insert(QStringLiteral("cfi"), v.toString()); }
        done(at);
    });
}

void ArcadeEpubHost::drawMarks(const QVariantList& marks)
{
    marks_ = marks;
    if (!busy_ && !page_view_->url().isEmpty()) { applyMarks(); }
}

// This chapter's marks, to the script; the Mac's CSS for the engines that draw highlights, each mark's fill for those that do not.
void ArcadeEpubHost::applyMarks(const std::function<void()>& then)
{
    const QString href = hrefs_.value(chapter_);
    QJsonArray list;
    for (const QVariant& v : std::as_const(marks_)) {
        const QVariantMap m = v.toMap(), at = m.value(QStringLiteral("locator")).toMap();
        const QString kind = m.value(QStringLiteral("kind")).toString();
        if (kind == QLatin1String("bookmark") || at.value(QStringLiteral("href")).toString() != href || at.value(QStringLiteral("cfi")).toString().isEmpty()) { continue; }
        list.append(QJsonObject{{QStringLiteral("id"), m.value(QStringLiteral("markID")).toString()}, {QStringLiteral("kind"), kind},
                                {QStringLiteral("cfi"), at.value(QStringLiteral("cfi")).toString()},
                                {QStringLiteral("noted"), !m.value(QStringLiteral("note")).toString().isEmpty()},
                                {QStringLiteral("fill"), ArcadeReader::kindFill(kind)}});
    }
    QString css;
    for (const QString& k : {QStringLiteral("highlight"), QStringLiteral("annotation"), QStringLiteral("quotation"), QStringLiteral("citation")}) {
        css += QStringLiteral("::highlight(inkwyn-%1){background-color:%2}").arg(k, ArcadeReader::kindFill(k));
    }
    css += QStringLiteral("::highlight(inkwyn-noted){text-decoration:underline dotted 1.5px;text-underline-offset:3px}");
    evaluate(QStringLiteral("inkwyn.drawMarks(%1, %2)").arg(QString::fromUtf8(QJsonDocument(list).toJson(QJsonDocument::Compact)), jsString(css)),
             [then](const QVariant&) { if (then) { then(); } });
}

void ArcadeEpubHost::showCfi(const QString& cfi)
{
    evaluate(QStringLiteral("inkwyn.pageOfCfi(%1)").arg(jsString(cfi)), [this](const QVariant& v) {
        if (v.toInt() >= 0) { show(std::min(v.toInt(), pages_ - 1)); }
    });
}

// A mark in another chapter: there, on its page (the Mac's).
void ArcadeEpubHost::goTo(const QVariantMap& mark)
{
    const QVariantMap at = mark.value(QStringLiteral("locator")).toMap();
    const int i = int(hrefs_.indexOf(at.value(QStringLiteral("href")).toString()));
    if (i < 0 || busy_) { return; }
    const QString cfi = at.value(QStringLiteral("cfi")).toString();
    const double progression = at.value(QStringLiteral("progression"), 0).toDouble();
    if (i != chapter_) {
        load(i, progression, false, {}, [this, cfi](bool ok) { if (ok && !cfi.isEmpty()) { showCfi(cfi); } });
    } else if (!cfi.isEmpty()) {
        showCfi(cfi);
    } else if (at.contains(QStringLiteral("progression"))) {
        show(pageAt(progression));
    }
}

void ArcadeEpubHost::hitAt(const QPoint& at)
{
    QPointer<QWebEngineView> view = view_;
    evaluate(QStringLiteral("getSelection().isCollapsed ? inkwyn.marksAt(%1, %2) : null").arg(at.x()).arg(at.y()),
             [this, view, at](const QVariant& v) {
                 const QStringList ids = v.toMap().value(QStringLiteral("ids")).toStringList();
                 if (!ids.isEmpty() && !view.isNull()) { emit marksHit(ids, view->mapToGlobal(at)); }
             });
}

bool ArcadeEpubHost::eventFilter(QObject* o, QEvent* e)
{
    if (o == view_ && e->type() == QEvent::Resize) { resizing_.start(); }
    if (o == filtered_ && e->type() == QEvent::MouseButtonPress) { pressAt_ = static_cast<QMouseEvent*>(e)->position().toPoint(); }
    if (o == filtered_ && e->type() == QEvent::MouseButtonRelease && static_cast<QMouseEvent*>(e)->button() == Qt::LeftButton) {
        const QPoint at = static_cast<QMouseEvent*>(e)->position().toPoint();
        if ((at - pressAt_).manhattanLength() < 4) { QTimer::singleShot(0, this, [this, at] { hitAt(at); }); }   // the click lands first
    }
    if (o == filtered_ && e->type() == QEvent::KeyPress) {
        const auto* k = static_cast<QKeyEvent*>(e);
        if (k->modifiers() & (Qt::ControlModifier | Qt::AltModifier)) { return false; }
        switch (k->key()) {
        case Qt::Key_Right: case Qt::Key_PageDown: case Qt::Key_Space: case Qt::Key_Down: turn(1); return true;
        case Qt::Key_Left: case Qt::Key_PageUp: case Qt::Key_Up: turn(-1); return true;
        default: break;
        }
    }
    if (o == filtered_ && e->type() == QEvent::Wheel) {
        const QPoint d = static_cast<QWheelEvent*>(e)->angleDelta();
        wheel_ += std::abs(d.x()) > std::abs(d.y()) ? d.x() : d.y();
        if (std::abs(wheel_) >= 120) { turn(wheel_ < 0 ? 1 : -1); wheel_ = 0; }
        return true;
    }
    return ArcadeReaderHost::eventFilter(o, e);
}

// ---- SP-291: the whole book's pages (I-0422), notes in a popup and Back (I-0423) ----------------------------------------------

// I-0422: "Page n of m" over the whole book, as other readers number it — every chapter laid out at this size and text size in
// a hidden view, in the background. Until the chapters before this one are counted the number is not known.
QString ArcadeEpubHost::label() const
{
    if (hrefs_.size() < 2) { return tr("Page %1 of %2").arg(page_ + 1).arg(pages_); }
    int before = 0, total = 0;
    bool all = counts_.size() == hrefs_.size();
    for (int i = 0; i < hrefs_.size(); ++i) {
        const int n = i == chapter_ ? pages_ : counts_.value(i, -1);
        if (n < 0) {
            if (i < chapter_) { return tr("Counting pages…"); }
            all = false;
            continue;
        }
        if (i < chapter_) { before += n; }
        total += n;
    }
    return all ? tr("Page %1 of %2").arg(before + page_ + 1).arg(total) : tr("Page %1").arg(before + page_ + 1);
}

bool ArcadeEpubHost::counted() const
{
    return counting_ < 0 && counts_.size() == hrefs_.size() && !counts_.contains(-1);
}

void ArcadeEpubHost::count()
{
    ++countGeneration_;
    countLoaded_ = {};
    countedSize_ = view_->size();
    countedScale_ = scale_;
    counts_ = QList<int>(hrefs_.size(), fixed_ ? 1 : -1);   // a fixed layout: a page a chapter
    counting_ = -1;
    if (!fixed_ && hrefs_.size() > 1) {
        if (counter_ == nullptr) {
            counter_ = new QWebEngineView(static_cast<QWidget*>(nullptr));
            counter_->setAttribute(Qt::WA_DontShowOnScreen);
            counterPage_ = new QWebEnginePage(profile_, this);   // the book's profile: the same script, the same refusals
            bookSettings(counterPage_->settings());
            counter_->setPage(counterPage_);
            connect(counterPage_, &QWebEnginePage::loadFinished, this, [this](bool ok) {
                if (auto done = std::exchange(countLoaded_, {})) { done(ok); }
            });
        }
        counter_->resize(countedSize_);
        counter_->show();
        counting_ = 0;
        countNext();
    }
    if (!busy_) { report(); }
}

void ArcadeEpubHost::countNext()
{
    if (counting_ < 0) { return; }
    if (counting_ >= hrefs_.size()) {
        counting_ = -1;
        if (!busy_) { report(); }   // a load under way reports its own, with its own page
        return;
    }
    const int generation = countGeneration_, i = counting_;
    const auto next = [this, generation, i](int pages) {
        if (generation != countGeneration_) { return; }
        counts_[i] = pages;
        ++counting_;
        if (i == chapter_ - 1 && !busy_) { report(); }   // this page's number is known now
        countNext();
    };
    countLoaded_ = [this, generation, next](bool ok) {
        if (generation != countGeneration_) { return; }
        if (!ok) { next(1); return; }
        std::shared_ptr<std::function<void(int)>> ask = std::make_shared<std::function<void(int)>>();
        *ask = [this, generation, next, ask](int tries) {   // as laidOut: no answer yet means the script is not in yet
            counterPage_->runJavaScript(QStringLiteral("typeof inkwyn === 'object' ? inkwyn.layout(%1, false, false) : null").arg(scale_),
                                        QWebEngineScript::ApplicationWorld, [this, generation, next, ask, tries](const QVariant& v) {
                if (generation != countGeneration_) { return; }
                if (!v.isValid() && tries < 40) { QTimer::singleShot(50, this, [ask, tries] { (*ask)(tries + 1); }); return; }
                next(std::max(v.toInt(), 1));
            });
        };
        (*ask)(0);
    };
    counterPage_->load(QUrl::fromLocalFile(root_ + QLatin1Char('/') + hrefs_.at(i)));
}

void ArcadeEpubHost::remember()
{
    QString here = label();
    static const QRegularExpression number(QStringLiteral("^Page (\\d+)"));
    const QRegularExpressionMatch m = number.match(here);
    back_.append({chapter_, double(page_) / double(pages_), m.hasMatch() ? tr("Back to Page %1").arg(m.captured(1)) : tr("Back")});
    emit backChanged(back_.constLast().label);
}

void ArcadeEpubHost::back()
{
    if (back_.isEmpty() || busy_) { return; }
    const Left left = back_.takeLast();
    emit backChanged(back_.isEmpty() ? QString() : back_.constLast().label);
    if (left.chapter == chapter_) { show(pageAt(left.progression)); }
    else { load(left.chapter, left.progression, false, {}, {}); }
}

// The note's link with `?inkwyn-note=<x>,<y>` — its text, from the core, in a popup below the link; a note it cannot read is
// followed instead (Back returns).
void ArcadeEpubHost::showNote(const QUrl& request)
{
    const QUrlQuery query(request);
    const QStringList parts = query.queryItemValue(QStringLiteral("inkwyn-note")).split(QLatin1Char(','));
    if (parts.size() < 2 || view_ == nullptr) { return; }
    QUrl link = request;
    link.setQuery(QString());
    const QString path = QDir::cleanPath(link.toLocalFile());
    if (!path.startsWith(root_ + QLatin1Char('/'))) { return; }
    const QString href = path.mid(root_.size() + 1), fragment = link.fragment();
    if (hrefs_.indexOf(href) < 0) { return; }
    const QString text = ScriviBridge::arcadeEpubNote(root_, href, fragment);
    if (text.isEmpty()) { remember(); follow(href, fragment); return; }

    if (note_ != nullptr) { note_->close(); }
    auto* f = new QFrame(view_, Qt::Popup);
    f->setAttribute(Qt::WA_DeleteOnClose);
    f->setObjectName(QStringLiteral("arcadeReaderNote"));
    f->setFrameShape(QFrame::StyledPanel);
    f->setAccessibleName(tr("Note"));
    auto* l = new QVBoxLayout(f);
    auto* words = new QLabel(text, f);
    words->setObjectName(QStringLiteral("arcadeReaderNoteText"));
    words->setTextFormat(Qt::PlainText);
    words->setWordWrap(true);
    words->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
    words->setFixedWidth(420);
    auto* scroll = new QScrollArea(f);   // a long note scrolls, the popup stays a popup
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidget(words);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    words->adjustSize();
    scroll->setFixedSize(words->width() + scroll->verticalScrollBar()->sizeHint().width(), std::min(words->height(), 320) + 2);
    auto* go = new QPushButton(tr("Go to Note"), f);
    go->setObjectName(QStringLiteral("arcadeReaderGoToNote"));
    connect(go, &QPushButton::clicked, this, [this, f, href, fragment] { f->close(); remember(); follow(href, fragment); });
    l->addWidget(scroll);
    l->addWidget(go, 0, Qt::AlignRight);
    f->adjustSize();
    QPoint at = view_->mapToGlobal(QPoint(parts.at(0).toInt() - f->width() / 2, parts.at(1).toInt() + 6));
    if (const QScreen* screen = view_->screen()) {
        const QRect room = screen->availableGeometry();
        at.setX(std::clamp(at.x(), room.left(), std::max(room.left(), room.right() - f->width())));
        if (at.y() + f->height() > room.bottom()) { at.setY(std::max(room.top(), at.y() - f->height() - 30)); }
    }
    f->move(at);
    f->show();
    go->setFocus();
    note_ = f;
}

