#include "BeginStoryDialog.hpp"

#include "InspectorLayoutStore.hpp"
#include "KeepModel.hpp"
#include "MosaicModel.hpp"
#include "ObjectKindScope.hpp"
#include "ScriviBridge.hpp"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QLocale>
#include <QPushButton>
#include <QRegularExpression>
#include <QVBoxLayout>

#include <algorithm>

namespace {
QString count(qint64 n, const QString& one, const QString& many) { return (n == 1 ? one : many).arg(QLocale().toString(n)); }

// Q3, Q4: what goes in, and what does not.
QString contents(const QVariantMap& p, int newer)
{
    const auto tr = [](const char* s) { return BeginStoryDialog::tr(s); };
    const auto n = [&p](const char* key) { return p.value(QLatin1String(key)).toLongLong(); };
    const QVariantMap left = p.value(QStringLiteral("leftOut")).toMap();
    const qint64 notes = left.value(QStringLiteral("notes")).toLongLong();
    QStringList out{tr("%1 in %2, %3").arg(count(n("sceneCount"), tr("%1 scene"), tr("%1 scenes")), count(n("chapterCount"), tr("%1 chapter"), tr("%1 chapters")),
                                           count(n("words"), tr("%1 word"), tr("%1 words")))};
    if (n("planned") > 0) { out += count(n("planned"), tr("%1 scene planned from your notes, not yet written"), tr("%1 scenes planned from your notes, not yet written")); }
    if (n("works") > 0) { out += count(n("works"), tr("Including all of %1 work"), tr("Including all of %1 works")); }
    for (const QString& t : p.value(QStringLiteral("unread")).toStringList()) {   // [SP-312] Q3
        out += tr("“%1” cannot be read now. To begin, make it available or take it out of the order.").arg(t);
    }
    if (notes > 0) { out += count(notes, tr("Not included: %1 note not in the order or connected to it"), tr("Not included: %1 notes not in the order or connected to it")); }
    if (newer > 0) {
        out += count(newer, tr("Newer revision not adopted: %1 passage. The words the Mosaic shows go in."),
                     tr("Newer revision not adopted: %1 passages. The words the Mosaic shows go in."));
    }
    return out.join(u'\n');
}
} // namespace

BeginStoryDialog::BeginStoryDialog(ScriviBridge* bridge, QString appSupportRoot, QString startFolder, QWidget* parent, MosaicModel* from)
    : QDialog(parent), bridge_(bridge), appSupportRoot_(std::move(appSupportRoot)), folder_(std::move(startFolder)), ready_(from == nullptr), from_(from)
{
    setWindowTitle(tr("Begin a Story"));
    setMinimumWidth(480);
    auto* layout = new QVBoxLayout(this);
    summary_ = new QLabel(tr("Reading the Mosaic…"), this);
    summary_->setObjectName(QStringLiteral("beginContents"));
    summary_->setWordWrap(true);
    summary_->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
    summary_->setVisible(from_ != nullptr);
    layout->addWidget(summary_);
    fields_ = new QWidget(this);
    auto* form = new QFormLayout(fields_);
    form->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(fields_);

    titleField_ = new QLineEdit(this);
    titleField_->setPlaceholderText(tr("My Novel"));
    form->addRow(tr("Title:"), titleField_);

    slugField_ = new QLineEdit(this);
    slugField_->setPlaceholderText(tr("my-novel"));
    form->addRow(tr("Slug:"), slugField_);

    authorField_ = new QComboBox(this);
    authorField_->setEditable(true);
    authorField_->setObjectName(QStringLiteral("authorField"));
    const QVariantMap menu = bridge_->getPenNames(appSupportRoot_);
    const QStringList pens = menu.value(QStringLiteral("penNames")).toStringList();
    authorField_->addItems(pens);
    authorField_->setCurrentIndex(int(pens.indexOf(menu.value(QStringLiteral("default")).toString())));   // -1: empty
    form->addRow(tr("Author:"), authorField_);

    formField_ = new QComboBox(this);   // SP-246 Q5: Novel unless the writer says otherwise
    formField_->addItem(tr("Short Story"), QStringLiteral("shortStory"));
    formField_->addItem(tr("Novella"), QStringLiteral("novella"));
    formField_->addItem(tr("Novel"), QStringLiteral("novel"));
    formField_->setCurrentIndex(2);
    form->addRow(tr("Form:"), formField_);

    auto* where = new QHBoxLayout;
    location_ = new QLabel(this);
    location_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    auto* choose = new QPushButton(tr("Choose…"), this);
    where->addWidget(location_, 1);
    where->addWidget(choose);
    form->addRow(tr("Location:"), where);

    error_ = new QLabel(this);
    error_->setWordWrap(true);
    error_->setStyleSheet(QStringLiteral("color: #c0392b"));
    error_->hide();
    layout->addWidget(error_);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
    createButton_ = buttons->addButton(tr("Begin"), QDialogButtonBox::AcceptRole);
    createButton_->setDefault(true);
    layout->addWidget(buttons);

    connect(titleField_, &QLineEdit::textChanged, this, [this](const QString& t) {
        if (!slugEdited_) {
            slugField_->setText(t.toLower().replace(QLatin1Char(' '), QLatin1Char('-'))
                                    .remove(QRegularExpression(QStringLiteral("[^a-z0-9-]"))));
        }
        refresh();
    });
    connect(slugField_, &QLineEdit::textEdited, this, [this] { slugEdited_ = true; refresh(); });
    connect(authorField_, &QComboBox::editTextChanged, this, &BeginStoryDialog::refresh);
    connect(choose, &QPushButton::clicked, this, [this] {
        const QString picked = bridge_->chooseFolder(folder_);
        if (!picked.isEmpty()) { folder_ = picked; }
        refresh();
    });
    connect(buttons, &QDialogButtonBox::accepted, this, from_ != nullptr ? &BeginStoryDialog::beginFromMosaic : &BeginStoryDialog::create);
    connect(buttons, &QDialogButtonBox::rejected, this, &BeginStoryDialog::reject);
    if (from_ != nullptr) {
        titleField_->setText(from_->mosaic() ? from_->mosaic()->name : QString());   // and its slug
        titleField_->setFocus();
        from_->previewBegin(this, [this](const QVariantMap& p) {
            if (p.contains(QStringLiteral("sceneCount"))) { summary_->setText(contents(p, from_->newerInOrder())); fit(); ready_ = !p.contains(QStringLiteral("unread")); refresh(); } else { summary_->hide(); fail(p.value(QStringLiteral("errorMessage")).toString()); }
        });
    }
    refresh();
}

void BeginStoryDialog::fail(const QString& message)
{
    error_->setText(tr("The story could not be begun: %1").arg(message));
    error_->show();
    fit();
}

void BeginStoryDialog::fit()
{
    layout()->activate();
    resize(width(), std::max(height(), layout()->totalHeightForWidth(width())));
}

void BeginStoryDialog::reject()
{
    if (making_) { return; }   // Q5: it cannot be stopped half way
    if (projectID_.isEmpty()) { QDialog::reject(); } else { accept(); }
}

void BeginStoryDialog::beginFromMosaic()
{
    if (making_) { return; }
    const QString path = composedPath(), author = authorField_->currentText().trimmed();
    making_ = true;
    error_->hide();
    fields_->setEnabled(false);
    auto* buttons = findChild<QDialogButtonBox*>();
    buttons->setEnabled(false);
    const QString said = summary_->text();
    summary_->setText(tr("Making the work…"));
    from_->begin({{QStringLiteral("projectRootPath"), path}, {QStringLiteral("title"), titleField_->text()},
                  {QStringLiteral("slug"), slugField_->text().trimmed()}, {QStringLiteral("form"), formField_->currentData()},
                  {QStringLiteral("identityID"), bridge_->identityID()}, {QStringLiteral("personaID"), bridge_->personaID()},
                  {QStringLiteral("displayName"), author}}, this, [=, this](const QVariantMap& r) {
        making_ = false;
        projectID_ = r.value(QStringLiteral("projectID")).toString();
        if (projectID_.isEmpty()) {
            fields_->setEnabled(true);
            buttons->setEnabled(true);
            summary_->setText(said);
            fail(r.value(QStringLiteral("errorDetail")).toString() == QLatin1String("exists")
                     ? tr("something with that name is already there. Choose another name or place.")
                     : r.value(QStringLiteral("errorMessage")).toString());
            return;
        }
        projectPath_ = path;
        bridge_->rememberPenName(appSupportRoot_, author);
        // What came with the scenes is shown: without its card a character linked to a scene is nowhere to be seen.
        const QStringList linked = r.value(QStringLiteral("linkedKinds")).toStringList();
        QStringList cards;
        for (const auto& k : ObjectKindScope::kinds(bridge_)) { if (linked.contains(k.kind)) { cards.append(QStringLiteral("objects.") + k.subdir); } }
        if (!cards.isEmpty()) { InspectorLayoutStore().startWith(bridge_, path, cards); }
        from_->keep()->admit(projectID_, path);
        if (const QVariantList skipped = r.value(QStringLiteral("skipped")).toList(); skipped.isEmpty()) { accept(); } else { showSkipped(skipped); }
    });
}

void BeginStoryDialog::showSkipped(const QVariantList& skipped)
{
    setWindowTitle(tr("“%1” Has Begun").arg(title()));
    summary_->setText(tr("Every word is in it. These could not be linked:"));
    fields_->hide();
    auto* list = new QListWidget(this);
    list->setObjectName(QStringLiteral("beginSkipped"));
    list->setWordWrap(true);
    for (const QVariant& v : skipped) {
        const QVariantMap s = v.toMap();
        const QString why = s.value(QStringLiteral("why")).toString();
        list->addItem((why == QLatin1String("work")    ? tr("%1: the work is not available, so its characters and places could not be read.")
                       : why == QLatin1String("world") ? tr("%1: its World is not available.")
                                                       : tr("%1: the link could not be made.")).arg(s.value(QStringLiteral("name")).toString()));
    }
    layout()->replaceWidget(fields_, list);
    auto* buttons = findChild<QDialogButtonBox*>();
    buttons->button(QDialogButtonBox::Cancel)->hide();
    createButton_->setText(tr("Done"));
    disconnect(buttons, &QDialogButtonBox::accepted, nullptr, nullptr);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    buttons->setEnabled(true);
    fit();
    list->setCurrentRow(0);
    list->setFocus();
}

QString BeginStoryDialog::title() const { return titleField_->text(); }

QString BeginStoryDialog::composedPath() const
{
    const QString slug = slugField_->text().trimmed();
    return folder_.isEmpty() || slug.isEmpty() ? QString() : QDir(folder_).filePath(slug + QStringLiteral(".inkwyn"));
}

void BeginStoryDialog::refresh()
{
    const QString path = composedPath();
    location_->setText(path.isEmpty() ? tr("Not chosen") : path);
    createButton_->setEnabled(ready_ && !titleField_->text().isEmpty() && !path.isEmpty()
                              && !authorField_->currentText().trimmed().isEmpty());
}

void BeginStoryDialog::create()
{
    error_->hide();
    QString failure;
    const auto connection = connect(bridge_, &ScriviBridge::errorOccurred, this,
                                    [&failure](int code, const QString& message) { failure = tr("Error %1: %2").arg(code).arg(message); });
    const QString path = composedPath();
    const QVariantMap r = bridge_->createProject(path, appSupportRoot_, titleField_->text(), slugField_->text().trimmed(),
                                                 authorField_->currentText().trimmed());
    disconnect(connection);
    projectID_ = r.value(QStringLiteral("projectID")).toString();
    if (projectID_.isEmpty()) {
        error_->setText(failure.isEmpty() ? tr("Could not create the project.") : failure);
        error_->show();
        return;
    }
    projectPath_ = path;
    const QString chosen = formField_->currentData().toString();
    if (chosen != QLatin1String("novel")) {   // a project without a form is a novel (scrivi.h); the others are written
        bridge_->setProjectLiterary(path, {{QStringLiteral("form"), chosen}});
    }
    accept();
}
