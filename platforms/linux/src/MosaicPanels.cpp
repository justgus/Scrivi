// EP-070 S6 (SP-310, T-0965–T-0967) — what a Mosaic's tile opens: Review, the World objects to add, one of them looked at, and a passage's
// or a note's tags and To Dos. The Mac's `FollowReview`, `WorldObjectChooser`, `WorldObjectLook` and `TileNotes` (MosaicView.swift).
#include "MosaicSurface.hpp"

#include "AsyncCall.hpp"
#include "FlowLayout.hpp"
#include "HistoryGate.hpp"
#include "ScriviBridge.hpp"

#include <QCheckBox>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QLocale>
#include <QMap>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QResizeEvent>
#include <QScrollArea>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <memory>

using Tile = MosaicModel::Tile;
using Todo = MosaicModel::Todo;

namespace {

QString str(const QVariantMap& m, const char* key) { return m.value(QLatin1String(key)).toString(); }

QLabel* words(const QString& text, QWidget* on, bool bold = false)
{
    auto* l = new QLabel(text, on);
    l->setTextFormat(Qt::PlainText);
    l->setWordWrap(true);
    if (bold) {
        QFont f = l->font();
        f.setBold(true);
        l->setFont(f);
    }
    return l;
}

QPushButton* press(const QString& text, QWidget* on)
{
    auto* b = new QPushButton(text, on);
    b->setAutoDefault(false);
    return b;
}

// Side by side; one above the other where it is narrow.
class ReviewDialog : public QDialog
{
public:
    using QDialog::QDialog;
    QBoxLayout* sides = nullptr;

protected:
    void resizeEvent(QResizeEvent* e) override
    {
        QDialog::resizeEvent(e);
        sides->setDirection(width() < 560 ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
    }
};

} // namespace

// ---- Review (T-0965): she reads both and chooses; no marks between them -----------------------------------------------------------------------

void MosaicSurface::review(const QString& id)
{
    if (auto* open = findChild<QDialog*>(QStringLiteral("mosaicReview"))) {
        if (open->property("tile").toString() == id) { open->raise(); open->activateWindow(); return; }
        open->setObjectName({});
        open->close();
    }
    auto* d = new ReviewDialog(this);
    d->setObjectName(QStringLiteral("mosaicReview"));
    d->setProperty("tile", id);
    d->setAttribute(Qt::WA_DeleteOnClose);
    d->setWindowTitle(tr("Review"));
    auto* rows = new QVBoxLayout(d);
    auto* branch = words(tr("The work is on another branch now. This is the passage's own."), d);
    auto* none = words(tr("Nothing newer to review now."), d);
    none->setAlignment(Qt::AlignCenter);
    auto* both = new QWidget(d);
    d->sides = new QBoxLayout(QBoxLayout::LeftToRight, both);
    d->sides->setContentsMargins(0, 0, 0, 0);
    d->sides->setSpacing(14);
    struct Side { QLabel* title; QPlainTextEdit* text; QPushButton *choose, *see; };
    const auto side = [&](const QString& name, const QString& choose) {
        auto* column = new QVBoxLayout;
        const Side s{words({}, both, true), new QPlainTextEdit(both), press(choose, both), press(tr("See It in the Spyglass"), both)};
        s.text->setReadOnly(true);
        s.text->setTabChangesFocus(true);
        s.text->setAccessibleName(name);
        s.text->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
        auto* line = new QHBoxLayout;
        line->addWidget(s.choose);
        line->addWidget(s.see);
        line->addStretch(1);
        column->addWidget(s.title);
        column->addWidget(s.text, 1);
        column->addLayout(line);
        d->sides->addLayout(column, 1);
        return s;
    };
    const Side mine = side(tr("Yours"), tr("Keep Mine")), theirs = side(tr("Newer"), tr("Adopt"));
    auto* close = new QDialogButtonBox(QDialogButtonBox::Close, d);
    for (QAbstractButton* b : close->buttons()) { static_cast<QPushButton*>(b)->setAutoDefault(false); }
    rows->addWidget(branch);
    rows->addWidget(both, 1);
    rows->addWidget(none, 1);
    rows->addWidget(close);
    const auto now = std::make_shared<QPair<QVariantMap, QVariantMap>>();   // where her words are from; the newer ones
    const auto fill = [=, this, mosaic = model_->openID()] {
        const Tile* t = model_->tile(id);
        if (model_->openID() != mosaic || t == nullptr) { d->close(); return; }
        const QVariantMap n = model_->newer(*t);
        if (model_->standing(*t).isEmpty() && t->from == now->first && !now->second.isEmpty()) { return; }   // being asked again
        *now = {t->from, n};
        branch->setVisible(n.value(QStringLiteral("otherBranch")).toBool());
        both->setVisible(!n.isEmpty());
        none->setVisible(n.isEmpty());
        const auto say = [](const Side& s, const QString& name, const QString& when, const QString& text) {
            const QDateTime at = QDateTime::fromString(when, Qt::ISODate);
            s.title->setText(at.isValid() ? name + QStringLiteral(" · ") + QLocale().toString(at.toLocalTime(), QLocale::ShortFormat) : name);
            if (s.text->toPlainText() != text) { s.text->setPlainText(text); }   // else what she has scrolled to stays
        };
        say(mine, tr("Yours"), str(n, "takenAt"), t->text);
        say(theirs, tr("Newer"), str(n, "at"), str(n, "text"));
    };
    const auto see = [this](const QVariantMap& from) { look(str(from, "projectID"), from); };
    connect(mine.see, &QPushButton::clicked, d, [now, see] { see(now->first); });
    connect(theirs.see, &QPushButton::clicked, d, [now, see] { see(now->second.value(QStringLiteral("provenance")).toMap()); });
    connect(mine.choose, &QPushButton::clicked, d, [this, d, id, now] { model_->keepMine(id, now->second); d->close(); });
    connect(theirs.choose, &QPushButton::clicked, d, [this, d, id, now] { model_->adopt(id, now->second); d->close(); });
    connect(close, &QDialogButtonBox::rejected, d, &QDialog::reject);
    connect(model_, &MosaicModel::changed, d, fill);
    fill();
    d->resize(820, 520);
    d->show();   // not modal: the Spyglass can be open beside it
}

// ---- Adding a World object (T-0966) --------------------------------------------------------------------------------------------------------------

void MosaicSurface::addObject()
{
    if (!model_->mosaic()) { return; }
    auto* d = new QDialog(this);
    d->setObjectName(QStringLiteral("mosaicObjects"));
    d->setAttribute(Qt::WA_DeleteOnClose);
    d->setWindowTitle(tr("Add World Object"));
    d->resize(360, 460);
    auto* rows = new QVBoxLayout(d);
    auto* filter = new QLineEdit(d);
    filter->setPlaceholderText(tr("Find a character, place…"));
    filter->setAccessibleName(tr("Find a World object"));
    auto* list = new QListWidget(d);
    list->setAccessibleName(tr("World objects"));
    list->setWordWrap(true);
    auto* says = words({}, d);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, d);
    QPushButton* add = buttons->addButton(tr("Add"), QDialogButtonBox::AcceptRole);
    add->setDefault(true);
    rows->addWidget(filter);
    rows->addWidget(list, 1);
    rows->addWidget(says);
    rows->addWidget(buttons);
    struct State { QVariantList all; int left = 1; QStringList unread; };
    const auto s = std::make_shared<State>();
    const auto fill = [=, this] {
        const QString had = list->currentItem() != nullptr ? str(list->currentItem()->data(Qt::UserRole).toMap(), "objectID") : QString();
        QSet<QString> here;
        if (model_->mosaic()) { for (const Tile& t : model_->mosaic()->tiles) { here.insert(t.objectID); } }
        list->clear();
        for (const QVariant& v : std::as_const(s->all)) {
            const QVariantMap m = v.toMap();
            const QString name = str(m, "displayName"), id = str(m, "objectID");
            if (!name.contains(filter->text().trimmed(), Qt::CaseInsensitive)) { continue; }
            auto* i = new QListWidgetItem(name + QStringLiteral("  ·  ") + MosaicModel::kindName(str(m, "kind")) + (here.contains(id) ? tr("  ·  in this Mosaic") : QString()), list);
            i->setData(Qt::UserRole, m);
            if (id == had) { list->setCurrentItem(i); }
        }
        if (list->currentRow() < 0) { list->setCurrentRow(0); }
        add->setEnabled(list->count() > 0);
        QStringList lines;
        if (s->left > 0) { lines.append(tr("Reading the works…")); }
        else if (s->all.isEmpty()) { lines.append(tr("No World object is tied to a scene of these works.")); }
        else if (list->count() == 0) { lines.append(tr("None by that name.")); }
        if (!s->unread.isEmpty()) { lines.append(tr("Could not be read: %1").arg(s->unread.join(QStringLiteral(", ")))); }
        says->setText(lines.join(u'\n'));
        says->setVisible(!lines.isEmpty());
    };
    const auto choose = [this, d, list] {
        if (list->currentItem() == nullptr || !d->isVisible()) { return; }   // Return in the list presses the button too
        const QVariantMap m = list->currentItem()->data(Qt::UserRole).toMap();
        d->accept();
        QVariantMap tile{{QStringLiteral("kind"), QStringLiteral("object")}, {QStringLiteral("objectKind"), m.value(QStringLiteral("kind"))}};
        for (const char* k : {"objectID", "displayName", "worldID", "projectID"}) { tile.insert(QLatin1String(k), m.value(QLatin1String(k))); }
        addTile(tile, {190, 90});
    };
    connect(filter, &QLineEdit::textChanged, d, fill);
    connect(list, &QListWidget::itemActivated, d, choose);
    connect(buttons, &QDialogButtonBox::accepted, d, choose);
    connect(buttons, &QDialogButtonBox::rejected, d, &QDialog::reject);
    fill();
    d->open();
    filter->setFocus();
    model_->objectChoices(d, trunkWorks_ ? trunkWorks_() : QSet<QString>(), [s, fill](const QVariantList& all, int left, const QStringList& unread) {
        *s = {all, left, unread};
        fill();
    });
}

// ---- A World object looked at: read when opened; nothing here can be changed ------------------------------------------------------------------------

void MosaicSurface::lookAtObject(const QString& id)
{
    const Tile* t = model_->tile(id);
    if (t == nullptr) { return; }
    auto* d = new QDialog(this);
    d->setObjectName(QStringLiteral("mosaicObject"));
    d->setAttribute(Qt::WA_DeleteOnClose);
    d->setWindowTitle(MosaicModel::kindName(t->objectKind));
    d->resize(440, 480);
    auto* rows = new QVBoxLayout(d);
    auto* name = words(model_->objectName(*t), d, true);
    auto* picture = new QLabel(d);
    picture->setAlignment(Qt::AlignCenter);
    picture->hide();
    auto* text = new QPlainTextEdit(tr("Reading…"), d);
    text->setReadOnly(true);
    text->setTabChangesFocus(true);
    text->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
    text->setAccessibleName(tr("What is written of it"));
    auto* close = new QDialogButtonBox(QDialogButtonBox::Close, d);
    connect(close, &QDialogButtonBox::rejected, d, &QDialog::reject);
    rows->addWidget(name);
    rows->addWidget(words(MosaicModel::kindName(t->objectKind), d));
    rows->addWidget(picture);
    rows->addWidget(text, 1);
    rows->addWidget(close);
    d->show();
    struct Read { QJsonObject object; QString failure; QImage image; };
    AsyncCall::run<Read>(d, [path = model_->keep()->work(t->projectID).lastPath, kind = t->objectKind, object = t->objectID, world = t->worldID,
                             image = str(model_->object(*t), "imagePath")] {
        if (const QVariantMap gone = HistoryGate::missing(path); !gone.isEmpty()) { return Read{{}, str(gone, "errorMessage"), {}}; }
        ScriviBridge b(ScriviBridge::Identity{.ready = true, .identityID = {}, .personaID = {}, .displayName = {}});
        const QVariantMap r = b.openObject(path, kind, object, world);
        Read out{QJsonDocument::fromJson(str(r, "objectJson").toUtf8()).object(), str(r, "errorMessage"), image.isEmpty() ? QImage() : QImage(image)};
        if (out.image.width() > 400 || out.image.height() > 240) { out.image = out.image.scaled(400, 240, Qt::KeepAspectRatio, Qt::SmoothTransformation); }
        return out;
    }, [=](const Read& r) {
        if (r.object.isEmpty()) { text->setPlainText(r.failure.isEmpty() ? tr("Not available") : tr("Not available: %1").arg(r.failure)); return; }
        const QString called = r.object.value(QStringLiteral("displayName")).toString();
        if (!called.isEmpty()) { name->setText(called); }
        if (!r.image.isNull()) {
            picture->setPixmap(QPixmap::fromImage(r.image));
            picture->setAccessibleName(tr("Picture of %1").arg(called));
            picture->show();
        }
        QStringList said;
        for (const char* k : {"subtitle", "notes"}) { if (const QString s = r.object.value(QLatin1String(k)).toString(); !s.isEmpty()) { said.append(s); } }
        QMap<QString, QString> details;
        for (const QJsonValue& v : r.object.value(QStringLiteral("attributes")).toArray()) { details.insert(v[QStringLiteral("k")].toString(), v[QStringLiteral("v")].toString()); }
        QStringList lines, tags;
        for (auto it = details.cbegin(); it != details.cend(); ++it) { if (!it.key().isEmpty() && !it.value().isEmpty()) { lines.append(MosaicModel::kindName(it.key()) + QStringLiteral(": ") + it.value()); } }
        for (const QJsonValue& v : r.object.value(QStringLiteral("tags")).toArray()) { tags.append(v[QStringLiteral("v")].toString()); }
        if (!tags.isEmpty()) { lines.append(tr("Tags: %1").arg(tags.join(QStringLiteral(", ")))); }
        if (!lines.isEmpty()) { said.append(lines.join(u'\n')); }
        text->setPlainText(said.isEmpty() ? (r.image.isNull() ? tr("Nothing is written of it yet.") : QString()) : said.join(QStringLiteral("\n\n")));
        text->setVisible(!text->toPlainText().isEmpty());
    }, {}, 0);
}

// ---- Tags and To Dos (T-0967): each change is kept as it is made ---------------------------------------------------------------------------------------

namespace {

class NotesDialog : public QDialog
{
public:
    NotesDialog(MosaicModel* model, const Tile& t, QWidget* parent) : QDialog(parent), model_(model), id_(t.id), tags_(t.tags), items_(t.todo)
    {
        setObjectName(QStringLiteral("mosaicNotes"));
        setAttribute(Qt::WA_DeleteOnClose);
        setWindowTitle(MosaicSurface::tr("Tags and To Dos"));
        resize(420, 480);
        auto* rows = new QVBoxLayout(this);
        auto* scroll = new QScrollArea(this);
        scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);
        auto* in = new QWidget(scroll);
        auto* v = new QVBoxLayout(in);
        chips_ = flow(in);
        offers_ = flow(in);
        from_ = words(MosaicSurface::tr("From its scene"), in);
        newTag_ = line(MosaicSurface::tr("Add a tag…"), in);
        newItem_ = line(MosaicSurface::tr("Add an item…"), in);
        list_ = new QVBoxLayout;
        v->addWidget(words(MosaicSurface::tr("Tags"), in, true));
        v->addWidget(chips_);
        v->addWidget(newTag_);
        v->addWidget(from_);
        v->addWidget(offers_);
        v->addSpacing(12);
        v->addWidget(words(MosaicSurface::tr("To Dos"), in, true));
        v->addLayout(list_);
        v->addWidget(newItem_);
        v->addSpacing(12);
        v->addWidget(words(MosaicSurface::tr("They go with it when you Begin a Story."), in));
        v->addStretch(1);
        scroll->setWidget(in);
        rows->addWidget(scroll, 1);
        QPushButton* close = press(MosaicSurface::tr("Done"), this);
        rows->addWidget(close, 0, Qt::AlignRight);
        connect(close, &QPushButton::clicked, this, &QDialog::accept);
        connect(newTag_, &QLineEdit::returnPressed, this, [this] { addTag(newTag_->text()); });
        connect(newItem_, &QLineEdit::returnPressed, this, [this] { addItem(); });
        showTags();
        showItems();
        if (!t.from.isEmpty()) { model_->sourceTags(this, t, [this](const QStringList& tags) { offered_ = tags; showTags(); }); }
        newTag_->setFocus();
    }

    void done(int r) override   // however it is closed, what is typed is kept
    {
        addTag(newTag_->text());
        addItem();
        keepItems();
        QDialog::done(r);
    }

private:
    static QWidget* flow(QWidget* on)
    {
        auto* w = new QWidget(on);
        new FlowLayout(w);
        QSizePolicy p(QSizePolicy::Preferred, QSizePolicy::Minimum);
        p.setHeightForWidth(true);
        w->setSizePolicy(p);
        return w;
    }
    static QLineEdit* line(const QString& says, QWidget* on)
    {
        auto* l = new QLineEdit(on);
        l->setPlaceholderText(says);
        l->setAccessibleName(says);
        return l;
    }
    static void empty(QLayout* l)
    {
        while (QLayoutItem* i = l->takeAt(0)) {
            if (i->widget() != nullptr) { i->widget()->hide(); i->widget()->deleteLater(); }   // it may be the one just pressed
            delete i;
        }
    }
    QToolButton* tool(QWidget* on, const QString& text, const QString& name, std::function<void()> does)
    {
        auto* b = new QToolButton(on);
        b->setText(text);
        b->setAccessibleName(name);
        b->setToolTip(name);
        b->setFocusPolicy(Qt::StrongFocus);
        connect(b, &QToolButton::clicked, this, std::move(does));
        return b;
    }

    void showTags()
    {
        const auto chip = [](const QString& t) { return QFontMetrics(QToolButton().font()).elidedText(t, Qt::ElideRight, 240).replace(u'&', QStringLiteral("&&")); };
        empty(chips_->layout());
        empty(offers_->layout());
        for (const QString& t : std::as_const(tags_)) {
            chips_->layout()->addWidget(tool(chips_, chip(t) + QStringLiteral("  ×"), MosaicSurface::tr("Remove the tag %1").arg(t), [this, t] {
                tags_.removeAll(t);
                keepTags();
                newTag_->setFocus();
            }));
        }
        for (const QString& t : std::as_const(offered_)) {
            if (!tags_.contains(t)) { offers_->layout()->addWidget(tool(offers_, QStringLiteral("+  ") + chip(t), MosaicSurface::tr("Add the tag %1").arg(t), [this, t] { addTag(t); newTag_->setFocus(); })); }
        }
        chips_->setVisible(chips_->layout()->count() > 0);
        offers_->setVisible(offers_->layout()->count() > 0);
        from_->setVisible(offers_->layout()->count() > 0);
    }

    void showItems()
    {
        empty(list_);
        for (int i = 0; i < items_.size(); ++i) {
            auto* row = new QWidget;
            auto* l = new QHBoxLayout(row);
            l->setContentsMargins(0, 0, 0, 0);
            auto* tick = new QCheckBox(row);
            tick->setChecked(items_.at(i).done);
            tick->setAccessibleName(items_.at(i).text);
            auto* text = new QLineEdit(items_.at(i).text, row);
            text->setAccessibleName(MosaicSurface::tr("Item"));
            const auto strike = [text](bool on) { QFont f = text->font(); f.setStrikeOut(on); text->setFont(f); };
            strike(items_.at(i).done);
            connect(tick, &QCheckBox::toggled, this, [this, i, strike](bool on) { items_[i].done = on; strike(on); keepItems(); });
            connect(text, &QLineEdit::textEdited, this, [this, i, tick](const QString& s) { items_[i].text = s; tick->setAccessibleName(s); });
            connect(text, &QLineEdit::editingFinished, this, [this] { keepItems(); });   // an item's new words, once she leaves it
            const auto swap = [this, i](int by) { items_.swapItemsAt(i, i + by); keepItems(); showItems(); focusRow(i + by, by < 0 ? 2 : 3); };
            QToolButton* up = tool(row, QStringLiteral("↑"), MosaicSurface::tr("Move Up"), [swap] { swap(-1); });
            QToolButton* down = tool(row, QStringLiteral("↓"), MosaicSurface::tr("Move Down"), [swap] { swap(1); });
            up->setEnabled(i > 0);
            down->setEnabled(i + 1 < items_.size());
            l->addWidget(tick);
            l->addWidget(text, 1);
            l->addWidget(up);
            l->addWidget(down);
            l->addWidget(tool(row, QStringLiteral("×"), MosaicSurface::tr("Remove"), [this, i] { items_.removeAt(i); keepItems(); showItems(); newItem_->setFocus(); }));
            list_->addWidget(row);
        }
    }

    void focusRow(int i, int part)   // the same button, for the next press; its neighbour where the row has come to an end
    {
        QLayout* l = list_->itemAt(i)->widget()->layout();
        QWidget* w = l->itemAt(part)->widget();
        (w->isEnabled() ? w : l->itemAt(part == 2 ? 3 : 2)->widget())->setFocus();
    }

    void addTag(const QString& raw)
    {
        const QString t = raw.trimmed();
        newTag_->clear();
        if (t.isEmpty() || tags_.contains(t)) { return; }
        tags_.append(t);
        keepTags();
    }
    void addItem()
    {
        const QString t = newItem_->text().trimmed();
        newItem_->clear();
        if (t.isEmpty()) { return; }
        items_.append({t, false});
        keepItems();
        showItems();
    }
    void keepTags() { model_->setTags(id_, tags_); showTags(); }
    void keepItems()
    {
        QList<Todo> kept;
        for (const Todo& t : std::as_const(items_)) { if (!t.text.trimmed().isEmpty()) { kept.append({t.text.trimmed(), t.done}); } }
        model_->setTodo(id_, kept);
    }

    MosaicModel* model_;
    QString      id_;
    QStringList  tags_, offered_;
    QList<Todo>  items_;
    QWidget*     chips_ = nullptr;
    QWidget*     offers_ = nullptr;
    QLabel*      from_ = nullptr;
    QLineEdit*   newTag_ = nullptr;
    QLineEdit*   newItem_ = nullptr;
    QVBoxLayout* list_ = nullptr;
};

} // namespace

void MosaicSurface::annotate(const QString& id)
{
    const Tile* t = model_->tile(id);
    if (t == nullptr) { return; }
    model_->endNote();
    (new NotesDialog(model_, *model_->tile(id), this))->open();
}
