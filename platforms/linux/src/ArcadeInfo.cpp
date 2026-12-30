#include "LastFolder.hpp"
#include "ArcadeInfo.hpp"

#include "AsyncCall.hpp"
#include "HallDialogs.hpp"
#include "ScriviBridge.hpp"

#include <QComboBox>
#include <QDateTime>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGroupBox>
#include <QImageReader>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QToolButton>
#include <QVBoxLayout>

namespace {

const QStringList kRoles{QStringLiteral("author"), QStringLiteral("editor"), QStringLiteral("translator"),
                         QStringLiteral("illustrator"), QStringLiteral("other")};
const QStringList kSchemes{QStringLiteral("isbn"), QStringLiteral("doi"), QStringLiteral("uri"), QStringLiteral("other")};
// The text fields, in the Mac's order: key and label.
const QList<std::pair<const char*, const char*>> kFields{
    {"title", "Title"}, {"subtitle", "Subtitle"}, {"publisher", "Publisher"}, {"published", "Published"},
    {"editionStatement", "Edition"}, {"language", "Language"}, {"subjects", "Subjects (separated by commas)"},
    {"sourceURL", "Source URL"}, {"acquiredAt", "Acquired"}};

QString date(const QString& iso)
{
    const QDateTime d = QDateTime::fromString(iso, Qt::ISODate);
    return d.isValid() ? QLocale().toString(d.toLocalTime(), QLocale::ShortFormat) : iso;
}

QString reasonOf(const QVariantMap& r)
{
    return HallText::reason(r.value(QStringLiteral("errorDetail")).toString(), r.value(QStringLiteral("errorMessage")).toString());
}

} // namespace

ArcadeInfoDialog::ArcadeInfoDialog(QString root, const QVariantMap& work, QWidget* parent)
    : QDialog(parent), root_(std::move(root)), id_(work.value(QStringLiteral("collectedID")).toString()), work_(work)
{
    setWindowTitle(tr("Get Info"));
    resize(560, 680);
    auto* outer = new QVBoxLayout(this);
    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto* page = new QWidget(scroll);
    auto* v = new QVBoxLayout(page);
    scroll->setWidget(page);
    outer->addWidget(scroll, 1);

    const auto section = [&](const QString& title) {
        auto* box = new QGroupBox(title, page);
        auto* f = new QFormLayout(box);
        v->addWidget(box);
        return f;
    };
    const auto text = [&](QFormLayout* f, const char* key, const char* label) {
        auto* e = new QLineEdit(page);
        e->setObjectName(QString::fromLatin1(key));
        e->setAccessibleName(tr(label));
        f->addRow(tr(label), e);
        fields_.insert(QString::fromLatin1(key), e);
    };
    QFormLayout* top = section(QString());
    text(top, "title", "Title");
    text(top, "subtitle", "Subtitle");

    QFormLayout* who = section(tr("Contributors"));
    contributorRows_ = new QVBoxLayout;
    who->addRow(contributorRows_);
    auto* addC = new QPushButton(tr("Add a Contributor"), page);
    connect(addC, &QPushButton::clicked, this, [this] { addContributor(QString(), QStringLiteral("author")); });
    who->addRow(addC);

    QFormLayout* edition = section(tr("Edition"));
    text(edition, "publisher", "Publisher");
    text(edition, "published", "Published");
    text(edition, "editionStatement", "Edition");
    text(edition, "language", "Language");
    identifierRows_ = new QVBoxLayout;
    edition->addRow(identifierRows_);
    auto* addI = new QPushButton(tr("Add an Identifier"), page);
    connect(addI, &QPushButton::clicked, this, [this] { addIdentifier(QStringLiteral("isbn"), QString()); });
    edition->addRow(addI);

    QFormLayout* about = section(tr("About"));
    text(about, "subjects", "Subjects (separated by commas)");
    text(about, "sourceURL", "Source URL");
    text(about, "acquiredAt", "Acquired");
    notes_ = new QPlainTextEdit(page);
    notes_->setAccessibleName(tr("Notes"));
    notes_->setMaximumHeight(110);
    about->addRow(tr("Notes"), notes_);

    QFormLayout* coverForm = section(tr("Cover"));
    auto* coverRow = new QHBoxLayout;
    cover_ = new QLabel(page);
    cover_->setFixedSize(84, 120);
    cover_->setAlignment(Qt::AlignCenter);
    coverRow->addWidget(cover_);
    auto* choices = new QVBoxLayout;
    auto* choose = new QPushButton(tr("Choose an Image…"), page);
    generate_ = new QPushButton(tr("Generate Another"), page);
    own_ = new QPushButton(tr("Use the Book’s Own Cover"), page);
    own_->hide();
    choices->addWidget(choose);
    choices->addWidget(generate_);
    choices->addWidget(own_);
    choices->addStretch();
    coverRow->addLayout(choices, 1);
    coverForm->addRow(coverRow);
    connect(choose, &QPushButton::clicked, this, [this] {
        const QString f = LastFolder::openFile(this, QStringLiteral("image"), tr("Choose an Image"), tr("Images (*.png *.jpg *.jpeg *.gif)"));
        if (!f.isEmpty()) { setCover({{QStringLiteral("imagePath"), f}}); }
    });
    connect(generate_, &QPushButton::clicked, this, [this] { setCover({{QStringLiteral("generated"), true}}); });
    connect(own_, &QPushButton::clicked, this, [this] { setCover({{QStringLiteral("imagePath"), own_->property("path")}}); });

    file_ = section(tr("File"));
    auto* historyBox = new QGroupBox(tr("History"), page);
    auto* hv = new QVBoxLayout(historyBox);
    history_label_ = new QLabel(tr("No changes yet."), historyBox);
    history_label_->setWordWrap(true);
    history_label_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    hv->addWidget(history_label_);
    v->addWidget(historyBox);
    v->addStretch();

    failure_ = new QLabel(this);
    failure_->setStyleSheet(QStringLiteral("color: #c0392b"));
    failure_->setWordWrap(true);
    failure_->hide();
    outer->addWidget(failure_);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
    save_ = buttons->addButton(tr("Save"), QDialogButtonBox::AcceptRole);
    save_->setDefault(true);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(save_, &QPushButton::clicked, this, &ArcadeInfoDialog::save);
    connect(fields_.value(QStringLiteral("title")), &QLineEdit::textChanged, this,
            [this](const QString& t) { save_->setEnabled(!t.trimmed().isEmpty()); });
    outer->addWidget(buttons);

    // Fill (the Mac's fill()).
    for (const auto& [key, label] : kFields) {
        const QVariant value = work_.value(QString::fromLatin1(key));
        fields_.value(QString::fromLatin1(key))->setText(QString::fromLatin1(key) == QLatin1String("subjects")
                                                              ? value.toStringList().join(QStringLiteral(", "))
                                                              : value.toString());
    }
    notes_->setPlainText(work_.value(QStringLiteral("notes")).toString());
    for (const QVariant& c : work_.value(QStringLiteral("contributors")).toList()) {
        addContributor(c.toMap().value(QStringLiteral("name")).toString(), c.toMap().value(QStringLiteral("role")).toString());
    }
    for (const QVariant& i : work_.value(QStringLiteral("identifiers")).toList()) {
        addIdentifier(i.toMap().value(QStringLiteral("scheme")).toString(), i.toMap().value(QStringLiteral("value")).toString());
    }
    showWork(work_);
    loadHistory();
}

QLineEdit* ArcadeInfoDialog::field(const QString& key) const { return fields_.value(key); }
QString ArcadeInfoDialog::failure() const { return failure_->isVisible() ? failure_->text() : QString(); }

void ArcadeInfoDialog::addContributor(const QString& name, const QString& role)
{
    auto* box = new QWidget(this);
    auto* h = new QHBoxLayout(box);
    h->setContentsMargins(0, 0, 0, 0);
    auto* text = new QLineEdit(name, box);
    text->setAccessibleName(tr("Contributor name"));
    auto* pick = new QComboBox(box);
    pick->setAccessibleName(tr("Role"));
    for (const QString& r : kRoles) { pick->addItem(r.left(1).toUpper() + r.mid(1), r); }
    pick->setCurrentIndex(std::max(0, int(kRoles.indexOf(role))));
    auto* remove = new QToolButton(box);
    remove->setText(QStringLiteral("−"));
    remove->setAccessibleName(tr("Remove %1").arg(name));
    h->addWidget(text, 1);
    h->addWidget(pick);
    h->addWidget(remove);
    contributorRows_->addWidget(box);
    contributors_.append({box, text, pick});
    connect(remove, &QToolButton::clicked, this, [this, box] {
        contributors_.removeIf([box](const Row& r) { return r.box == box; });
        box->deleteLater();
    });
}

void ArcadeInfoDialog::addIdentifier(const QString& scheme, const QString& value)
{
    auto* box = new QWidget(this);
    auto* h = new QHBoxLayout(box);
    h->setContentsMargins(0, 0, 0, 0);
    auto* pick = new QComboBox(box);
    pick->setAccessibleName(tr("Scheme"));
    for (const QString& s : kSchemes) { pick->addItem(s.toUpper(), s); }
    pick->setCurrentIndex(std::max(0, int(kSchemes.indexOf(scheme))));
    auto* text = new QLineEdit(value, box);
    text->setAccessibleName(tr("Identifier"));
    auto* remove = new QToolButton(box);
    remove->setText(QStringLiteral("−"));
    remove->setAccessibleName(tr("Remove identifier"));
    h->addWidget(pick);
    h->addWidget(text, 1);
    h->addWidget(remove);
    identifierRows_->addWidget(box);
    identifiers_.append({box, text, pick});
    connect(remove, &QToolButton::clicked, this, [this, box] {
        identifiers_.removeIf([box](const Row& r) { return r.box == box; });
        box->deleteLater();
    });
}

// The cover and the file's facts, from the work as it stands (after a cover change too).
void ArcadeInfoDialog::showWork(const QVariantMap& w)
{
    const QString path = w.value(QStringLiteral("coverPath")).toString();
    QImageReader reader(path);
    reader.setAutoTransform(true);
    const QImage img = path.isEmpty() ? QImage() : reader.read();
    if (!img.isNull()) {
        cover_->setPixmap(QPixmap::fromImage(img.scaled(cover_->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation)));
    } else {
        cover_->setText(tr("Generated"));
    }
    while (file_->rowCount() > 0) { file_->removeRow(0); }
    file_->addRow(tr("Format"), new QLabel(HallText::formatName(w.value(QStringLiteral("format")).toString()), this));
    file_->addRow(tr("Size"), new QLabel(QLocale().formattedDataSize(w.value(QStringLiteral("bytes")).toLongLong()), this));
    file_->addRow(tr("Added"), new QLabel(date(w.value(QStringLiteral("addedAt")).toString()), this));
    if (w.value(QStringLiteral("protected")).toBool()) { file_->addRow(new QLabel(tr("Protected — Inkwyn keeps it but cannot open it."), this)); }
    const QVariantMap p = w.value(QStringLiteral("provenance")).toMap();
    if (!p.isEmpty()) {
        file_->addRow(tr("Imported from"), new QLabel(tr("%1, exported %2").arg(p.value(QStringLiteral("package")).toString(),
                                                                                  date(p.value(QStringLiteral("exportedAt")).toString())), this));
    }
    if (w.value(QStringLiteral("document")).toString() == QLatin1String("missing")) {
        file_->addRow(new QLabel(tr("Its document did not come with it."), this));
    }
}

QString ArcadeInfoDialog::describe(const QVariantMap& e)
{
    const QString op = e.value(QStringLiteral("op")).toString();
    if (op == QLatin1String("admit")) { return tr("Added to the Arcade"); }
    if (op == QLatin1String("setCover")) { return tr("Cover changed"); }
    if (op == QLatin1String("remove")) { return tr("Removed from the Arcade"); }
    if (op == QLatin1String("restore")) { return tr("Put back in the Arcade"); }
    QStringList fields = e.value(QStringLiteral("changes")).toMap().keys();
    std::sort(fields.begin(), fields.end());
    for (QString& f : fields) {
        if (f == QLatin1String("editionStatement")) { f = tr("edition"); }
        else if (f == QLatin1String("acquiredAt")) { f = tr("acquired"); }
        else if (f == QLatin1String("sourceURL")) { f = tr("source URL"); }
    }
    if (fields.isEmpty()) { return op; }
    const QString list = fields.size() == 1 ? fields.first()
                                             : QStringList(fields.mid(0, fields.size() - 1)).join(QStringLiteral(", ")) + tr(" and ") + fields.last();
    return tr("Changed %1").arg(list);
}

QStringList ArcadeInfoDialog::historyLines() const
{
    QStringList out;
    for (auto it = history_.crbegin(); it != history_.crend(); ++it) {
        out.append(date(it->toMap().value(QStringLiteral("at")).toString()) + QStringLiteral(" — ") + describe(it->toMap()));
    }
    return out;
}

void ArcadeInfoDialog::loadHistory()
{
    const QString root = root_, id = id_;
    AsyncCall::run<QVariantList>(this, [root, id] {
        return ScriviBridge().arcadeHistory(root, id).value(QStringLiteral("entries")).toList();
    }, [this](QVariantList entries) {
        history_ = entries;
        const QStringList lines = historyLines();
        history_label_->setText(lines.isEmpty() ? tr("No changes yet.") : lines.join(u'\n'));
        // Use the Book's Own Cover: the cover it was added with, if another is shown now and it is still in its folder.
        own_->hide();
        for (const QVariant& v : std::as_const(history_)) {
            const QVariantMap e = v.toMap();
            if (e.value(QStringLiteral("op")).toString() != QLatin1String("admit")) { continue; }
            const QString first = e.value(QStringLiteral("changes")).toMap().value(QStringLiteral("cover")).toMap()
                                       .value(QStringLiteral("after")).toMap().value(QStringLiteral("path")).toString();
            const QString now = work_.value(QStringLiteral("cover")).toMap().value(QStringLiteral("path")).toString();
            const QString inFolder = work_.value(QStringLiteral("originalPath"), work_.value(QStringLiteral("coverPath"))).toString();
            if (first.isEmpty() || first == now || inFolder.isEmpty()) { break; }
            const QString own = QFileInfo(inFolder).dir().filePath(first);
            if (QFileInfo::exists(own)) {
                own_->setProperty("path", own);
                own_->show();
            }
            break;
        }
    }, {}, AsyncCall::kDefaultTimeoutMs);
}

void ArcadeInfoDialog::setCover(const QVariantMap& choice)
{
    const QString root = root_, id = id_;
    AsyncCall::run<QVariantMap>(this, [root, id, choice] {
        ScriviBridge b;
        QVariantMap r = b.arcadeSetCover(root, id, choice);
        if (b.lastCallFailed()) { r.insert(QStringLiteral("failed"), true); }
        return r;
    }, [this](QVariantMap r) {
        if (r.value(QStringLiteral("failed")).toBool()) {
            failure_->setText(tr("The cover was not changed: %1").arg(reasonOf(r)));
            failure_->show();
            return;
        }
        failure_->hide();
        work_ = r.value(QStringLiteral("work")).toMap();
        showWork(work_);
        loadHistory();
        emit changed();
    }, {}, AsyncCall::kDefaultTimeoutMs);
}

// Only what changed goes in the patch; "" or [] clears a field (never the title).
QVariantMap ArcadeInfoDialog::patch() const
{
    QVariantMap p;
    for (const auto& [k, label] : kFields) {
        const QString key = QString::fromLatin1(k);
        if (key == QLatin1String("subjects")) { continue; }
        const QString now = fields_.value(key)->text().trimmed();
        if (now != work_.value(key).toString()) { p.insert(key, now); }
    }
    const QString notes = notes_->toPlainText().trimmed();
    if (notes != work_.value(QStringLiteral("notes")).toString()) { p.insert(QStringLiteral("notes"), notes); }
    QStringList subjects;
    for (const QString& s : fields_.value(QStringLiteral("subjects"))->text().split(u',')) {
        if (!s.trimmed().isEmpty()) { subjects.append(s.trimmed()); }
    }
    if (subjects != work_.value(QStringLiteral("subjects")).toStringList()) { p.insert(QStringLiteral("subjects"), subjects); }
    const auto rows = [](const QList<Row>& rs, const char* textKey, const char* pickKey) {
        QVariantList out;
        for (const Row& r : rs) {
            if (r.text->text().trimmed().isEmpty()) { continue; }
            out.append(QVariantMap{{QString::fromLatin1(textKey), r.text->text().trimmed()},
                                   {QString::fromLatin1(pickKey), r.pick->currentData().toString()}});
        }
        return out;
    };
    const QVariantList cs = rows(contributors_, "name", "role");
    if (cs != work_.value(QStringLiteral("contributors")).toList()) { p.insert(QStringLiteral("contributors"), cs); }
    const QVariantList ids = rows(identifiers_, "value", "scheme");
    if (ids != work_.value(QStringLiteral("identifiers")).toList()) { p.insert(QStringLiteral("identifiers"), ids); }
    return p;
}

void ArcadeInfoDialog::save()
{
    const QVariantMap p = patch();
    if (p.isEmpty()) { accept(); return; }
    save_->setEnabled(false);
    const QString root = root_, id = id_;
    AsyncCall::run<QVariantMap>(this, [root, id, p] {
        ScriviBridge b;
        QVariantMap r = b.arcadeUpdate(root, id, p);
        if (b.lastCallFailed()) { r.insert(QStringLiteral("failed"), true); }
        return r;
    }, [this](QVariantMap r) {
        save_->setEnabled(true);
        if (r.value(QStringLiteral("failed")).toBool()) {   // said, and the dialog stays open (Q7)
            failure_->setText(tr("It was not saved: %1").arg(reasonOf(r)));
            failure_->show();
            return;
        }
        emit changed();
        accept();
    }, [this] {
        save_->setEnabled(true);
        failure_->setText(tr("It was not saved: it took too long."));
        failure_->show();
    }, AsyncCall::kDefaultTimeoutMs);
}
