#include "BeginStoryDialog.hpp"

#include "ScriviBridge.hpp"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QVBoxLayout>

BeginStoryDialog::BeginStoryDialog(ScriviBridge* bridge, QString appSupportRoot, QString startFolder, QWidget* parent)
    : QDialog(parent), bridge_(bridge), appSupportRoot_(std::move(appSupportRoot)), folder_(std::move(startFolder))
{
    setWindowTitle(tr("Begin a Story"));
    setMinimumWidth(480);
    auto* layout = new QVBoxLayout(this);
    auto* form = new QFormLayout;
    layout->addLayout(form);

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
    connect(buttons, &QDialogButtonBox::accepted, this, &BeginStoryDialog::create);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    refresh();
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
    createButton_->setEnabled(!titleField_->text().isEmpty() && !path.isEmpty()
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
