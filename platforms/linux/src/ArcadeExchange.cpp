// EP-069 S4 (SP-287, T-0871, T-0872) — Export Collection…, Import Collection… and Associate a File… on Linux, as the Mac's
// SP-270 left them (`ArcadeModel.swift:448–532`, `ArcadeView.swift:1140–1240`). The package format is the core's alone.

#include "LastFolder.hpp"
#include "ArcadeExchange.hpp"

#include "ArcadeAdd.hpp"
#include "ArcadeSurface.hpp"
#include "AsyncCall.hpp"
#include "HallDialogs.hpp"
#include "ScriviBridge.hpp"

#include <QCheckBox>
#include <QCoreApplication>
#include <QFile>
#include <QComboBox>
#include <QDateTime>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLocale>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollBar>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <algorithm>

namespace {

QString tr(const char* s) { return QCoreApplication::translate("ArcadeExchange", s); }

// SP-287 Q5: the core's refusals in the writer's words; anything else as the core says it.
QString reasonOf(const QVariantMap& r)
{
    const QString d = r.value(QStringLiteral("errorDetail")).toString();
    if (d == QLatin1String("notACollection")) { return tr("This is not an Inkwyn Collection."); }
    if (d == QLatin1String("laterSchema")) { return tr("This Collection was made by a later Inkwyn."); }
    if (d == QLatin1String("unsafeEntry")) { return tr("This Collection's contents are not safe to open."); }
    return HallText::reason(d, r.value(QStringLiteral("errorMessage")).toString());
}

QString date(const QString& iso)
{
    const QDateTime d = QDateTime::fromString(iso, Qt::ISODate);
    return d.isValid() ? QLocale().toString(d.toLocalTime(), QLocale::ShortFormat) : iso;
}

QLabel* heading(const QString& text, QWidget* parent)
{
    auto* h = new QLabel(text, parent);
    QFont f = h->font();
    f.setPointSizeF(f.pointSizeF() * 1.4);
    f.setWeight(QFont::DemiBold);
    h->setFont(f);
    h->setWordWrap(true);
    return h;
}

QLabel* quiet(const QString& text, QWidget* parent)
{
    auto* l = new QLabel(text, parent);
    l->setEnabled(false);
    l->setWordWrap(true);
    return l;
}

} // namespace

// ---- Export Collection… (T-0871) ------------------------------------------------------------------------------------------

ArcadeExportDialog::ArcadeExportDialog(ArcadeSurface* arcade, const QString& collectionID, QWidget* parent)
    : QDialog(parent), arcade_(arcade)
{
    const ArcadeSurface::Arch* given = nullptr;
    for (const ArcadeSurface::Arch& a : arcade->arches()) {
        if (a.collection && a.id == collectionID) { given = &a; }
    }
    // I-0396: with no picker, the title names the Collection being exported.
    const QString title = given != nullptr ? tr("Export “%1”").arg(given->name) : tr("Export Collection");
    setWindowTitle(title);
    resize(460, 380);
    auto* v = new QVBoxLayout(this);
    v->addWidget(heading(title, this));
    auto* form = new QFormLayout;
    collection_ = new QComboBox(this);
    collection_->setAccessibleName(tr("Collection"));
    QString preferred = collectionID;
    if (given == nullptr) {   // the Mac's default: the chosen work's Collection, else the first
        for (const ArcadeSurface::Occurrence& o : arcade->selection()) {
            if (preferred.isEmpty()) { preferred = o.arch; }
        }
    }
    for (const ArcadeSurface::Arch& a : arcade->arches()) {
        if (!a.collection) { continue; }
        collection_->addItem(a.name, a.id);
        if (a.id == preferred) { collection_->setCurrentIndex(collection_->count() - 1); }
    }
    if (given == nullptr) { form->addRow(tr("Collection"), collection_); }
    else { collection_->hide(); }
    history_ = new QComboBox(this);
    history_->addItems({tr("Current revision"), tr("Full History")});
    history_->setAccessibleName(tr("History"));
    form->addRow(tr("History"), history_);
    documents_ = new QComboBox(this);
    documents_->addItems({tr("References only"), tr("Include documents")});
    documents_->setAccessibleName(tr("Documents"));
    form->addRow(tr("Documents"), documents_);
    v->addLayout(form);
    leftOut_ = new QLabel(this);
    leftOut_->setWordWrap(true);
    v->addWidget(leftOut_);
    rights_ = quiet(tr("Include only documents you may share."), this);
    v->addWidget(rights_);
    v->addStretch(1);
    note_ = new QLabel(this);
    note_->setWordWrap(true);
    note_->hide();
    v->addWidget(note_);
    bar_ = new QProgressBar(this);
    bar_->setRange(0, 0);   // Q3: indeterminate — the core writes it in one call
    bar_->hide();
    v->addWidget(bar_);
    auto* buttons = new QDialogButtonBox(this);
    buttons->addButton(QDialogButtonBox::Cancel);
    export_ = buttons->addButton(tr("Export…"), QDialogButtonBox::AcceptRole);
    export_->setDefault(true);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(export_, &QPushButton::clicked, this, &ArcadeExportDialog::run);
    v->addWidget(buttons);
    connect(collection_, &QComboBox::currentIndexChanged, this, &ArcadeExportDialog::update);
    connect(documents_, &QComboBox::currentIndexChanged, this, &ArcadeExportDialog::update);
    update();
}

QString ArcadeExportDialog::chosen() const { return collection_->currentData().toString(); }

QString ArcadeExportDialog::leftOutText() const { return leftOut_->isHidden() ? QString() : leftOut_->text(); }

QString ArcadeExportDialog::failure() const { return note_->isHidden() ? QString() : note_->text(); }

// Q2 (the Mac's leftOut): with its documents, a protected work's is never included, nor one this device does not have.
void ArcadeExportDialog::update()
{
    const auto [prot, missing] = arcade_->leftOut(chosen());
    const bool documents = documents_->currentIndex() == 1;
    QStringList lines;
    if (documents && prot > 0) { lines.append(tr("%n will be left out: protected.", nullptr, prot)); }
    if (documents && missing > 0) { lines.append(tr("%n will be left out: the document is not here.", nullptr, missing)); }
    leftOut_->setText(lines.join(u'\n'));
    leftOut_->setHidden(lines.isEmpty());
    rights_->setHidden(!documents);
    export_->setEnabled(!chosen().isEmpty());
}

// Q2, Q3: where, then the package written off the UI thread — no timeout: a Collection with its documents may take minutes.
void ArcadeExportDialog::run()
{
    const QString id = chosen();
    if (id.isEmpty()) { return; }
    QString name = collection_->currentText();
    name.replace(u'/', u'-');
    const QString suggested = QDir(LastFolder::start(QStringLiteral("collection"))).filePath(name + QStringLiteral(".inkwyncollection"));
    QString path = arcade_->askSavePath ? arcade_->askSavePath(suggested)
                                        : LastFolder::keepParent(QStringLiteral("collection"),
                                                                 QFileDialog::getSaveFileName(this, tr("Export Collection"), suggested,
                                                                                              tr("Inkwyn Collection (*.inkwyncollection)")));
    if (path.isEmpty()) { return; }
    if (!path.endsWith(QLatin1String(".inkwyncollection"), Qt::CaseInsensitive)) { path += QStringLiteral(".inkwyncollection"); }
    for (QWidget* w : {static_cast<QWidget*>(collection_), static_cast<QWidget*>(history_), static_cast<QWidget*>(documents_),
                       static_cast<QWidget*>(export_)}) {
        w->setEnabled(false);
    }
    note_->hide();
    bar_->show();
    const QVariantMap options{{QStringLiteral("history"), history_->currentIndex() == 1},
                              {QStringLiteral("documents"), documents_->currentIndex() == 1}};
    const QString root = arcade_->appSupportRoot();
    AsyncCall::run<QVariantMap>(this, [root, id, path, options] {
        ScriviBridge b;
        QVariantMap r = b.arcadeExportCollection(root, id, path, options);
        if (b.lastCallFailed()) { r.insert(QStringLiteral("failed"), true); }
        return r;
    }, [this](QVariantMap r) {
        bar_->hide();
        if (r.value(QStringLiteral("failed")).toBool()) {   // the core leaves no file behind
            note_->setText(tr("It was not exported: %1").arg(reasonOf(r)));
            note_->show();
            for (QWidget* w : {static_cast<QWidget*>(collection_), static_cast<QWidget*>(history_), static_cast<QWidget*>(documents_)}) {
                w->setEnabled(true);
            }
            update();
            return;
        }
        result_ = r;
        accept();
    }, {}, 0);
}

void ArcadeSurface::exportCollection(const QString& collectionID)
{
    ArcadeExportDialog d(this, collectionID, window());
    if (d.exec() != QDialog::Accepted) { return; }
    const QVariantMap r = d.result();
    const QString file = QFileInfo(r.value(QStringLiteral("path")).toString()).fileName();
    QStringList out;
    for (const QVariant& v : r.value(QStringLiteral("notIncluded")).toList()) {
        const QVariantMap m = v.toMap();
        out.append(tr("%1 (%2)").arg(m.value(QStringLiteral("title")).toString(),
                                     m.value(QStringLiteral("reason")).toString() == QLatin1String("protected") ? tr("protected")
                                                                                                                : tr("not on this device")));
    }
    if (out.isEmpty()) {
        showNotice(tr("Exported “%1”.").arg(file));
        return;
    }
    // Q3: what was left out, named — a list does not fit a six-second notice.
    QMessageBox::information(window(), tr("Export Collection"),
                             tr("Exported “%1”.").arg(file) + QStringLiteral("\n\n") + tr("Their documents were left out:") +
                                 QStringLiteral("\n") + out.join(u'\n'));
}

QPair<int, int> ArcadeSurface::leftOut(const QString& collectionID) const
{
    int prot = 0, missing = 0;
    if (const Arch* a = arch(collectionID); a != nullptr) {
        for (const QString& m : a->members) {
            const QVariantMap w = works_.value(m);
            if (w.value(QStringLiteral("protected")).toBool()) { ++prot; }
            else if (w.value(QStringLiteral("document")).toString() == QLatin1String("missing")) { ++missing; }
        }
    }
    return {prot, missing};
}

// ---- Import Collection… (T-0872) ------------------------------------------------------------------------------------------

ArcadeImportDialog::ArcadeImportDialog(const QVariantMap& p, QWidget* parent)
    : QDialog(parent), works_(p.value(QStringLiteral("works")).toList())
{
    const QString name = p.value(QStringLiteral("name")).toString();
    setWindowTitle(tr("Import Collection"));
    resize(560, 480);
    auto* v = new QVBoxLayout(this);
    v->addWidget(heading(tr("Import “%1”").arg(name), this));
    if (const QString d = p.value(QStringLiteral("description")).toString(); !d.isEmpty()) { v->addWidget(quiet(d, this)); }
    v->addWidget(quiet(tr("Exported %1 · %2 · %3")
                           .arg(date(p.value(QStringLiteral("exportedAt")).toString()),
                                p.value(QStringLiteral("history")).toBool() ? tr("Full History") : tr("Current revision"),
                                p.value(QStringLiteral("documents")).toBool() ? tr("Documents included") : tr("References only")),
                       this));
    rows_ = new QTreeWidget(this);
    rows_->setColumnCount(3);
    rows_->setHeaderLabels({tr("Title"), tr(""), tr("Format")});
    rows_->setRootIsDecorated(false);
    rows_->header()->setStretchLastSection(false);
    rows_->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    rows_->setAccessibleName(tr("The works it brings"));
    v->addWidget(rows_, 1);
    copies_ = new QCheckBox(tr("Add copies instead"), this);
    v->addWidget(copies_);
    auto* off = quiet(tr("Off: a work already in the Arcade joins the Collection as it is; its details are not changed."), this);
    v->addWidget(off);
    const bool already = std::any_of(works_.begin(), works_.end(), [](const QVariant& w) {
        return !w.toMap().value(QStringLiteral("alreadyCollected")).toString().isEmpty();
    });
    copies_->setVisible(already);
    off->setVisible(already);
    auto* buttons = new QDialogButtonBox(this);
    buttons->addButton(QDialogButtonBox::Cancel);
    import_ = buttons->addButton(tr("Import"), QDialogButtonBox::AcceptRole);
    import_->setDefault(true);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(import_, &QPushButton::clicked, this, &QDialog::accept);
    v->addWidget(buttons);
    connect(copies_, &QCheckBox::toggled, this, &ArcadeImportDialog::fill);
    fill();
}

// The Mac's rows: already in the Arcade (unless copies), else a document not included (and why), else new.
void ArcadeImportDialog::fill()
{
    rows_->clear();
    for (const QVariant& v : std::as_const(works_)) {
        const QVariantMap w = v.toMap();
        QString mark = tr("New");
        if (!w.value(QStringLiteral("alreadyCollected")).toString().isEmpty() && !copies_->isChecked()) { mark = tr("Already in the Arcade"); }
        else if (!w.value(QStringLiteral("hasDocument")).toBool()) {
            mark = w.value(QStringLiteral("notIncluded")).toString() == QLatin1String("protected") ? tr("Document not included: protected")
                                                                                                    : tr("Document not included");
        }
        auto* it = new QTreeWidgetItem({w.value(QStringLiteral("title")).toString(), mark,
                                        HallText::formatName(w.value(QStringLiteral("format")).toString())});
        it->setData(0, Qt::AccessibleTextRole, it->text(0) + QStringLiteral(", ") + mark);
        rows_->addTopLevelItem(it);
    }
}

QString ArcadeImportDialog::rowText(int row, int column) const
{
    const QTreeWidgetItem* it = rows_->topLevelItem(row);
    return it != nullptr ? it->text(column) : QString();
}

// Q4, Q5: the package chosen, its preview read (nothing written), then the import in the Arcade's write queue — so no Undo can
// overtake it — as one Undo that takes the Collection away and leaves its works standing alone.
void ArcadeSurface::importCollection(const QString& packagePath)
{
    QString path = packagePath;
    if (path.isEmpty()) {
        path = askOpenPath ? askOpenPath(true)
                           : LastFolder::openFile(window(), QStringLiteral("collection"), tr("Import Collection"),
                                                  tr("Inkwyn Collection (*.inkwyncollection)"));
    }
    if (path.isEmpty()) { return; }
    const QString root = appSupportRoot_;
    const QString file = QFileInfo(path).fileName();
    AsyncCall::run<QVariantMap>(this, [root, path] {
        ScriviBridge b;
        QVariantMap r = b.arcadeImportCollection(root, path, {{QStringLiteral("preview"), true}});
        if (b.lastCallFailed()) { r.insert(QStringLiteral("failed"), true); }
        return r;
    }, [this, path, file](QVariantMap p) {
        if (p.value(QStringLiteral("failed")).toBool()) {
            QMessageBox::warning(window(), tr("Import Collection"), tr("“%1” could not be imported.").arg(file) + u'\n' + reasonOf(p));
            return;
        }
        ArcadeImportDialog d(p, window());
        if (d.exec() != QDialog::Accepted) { return; }
        const QVariantMap step{{QStringLiteral("import"), path}, {QStringLiteral("copies"), d.copies()->isChecked()}};
        record(tr("Import Collection"), {step}, tr("“%1” could not be imported.").arg(file),
               tr("Imported “%1”.").arg(p.value(QStringLiteral("name")).toString()), [this] { scroll_->setValue(0); });   // its arch is first
    }, [this, file] {
        QMessageBox::warning(window(), tr("Import Collection"), tr("“%1” took too long to read.").arg(file));
    });
}

// ---- Associate a File… (T-0872, Q6): not undoable, as an admission is not ------------------------------------------------

void ArcadeSurface::associate(const QString& collectedID, const QString& filePath, bool force)
{
    QString path = filePath;
    if (path.isEmpty()) {
        path = askOpenPath ? askOpenPath(false) : LastFolder::openFile(window(), QStringLiteral("arcade"), tr("Associate a File"));
    }
    if (path.isEmpty()) { return; }
    const QString root = appSupportRoot_;
    AsyncCall::run<QVariantMap>(this, [root, collectedID, path, force] {
        const std::optional<ArcadeAdd::Pdf> pdf = ArcadeAdd::isPdf(path) ? ArcadeAdd::readPdf(path, 64) : std::nullopt;
        QVariantMap o;
        if (pdf) { o.insert(QStringLiteral("pdf"), pdf->facts); }
        if (force) { o.insert(QStringLiteral("force"), true); }
        ScriviBridge b;
        QVariantMap r = b.arcadeAssociate(root, collectedID, path, o);
        if (b.lastCallFailed()) { r.insert(QStringLiteral("failed"), true); }
        if (pdf && !pdf->coverPath.isEmpty()) { QFile::remove(pdf->coverPath); }
        return r;
    }, [this, collectedID, path](QVariantMap r) {
        if (r.value(QStringLiteral("failed")).toBool()) {
            QMessageBox::warning(window(), tr("Associate a File"), tr("The file could not be used: %1").arg(reasonOf(r)));
            return;
        }
        if (r.value(QStringLiteral("mismatch")).toBool()) {
            const QString q = tr("This file is not the one that was exported. Use it anyway?");
            bool use = false;
            if (askUseAnyway) {
                use = askUseAnyway(q);
            } else {
                QMessageBox m(QMessageBox::Question, tr("Associate a File"), q, QMessageBox::Cancel, window());
                QPushButton* useIt = m.addButton(tr("Use It"), QMessageBox::AcceptRole);
                m.setDefaultButton(QMessageBox::Cancel);
                m.exec();
                use = m.clickedButton() == useIt;
            }
            if (use) { associate(collectedID, path, true); }
            return;
        }
        load();   // the work is whole: its ghost lifts
    }, {}, 0);   // the file is copied in: no timeout
}
