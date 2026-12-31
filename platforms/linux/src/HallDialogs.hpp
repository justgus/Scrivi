#pragma once

// EP-068 S2 (SP-278, T-0844, T-0845) — the Hall's dialogs on Linux, as the Mac's sheets: Add a Completed Work… (`AdmitSheet`),
// Edition History… (`EditionHistorySheet`), Literary Information… (`LiteraryInformationSheet`). Read-only views over what
// the Hall already holds, and the admission's answers — no core call is made here (HallSurface makes them, off the UI thread).
// Header-only, included by HallSurface.cpp alone, so no build target lists a new file. No Q_OBJECT: lambdas only.
// AT-SPI: every field and list carries an accessible name; objectNames are the smoke's handles.

#include "HallSurface.hpp"
#include "ImportNotes.hpp"
#include "ManuscriptTypography.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QVBoxLayout>

#include <QCoreApplication>
#include <QFileInfo>

#include <algorithm>
#include <functional>

namespace HallText {

inline QString tr(const char* s) { return QCoreApplication::translate("HallSurface", s); }

// SP-263 Q3: a PDF (and an ePub Inkwyn cannot read, T-0784) is kept, not read, so its words are not counted.
inline bool isRead(const QVariantMap& e) { return e.value(QStringLiteral("textFormat")).toString() == QLatin1String("markdown"); }
inline bool isAdmitted(const QVariantMap& e) { return e.value(QStringLiteral("source")).toMap().contains(QStringLiteral("admittedFrom")); }
inline QString toldVerb(const QVariantMap& e) { return isAdmitted(e) ? tr("admitted") : tr("told"); }
inline QString capitalized(QString s) { if (!s.isEmpty()) { s[0] = s[0].toUpper(); } return s; }
inline QString words(const QVariantMap& e)
{
    return isRead(e) ? tr("%L1 words").arg(e.value(QStringLiteral("wordCount")).toLongLong()) : tr("Not counted");
}

// SP-263 Q4: the format an admitted original was in, as the writer names it.
inline QString formatName(const QString& f)
{
    if (f == QLatin1String("markdown")) { return tr("Markdown"); }
    if (f == QLatin1String("text")) { return tr("Plain text"); }
    if (f == QLatin1String("docx")) { return tr("Word document"); }
    if (f == QLatin1String("scrivener")) { return tr("Scrivener project"); }
    if (f == QLatin1String("pdf")) { return tr("PDF"); }
    if (f == QLatin1String("epub")) { return tr("EPUB"); }
    if (f == QLatin1String("image")) { return tr("Image"); }
    return f.isEmpty() ? tr("Unknown") : f;
}

inline const QList<std::pair<QString, QString>>& forms()
{
    static const QList<std::pair<QString, QString>> all{{QStringLiteral("shortStory"), tr("Short Story")},
                                                        {QStringLiteral("novella"), tr("Novella")},
                                                        {QStringLiteral("novel"), tr("Novel")}};
    return all;
}
inline QString formName(const QString& form)
{
    for (const auto& [raw, name] : forms()) { if (raw == form) { return name; } }
    return form;
}

// The Mac's `HallModel.reason`: a refusal in the writer's words, else the core's own.
inline QString reason(const QString& detail, const QString& message)
{
    if (detail == QLatin1String("tooLarge")) { return tr("it is larger than Inkwyn keeps (512 MB for a PDF or EPUB, 64 MB for anything else)."); }
    if (detail == QLatin1String("legacyDoc")) { return tr("it is an old Word document (.doc). Save it as .docx in Word, then add that."); }
    if (detail == QLatin1String("notText")) { return tr("it is not text Inkwyn can read."); }
    return message;
}

// The project it was told from, or — SP-263 — the file it was admitted from.
inline QString from(const QVariantMap& e)
{
    const QVariantMap s = e.value(QStringLiteral("source")).toMap();
    if (s.contains(QStringLiteral("admittedFrom"))) { return QFileInfo(s.value(QStringLiteral("admittedFrom")).toString()).fileName(); }
    const QString t = s.value(QStringLiteral("projectTitleAtTell")).toString();
    return t.isEmpty() ? tr("Untitled") : t;
}

} // namespace HallText

// SP-263 Q2: what the file will be admitted as, filled from the core's preview. Admit (or Admit Again, Q5) or Cancel.
class AdmitDialog : public QDialog
{
public:
    AdmitDialog(const QString& fileName, const QVariantMap& preview, const QString& defaultPenName, QWidget* parent)
        : QDialog(parent)
    {
        using namespace HallText;
        setWindowTitle(tr("Add a Completed Work"));
        setObjectName(QStringLiteral("admitDialog"));
        auto* v = new QVBoxLayout(this);
        auto* file = new QLabel(fileName, this);
        file->setEnabled(false);   // the secondary colour
        v->addWidget(file);
        auto* form = new QFormLayout;
        title_ = field(preview.value(QStringLiteral("title")).toString(), QStringLiteral("admitTitle"), tr("Title"));
        subtitle_ = field(preview.value(QStringLiteral("subtitle")).toString(), QStringLiteral("admitSubtitle"), tr("Subtitle"));
        form->addRow(tr("Title"), title_);
        form->addRow(tr("Subtitle"), subtitle_);

        authors_ = new QListWidget(this);
        authors_->setObjectName(QStringLiteral("admitAuthors"));
        authors_->setAccessibleName(tr("Authors"));
        authors_->setMaximumHeight(96);
        if (!defaultPenName.isEmpty()) { authors_->addItem(defaultPenName); }   // Q2: the default pen name
        newAuthor_ = field(QString(), QStringLiteral("admitNewAuthor"), tr("Add an author"));
        newAuthor_->setPlaceholderText(tr("Add an author"));
        auto* add = new QPushButton(tr("Add"), this);
        auto* remove = new QPushButton(tr("Remove"), this);
        remove->setAccessibleName(tr("Remove the chosen author"));
        const auto addAuthor = [this] {
            const QString n = newAuthor_->text().trimmed();
            if (!n.isEmpty() && authors_->findItems(n, Qt::MatchExactly).isEmpty()) { authors_->addItem(n); }
            newAuthor_->clear();
        };
        connect(add, &QPushButton::clicked, this, addAuthor);
        connect(newAuthor_, &QLineEdit::returnPressed, this, addAuthor);
        connect(remove, &QPushButton::clicked, this, [this] { delete authors_->currentItem(); });
        auto* row = new QHBoxLayout;
        row->addWidget(newAuthor_);
        row->addWidget(add);
        row->addWidget(remove);
        auto* box = new QVBoxLayout;
        box->addWidget(authors_);
        box->addLayout(row);
        form->addRow(tr("Authors"), box);

        form_ = new QComboBox(this);
        form_->setObjectName(QStringLiteral("admitForm"));
        form_->setAccessibleName(tr("Form"));
        for (const auto& [raw, name] : forms()) { form_->addItem(name, raw); }
        form_->setCurrentIndex(std::max(0, form_->findData(preview.value(QStringLiteral("form")).toString())));
        form->addRow(tr("Form"), form_);
        const bool readable = preview.contains(QStringLiteral("wordCount"));
        form->addRow(tr("Words"), new QLabel(readable ? tr("%L1").arg(preview.value(QStringLiteral("wordCount")).toLongLong())
                                                      : tr("Not counted"), this));
        v->addLayout(form);
        workingCopy_ = new QCheckBox(tr("Make a working copy"), this);
        workingCopy_->setObjectName(QStringLiteral("admitWorkingCopy"));
        workingCopy_->setVisible(readable);   // Q2: absent for a PDF or ePub, which is not read
        v->addWidget(workingCopy_);
        if (!readable) {
            auto* kept = new QLabel(tr("A %1 is kept as it is, not read: it opens in the desktop’s own viewer.")
                                        .arg(formatName(preview.value(QStringLiteral("format")).toString())), this);
            kept->setWordWrap(true);
            v->addWidget(kept);
        }
        again_ = preview.contains(QStringLiteral("alreadyAdmitted"));
        if (again_) {   // Q5
            auto* already = new QLabel(tr("“%1” is already in the Hall.").arg(fileName), this);
            already->setObjectName(QStringLiteral("admitAlready"));
            v->addWidget(already);
        }
        auto* buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
        QPushButton* admit = buttons->addButton(again_ ? tr("Admit Again") : tr("Admit"), QDialogButtonBox::AcceptRole);
        admit->setObjectName(QStringLiteral("admitButton"));
        admit->setDefault(true);
        connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
        v->addWidget(buttons);
        setMinimumWidth(440);
    }

    // {title, subtitle, authors, form, workingCopy}
    [[nodiscard]] QVariantMap answers() const
    {
        QStringList names;
        for (int i = 0; i < authors_->count(); ++i) { names << authors_->item(i)->text(); }
        return {{QStringLiteral("title"), title_->text().trimmed()}, {QStringLiteral("subtitle"), subtitle_->text().trimmed()},
                {QStringLiteral("authors"), names}, {QStringLiteral("form"), form_->currentData()},
                {QStringLiteral("workingCopy"), workingCopy_->isVisible() && workingCopy_->isChecked()}};
    }

protected:
    void keyPressEvent(QKeyEvent* e) override
    {
        // Return in "Add an author" adds the name; it never admits the work.
        if ((e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter) && newAuthor_->hasFocus()) { return; }
        QDialog::keyPressEvent(e);
    }

private:
    QLineEdit* field(const QString& text, const QString& name, const QString& spoken)
    {
        auto* f = new QLineEdit(text, this);
        f->setObjectName(name);
        f->setAccessibleName(spoken);
        return f;
    }

    QLineEdit* title_ = nullptr;
    QLineEdit* subtitle_ = nullptr;
    QLineEdit* newAuthor_ = nullptr;
    QListWidget* authors_ = nullptr;
    QComboBox* form_ = nullptr;
    QCheckBox* workingCopy_ = nullptr;
    bool again_ = false;
};

// SP-262 Q9: the work's editions, oldest first; Return or a double-click reads one; whether its project is on this device.
class EditionHistoryDialog : public QDialog
{
public:
    EditionHistoryDialog(const QList<QVariantMap>& editions, const QString& title, bool projectHere,
                         std::function<void(const QString& editionID)> read, QWidget* parent)
        : QDialog(parent)
    {
        using namespace HallText;
        setWindowTitle(title);
        setObjectName(QStringLiteral("editionHistory"));
        auto* v = new QVBoxLayout(this);
        list_ = new QListWidget(this);
        list_->setObjectName(QStringLiteral("editionHistoryList"));
        list_->setAccessibleName(tr("Editions of %1").arg(title));
        for (const QVariantMap& e : editions) {
            auto* item = new QListWidgetItem(HallSurface::ordinalEdition(e) + QLatin1Char('\n') +
                                             tr("%1 %2 · “%3” · %4").arg(capitalized(toldVerb(e)), HallSurface::toldDate(e),
                                                                         from(e), words(e)), list_);
            item->setData(Qt::UserRole, e.value(QStringLiteral("editionID")));
            item->setData(Qt::AccessibleTextRole, tr("%1, %2 %3, %4").arg(HallSurface::ordinalEdition(e), toldVerb(e),
                                                                           HallSurface::toldDate(e), words(e)));
        }
        list_->setCurrentRow(0);
        connect(list_, &QListWidget::itemActivated, this, [this, read](QListWidgetItem* item) {
            accept();
            read(item->data(Qt::UserRole).toString());
        });
        v->addWidget(list_);
        auto* where = new QLabel(projectHere ? tr("Its project is in the Keep.") : tr("Its project cannot be found on this device."), this);
        where->setObjectName(QStringLiteral("editionHistoryProject"));
        where->setEnabled(false);
        v->addWidget(where);
        auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
        connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
        v->addWidget(buttons);
        resize(440, 360);
    }

    [[nodiscard]] QListWidget* list() const { return list_; }

private:
    QListWidget* list_ = nullptr;
};

// SP-262 Q8: an edition's record, read-only — an edition never changes. `penNames`: id → the name now (for "now “…”").
class LiteraryInformationDialog : public QDialog
{
public:
    LiteraryInformationDialog(const QVariantMap& e, const QHash<QString, QString>& penNames, QWidget* parent) : QDialog(parent)
    {
        using namespace HallText;
        setWindowTitle(tr("Literary Information"));
        setObjectName(QStringLiteral("literaryInformation"));
        auto* v = new QVBoxLayout(this);
        const auto section = [this, v](const QString& name) {
            auto* g = new QGroupBox(name, this);
            g->setAccessibleName(name);
            auto* f = new QFormLayout(g);
            v->addWidget(g);
            return f;
        };
        const auto row = [this](QFormLayout* f, const QString& label, const QString& value) {
            auto* l = new QLabel(value, this);
            l->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
            l->setAccessibleName(label);
            l->setAccessibleDescription(value);
            f->addRow(label, l);
        };
        QFormLayout* top = section(HallSurface::titleOf(e));
        row(top, tr("Title"), HallSurface::titleOf(e));
        if (const QString s = e.value(QStringLiteral("subtitle")).toString(); !s.isEmpty()) { row(top, tr("Subtitle"), s); }
        row(top, tr("Edition"), HallSurface::ordinalEdition(e));
        row(top, capitalized(toldVerb(e)), HallSurface::toldDate(e));

        QFormLayout* authors = section(tr("Authors"));
        const QVariantList credited = e.value(QStringLiteral("authors")).toList();
        if (credited.isEmpty()) { authors->addRow(new QLabel(tr("No author is credited."), this)); }
        for (const QVariant& a : credited) {
            const QVariantMap m = a.toMap();
            const QString name = m.value(QStringLiteral("displayName")).toString(), id = m.value(QStringLiteral("penNameID")).toString();
            const QString now = penNames.value(id);
            row(authors, name, id.isEmpty() ? tr("Not a pen name")
                               : (now.isEmpty() || now == name) ? tr("Pen name") : tr("Pen name, now “%1”").arg(now));
        }

        QFormLayout* work = section(tr("The Work"));
        const QVariantMap literary = e.value(QStringLiteral("literary")).toMap();
        row(work, tr("Form"), literary.isEmpty() ? tr("Not recorded") : formName(literary.value(QStringLiteral("form")).toString()));
        row(work, tr("Bar"), literary.isEmpty() ? tr("Not recorded") : tr("%L1 words").arg(literary.value(QStringLiteral("bar")).toLongLong()));
        row(work, tr("Words"), words(e));
        const QVariantMap source = e.value(QStringLiteral("source")).toMap();
        if (isAdmitted(e)) {   // SP-263 AC4
            row(work, tr("Admitted from"), from(e));
            row(work, tr("Format"), formatName(source.value(QStringLiteral("format")).toString()));
        } else {
            row(work, tr("Project at the Tell"), from(e));
        }
        if (const QVariantList report = source.value(QStringLiteral("report")).toList(); !report.isEmpty()) {
            QFormLayout* notes = section(tr("Notes on the Admission"));
            auto* l = new QLabel(importNotes(report), this);
            l->setWordWrap(true);
            notes->addRow(l);
        }

        QFormLayout* type = section(tr("Typography"));
        const QVariantMap t = e.value(QStringLiteral("typography")).toMap();
        const ManuscriptTypography d;
        const QString indent = t.value(QStringLiteral("paragraphIndent"), QStringLiteral("book")).toString();
        row(type, tr("Typeface"), t.value(QStringLiteral("typeface"), d.faceName).toString());
        row(type, tr("Size"), tr("%1 pt").arg(qRound(t.value(QStringLiteral("textSize"), d.size).toDouble())));
        row(type, tr("Paragraph Indent"), capitalized(indent));

        auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
        connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
        v->addWidget(buttons);
        setMinimumWidth(420);
    }
};
