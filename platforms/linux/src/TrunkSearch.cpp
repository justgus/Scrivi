// The Trunk's search, its results, Discovery and the World criteria (EP-070 S3, SP-307, T-0952–T-0955) — TrunkSurface's other half, as
// HallArrange.cpp is HallSurface's. The Mac's `TrunkModel.search`, `arrange` and `resting`, and `TrunkSearchField` / `TrunkOccurrences`.
#include "TrunkSurface.hpp"

#include "MosaicModel.hpp"
#include "AsyncCall.hpp"
#include "FlowLayout.hpp"
#include "HistoryGate.hpp"
#include "Inscription.hpp"
#include "KeepSettings.hpp"
#include "ScriviBridge.hpp"
#include "Spyglass.hpp"

#include <QAbstractTextDocumentLayout>
#include <QApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QPainter>
#include <QPushButton>
#include <QStyledItemDelegate>
#include <QStyle>
#include <QTextDocument>
#include <QTimer>
#include <QToolButton>
#include <QUuid>
#include <QVBoxLayout>

#include <algorithm>
#include <memory>

using Object = TrunkSurface::Object;

namespace {

// The Mac's keys, on this device.
const QString kQueryKey = QStringLiteral("scrivi.trunk.query.v1"), kOrganizationKey = QStringLiteral("scrivi.trunk.organization.v1"),
              kSeedKey = QStringLiteral("scrivi.trunk.seed.v1"), kCriteriaKey = QStringLiteral("scrivi.trunk.criteria.v1"),
              kRelatedKey = QStringLiteral("scrivi.trunk.related.v1");
constexpr const char* kOrganizations[] = {"discovery", "chronological", "origin"};   // TrunkSurface::Organization's order
constexpr int kTop = 64 + TrunkSurface::kTabs, kPanelWidth = 340, kLimit = 500;

QString str(const QVariantMap& m, const char* key) { return m.value(QLatin1String(key)).toString(); }
QVariantMap map(const QVariantMap& m, const char* key) { return m.value(QLatin1String(key)).toMap(); }

QStringList idsOf(const QVariantList& objects)
{
    QStringList out;
    for (const QVariant& o : objects) { out.append(str(o.toMap(), "objectID")); }
    return out;
}

// The scenes an entry came from.
QStringList scenesOf(const QVariantMap& provenance)
{
    QStringList out{str(provenance, "sceneID")};
    for (const QVariant& s : provenance.value(QStringLiteral("scenes")).toList()) { out.append(str(s.toMap(), "sceneID")); }
    return out;
}

// A retained passage's words with a little of what stands around them, on its own line of the text.
QString around(const QString& sceneText, qint64 offsetUtf8, qint64 length)
{
    const QByteArray bytes = sceneText.toUtf8();
    if (offsetUtf8 < 0 || length <= 0 || offsetUtf8 + length > bytes.size()) { return {}; }
    constexpr int kAround = 80;
    QString before = QString::fromUtf8(bytes.left(offsetUtf8)), after = QString::fromUtf8(bytes.mid(offsetUtf8 + length));
    before = before.mid(before.lastIndexOf(u'\n') + 1);
    after = after.section(u'\n', 0, 0);
    if (before.size() > kAround) { before = QStringLiteral("…") + before.right(kAround).section(u' ', 1); }
    if (after.size() > kAround) { after = after.left(kAround).section(u' ', 0, -2) + QStringLiteral("…"); }
    return before + QString::fromUtf8(bytes.mid(offsetUtf8, length)) + after;
}

// A passage in the panel: its words, those found in bold and the accent, and its citation.
class PassageDelegate : public QStyledItemDelegate
{
public:
    enum Role { Html = Qt::UserRole, Citation };
    using QStyledItemDelegate::QStyledItemDelegate;
    static constexpr int kPad = 8;

    static void lay(QTextDocument& d, const QStyleOptionViewItem& o, const QModelIndex& i, const QPalette& p, bool chosen)
    {
        d.setDefaultFont(o.font);
        d.setDocumentMargin(kPad);
        const QString accent = p.color(chosen ? QPalette::HighlightedText : QPalette::Link).name();
        d.setHtml(i.data(Html).toString().arg(accent) + QStringLiteral("<br><small>") + i.data(Citation).toString() + QStringLiteral("</small>"));
        d.setTextWidth(kPanelWidth - 40);   // the panel's width is fixed: clear of its scroll bar
    }
    QSize sizeHint(const QStyleOptionViewItem& o, const QModelIndex& i) const override
    {
        QTextDocument d;
        lay(d, o, i, o.palette, false);
        return d.size().toSize();
    }
    void paint(QPainter* g, const QStyleOptionViewItem& option, const QModelIndex& i) const override
    {
        QStyleOptionViewItem o = option;
        initStyleOption(&o, i);
        o.text.clear();
        o.widget->style()->drawControl(QStyle::CE_ItemViewItem, &o, g, o.widget);
        const bool chosen = o.state & QStyle::State_Selected;
        QTextDocument d;
        lay(d, option, i, o.palette, chosen);
        QAbstractTextDocumentLayout::PaintContext c;
        c.palette = o.palette;
        c.palette.setColor(QPalette::Text, o.palette.color(chosen ? QPalette::HighlightedText : QPalette::Text));
        g->save();
        g->translate(o.rect.topLeft());
        d.documentLayout()->draw(g, c);
        g->restore();
    }
};

} // namespace

// ---- The field, its line, and the passages --------------------------------------------------------------------------------

void TrunkSurface::buildSearch()
{
    const auto overlay = [this](const char* name) {
        auto* w = new QFrame(this);
        w->setObjectName(QString::fromLatin1(name));
        w->setAutoFillBackground(true);
        w->setFrameShape(QFrame::StyledPanel);
        w->setAttribute(Qt::WA_NoMousePropagation);   // a click or a wheel on it is not the surface's
        return w;
    };
    bar_ = overlay("trunkSearchBar");
    auto* rows = new QVBoxLayout(bar_);
    rows->setContentsMargins(8, 6, 8, 6);
    auto* row = new QHBoxLayout;
    rows->addLayout(row);
    field_ = new QLineEdit(bar_);
    field_->setObjectName(QStringLiteral("trunkSearchField"));
    field_->setPlaceholderText(tr("Search everything ever written"));
    field_->setAccessibleName(tr("Search everything ever written"));
    field_->setText(keep_->preference(kQueryKey).toString());
    connect(field_, &QLineEdit::returnPressed, this, &TrunkSurface::search);
    connect(field_, &QLineEdit::textEdited, this, [this] { queryError_.clear(); showStatus(); });
    const auto button = [&](const QString& text, const QString& name) {
        auto* b = new QToolButton(bar_);
        b->setText(text);
        b->setAccessibleName(name);
        b->setToolTip(name);
        b->setFocusPolicy(Qt::StrongFocus);
        return b;
    };
    matchCase_ = button(QStringLiteral("Aa"), tr("Match Case"));
    matchCase_->setCheckable(true);
    connect(matchCase_, &QToolButton::toggled, this, [this] { if (isQuerying()) { search(); } });
    criteriaButton_ = button(tr("World Criteria"), tr("World Criteria"));
    connect(criteriaButton_, &QToolButton::clicked, this, &TrunkSurface::showCriteria);
    clear_ = button(tr("Clear"), tr("Clear the Search"));
    connect(clear_, &QToolButton::clicked, this, &TrunkSurface::clear);
    row->addWidget(field_, 1);
    row->addWidget(matchCase_);
    row->addWidget(criteriaButton_);
    row->addWidget(clear_);

    auto* line = new QHBoxLayout;
    rows->addLayout(line);
    status_ = new QLabel(bar_);
    status_->setObjectName(QStringLiteral("trunkSearchStatus"));
    status_->setTextFormat(Qt::PlainText);   // a title is the writer's own text
    status_->setWordWrap(true);
    cancel_ = new QPushButton(tr("Cancel"), bar_);
    cancel_->setAccessibleName(tr("Cancel the Search"));
    connect(cancel_, &QPushButton::clicked, this, &TrunkSurface::cancelSearch);
    line->addWidget(status_, 1);
    line->addWidget(cancel_);

    tokens_ = new QWidget(bar_);
    new FlowLayout(tokens_);
    rows->addWidget(tokens_);

    relatedRow_ = new QWidget(bar_);
    auto* rl = new QHBoxLayout(relatedRow_);
    rl->setContentsMargins(0, 0, 0, 0);
    relatedText_ = new QLabel(relatedRow_);
    relatedText_->setTextFormat(Qt::PlainText);
    relatedText_->setWordWrap(true);
    auto* all = new QPushButton(tr("Show All"), relatedRow_);
    connect(all, &QPushButton::clicked, this, [this] { showRelated({}); });
    rl->addWidget(relatedText_, 1);
    rl->addWidget(all);
    rows->addWidget(relatedRow_);

    panel_ = overlay("trunkPassages");
    auto* pl = new QVBoxLayout(panel_);
    panelTitle_ = new QLabel(panel_);
    panelTitle_->setTextFormat(Qt::PlainText);
    panelTitle_->setWordWrap(true);
    QFont bold = panelTitle_->font();
    bold.setBold(true);
    panelTitle_->setFont(bold);
    passages_ = new QListWidget(panel_);
    passages_->setObjectName(QStringLiteral("trunkPassagesList"));
    passages_->setAccessibleName(tr("Passages"));
    passages_->setItemDelegate(new PassageDelegate(passages_));
    passages_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    passages_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    passages_->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(passages_, &QWidget::customContextMenuRequested, this, [this](const QPoint& at) {
        const QListWidgetItem* under = passages_->itemAt(at);   // none under the keyboard's menu key: the chosen one
        const int i = under != nullptr ? passages_->row(under) : passages_->currentRow();
        if (i < 0) { return; }
        QMenu menu(this);
        menu.addAction(tr("Retain in the Trunk"), this, [this, i] { retain(i); });
        menu.addAction(tr("See It in the Spyglass"), this, [this, i] { lookAt(i); });
        addToMosaicMenu(&menu, [this, from = passageAt(i)](const QString& mosaic) {
            mosaics_->addPassage(from, mosaic, [this](const MosaicModel::Head& h) { emit addedToMosaic(h.id, MosaicModel::nameOf(h)); });
        });
        menu.exec(passages_->viewport()->mapToGlobal(under != nullptr ? at : passages_->visualItemRect(passages_->item(i)).center()));
    });
    connect(passages_, &QListWidget::itemActivated, this, [this](QListWidgetItem* i) { lookAt(passages_->row(i)); });
    panelMore_ = new QLabel(panel_);
    pl->addWidget(panelTitle_);
    pl->addWidget(passages_, 1);
    pl->addWidget(panelMore_);
    panel_->hide();

    const QString organized = keep_->preference(kOrganizationKey).toString();
    for (int i = 0; i < int(std::size(kOrganizations)); ++i) {
        if (organized == QLatin1String(kOrganizations[i])) { organization_ = Organization(i); }
    }
    seed_ = keep_->preference(kSeedKey, QStringLiteral("the Trunk")).toString();
    criteria_ = keep_->preference(kCriteriaKey).toList();
    related_ = keep_->preference(kRelatedKey).toString();
    showStatus();
}

QRectF TrunkSurface::view() const
{
    const double right = panel_ != nullptr && !panel_->isHidden() ? kPanelWidth : 0;
    return {0, double(kTop), std::max(1.0, width() - right), std::max(1.0, double(height() - kTop - footRoom_))};
}

void TrunkSurface::placeOverlays()
{
    footRoom_ = Inscription::footRoom();
    if (panel_ == nullptr) { return; }
    constexpr int kButton = 180;   // clear of the destination menu
    const int w = std::clamp(width() - kButton - 16, 200, 560);
    bar_->layout()->activate();   // its inner rows keep the height of the text before, else (SP-307 live pass, step 5)
    const int h = bar_->layout()->hasHeightForWidth() ? bar_->layout()->totalHeightForWidth(w) : bar_->sizeHint().height();
    bar_->setGeometry(std::max(kButton, (width() - w) / 2), 10 + kTabs, w, h);
    const int left = width() - kPanelWidth, top = bar_->geometry().right() >= left ? std::max(kTop, bar_->geometry().bottom() + 6) : kTop;
    panel_->setGeometry(left, top, kPanelWidth, std::max(1, height() - top));
}

void TrunkSurface::showStatus()
{
    QString line = queryError_;
    if (line.isEmpty() && isSearching()) {
        line = searching_.isEmpty() ? tr("Searching the Trunk…") : tr("Searching “%1”…").arg(searching_);
    }
    if (line.isEmpty()) {
        QStringList lines;
        if (isQuerying()) {
            qint64 passages = 0;
            for (const Object& o : std::as_const(objects_)) { passages += o.occurrences; }
            lines.append(passages == 0 ? tr("Nothing matches.") : passages == 1 ? tr("1 passage") : tr("%1 passages").arg(passages));
            QStringList not_;
            for (const Finds& f : finds_) {
                if (!f.unavailable.isEmpty()) { not_.append(QStringLiteral("%1 (%2)").arg(labelOf(f.projectID), f.unavailable)); }
            }
            if (!not_.isEmpty()) { lines.append(tr("Could not search: %1").arg(not_.join(QStringLiteral(", ")))); }
            if (!notSearched_.isEmpty()) { lines.append(tr("Cancelled. Not searched: %1").arg(notSearched_.join(QStringLiteral(", ")))); }
        } else if (!unprofiled_.isEmpty()) {
            lines.append(tr("Placed without their World objects: %1").arg(unprofiled_.join(QStringLiteral(", "))));
        }
        if (!said_.isEmpty()) { lines.append(said_); }
        line = lines.join(u'\n');
    }
    status_->setText(line);
    status_->setVisible(!line.isEmpty());
    cancel_->setVisible(isSearching());
    const bool related = held_.contains(related_);
    clear_->setVisible(isQuerying() || !field_->text().isEmpty() || !criteria_.isEmpty() || related);

    if (const QString shows = idsOf(criteria_).join(u'\n'); shows != tokensShow_ || shows.isEmpty()) {
        tokensShow_ = shows;
        const bool had = tokens_->isAncestorOf(QApplication::focusWidget());
        while (QLayoutItem* i = tokens_->layout()->takeAt(0)) {
            i->widget()->hide();
            i->widget()->deleteLater();   // it may be the one just pressed
            delete i;
        }
        for (const QVariant& c : std::as_const(criteria_)) {
            const QVariantMap o = c.toMap();
            auto* t = new QToolButton(tokens_);
            t->setText(str(o, "displayName") + QStringLiteral("  ×"));
            t->setAccessibleName(tr("Remove the criterion %1").arg(str(o, "displayName")));
            t->setFocusPolicy(Qt::StrongFocus);
            connect(t, &QToolButton::clicked, this, [this, o] { setCriterion(o, false); });
            tokens_->layout()->addWidget(t);
            t->show();
        }
        if (had) { field_->setFocus(); }
    }
    tokens_->setVisible(!criteria_.isEmpty());
    if (related) {
        const auto it = std::ranges::find(resting_, related_, &Object::id);
        if (it != resting_.end()) {
            relatedText_->setText((it->kind == Object::Kind::Folio ? tr("Related to %1") : tr("Related to a passage from %1")).arg(it->title));
        }
    }
    relatedRow_->setVisible(related);
    placeOverlays();
}

void TrunkSurface::updatePanel()
{
    const Object* o = find(selected_);
    const auto f = std::ranges::find(finds_, selected_, &Finds::projectID);
    const bool show = isQuerying() && o != nullptr && o->kind == Object::Kind::Found && f != finds_.end();
    if (show == panel_->isHidden()) {   // what is seen stays where it is on the screen, though the view's centre moves
        const bool had = panel_->isAncestorOf(QApplication::focusWidget());
        const QPointF was = origin();
        panel_->setVisible(show);
        const QPointF at = (view().center() - was) / camera_.zoom;
        camera_.x = at.x();
        camera_.y = at.y();
        if (had && !show) { setFocus(); }
        emit viewChanged();
    }
    const QString shows = show ? QStringLiteral("%1 %2").arg(searchGeneration_).arg(selected_) : QString();
    if (shows == panelShows_) { return; }
    panelShows_ = shows;
    passages_->clear();
    if (!show) { return; }
    panelTitle_->setText(called(o->title, o->folder, QStringLiteral(" — ")));
    for (const QVariant& v : f->results) {
        const QVariantMap r = v.toMap(), m = map(r, "match"), n = map(r, "occurrences");
        QStringList cited{str(r, "chapterTitle"), str(r, "sceneTitle")};
        if (cited.at(1).isEmpty()) {
            cited[1] = r.value(QStringLiteral("inManuscript")).toBool() ? tr("A scene") : tr("A scene no longer in the manuscript");
        }
        if (cited.first().isEmpty()) { cited.removeFirst(); }
        if (const QString d = day(str(map(r, "passage"), "writtenAt")); !d.isEmpty()) { cited.append(tr("written %1").arg(d)); }
        if (const int e = n.value(QStringLiteral("events")).toInt(); e > 1) { cited.append(tr("in %1 versions").arg(e)); }
        if (!n.value(QStringLiteral("inCurrentText")).toBool()) { cited.append(tr("no longer in the work")); }
        const QString cite = cited.join(QStringLiteral(" · "));
        // The colour is filled in as it is drawn: the only %1, whatever the writer wrote.
        const auto safe = [](const QString& s) { return s.toHtmlEscaped().replace(u'%', QStringLiteral("&#37;")).replace(u'\n', u' '); };
        auto* i = new QListWidgetItem(passages_);
        i->setData(PassageDelegate::Html, safe(str(m, "before")) + QStringLiteral("<b><font color=\"%1\">") + safe(str(m, "text"))
                                              + QStringLiteral("</font></b>") + safe(str(m, "after")));
        i->setData(PassageDelegate::Citation, cite.toHtmlEscaped());
        i->setData(Qt::AccessibleTextRole, str(m, "before") + str(m, "text") + str(m, "after") + QStringLiteral(". ") + cite);
    }
    const qint64 more = f->total - f->results.size();
    panelMore_->setText(tr("And %1 more").arg(more));
    panelMore_->setVisible(more > 0);
}

void TrunkSurface::setSelected(const QString& id)
{
    selected_ = id;
    updatePanel();
}

void TrunkSurface::showPassages(const QString& projectID)
{
    select(projectID);
    if (panel_->isHidden() || passages_->count() == 0) { return; }
    if (passages_->currentRow() < 0) { passages_->setCurrentRow(0); }
    passages_->setFocus();
}

QString TrunkSurface::titleOf(const QString& projectID) const { return titleOf(*keep_, projectID); }

QString TrunkSurface::titleOf(const KeepModel& keep, const QString& projectID)
{
    const KeepModel::Card card = keep.card(keep.work(projectID).id);
    const QString title = card.state == KeepModel::CardState::Ready ? str(card.summary, "title")
                                                                    : QFileInfo(keep.work(projectID).lastPath).completeBaseName();
    return title.isEmpty() ? tr("Untitled") : title;
}

QString TrunkSurface::called(const QString& title, const QString& folder, const QString& between) { return title.isEmpty() || folder.isEmpty() ? title + folder : title + between + folder; }

QString TrunkSurface::labelOf(const QString& id) const { return called(titleOf(id), keep_->folderOf(keep_->work(id)), QStringLiteral(" — ")); }

void TrunkSurface::lookThrough(const KeepModel& keep, const KeepModel::Work& w, const SpyglassTarget& at)
{
    const QString folder = keep.folderOf(w);
    Spyglass::open(w.projectID, titleOf(keep, w.id), w.lastPath, at, folder.isEmpty() ? QString() : w.version, folder);
}

QString TrunkSurface::placeNow(const QString& projectID) const
{
    if (!keep_->work(projectID).setAsideAt.isEmpty()) { return tr("In the Trunk"); }
    return keep_->shelf().contains(projectID) ? tr("On the Shelf") : tr("In the Keep");
}

// ---- The queue (Q4) ---------------------------------------------------------------------------------------------------------

void TrunkSurface::ask(bool search, Call call)
{
    (search ? searches_ : reads_).append(std::move(call));
    runNext();
}

void TrunkSurface::runNext()
{
    if (asking_ || (searches_.isEmpty() && reads_.isEmpty())) { return; }
    const bool search = !searches_.isEmpty();
    const Call c = search ? searches_.takeFirst() : reads_.takeFirst();
    asking_ = true;
    if (search) {
        searching_ = c.projectID.isEmpty() ? QString() : labelOf(c.projectID);
        showStatus();
    }
    HistoryGate::ask(this, false, c.work, [this, done = c.done](const QVariantMap& r) {
        asking_ = false;
        done(r);
        runNext();
    });
}

// ---- The search (T-0952) ----------------------------------------------------------------------------------------------------

void TrunkSurface::focusSearch()
{
    field_->setFocus(Qt::ShortcutFocusReason);
    field_->selectAll();
}

void TrunkSurface::search()
{
    const QString q = field_->text().trimmed();
    if (q.isEmpty()) { endQuery(); return; }
    const bool matchCase = matchCase_->isChecked();
    ScriviBridge b;
    const QVariantMap parsed = b.trunkParseQuery({{QStringLiteral("query"), q}, {QStringLiteral("matchCase"), matchCase}});   // pure
    if (const QVariantMap e = map(parsed, "error"); !e.isEmpty()) {
        endQuery();
        queryError_ = tr("%1 — at character %2").arg(str(e, "message")).arg(e.value(QStringLiteral("column")).toInt() + 1);
        field_->setCursorPosition(int(field_->text().indexOf(q)
                                      + QString::fromUtf8(q.toUtf8().left(e.value(QStringLiteral("offsetUtf8")).toInt())).size()));
        showStatus();
        return;
    }
    dropSearch();
    if (!isQuerying()) { restingCamera_ = camera_; }
    shownQuery_ = q;
    queryError_.clear();
    said_.clear();
    notSearched_.clear();
    finds_.clear();
    entryFinds_.clear();
    keep_->setPreference(kQueryKey, q);

    const QList<KeepModel::Work> works = keep_->works();
    const QStringList chosen = idsOf(criteria_);
    const int generation = searchGeneration_;
    searchLeft_ = int(works.size()) + 1;
    const QVariantMap base{{QStringLiteral("query"), q}, {QStringLiteral("matchCase"), matchCase}, {QStringLiteral("limit"), kLimit}};
    // With criteria: the scenes tied to every one of them, gathered from each work as it is searched. Filled here on the UI thread
    // between the queue's calls, read by the last of them.
    const auto tied = std::make_shared<QVariantList>();
    const Call entries{{}, [root = root_, base, tied, narrowed = !chosen.isEmpty()] {
        QVariantMap ask = base;
        if (narrowed) { ask.insert(QStringLiteral("scenes"), *tied); }
        ScriviBridge b;
        return b.trunkSearchEntries(root, ask);
    }, [this, generation](const QVariantMap& r) {
        if (generation != searchGeneration_) { return; }
        --searchLeft_;
        for (const QVariant& v : r.value(QStringLiteral("results")).toList()) { entryFinds_.insert(str(map(v.toMap(), "entry"), "entryID")); }
        if (!r.contains(QStringLiteral("results"))) { said_ = tr("The passages in the Trunk could not be searched: %1").arg(str(r, "errorMessage")); }
        arrange();
    }};
    // Every one is queued before the first can run, so Cancel can name them all.
    QList<Call> calls;
    if (chosen.isEmpty()) { calls.append(entries); }
    for (const KeepModel::Work& w : works) {
        QVariantMap ask = base;
        ask.insert(QStringLiteral("goneOnly"), w.setAsideAt.isEmpty());   // Q3: what the others still hold is not what is looked for here
        calls.append({w.id, [path = w.lastPath, ask, chosen, unread = tr("its World objects could not be read")]() mutable {
            if (const QVariantMap gone = HistoryGate::missing(path); !gone.isEmpty()) { return gone; }
            ScriviBridge b;
            QVariantList scenes;
            if (!chosen.isEmpty()) {
                const QVariantMap profile = b.trunkWorkProfile(path);
                if (!profile.contains(QStringLiteral("objects"))) { return QVariantMap{{QStringLiteral("errorMessage"), unread}}; }   // never searched unnarrowed
                QHash<QString, QStringList> in;
                for (const QVariant& o : profile.value(QStringLiteral("objects")).toList()) {
                    in.insert(str(o.toMap(), "objectID"), o.toMap().value(QStringLiteral("scenes")).toStringList());
                }
                for (const QString& s : in.value(chosen.first())) {
                    if (std::ranges::all_of(chosen, [&](const QString& c) { return in.value(c).contains(s); })) { scenes.append(s); }
                }
                if (scenes.isEmpty()) { return QVariantMap{{QStringLiteral("results"), QVariantList{}}}; }
                ask.insert(QStringLiteral("scenes"), scenes);
            }
            QVariantMap r = b.trunkSearchWork(path, ask);
            r.insert(QStringLiteral("tied"), scenes);
            return r;
        }, [this, generation, tied, id = w.id](const QVariantMap& r) {
            if (generation != searchGeneration_) { return; }
            --searchLeft_;
            tied->append(r.value(QStringLiteral("tied")).toList());
            Finds f{id, r.value(QStringLiteral("total")).toLongLong(), r.value(QStringLiteral("results")).toList(), {}};
            if (!r.contains(QStringLiteral("results")) && !r.value(QStringLiteral("skipped")).toBool()) {
                f.unavailable = str(r, "errorMessage");
                if (f.unavailable.isEmpty()) { f.unavailable = tr("it could not be read"); }
            }
            finds_.append(f);
            arrange();
        }});
    }
    if (!chosen.isEmpty()) { calls.append(entries); }
    searches_ = calls;
    arrange();
    bringResultsIntoView();
    runNext();
}

// The results lie from the surface's top left on; a camera left elsewhere would show nothing found.
void TrunkSurface::bringResultsIntoView()
{
    const QSizeF room = view().size() / camera_.zoom;
    setCamera({camera_.zoom, room.width() / 2 - kGap, room.height() / 2 - kGap});
}

void TrunkSurface::dropSearch()
{
    ++searchGeneration_;   // the one being read finishes unseen: the core cannot be stopped
    searches_.clear();
    searchLeft_ = 0;
    searching_.clear();
}

void TrunkSurface::cancelSearch()
{
    if (!isSearching()) { return; }
    const QString trunk = tr("the passages in the Trunk");
    if (asking_ && searches_.size() < searchLeft_) { notSearched_.append(searching_.isEmpty() ? trunk : searching_); }
    for (const Call& c : std::as_const(searches_)) { notSearched_.append(c.projectID.isEmpty() ? trunk : labelOf(c.projectID)); }
    dropSearch();
    arrange();
}

// Back to what rests here, and where the camera was. The field keeps what is typed.
void TrunkSurface::endQuery()
{
    dropSearch();
    shownQuery_.clear();
    queryError_.clear();
    said_.clear();
    notSearched_.clear();
    finds_.clear();
    entryFinds_.clear();
    if (keep_->preference(kQueryKey).isValid()) { keep_->setPreference(kQueryKey, {}); }
    arrange();
    if (restingCamera_) { setCamera(*std::exchange(restingCamera_, std::nullopt)); }
}

void TrunkSurface::clear()
{
    field_->clear();
    criteria_.clear();
    related_.clear();
    keep_->setPreference(kCriteriaKey, {});
    keep_->setPreference(kRelatedKey, {});
    endQuery();
}

// One Folio for each work with a match, larger the more it holds, and the passages resting here that match; most first.
QList<Object> TrunkSurface::foundIn(const QList<Object>& resting) const
{
    QList<Object> out;
    for (const Finds& f : finds_) {
        if (f.total == 0) { continue; }
        KeepModel::Work w = keep_->work(f.projectID);
        w.scale = 1;
        Object o{f.projectID, Object::Kind::Found, titleOf(f.projectID), {}, {}, {}, {}, {}, {}};
        o.folder = keep_->folderOf(w);
        o.occurrences = f.total;
        o.growth = 1 + double(std::min<qint64>(f.total, 40)) / 80;
        o.frame = QRectF(QPointF(), keep_->size(w) * o.growth);
        out.append(o);
    }
    for (Object o : resting) {
        if (!entryFinds_.contains(o.id)) { continue; }
        o.occurrences = 1;
        out.append(o);
    }
    std::ranges::sort(out, [](const Object& a, const Object& b) { return a.occurrences != b.occurrences ? a.occurrences > b.occurrences : a.id < b.id; });
    return out;
}

// ---- A passage retained (T-0953) ----------------------------------------------------------------------------------------------

void TrunkSurface::lookAt(int row)
{
    const auto f = std::ranges::find(finds_, selected_, &Finds::projectID);
    if (f == finds_.end() || row < 0 || row >= f->results.size()) { return; }
    const QVariantMap r = f->results.at(row).toMap(), m = map(r, "match");
    SpyglassTarget t;
    t.eventID = str(m, "eventID");
    t.sceneID = str(r, "sceneID");
    t.offsetUtf8 = m.value(QStringLiteral("startUtf8")).toLongLong();
    t.lengthUtf8 = m.value(QStringLiteral("endUtf8")).toLongLong() - t.offsetUtf8;
    lookThrough(*keep_, keep_->work(f->projectID), t);
}

void TrunkSurface::look(const QString& id)
{
    const Object* o = find(id);
    if (o == nullptr) { return; }
    const auto open = [this](const KeepModel::Work& w, const SpyglassTarget& t) {
        if (w.lastPath.isEmpty()) { emit errorRaised(tr("Its work is not in the Keep or the Trunk, so it cannot be read.")); return; }
        lookThrough(*keep_, w, t);
    };
    if (o->kind != Object::Kind::Fragment && o->kind != Object::Kind::Gathering) { open(keep_->work(o->id), {}); return; }
    keep_->findHolding(this, o->from, [open, t = spyglassTargetOf(o->from)](const KeepModel::Work& w) { open(w, t); });
}

QVariantMap TrunkSurface::passageAt(int row) const
{
    const auto f = std::ranges::find(finds_, selected_, &Finds::projectID);
    if (f == finds_.end() || row < 0 || row >= f->results.size()) { return {}; }
    const QVariantMap r = f->results.at(row).toMap(), m = map(r, "match");
    const qint64 from = m.value(QStringLiteral("startUtf8")).toLongLong();
    QVariantMap entry{{QStringLiteral("projectID"), keep_->work(f->projectID).projectID},
                      {QStringLiteral("workTitle"), titleOf(f->projectID)}, {QStringLiteral("eventID"), str(m, "eventID")},
                      {QStringLiteral("sceneID"), str(r, "sceneID")}, {QStringLiteral("offsetUtf8"), from},
                      {QStringLiteral("length"), m.value(QStringLiteral("endUtf8")).toLongLong() - from}};
    for (const char* k : {"chapterTitle", "sceneTitle"}) {
        if (const QString t = str(r, k); !t.isEmpty()) { entry.insert(QString::fromLatin1(k), t); }
    }
    return entry;
}

void TrunkSurface::retain(int row)
{
    QVariantMap entry = passageAt(row);
    if (entry.isEmpty()) { return; }
    entry.insert(QStringLiteral("mode"), QStringLiteral("retained"));   // no text: it stays its work's
    // No time limit: a write already on its way is not stopped by giving up on it, and "failed" would be untrue.
    AsyncCall::run<QVariantMap>(this, [root = root_, entry] {
        ScriviBridge b;
        return b.trunkAdmit(root, entry);
    }, [this](const QVariantMap& r) {
        if (!r.contains(QStringLiteral("entry"))) {
            emit errorRaised(tr("It could not be retained: %1").arg(str(r, "errorMessage")));
            return;
        }
        said_ = tr("Retained in the Trunk.");
        readEntries();
    }, {}, 0);
}

// A retained passage's words are its work's: read from the history there, never kept here.
void TrunkSurface::readWords()
{
    for (const Object& e : std::as_const(entries_)) {
        if (e.mode != QLatin1String("retained") || !words_.value(e.id).isEmpty()) { continue; }
        const QString project = str(e.from, "projectID"), event = str(e.from, "eventID"), scene = str(e.from, "sceneID");
        const qint64 offset = e.from.value(QStringLiteral("offsetUtf8")).toLongLong(), length = e.from.value(QStringLiteral("length")).toLongLong();
        ask(false, {project, [paths = keep_->pathsOf(project), event, scene] { return KeepModel::textAt(paths, event, scene); }, [this, id = e.id, scene, offset, length](const QVariantMap& r) {
            words_.insert(id, around(map(r, "texts").value(scene).toString(), offset, length));
            ++profilesVersion_;
            arrange();
        }});
    }
}

// ---- Discovery (T-0954) ---------------------------------------------------------------------------------------------------------

void TrunkSurface::setOrganization(Organization o)
{
    organization_ = o;
    keep_->setPreference(kOrganizationKey, QString::fromLatin1(kOrganizations[int(o)]));   // `changed` arranges
}

bool TrunkSurface::canRecompose() const { return organization_ == Organization::Discovery && !isQuerying() && !held_.contains(related_); }

void TrunkSurface::recompose()
{
    if (!canRecompose()) { return; }
    seed_ = QUuid::createUuid().toString(QUuid::WithoutBraces);
    keep_->setPreference(kSeedKey, seed_);
}

// The works Discovery needs: those set aside, and those the passages came from. The core answers an unchanged one from memory.
QSet<QString> TrunkSurface::worksHere() const
{
    QSet<QString> works;
    for (const KeepModel::Work& w : keep_->setAsideWorks()) { works.insert(w.id); }
    for (const Object& e : entries_) { for (const KeepModel::Work& w : keep_->versionsOf(str(e.from, "projectID"))) { works.insert(w.id); } }
    return works;
}

void TrunkSurface::readProfiles()
{
    const QSet<QString> needed = worksHere();
    QList<KeepModel::Work> works = keep_->works();
    works.removeIf([&](const KeepModel::Work& w) { return !needed.contains(w.id); });
    QStringList ids;
    for (const KeepModel::Work& w : std::as_const(works)) { ids.append(w.version); }
    ids.sort();
    if (const QString key = u'\n' + ids.join(u'\n'); key == neededKey_) { return; } else { neededKey_ = key; }
    unprofiled_.clear();
    for (const KeepModel::Work& w : std::as_const(works)) {
        ask(false, {w.id, [path = w.lastPath] {
            if (const QVariantMap gone = HistoryGate::missing(path); !gone.isEmpty()) { return gone; }
            ScriviBridge b;
            return b.trunkWorkProfile(path);
        }, [this, id = w.id](QVariantMap r) {
            r.remove(QStringLiteral("index"));
            if (!r.contains(QStringLiteral("objects"))) {
                if (!unprofiled_.contains(titleOf(id))) { unprofiled_.append(titleOf(id)); }
                r.clear();
            }
            if (profiles_.value(id) == r) { showStatus(); update(); return; }
            profiles_.insert(id, r);
            tied_.clear();
            ++profilesVersion_;
            arrange();
        }});
    }
}

// A work's own; a passage's are those tied to a scene it came from.
QVariantList TrunkSurface::worldObjects(const Object& o) const
{
    if (o.kind == Object::Kind::Folio) { return profiles_.value(o.id).value(QStringLiteral("objects")).toList(); }
    const QStringList scenes = scenesOf(o.from);
    QVariantList out;
    for (const KeepModel::Work& w : keep_->versionsOf(str(o.from, "projectID"))) {   // the first version with anything of its scenes
        for (const QVariant& v : profiles_.value(w.id).value(QStringLiteral("objects")).toList()) {
            const QStringList in = v.toMap().value(QStringLiteral("scenes")).toStringList();
            if (std::ranges::any_of(scenes, [&](const QString& s) { return in.contains(s); })) { out.append(v); }
        }
        if (!out.isEmpty()) { break; }
    }
    return out;
}

// Asks the core for the resting order, when anything it depends on has changed.
void TrunkSurface::discover()
{
    if (!loaded_) { return; }
    QVariantMap weights;
    const char* const names[] = {"relational", "lexical", "chance"};   // kTrunkWeights' order
    QStringList key = held_;
    for (int i = 0; i < 3; ++i) {
        const KeepSettings::TrunkWeight& w = KeepSettings::kTrunkWeights[i];
        const int v = keep_->preference(QString::fromLatin1(w.key), w.fallback).toInt();
        weights.insert(QString::fromLatin1(names[i]), v);
        key.append(QString::number(v));
    }
    const QString related = held_.contains(related_) ? related_ : QString();
    key << seed_ << related << QString::number(profilesVersion_) << idsOf(criteria_);
    const QString now = key.join(u'\n');
    if (now == discoverKey_) { return; }
    discoverKey_ = now;
    discovering_ = true;
    QVariantList objects;
    for (const Object& o : std::as_const(resting_)) {
        QVariantMap in{{QStringLiteral("id"), o.id}, {QStringLiteral("objects"), idsOf(tied_.value(o.id))}};
        if (o.kind == Object::Kind::Folio) { in.insert(QStringLiteral("words"), profiles_.value(o.id).value(QStringLiteral("words")).toMap()); }
        else { in.insert(QStringLiteral("text"), o.text); }
        objects.append(in);
    }
    QVariantMap input{{QStringLiteral("objects"), objects}, {QStringLiteral("weights"), weights}, {QStringLiteral("seed"), seed_}};
    if (!criteria_.isEmpty()) { input.insert(QStringLiteral("criteria"), idsOf(criteria_)); }
    if (!related.isEmpty()) { input.insert(QStringLiteral("related"), related); }
    AsyncCall::run<QVariantMap>(this, [input] {   // it reads no history: not the queue's
        ScriviBridge b;
        return b.trunkDiscover(input);
    }, [this, now, related](const QVariantMap& r) {
        if (now != discoverKey_) { return; }   // asked again since
        discovering_ = false;
        arranged_ = r.contains(QStringLiteral("order")) ? std::optional(r.value(QStringLiteral("order")).toStringList()) : std::nullopt;
        arrange();
        if (!related.isEmpty() && selected_ == related) { select(related); }   // it is first now: into view
    }, {}, 0);
}

// What rests here, in the Organization's order: the related view in its own, else narrowed by the criteria.
QList<Object> TrunkSurface::ordered(const QList<Object>& resting) const
{
    const bool related = held_.contains(related_), narrowed = related || !criteria_.isEmpty();
    if (!arranged_ && narrowed) { return {}; }   // until the core answers
    if (related || organization_ == Organization::Discovery) {
        if (!arranged_) { return resting; }
        QList<Object> out;
        for (const QString& id : *arranged_) {
            if (const auto it = std::ranges::find(resting, id, &Object::id); it != resting.end()) { out.append(*it); }
        }
        if (!narrowed) {   // one that has just come is not in the last answer yet
            for (const Object& o : resting) { if (!arranged_->contains(o.id)) { out.append(o); } }
        }
        return out;
    }
    QList<Object> kept = resting;
    if (narrowed) { kept.removeIf([&](const Object& o) { return !arranged_->contains(o.id); }); }
    if (organization_ == Organization::Origin) {   // by work, by title: its Folio, then its passages, oldest first
        const auto folio = [](const Object& o) { return o.kind == Object::Kind::Folio; };
        const auto work = [&](const Object& o) {
            const QString project = str(o.from, "projectID"), here = keep_->work(project).id;
            return folio(o) ? o.id : here.isEmpty() ? project : here;
        };
        std::ranges::sort(kept, [&](const Object& a, const Object& b) {
            const QString wa = work(a), wb = work(b);
            if (wa != wb) {
                // A work's passages go by one title: the Keep's, else the one they came with.
                const auto title = [&](const Object& o, const QString& id) { return (keep_->work(id).projectID.isEmpty() ? o.title : titleOf(id)).toLower(); };
                return std::pair(title(a, wa), wa) < std::pair(title(b, wb), wb);
            }
            if (folio(a) != folio(b)) { return folio(a); }
            return std::pair(a.date, a.id) < std::pair(b.date, b.id);
        });
    }
    return kept;
}

void TrunkSurface::showRelated(const QString& id)
{
    related_ = id;
    if (!id.isEmpty()) {
        selected_ = id;
        if (isQuerying()) { field_->clear(); endQuery(); }   // a query would hide it
    }
    keep_->setPreference(kRelatedKey, id.isEmpty() ? QVariant() : QVariant(id));
}

// ---- World criteria (T-0955) ------------------------------------------------------------------------------------------------------

QVariantList TrunkSurface::criteriaChoices() const
{
    QVariantList out;
    QSet<QString> seen;
    for (const Object& o : resting_) {
        for (const QVariant& v : tied_.value(o.id)) {
            const QVariantMap m = v.toMap();
            if (seen.contains(str(m, "objectID"))) { continue; }
            seen.insert(str(m, "objectID"));
            out.append(QVariantMap{{QStringLiteral("objectID"), str(m, "objectID")}, {QStringLiteral("kind"), str(m, "kind")},
                                   {QStringLiteral("displayName"), str(m, "displayName")}});
        }
    }
    std::ranges::sort(out, [](const QVariant& a, const QVariant& b) {
        const auto key = [](const QVariantMap& m) { return std::tuple(str(m, "kind"), str(m, "displayName").toLower(), str(m, "objectID")); };
        return key(a.toMap()) < key(b.toMap());
    });
    return out;
}

void TrunkSurface::setCriterion(const QVariantMap& object, bool on)
{
    const QString id = str(object, "objectID");
    criteria_.removeIf([&](const QVariant& v) { return str(v.toMap(), "objectID") == id; });
    if (on) { criteria_.append(object); }
    keep_->setPreference(kCriteriaKey, criteria_.isEmpty() ? QVariant() : QVariant(criteria_));
    if (isQuerying()) { search(); }
}

void TrunkSurface::showCriteria()
{
    if (auto* open = findChild<QDialog*>(QStringLiteral("trunkCriteria"))) { open->raise(); open->activateWindow(); return; }
    auto* d = new QDialog(this);
    d->setObjectName(QStringLiteral("trunkCriteria"));
    d->setAttribute(Qt::WA_DeleteOnClose);
    d->setWindowTitle(tr("World Criteria"));
    d->resize(340, 440);
    auto* layout = new QVBoxLayout(d);
    auto* filter = new QLineEdit(d);
    filter->setPlaceholderText(tr("Find a character, place…"));
    filter->setAccessibleName(tr("Find a World object"));
    auto* list = new QListWidget(d);
    list->setAccessibleName(tr("World objects"));
    auto* none = new QLabel(d);
    none->setWordWrap(true);
    none->setAlignment(Qt::AlignCenter);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, d);
    layout->addWidget(filter);
    layout->addWidget(list, 1);
    layout->addWidget(none, 1);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::rejected, d, &QDialog::reject);
    const auto shown = std::make_shared<QString>();
    const auto fill = [this, list, filter, none, shown] {
        const QVariantList all = criteriaChoices();
        const QStringList chosen = idsOf(criteria_);
        const QString key = idsOf(all).join(u' ') + u'|' + chosen.join(u' ') + u'|' + filter->text();
        if (key == *shown) { return; }   // `loaded` and `changed` come often
        *shown = key;
        const QSignalBlocker quiet(list);
        const int row = list->currentRow();
        list->clear();
        for (const QVariant& v : all) {
            const QVariantMap m = v.toMap();
            const QString name = str(m, "displayName"), kind = str(m, "kind");
            if (!name.contains(filter->text().trimmed(), Qt::CaseInsensitive)) { continue; }
            // The core's word for the kind, as the Mac shows it: a list of kinds here would go stale.
            auto* i = new QListWidgetItem(name + QStringLiteral("  ·  ") + kind.left(1).toUpper() + kind.mid(1), list);
            i->setData(Qt::UserRole, m);
            i->setFlags(i->flags() | Qt::ItemIsUserCheckable);
            i->setCheckState(chosen.contains(str(m, "objectID")) ? Qt::Checked : Qt::Unchecked);
        }
        list->setCurrentRow(std::min(row, list->count() - 1));
        list->setVisible(list->count() > 0);
        none->setVisible(list->count() == 0);
        none->setText(all.isEmpty() ? (settled() ? tr("Nothing in the Trunk is tied to a World object.") : tr("Reading the works…")) : tr("None by that name."));
    };
    connect(filter, &QLineEdit::textChanged, d, fill);
    connect(keep_, &KeepModel::changed, d, fill);
    connect(this, &TrunkSurface::arrangedAgain, d, [shown, fill, none] { if (!none->isHidden()) { shown->clear(); } fill(); });
    connect(list, &QListWidget::itemChanged, d, [this](QListWidgetItem* i) {
        const QVariantMap m = i->data(Qt::UserRole).toMap();
        const bool on = i->checkState() == Qt::Checked;
        QTimer::singleShot(0, this, [this, m, on] { setCriterion(m, on); });   // the list is filled again: not inside its own signal
    });
    shown->append(u'?');
    fill();
    d->show();
}
