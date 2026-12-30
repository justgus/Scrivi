#include "Spyglass.hpp"

#include "HistoryGate.hpp"
#include "ManuscriptEscapes.hpp"
#include "ManuscriptLayout.hpp"
#include "ManuscriptPresenter.hpp"
#include "ManuscriptTypography.hpp"
#include "ProjectPreferences.hpp"
#include "ReaderLinks.hpp"
#include "TrunkPage.hpp"

#include <QCloseEvent>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QHash>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QLocale>
#include <QMenu>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QSettings>
#include <QShortcut>
#include <QSplitter>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>

namespace {

QString str(const QVariantMap& m, const char* key) { return m.value(QLatin1String(key)).toString(); }

QString when(const QString& iso)
{
    const QDateTime d = QDateTime::fromString(iso, Qt::ISODate);
    return d.isValid() ? QLocale().toString(d.toLocalTime(), QLocale::ShortFormat) : iso;
}

ManuscriptTypography typographyOf(const QVariantMap& settings)
{
    const ManuscriptTypography d;
    const auto value = [&](const char* key, const QVariant& fallback) { return settings.value(QLatin1String(key), fallback); };
    return {value(ProjectPreferences::kTypefaceKey, d.faceName).toString(), value(ProjectPreferences::kTextSizeKey, d.size).toDouble(),
            settings.contains(QLatin1String(ProjectPreferences::kParagraphIndentKey))
                ? ManuscriptTypography::indentFromName(str(settings, ProjectPreferences::kParagraphIndentKey)) : d.indent,
            value(ProjectPreferences::kIndentEmKey, d.indentEm).toDouble()};
}

// The core's reader keeps the backslashes that the manuscript hides [I-0444], where readable marks count them; no mark counts in this one.
void dropEscapes(ScriviBridge::ReaderText& r)
{
    const QVector<int> gone = ManuscriptEscapes::hiddenBackslashes(r.text, false);
    if (gone.isEmpty()) { return; }
    const auto now = [&](int drawn) { return drawn - int(std::ranges::lower_bound(gone, drawn) - gone.begin()); };
    QList<ScriviBridge::ReaderSegment> kept;
    for (const auto& g : std::as_const(r.segments)) {
        const int end = g.drawn + g.length;
        int from = g.drawn;
        const auto take = [&](int to) {
            if (to > from) { auto part = g; part.source += from - g.drawn; part.drawn = now(from); part.length = to - from; kept.append(part); }
        };
        for (auto i = std::ranges::lower_bound(gone, from); i != gone.end() && *i < end; ++i) { take(*i); from = *i + 1; }
        take(end);
    }
    r.segments = kept;
    for (auto& l : r.links) { const int end = now(l.drawn + l.length); l.drawn = now(l.drawn); l.length = end - l.drawn; }
    for (auto& s : r.styles) { const int end = now(s.drawn + s.length); s.drawn = now(s.drawn); s.length = end - s.drawn; }
    for (auto& t : r.targets) { t.drawn = now(t.drawn); }
    QString text;
    text.reserve(r.text.size());
    int from = 0;
    for (const int i : gone) { text += QStringView(r.text).mid(from, i - from); from = i + 1; }
    text += QStringView(r.text).mid(from);
    r.text = text;
}

QPointer<TrunkPage>& mosaicsPage()
{
    static QPointer<TrunkPage> page;
    return page;
}

QHash<QString, QPointer<Spyglass>>& windows()
{
    static QHash<QString, QPointer<Spyglass>> open;
    return open;
}

// Q7: per work, on this device — the revision, the branch it was read on, and the character at the top of the page.
QString keptKey(const QString& projectID) { return QStringLiteral("trunk/spyglass/") + projectID; }

} // namespace

// ---- A page (T-0956) ----------------------------------------------------------------------------------------------------------

struct SpyglassPage::Loaded {
    QString                  error, event, at, text;
    QVariantMap              revisions, settings;
    QByteArray               utf8;
    QList<Scene>             scenes;
    ScriviBridge::ReaderText drawn;
    SpyglassTarget           target;
    QString                  change;   // what the heading says of it
};

namespace {

struct Text { QString id; QByteArray words; };

QList<Text> textsOf(const QVariantMap& work)
{
    const QByteArray all = str(work, "text").toUtf8();
    QList<Text> out;
    for (const QVariant& v : work.value(QStringLiteral("scenes")).toList()) {
        const QVariantMap s = v.toMap();
        out.append({str(s, "sceneID"), all.mid(s.value(QStringLiteral("startUtf8")).toLongLong(), s.value(QStringLiteral("lengthUtf8")).toLongLong())});
    }
    return out;
}

// `t` moved to the words of `now` that `then` does not have; what the heading says of it. Two revisions side by side: only a scene both have,
// and no mark (Q6).
QString toChange(SpyglassTarget& t, const QList<Text>& now, const QList<Text>& then)
{
    const bool beside = t.beside;
    QHash<QString, QByteArray> before;
    for (const Text& s : then) { before.insert(s.id, s.words); }
    const Text* to = nullptr;
    int changed = 0, both = 0;
    for (const Text& s : now) {
        const auto old = before.constFind(s.id);
        if (old != before.constEnd()) { ++both; if (*old == s.words) { continue; } }
        ++changed;
        if ((!beside || old != before.constEnd()) && (to == nullptr || s.id == t.sceneID)) { to = &s; }
    }
    if (to == nullptr) { return changed == 0 && both == then.size() ? (beside ? QObject::tr("the same words") : QObject::tr("no words changed")) : QString(); }
    const QByteArray old = before.value(to->id), &words = to->words;
    const qsizetype least = std::min(old.size(), words.size());
    const auto inside = [](const QByteArray& b, qsizetype i) { return i > 0 && i < b.size() && (uchar(b.at(i)) & 0xC0) == 0x80; };   // within a character
    qsizetype from = 0, tail = 0;
    while (from < least && old.at(from) == words.at(from)) { ++from; }
    while (inside(words, from) || inside(old, from)) { --from; }
    while (tail < least - from && old.at(old.size() - 1 - tail) == words.at(words.size() - 1 - tail)) { ++tail; }
    while (tail > 0 && inside(words, words.size() - tail)) { --tail; }
    t.sceneID = to->id;
    t.offsetUtf8 = from;
    t.lengthUtf8 = words.size() - tail - from;
    t.mark = !beside;
    if (beside) { return {}; }
    QStringList said;
    if (t.lengthUtf8 == 0) {   // only taken out: the paragraph it was in, or the one after
        said.append(QObject::tr("words taken out here"));
        qsizetype start = from, end = from;
        while (start < words.size() && words.at(start) == '\n') { ++start; }
        if (start >= words.size()) { start = from; }
        while (start > 0 && words.at(start - 1) != '\n') { --start; }
        end = std::max(from, start);
        while (end < words.size() && words.at(end) != '\n') { ++end; }
        t.offsetUtf8 = start;
        t.lengthUtf8 = end - start;
    }
    if (changed > 1) { said.append(QObject::tr("%1 scenes changed").arg(changed)); }
    return said.join(QStringLiteral(" · "));
}

} // namespace

SpyglassPage::SpyglassPage(QWidget* parent) : QWidget(parent)
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    said_ = new QLabel(this);
    said_->setObjectName(QStringLiteral("spyglassSaid"));
    said_->setTextFormat(Qt::PlainText);
    said_->setWordWrap(true);
    said_->setAlignment(Qt::AlignCenter);
    said_->setMargin(24);
    layout->addWidget(said_, 1);

    // As HallReader: the work's own text laid out by `ManuscriptLayout`, drawn by the presenter, every marker hidden.
    doc_.setDocumentLayout(new ManuscriptLayout(&doc_));
    doc_.setUndoRedoEnabled(false);
    doc_.setDocumentMargin(40);
    view_ = new QPlainTextEdit(this);
    view_->setObjectName(QStringLiteral("spyglassText"));
    view_->setDocument(&doc_);
    view_->setReadOnly(true);
    view_->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
    view_->setFrameShape(QFrame::NoFrame);
    view_->hide();
    layout->addWidget(view_, 1);
    presenter_ = new ManuscriptPresenter(&ScriviBridge::analyzeMarkdown, this);
    presenter_->setHintsEnabled(false, 0, 0);
    links_ = new ReaderLinks(view_, &drawn_, [this](int at) { scrollTo(at); }, this);
    connect(view_->verticalScrollBar(), &QScrollBar::valueChanged, this, &SpyglassPage::moved);
}

// ⚠️ `doc_` is a member, destroyed BEFORE the child widgets: the presenter (which detaches from it) and the view go first.
SpyglassPage::~SpyglassPage()
{
    delete presenter_;
    delete view_;
}

void SpyglassPage::setWork(const QString& path, const QString& title)
{
    path_ = path;
    title_ = title;
    view_->setAccessibleName(tr("%1, the text").arg(title));
}

void SpyglassPage::load(const SpyglassTarget& t, const std::optional<SpyglassTarget>& otherwise)
{
    loading_ = true;
    said_->setText(tr("Reading…"));
    said_->setVisible(view_->isHidden());   // the page being left stays until the next is ready
    const auto l = std::make_shared<Loaded>();
    const int generation = ++generation_;
    HistoryGate::ask(this, true, [l, t, otherwise, path = path_]() -> QVariantMap {
        if (const QVariantMap gone = HistoryGate::missing(path); !gone.isEmpty()) {
            l->error = str(gone, "errorMessage");
            return {};
        }
        ScriviBridge b(ScriviBridge::Identity{.ready = true, .identityID = {}, .personaID = {}, .displayName = {}});   // it only reads
        QVariantMap work;
        const auto read = [&](const SpyglassTarget& at) {
            const QString through = at.through.isEmpty() ? at.eventID : at.through;
            l->target = at;
            l->revisions = b.trunkRevisions(path, through.isEmpty() ? QVariantMap{} : QVariantMap{{QStringLiteral("through"), through}});
            if (!l->revisions.contains(QStringLiteral("sessions"))) { l->error = str(l->revisions, "errorMessage"); return false; }
            l->event = at.eventID.isEmpty() ? str(l->revisions, "current") : at.eventID;
            const QVariantMap w = b.trunkWorkAt(path, l->event);
            if (!w.contains(QStringLiteral("text"))) { l->error = str(w, "errorMessage"); return false; }
            l->error.clear();
            work = w;
            l->text = str(w, "text");
            l->at = str(w, "at");
            l->utf8 = l->text.toUtf8();
            qint64 byte = 0;
            int position = 0;
            for (const QVariant& v : w.value(QStringLiteral("scenes")).toList()) {   // in the text's order
                const QVariantMap s = v.toMap();
                const qint64 start = s.value(QStringLiteral("startUtf8")).toLongLong();
                position += int(QString::fromUtf8(l->utf8.mid(byte, start - byte)).size());
                byte = start;
                l->scenes.append({str(s, "sceneID"), start, s.value(QStringLiteral("lengthUtf8")).toLongLong(), position});
            }
            return true;
        };
        if (!read(t) && !(otherwise && read(*otherwise))) { return {}; }
        l->drawn = ScriviBridge::readerText(l->text);
        dropEscapes(l->drawn);
        if (l->target.change) {
            QString before = l->target.against;
            if (before.isEmpty()) {
                const QVariantList all = l->revisions.value(QStringLiteral("sessions")).toList();
                for (int i = 0; i < all.size(); ++i) {
                    if (str(all.at(i).toMap(), "lastEventID") == l->event) { before = i > 0 ? str(all.at(i - 1).toMap(), "lastEventID") : str(all.at(i).toMap(), "firstEventID"); }
                }
            }
            if (!before.isEmpty() && (before != l->event || l->target.beside)) {
                const QVariantMap then = b.trunkWorkAt(path, before);
                if (then.contains(QStringLiteral("text"))) { l->change = toChange(l->target, textsOf(work), textsOf(then)); }
            }
        }
        l->settings = b.getProjectSettings(path).value(QStringLiteral("document")).toMap();
        return {};
    }, [this, l, generation](const QVariantMap&) {
        if (generation == generation_) { show(*l); }
    });
}

void SpyglassPage::show(Loaded& l)
{
    loading_ = false;
    failure_ = l.error.isEmpty() ? QString() : tr("This work cannot be read now: %1").arg(l.error);
    view_->setVisible(failure_.isEmpty());
    said_->setVisible(!failure_.isEmpty());
    said_->setText(failure_);
    if (!failure_.isEmpty()) { emit loaded(); return; }

    presenter_->attach(nullptr);
    eventID_ = l.event;
    at_ = l.at;
    change_ = l.change;
    changedScene_ = l.target.change ? l.target.sceneID : QString();
    changedAt_ = l.target.offsetUtf8;
    revisions_ = std::move(l.revisions);
    scenes_ = std::move(l.scenes);
    utf8_ = std::move(l.utf8);
    drawn_ = std::move(l.drawn);
    const ManuscriptTypography type = typographyOf(l.settings);
    view_->setExtraSelections({});
    view_->setFont(type.bodyFont());
    doc_.setDefaultFont(type.bodyFont());
    text_ = std::move(l.text);
    doc_.setPlainText(text_);
    presenter_->setParagraphs(type.indent, type.indentEm);
    presenter_->setReaderText(&drawn_);
    presenter_->attach(&doc_);

    int at = std::max(l.target.place, 0);
    const auto scene = std::ranges::find(scenes_, l.target.sceneID, &Scene::id);
    if (scene != scenes_.end()) {
        at = positionOf(*scene, l.target.offsetUtf8);
        const int to = positionOf(*scene, l.target.offsetUtf8 + l.target.lengthUtf8);
        if (l.target.mark && to > at) {
            QTextEdit::ExtraSelection passage;
            passage.cursor = QTextCursor(&doc_);
            passage.cursor.setPosition(at);
            passage.cursor.setPosition(to, QTextCursor::KeepAnchor);
            passage.format.setBackground(QColor(255, 204, 0, 90));
            view_->setExtraSelections({passage});
        }
    }
    view_->setAccessibleDescription(heading());
    // ⚠️ After the presenter's first highlight (the next turn of the event loop), which changes every line's height.
    QTimer::singleShot(0, this, [this, at, generation = generation_] {
        if (generation != generation_) { return; }
        scrollTo(at);
        emit loaded();
    });
}

int SpyglassPage::positionOf(const Scene& s, qint64 utf8) const
{
    return s.start + int(QString::fromUtf8(utf8_.mid(s.startUtf8, std::clamp<qint64>(utf8, 0, s.lengthUtf8))).size());
}

void SpyglassPage::goToScene(const QString& sceneID, qint64 offsetUtf8)
{
    const auto s = std::ranges::find(scenes_, sceneID, &Scene::id);
    if (s != scenes_.end()) { scrollTo(positionOf(*s, offsetUtf8)); }
}

void SpyglassPage::scrollTo(int at)
{
    // Scrolled to the end, then back until the place is visible: the place's line comes to rest at the top.
    view_->verticalScrollBar()->setValue(at <= 0 ? 0 : view_->verticalScrollBar()->maximum());
    QTextCursor c(&doc_);
    c.setPosition(std::clamp(at, 0, std::max(doc_.characterCount() - 1, 0)));
    view_->setTextCursor(c);
    view_->ensureCursorVisible();
}

int SpyglassPage::place() const { return view_->cursorForPosition(QPoint(0, 0)).position(); }

SpyglassTarget SpyglassPage::here() const
{
    if (scenes_.isEmpty()) { return {}; }
    const int at = place();
    const Scene* scene = &scenes_.first();
    for (const Scene& s : scenes_) { if (s.start <= at) { scene = &s; } }
    SpyglassTarget t;
    t.sceneID = scene->id;
    t.offsetUtf8 = std::min<qint64>(text_.mid(scene->start, std::max(at - scene->start, 0)).toUtf8().size(), scene->lengthUtf8);
    return t;
}

// The work's own text there, and each scene it touches (the Mac's `passage`).
QVariantMap SpyglassPage::passage(const QString& projectID) const
{
    const QTextCursor c = view_->textCursor();
    if (!c.hasSelection() || view_->isHidden()) { return {}; }
    const int start = drawn_.sourceAt(drawn_.drawnAt(c.selectionStart(), false), false), end = drawn_.sourceAt(drawn_.drawnAt(c.selectionEnd(), true), true);
    if (end <= start) { return {}; }
    const qint64 from = QStringView(text_).left(start).toUtf8().size(), to = from + QStringView(text_).mid(start, end - start).toUtf8().size();
    QVariantList spans;
    const Scene* first = nullptr;
    for (const Scene& s : scenes_) {
        const qint64 a = std::max(from, s.startUtf8), b = std::min(to, s.startUtf8 + s.lengthUtf8);
        if (a >= b) { continue; }
        if (first == nullptr) { first = &s; }
        spans.append(QVariantMap{{QStringLiteral("sceneID"), s.id}, {QStringLiteral("offsetUtf8"), a - s.startUtf8}, {QStringLiteral("length"), b - a}});
    }
    if (first == nullptr) { return {}; }   // a heading alone
    QVariantMap at = spans.first().toMap();
    at.insert({{QStringLiteral("projectID"), projectID}, {QStringLiteral("workTitle"), title_}, {QStringLiteral("eventID"), eventID_}});
    if (spans.size() > 1) { at.insert(QStringLiteral("scenes"), spans); }
    const QByteArray before = utf8_.left(first->startUtf8);
    if (const qsizetype h = before.lastIndexOf("\n# ") + 1; before.mid(h).startsWith("# ")) {
        const qsizetype line = before.indexOf('\n', h);
        at.insert(QStringLiteral("chapterTitle"), QString::fromUtf8(before.mid(h + 2, line < 0 ? -1 : line - h - 2)));
    }
    return MosaicModel::passageTile(QString::fromUtf8(utf8_.mid(from, to - from)), at);
}

int SpyglassPage::sessionIndex() const
{
    const QVariantList all = sessions();
    int last = -1;
    for (int i = 0; i < all.size(); ++i) {
        const QVariantMap s = all.at(i).toMap();
        if (str(s, "lastEventID") == eventID_) { return i; }
        if (str(s, "firstAt") <= at_) { last = i; }
    }
    return last;
}

void SpyglassPage::setStop(const QString& eventID)
{
    const QVariantMap session = sessions().value(sessionIndex()).toMap();
    const bool inside = !session.isEmpty() && str(session, "lastEventID") != eventID;
    stop_ = inside ? eventID : QString();
    stopSession_ = str(session, "sessionID");
    stopTip_ = tip();
}

QStringList SpyglassPage::stops() const
{
    QStringList out;
    for (const QVariant& v : sessions()) {
        const QVariantMap s = v.toMap();
        if (!stop_.isEmpty() && stopTip_ == tip() && str(s, "sessionID") == stopSession_) { out.append(stop_); }
        out.append(str(s, "lastEventID"));
    }
    return out;
}

QString SpyglassPage::before(const QString& eventID) const { return stops().value(stops().indexOf(eventID) - 1); }

QString SpyglassPage::step(int by) const
{
    const QStringList all = stops();
    if (const qsizetype here = all.indexOf(eventID_); here >= 0) { return all.value(here + by); }
    // Inside a session: Later is its end. Before the first edit: the first.
    const int i = sessionIndex();
    const qsizetype end = i < 0 ? 0 : all.indexOf(str(sessions().at(i).toMap(), "lastEventID"));
    return all.value(by > 0 ? end : end - 1);
}

QString SpyglassPage::heading() const
{
    QStringList parts;
    if (!at_.isEmpty()) { parts.append(tr("As it was %1").arg(when(at_))); }
    for (const QVariant& b : branches()) {
        if (b.toMap().value(QStringLiteral("current")).toBool() && str(b.toMap(), "tipEventID") != tip()) { parts.append(tr("another branch")); }
    }
    if (!change_.isEmpty()) { parts.append(change_); }
    return parts.join(QStringLiteral(" · "));
}

bool SpyglassPage::find(const QString& query, bool forward)
{
    if (query.isEmpty() || view_->isHidden()) { return false; }
    const QTextCursor c = view_->textCursor();
    const int from = c.hasSelection() ? drawn_.drawnAt(forward ? c.selectionEnd() : c.selectionStart(), forward) : drawn_.drawnAt(place(), false);
    const int hit = drawn_.find(query, from, forward);
    if (hit < 0) { return false; }
    QTextCursor found(&doc_);
    found.setPosition(drawn_.sourceAt(hit, false));
    found.setPosition(drawn_.sourceAt(hit + int(query.size()), true), QTextCursor::KeepAnchor);
    view_->setTextCursor(found);
    view_->ensureCursorVisible();
    return true;
}

// ---- The window ----------------------------------------------------------------------------------------------------------------

Spyglass* Spyglass::open(const QString& projectID, const QString& title, const QString& path, const SpyglassTarget& target, const QString& version,
                         const QString& folder)
{
    const QString key = version.isEmpty() ? projectID : version;
    Spyglass* w = find(key);
    if (w == nullptr) {   // open since before the work had another version, or while it had: the same package is the same window
        for (const auto& each : std::as_const(windows())) {
            if (each != nullptr && each->projectID_ == projectID && each->path_ == path) { w = each; }
        }
        if (w != nullptr) { windows().remove(w->key_); }
    }
    const bool already = w != nullptr;
    if (!already) { w = new Spyglass(projectID, title); }
    w->key_ = key;
    windows().insert(key, w);
    w->path_ = path;
    w->setWindowTitle(folder.isEmpty() ? tr("%1 — Spyglass").arg(title) : tr("%1 — %2 — Spyglass").arg(title, folder));
    w->page_->setWork(path, title);
    w->show();
    w->raise();
    w->activateWindow();
    // A Folio opened again while its window is there: it is already where the writer last was.
    if (!already || !target.eventID.isEmpty() || !w->page_->failure().isEmpty()) { w->start(target); }
    return w;
}

Spyglass* Spyglass::find(const QString& key) { return windows().value(key).data(); }

Spyglass::Spyglass(QString projectID, const QString& title) : QWidget(nullptr, Qt::Window), projectID_(std::move(projectID)), title_(title)
{
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowTitle(tr("%1 — Spyglass").arg(title));
    resize(820, 860);
    auto* rows = new QVBoxLayout(this);
    rows->setContentsMargins(0, 0, 0, 0);
    rows->setSpacing(0);

    // SP-299 finding 1: in plain sight above the page, each by name.
    bar_ = new QWidget(this);
    auto* bar = new QHBoxLayout(bar_);
    bar->setContentsMargins(12, 8, 12, 8);
    const auto button = [&](const QString& name, void (Spyglass::*run)()) {
        auto* p = new QPushButton(name, bar_);
        p->setAutoDefault(false);
        connect(p, &QPushButton::clicked, this, run);
        bar->addWidget(p);
        return p;
    };
    bar->addStretch();
    earlier_ = button(tr("Earlier"), &Spyglass::earlier);
    later_ = button(tr("Later"), &Spyglass::later);
    more_ = {button(tr("Revisions"), &Spyglass::showRevisions), button(tr("Branches"), &Spyglass::showBranches),
             button(tr("Compare With…"), &Spyglass::showCompare), button(tr("Return to the Start"), &Spyglass::returnToStart)};
    add_ = new QPushButton(tr("Add to Mosaic…"), bar_);   // as it was selected, a comparison's other side too
    add_->setObjectName(QStringLiteral("spyglassAdd"));
    add_->setAutoDefault(false);
    add_->setMenu(new QMenu(add_));
    connect(add_->menu(), &QMenu::aboutToShow, this, [this] {
        add_->menu()->clear();
        if (SpyglassPage* p = selecting()) { fillAdd(add_->menu(), p); }
    });
    folded_ = new QToolButton(bar_);
    folded_->setObjectName(QStringLiteral("spyglassMore"));
    folded_->setText(tr("Revisions"));
    folded_->setPopupMode(QToolButton::InstantPopup);
    folded_->setFocusPolicy(Qt::StrongFocus);
    auto* menu = new QMenu(folded_);
    for (QPushButton* p : std::as_const(more_)) { menu->addAction(p->text(), p, &QPushButton::click); }
    folded_->setMenu(menu);
    bar->addWidget(folded_);
    bar->addWidget(add_);
    bar->addStretch();
    bar_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);   // it folds; it never holds the window wide
    rows->addWidget(bar_);

    auto* head = new QHBoxLayout;
    head->setContentsMargins(12, 0, 12, 8);
    heading_ = new QLabel(this);
    heading_->setObjectName(QStringLiteral("spyglassHeading"));
    heading_->setTextFormat(Qt::PlainText);
    heading_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    find_ = new QLineEdit(this);
    find_->setPlaceholderText(tr("Find"));
    find_->setAccessibleName(tr("Find in this revision"));
    find_->setClearButtonEnabled(true);
    find_->setMaximumWidth(220);
    notFound_ = new QLabel(tr("Not found"), this);
    notFound_->hide();
    head->addWidget(heading_, 1);
    head->addWidget(notFound_);
    head->addWidget(find_);
    rows->addLayout(head);
    connect(find_, &QLineEdit::returnPressed, this, [this] { findNext(); });
    connect(find_, &QLineEdit::textEdited, notFound_, &QWidget::hide);

    split_ = new QSplitter(Qt::Horizontal, this);
    split_->setChildrenCollapsible(false);
    page_ = new SpyglassPage(split_);
    side_ = new QWidget(split_);
    auto* sl = new QVBoxLayout(side_);
    sl->setContentsMargins(0, 0, 0, 0);
    auto* sh = new QHBoxLayout;
    sh->setContentsMargins(12, 0, 12, 4);
    sideHeading_ = new QLabel(side_);
    sideHeading_->setObjectName(QStringLiteral("spyglassComparedHeading"));
    sideHeading_->setTextFormat(Qt::PlainText);
    sideHeading_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    auto* close = new QPushButton(tr("Close Comparison"), side_);
    close->setAutoDefault(false);
    connect(close, &QPushButton::clicked, this, &Spyglass::closeComparison);
    sh->addWidget(sideHeading_, 1);
    sh->addWidget(close);
    sl->addLayout(sh);
    side_->hide();
    split_->addWidget(page_);
    split_->addWidget(side_);
    rows->addWidget(split_, 1);
    setMinimumSize(520, 420);

    connect(page_, &SpyglassPage::loaded, this, [this] {
        if (page_->failure().isEmpty() && !start_) {   // where a Folio opened is known only now
            start_ = asked_;
            if (asked_.eventID.isEmpty()) {
                start_->eventID = page_->eventID();
                start_->place = page_->place();
            }
            start_->through = page_->tip();
            page_->setStop(start_->eventID);
        }
        refresh();
        keep();
        if (focusWidget() == nullptr) { page_->view()->setFocus(); }
    });
    watch(page_);

    auto* notice = new QFrame(this);
    notice_ = notice;
    notice_->setObjectName(QStringLiteral("spyglassNotice"));
    notice_->setAutoFillBackground(true);
    notice->setFrameShape(QFrame::StyledPanel);
    auto* nl = new QHBoxLayout(notice_);
    noticeText_ = new QLabel(notice_);
    noticeText_->setTextFormat(Qt::PlainText);
    noticeOpen_ = new QPushButton(tr("Open"), notice_);
    noticeOpen_->setAutoDefault(false);
    connect(noticeOpen_, &QPushButton::clicked, this, [this] {
        notice_->hide();
        if (mosaicsPage()) { mosaicsPage()->showMosaic(noticeID_); }
    });
    nl->addWidget(noticeText_);
    nl->addWidget(noticeOpen_);
    notice_->hide();
    noticeFor_.setSingleShot(true);
    noticeFor_.setInterval(6000);
    connect(&noticeFor_, &QTimer::timeout, this, [this] { if (noticeOpen_->hasFocus()) { noticeFor_.start(); } else { notice_->hide(); } });
    if (mosaicsPage()) {   // the Landing Page may not be up to say it
        connect(mosaicsPage()->mosaics(), &MosaicModel::errorRaised, this, [this](const QString& e) { if (std::exchange(adding_, false)) { say(e); } });
    }
    remember_.setSingleShot(true);
    remember_.setInterval(400);
    connect(&remember_, &QTimer::timeout, this, &Spyglass::keep);
    connect(page_, &SpyglassPage::moved, &remember_, qOverload<>(&QTimer::start));

    const auto key = [this](const QKeySequence& k, auto fn) { connect(new QShortcut(k, this), &QShortcut::activated, this, fn); };
    key(QKeySequence::Find, [this] { find_->setFocus(Qt::ShortcutFocusReason); find_->selectAll(); });
    key(QKeySequence(Qt::CTRL | Qt::Key_G), [this] { findNext(true); });
    key(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_G), [this] { findNext(false); });
    key(QKeySequence::Close, [this] { this->close(); });
    refresh();
    fold();
}

void Spyglass::start(const SpyglassTarget& target)
{
    closeComparison();
    notFound_->hide();
    start_.reset();
    asked_ = target;
    asked_.mark = target.lengthUtf8 > 0;
    SpyglassTarget t = asked_;
    if (t.eventID.isEmpty()) {
        const QVariantMap k = QSettings().value(keptKey(key_)).toMap();
        t.eventID = str(k, "eventID");
        t.through = str(k, "through");
        t.place = k.value(QStringLiteral("place"), 0).toInt();
    }
    page_->load(t, asked_);
    refresh();
}

void Spyglass::refresh()
{
    const bool ready = !page_->eventID().isEmpty() && page_->failure().isEmpty();
    heading_->setText(page_->isLoading() ? tr("Reading…") : ready ? page_->heading() : QString());   // a slow drive: it takes seconds
    earlier_->setEnabled(ready && !page_->step(-1).isEmpty());
    later_->setEnabled(ready && !page_->step(1).isEmpty());
    for (QPushButton* p : std::as_const(more_)) { p->setEnabled(ready); }
    more_.last()->setEnabled(start_.has_value());   // the way back from a revision that could not be read
    folded_->setEnabled(ready || start_);
    add_->setEnabled(mosaicsPage() && selecting() != nullptr);
    if (compared_ != nullptr) { sideHeading_->setText(compared_->isLoading() ? tr("Reading…") : compared_->heading()); }
}

void Spyglass::goTo(const QString& eventID, const QString& through, const QString& against)
{
    if (eventID.isEmpty()) { return; }
    SpyglassTarget t = page_->here();
    t.eventID = eventID;
    t.through = through;
    t.change = true;
    t.against = against;
    page_->load(t);
    refresh();
}

// ⚠️ Along the branch being read: from a revision two branches share, Later must not cross to the other one.
// While one is being read there is no knowing what is earlier than it.
void Spyglass::earlier() { step(-1); }
void Spyglass::later() { step(1); }

void Spyglass::step(int by)
{
    if (page_->isLoading()) { return; }
    const QString to = page_->step(by);
    if (!to.isEmpty() && to == page_->stop()) { returnToStart(); return; }   // at its passage, marked, as it opened
    goTo(to, page_->tip(), page_->before(to));
}

void Spyglass::returnToStart()
{
    if (!start_) { return; }
    page_->load(*start_);
    refresh();
}

// ---- Revisions, branches, comparison (T-0957) -------------------------------------------------------------------------------------

// Q3: a scrolling list of dates, newest first — a menu of 458 runs off the screen.
void Spyglass::choose(const QString& title, const QString& verb, const QVariantList& rows, const char* idKey, const QString& current,
                      const std::function<void(const QVariantMap&)>& chosen)
{
    auto* d = new QDialog(this);
    d->setObjectName(QStringLiteral("spyglassList"));
    d->setAttribute(Qt::WA_DeleteOnClose);
    d->setWindowTitle(title);
    d->resize(320, 440);
    auto* layout = new QVBoxLayout(d);
    auto* list = new QListWidget(d);
    list->setAccessibleName(title);
    for (const QVariant& v : rows) {
        const QVariantMap m = v.toMap();
        const bool own = m.value(QStringLiteral("current")).toBool();
        auto* i = new QListWidgetItem(own ? tr("%1 — the work's own").arg(when(str(m, "lastAt"))) : when(str(m, "lastAt")), list);
        i->setData(Qt::UserRole, m);
        if (str(m, idKey) == current) { list->setCurrentItem(i); }
    }
    if (list->currentRow() < 0) { list->setCurrentRow(0); }
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, d);
    QPushButton* go = buttons->addButton(verb, QDialogButtonBox::AcceptRole);
    go->setDefault(true);
    layout->addWidget(list, 1);
    layout->addWidget(buttons);
    const auto take = [d, list, chosen] {
        const QListWidgetItem* i = list->currentItem();
        if (i == nullptr) { return; }
        const QVariantMap m = i->data(Qt::UserRole).toMap();
        d->accept();
        chosen(m);
    };
    connect(list, &QListWidget::itemDoubleClicked, d, take);
    connect(buttons, &QDialogButtonBox::accepted, d, take);   // Return too: the default button's
    connect(buttons, &QDialogButtonBox::rejected, d, &QDialog::reject);
    d->open();
    list->setFocus();
    if (list->currentItem() != nullptr) { list->scrollToItem(list->currentItem(), QAbstractItemView::PositionAtCenter); }
}

void Spyglass::showRevisions()
{
    QVariantList rows = page_->sessions();
    const QString at = str(rows.value(page_->sessionIndex()).toMap(), "lastEventID");
    std::ranges::reverse(rows);
    choose(tr("Revisions"), tr("Read"), rows, "lastEventID", at, [this](const QVariantMap& m) { goTo(str(m, "lastEventID"), page_->tip()); });
}

void Spyglass::showBranches()
{
    choose(tr("Branches"), tr("Read"), page_->branches(), "tipEventID", page_->tip(),
           [this](const QVariantMap& m) { goTo(str(m, "tipEventID"), str(m, "tipEventID")); });
}

void Spyglass::showCompare()
{
    QVariantList rows = page_->sessions();
    const QString earlier = str(rows.value(page_->sessionIndex() - 1).toMap(), "lastEventID");
    std::ranges::reverse(rows);
    choose(tr("Compare With…"), tr("Compare"), rows, "lastEventID", earlier, [this](const QVariantMap& m) { compareWith(str(m, "lastEventID")); });
}

void Spyglass::compareWith(const QString& eventID)
{
    if (eventID.isEmpty() || page_->isLoading()) { return; }
    SpyglassTarget t = page_->here();
    t.eventID = eventID;
    t.through = page_->tip();
    t.change = true;
    t.against = page_->eventID();
    t.beside = true;
    if (compared_ == nullptr) {
        compared_ = new SpyglassPage(side_);
        watch(compared_);
        side_->layout()->addWidget(compared_);
        connect(compared_, &SpyglassPage::loaded, this, [this] {
            if (compared_->failure().isEmpty()) { page_->goToScene(compared_->changedScene(), compared_->changedAt()); }
            refresh();
        });
    }
    compared_->setWork(path_, title_);
    if (side_->isHidden()) {
        side_->show();
        split_->setSizes({width() / 2, width() / 2});
    }
    compared_->load(t);
    refresh();
}

void Spyglass::closeComparison()
{
    if (compared_ == nullptr) { return; }
    side_->hide();
    delete std::exchange(compared_, nullptr);
    refresh();
    sideHeading_->clear();
    page_->view()->setFocus();
}

void Spyglass::findNext(bool forward)
{
    if (find_->text().isEmpty()) { find_->setFocus(Qt::ShortcutFocusReason); return; }
    notFound_->setVisible(!page_->find(find_->text(), forward));
}

// ---- The place kept (T-0958), the bar folded --------------------------------------------------------------------------------------

void Spyglass::keep()
{
    if (page_->isLoading() || page_->eventID().isEmpty() || !page_->failure().isEmpty()) { return; }
    QSettings().setValue(keptKey(key_), QVariantMap{{QStringLiteral("eventID"), page_->eventID()}, {QStringLiteral("through"), page_->tip()},
                                                          {QStringLiteral("place"), page_->place()}});
}

// ---- Add to Mosaic… (SP-309 Q6, T-0961) -------------------------------------------------------------------------------------------

void Spyglass::setMosaics(TrunkPage* page) { mosaicsPage() = page; }

void Spyglass::watch(SpyglassPage* page)
{
    connect(page->view(), &QPlainTextEdit::selectionChanged, this, [this, page] {
        selectedLast_ = page;
        add_->setEnabled(mosaicsPage() && selecting() != nullptr);
    });
    page->view()->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(page->view(), &QWidget::customContextMenuRequested, this, [this, page](const QPoint& at) {
        const std::unique_ptr<QMenu> menu(page->view()->createStandardContextMenu(at));
        if (mosaicsPage() && page->view()->textCursor().hasSelection()) {
            menu->addSeparator();
            fillAdd(menu->addMenu(tr("Add to Mosaic")), page);
        }
        menu->exec(page->view()->viewport()->mapToGlobal(at));
    });
}

SpyglassPage* Spyglass::selecting() const
{
    for (SpyglassPage* p : {selectedLast_.data(), page_, compared_}) {
        if (p != nullptr && p->view()->textCursor().hasSelection()) { return p; }
    }
    return nullptr;
}

void Spyglass::fillAdd(QMenu* menu, SpyglassPage* from)
{
    if (!mosaicsPage()) { return; }
    MosaicModel* m = mosaicsPage()->mosaics();
    m->fillMenu(menu, [this, m, from = QPointer(from)](const QString& mosaic) {
        const QVariantMap tile = from ? from->passage(projectID_) : QVariantMap();
        if (tile.isEmpty()) { say(tr("Only words of the work can be added; a chapter's title alone is not.")); return; }
        adding_ = true;
        m->add(tile, mosaic, [me = QPointer(this)](const MosaicModel::Head& h) {
            if (!me) { return; }
            me->adding_ = false;
            me->say(tr("Added to %1").arg(MosaicModel::nameOf(h)), h.id);
        });
    });
}

void Spyglass::say(const QString& message, const QString& mosaicID)
{
    noticeID_ = mosaicID;
    noticeText_->setText(message);
    noticeOpen_->setVisible(!mosaicID.isEmpty() && mosaicsPage() && mosaicsPage()->window()->isVisible());   // ⛔ never up beside a project window
    notice_->layout()->activate();
    notice_->adjustSize();
    notice_->move((width() - notice_->width()) / 2, height() - notice_->height() - 24);
    notice_->show();
    notice_->raise();
    noticeFor_.start();
}

void Spyglass::fold()
{
    int wide = earlier_->sizeHint().width() + later_->sizeHint().width() + add_->sizeHint().width() + 24 + 8 * bar_->layout()->spacing();
    for (const QPushButton* p : std::as_const(more_)) { wide += p->sizeHint().width(); }
    const bool all = wide <= width();
    for (QPushButton* p : std::as_const(more_)) { p->setVisible(all); }
    folded_->setVisible(!all);
}

void Spyglass::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    fold();
    notice_->move((width() - notice_->width()) / 2, height() - notice_->height() - 24);
}

void Spyglass::closeEvent(QCloseEvent* event)
{
    remember_.stop();
    keep();
    windows().remove(key_);   // closing: a reopen now makes a new window, never this dying one
    QWidget::closeEvent(event);
}
