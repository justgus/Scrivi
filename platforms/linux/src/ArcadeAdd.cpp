#include "LastFolder.hpp"
#include "ArcadeAdd.hpp"

#include "AsyncCall.hpp"
#include "HallDialogs.hpp"
#include "ScriviBridge.hpp"

#include <QCheckBox>
#include <QCollator>
#include <QLocale>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QDirIterator>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHeaderView>
#include <QImage>
#include <QLabel>
#include <QLineEdit>
#include <QMimeDatabase>
#include <QPainter>
#include <QPdfDocument>
#include <QPixmap>
#include <QProgressBar>
#include <QPushButton>
#include <QTreeWidget>
#include <QUuid>
#include <QVBoxLayout>

namespace ArcadeAdd {

namespace {

QString tr(const char* s) { return QCoreApplication::translate("ArcadeAdd", s); }

// What a refusal says, in the writer's words (the Mac's HallModel.reason).
QString reasonOf(const QVariantMap& r)
{
    return HallText::reason(r.value(QStringLiteral("errorDetail")).toString(), r.value(QStringLiteral("errorMessage")).toString());
}

// The options an admit takes: the PDF's facts and first page when it has them.
QVariantMap options(const std::optional<Pdf>& pdf)
{
    QVariantMap o;
    if (pdf) {
        o.insert(QStringLiteral("pdf"), pdf->facts);
        if (!pdf->coverPath.isEmpty()) { o.insert(QStringLiteral("coverPath"), pdf->coverPath); }
    }
    return o;
}

void removeCover(const std::optional<Pdf>& pdf)
{
    if (pdf && !pdf->coverPath.isEmpty()) { QFile::remove(pdf->coverPath); }
}

QString contributorsLine(const QVariantList& cs)
{
    QStringList out;
    for (const QVariant& v : cs) {
        const QVariantMap c = v.toMap();
        const QString role = c.value(QStringLiteral("role")).toString();
        out.append(role == QLatin1String("author") ? c.value(QStringLiteral("name")).toString()
                                                   : QStringLiteral("%1 (%2)").arg(c.value(QStringLiteral("name")).toString(), role));
    }
    return out.join(QStringLiteral(", "));
}

} // namespace

// ---- PDF (Q2) -------------------------------------------------------------------------------------------------------------

bool isPdf(const QString& path)
{
    return QMimeDatabase().mimeTypeForFile(path, QMimeDatabase::MatchExtension).inherits(QStringLiteral("application/pdf"));
}

std::optional<Pdf> readPdf(const QString& path, int coverWidth)
{
    QPdfDocument doc;
    const QPdfDocument::Error e = doc.load(path);
    Pdf out;
    // shortcut: Qt PDF reports only a PDF it cannot open as locked; one with an owner password alone opens and is not flagged
    // encrypted, where the Mac's CGPDFDocument.isEncrypted says so — upgrade if Qt PDF gains the flag.
    if (e == QPdfDocument::Error::IncorrectPassword || e == QPdfDocument::Error::UnsupportedSecurityScheme) {
        out.facts = {{QStringLiteral("pages"), 0}, {QStringLiteral("encrypted"), true}};
        return out;
    }
    if (e != QPdfDocument::Error::None) { return std::nullopt; }
    out.facts = {{QStringLiteral("pages"), doc.pageCount()}, {QStringLiteral("encrypted"), false}};
    for (const auto& [key, field] : {std::pair{"title", QPdfDocument::MetaDataField::Title},
                                     std::pair{"author", QPdfDocument::MetaDataField::Author},
                                     std::pair{"subject", QPdfDocument::MetaDataField::Subject},
                                     std::pair{"keywords", QPdfDocument::MetaDataField::Keywords}}) {
        const QString v = doc.metaData(field).toString().trimmed();
        if (!v.isEmpty()) { out.facts.insert(QString::fromLatin1(key), v); }
    }
    if (doc.pageCount() > 0) {
        const QSizeF pt = doc.pagePointSize(0);
        if (pt.width() > 0 && pt.height() > 0) {
            const QSize px(coverWidth, int(std::round(coverWidth * pt.height() / pt.width())));
            QImage page = doc.render(0, px);
            if (!page.isNull()) {
                QImage white(page.size(), QImage::Format_RGB32);   // a page with no background of its own is white
                white.fill(Qt::white);
                QPainter(&white).drawImage(0, 0, page);
                const QString file = QDir::temp().filePath(QStringLiteral("inkwyn-cover-%1.png").arg(QUuid::createUuid().toString(QUuid::WithoutBraces)));
                if (white.save(file, "PNG")) { out.coverPath = file; }
            }
        }
    }
    return out;
}

// ---- Folders (SP-269 Q17, Q19) --------------------------------------------------------------------------------------------

bool isFolder(const QString& path)
{
    const QFileInfo f(path);
    return f.isDir() && f.suffix().compare(QLatin1String("scriv"), Qt::CaseInsensitive) != 0;
}

QStringList expand(const QStringList& paths)
{
    QStringList out;
    for (const QString& p : paths) {
        if (!isFolder(p)) { out.append(p); continue; }
        QStringList inside;
        QDirIterator it(p, QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);   // hidden skipped
        while (it.hasNext()) {
            const QString f = it.next();
            const QFileInfo fi(f);
            if (fi.isDir()) {
                if (fi.suffix().compare(QLatin1String("scriv"), Qt::CaseInsensitive) == 0) { inside.append(f); }
                continue;
            }
            bool inScriv = false;   // a file inside a Scrivener project is the project's
            for (QDir d = fi.dir(); d.path() != p && !d.isRoot(); d.cdUp()) {
                if (d.dirName().endsWith(QLatin1String(".scriv"), Qt::CaseInsensitive)) { inScriv = true; break; }
            }
            if (!inScriv) { inside.append(f); }
        }
        out += inside;
    }
    // The C locale ignores numeric mode (Qt's docs), and a session can run in it (CI does): "Book 10" would come before "Book 2".
    QCollator c(QLocale().language() == QLocale::C ? QLocale(QLocale::English) : QLocale());
    c.setNumericMode(true);
    c.setCaseSensitivity(Qt::CaseInsensitive);
    std::sort(out.begin(), out.end(), [&c](const QString& a, const QString& b) { return c.compare(a, b) < 0; });
    return out;
}

QStringList choose(QWidget* parent, bool folder)
{
    if (folder) {
        const QString d = LastFolder::openFolder(parent, QStringLiteral("arcade"), tr("Add a Folder"));
        return d.isEmpty() ? QStringList() : QStringList{d};
    }
    const QStringList files = QFileDialog::getOpenFileNames(
        parent, tr("Add a Work"), LastFolder::start(QStringLiteral("arcade")),
        tr("Works (*.epub *.pdf *.docx *.md *.markdown *.txt *.png *.jpg *.jpeg *.gif);;All files (*)"));
    LastFolder::keepParent(QStringLiteral("arcade"), files.value(0));
    return files;
}

void add(QWidget* parent, const QString& root, const QStringList& paths, const QVariantList& collections,
         const std::function<void(const QString&)>& done, const std::function<void(const QVariantMap&, const QString&)>& placed)
{
    const QStringList files = expand(paths);
    if (files.isEmpty()) { return; }
    const bool folder = std::any_of(paths.begin(), paths.end(), isFolder);
    if (files.size() == 1 && !folder) {
        AdmitDialog d(root, files.first(), parent);
        if (d.exec() == QDialog::Accepted && !d.added().isEmpty() && done) { done(d.added()); }
        return;
    }
    const QString suggested = paths.size() == 1 && folder ? QFileInfo(paths.first()).fileName() : QString();
    BulkDialog d(root, files, suggested, collections, parent);
    d.exec();
    if (!d.placement().isEmpty() && placed) { placed(d.placement(), d.placementName()); }
    if (!d.added().isEmpty() && done) { done(d.added().first()); }
}

// ---- One file ------------------------------------------------------------------------------------------------------------

AdmitDialog::AdmitDialog(QString root, QString path, QWidget* parent) : QDialog(parent), root_(std::move(root)), path_(std::move(path))
{
    setWindowTitle(tr("Add a Work"));
    setMinimumWidth(480);
    auto* v = new QVBoxLayout(this);
    auto* heading = new QLabel(tr("Add a Work"), this);
    QFont hf = heading->font();
    hf.setPointSizeF(hf.pointSizeF() * 1.4);
    hf.setWeight(QFont::DemiBold);
    heading->setFont(hf);
    v->addWidget(heading);
    auto* file = new QLabel(QFileInfo(path_).fileName(), this);
    file->setEnabled(false);
    v->addWidget(file);
    auto* body = new QHBoxLayout;
    cover_ = new QLabel(this);
    cover_->hide();
    body->addWidget(cover_, 0, Qt::AlignTop);
    form_ = new QFormLayout;
    title_ = new QLineEdit(this);
    title_->setObjectName(QStringLiteral("title"));
    title_->setAccessibleName(tr("Title"));
    form_->addRow(tr("Title"), title_);
    body->addLayout(form_, 1);
    v->addLayout(body);
    note_ = new QLabel(tr("Reading the file…"), this);
    note_->setWordWrap(true);
    v->addWidget(note_);
    auto* buttons = new QDialogButtonBox(this);
    buttons->addButton(QDialogButtonBox::Cancel);
    add_ = buttons->addButton(tr("Add"), QDialogButtonBox::AcceptRole);
    add_->setDefault(true);
    add_->setEnabled(false);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(add_, &QPushButton::clicked, this, &AdmitDialog::admit);
    v->addWidget(buttons);

    // Read off the UI thread: a PDF's facts and first page (Q2), then the core's preview — nothing written.
    const QString r0 = root_, p = path_;
    AsyncCall::run<QVariantMap>(this, [r0, p] {
        const QString& root = r0;
        const std::optional<Pdf> pdf = isPdf(p) ? readPdf(p) : std::nullopt;
        ScriviBridge b;
        QVariantMap o = options(pdf);
        o.insert(QStringLiteral("preview"), true);
        QVariantMap r = b.arcadeAdmit(root, p, o);
        if (b.lastCallFailed()) { r.insert(QStringLiteral("failed"), true); }
        if (pdf) {
            r.insert(QStringLiteral("_pdfFacts"), pdf->facts);
            r.insert(QStringLiteral("_pdfCover"), pdf->coverPath);
        }
        return r;
    }, [this](QVariantMap r) {
        if (r.contains(QStringLiteral("_pdfFacts"))) {
            pdf_ = Pdf{r.take(QStringLiteral("_pdfFacts")).toMap(), r.take(QStringLiteral("_pdfCover")).toString()};
        }
        if (r.value(QStringLiteral("failed")).toBool()) {
            note_->setText(tr("This file cannot be added: %1").arg(reasonOf(r)));
            note_->setStyleSheet(QStringLiteral("color: #c0392b"));
            return;
        }
        showPreview(r);
    }, [this] { note_->setText(tr("This file cannot be added: it took too long to read.")); }, AsyncCall::kDefaultTimeoutMs);
}

AdmitDialog::~AdmitDialog() { removeCover(pdf_); }

QString AdmitDialog::failure() const
{
    return note_->text().startsWith(tr("This file cannot")) || note_->text().startsWith(tr("It was not added")) ? note_->text() : QString();
}

void AdmitDialog::showPreview(const QVariantMap& p)
{
    preview_ = p;
    title_->setText(p.value(QStringLiteral("title")).toString());
    const auto row = [this](const QString& label, const QString& value) {
        if (value.isEmpty()) { return; }
        auto* l = new QLabel(value, this);
        l->setWordWrap(true);
        l->setTextInteractionFlags(Qt::TextSelectableByMouse);
        form_->addRow(label, l);
    };
    row(tr("Subtitle"), p.value(QStringLiteral("subtitle")).toString());
    row(tr("By"), contributorsLine(p.value(QStringLiteral("contributors")).toList()));
    row(tr("Publisher"), p.value(QStringLiteral("publisher")).toString());
    row(tr("Published"), p.value(QStringLiteral("published")).toString());
    row(tr("Language"), p.value(QStringLiteral("language")).toString());
    QStringList ids;
    for (const QVariant& v : p.value(QStringLiteral("identifiers")).toList()) {
        ids.append(v.toMap().value(QStringLiteral("scheme")).toString().toUpper() + u' ' + v.toMap().value(QStringLiteral("value")).toString());
    }
    row(tr("Identifiers"), ids.join(QStringLiteral(", ")));
    row(tr("Format"), HallText::formatName(p.value(QStringLiteral("format")).toString()));
    row(tr("Cover"), p.value(QStringLiteral("hasCover")).toBool() ? tr("Its own") : tr("One will be made from its title"));
    if (pdf_ && !pdf_->coverPath.isEmpty()) {
        const QPixmap px(pdf_->coverPath);
        cover_->setPixmap(px.scaledToWidth(96, Qt::SmoothTransformation));
        cover_->show();
    }
    QStringList notes;
    if (p.value(QStringLiteral("protected")).toBool()) { notes.append(tr("Protected — Inkwyn can keep it but not open it.")); }
    const bool already = !p.value(QStringLiteral("alreadyCollected")).toString().isEmpty();
    if (already) { notes.append(tr("Already in the Arcade.")); }
    note_->setText(notes.join(u'\n'));
    note_->setStyleSheet(notes.isEmpty() ? QString() : QStringLiteral("color: #b9770e"));
    add_->setText(already ? tr("Add Again") : tr("Add"));
    add_->setEnabled(true);
}

void AdmitDialog::admit()
{
    add_->setEnabled(false);
    const QString root = root_, p = path_;
    const QString title = title_->text().trimmed();
    const QString original = preview_.value(QStringLiteral("title")).toString();
    QVariantMap o = options(pdf_);
    if (!title.isEmpty() && title != original) { o.insert(QStringLiteral("title"), title); }
    if (!preview_.value(QStringLiteral("alreadyCollected")).toString().isEmpty()) { o.insert(QStringLiteral("force"), true); }
    AsyncCall::run<QVariantMap>(this, [root, p, o] {
        ScriviBridge b;
        QVariantMap r = b.arcadeAdmit(root, p, o);
        if (b.lastCallFailed()) { r.insert(QStringLiteral("failed"), true); }
        return r;
    }, [this](QVariantMap r) {
        if (r.value(QStringLiteral("failed")).toBool()) {
            note_->setText(tr("It was not added: %1").arg(reasonOf(r)));
            note_->setStyleSheet(QStringLiteral("color: #c0392b"));
            add_->setEnabled(true);
            return;
        }
        added_ = r.value(QStringLiteral("work")).toMap().value(QStringLiteral("collectedID")).toString();
        accept();
    }, [this] {
        note_->setText(tr("It was not added: it took too long."));
        add_->setEnabled(true);
    }, AsyncCall::kDefaultTimeoutMs);
}

// ---- Many (SP-269 Q15–Q19) ------------------------------------------------------------------------------------------------

BulkDialog::BulkDialog(QString root, QStringList files, QString suggestedName, const QVariantList& collections, QWidget* parent)
    : QDialog(parent), root_(std::move(root)), files_(std::move(files)), collections_(collections)
{
    setWindowTitle(tr("Add Works"));
    resize(600, 540);
    auto* v = new QVBoxLayout(this);
    auto* heading = new QLabel(tr("Add %1 Works").arg(files_.size()), this);
    QFont hf = heading->font();
    hf.setPointSizeF(hf.pointSizeF() * 1.4);
    hf.setWeight(QFont::DemiBold);
    heading->setFont(hf);
    v->addWidget(heading);
    progress_ = new QLabel(this);
    bar_ = new QProgressBar(this);
    bar_->setRange(0, int(files_.size()));
    v->addWidget(progress_);
    v->addWidget(bar_);
    rows_ = new QTreeWidget(this);
    rows_->setColumnCount(3);
    rows_->setHeaderLabels({tr("Title"), tr("File"), tr("")});
    rows_->setRootIsDecorated(false);
    rows_->header()->setStretchLastSection(false);
    rows_->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    rows_->setAccessibleName(tr("The works to add"));
    for (const QString& f : std::as_const(files_)) {
        rows_->addTopLevelItem(new QTreeWidgetItem({QFileInfo(f).completeBaseName(), QFileInfo(f).fileName(), QString()}));
    }
    v->addWidget(rows_, 1);
    skip_ = new QCheckBox(tr("Skip works already in the Arcade"), this);
    skip_->setChecked(true);
    v->addWidget(skip_);
    auto* form = new QFormLayout;
    target_ = new QComboBox(this);
    target_->setAccessibleName(tr("Put them in"));
    target_->addItem(tr("Their own arches"));
    target_->addItem(tr("A new Collection"));
    for (const QVariant& c : collections_) { target_->addItem(c.toMap().value(QStringLiteral("name")).toString()); }
    form->addRow(tr("Put them in"), target_);
    name_ = new QLineEdit(suggestedName.isEmpty() ? QFileInfo(files_.value(0)).completeBaseName() : suggestedName, this);
    name_->setAccessibleName(tr("Collection name"));
    form->addRow(tr("Collection name"), name_);
    v->addLayout(form);
    auto* note = new QLabel(tr("They are added in file-name order; adding cannot be undone, but each can be removed."), this);
    note->setEnabled(false);
    note->setWordWrap(true);
    v->addWidget(note);
    auto* buttons = new QDialogButtonBox(this);
    cancel_ = buttons->addButton(QDialogButtonBox::Cancel);
    stop_ = buttons->addButton(tr("Stop"), QDialogButtonBox::ActionRole);
    stop_->hide();
    add_ = buttons->addButton(tr("Add %1").arg(files_.size()), QDialogButtonBox::AcceptRole);
    add_->setDefault(true);
    connect(cancel_, &QPushButton::clicked, this, &QDialog::reject);
    connect(stop_, &QPushButton::clicked, this, [this] { *stopped_ = true; stop_->setEnabled(false); });   // those added stay
    connect(add_, &QPushButton::clicked, this, [this] { finished_ ? accept() : addAll(); });
    v->addWidget(buttons);
    const auto naming = [this] {
        name_->setEnabled(target_->currentIndex() == 1);
        add_->setEnabled(finished_ || target_->currentIndex() != 1 || !name_->text().trimmed().isEmpty());
    };
    connect(target_, &QComboBox::currentIndexChanged, this, naming);
    connect(name_, &QLineEdit::textChanged, this, naming);
    naming();
    previewNext();
}

BulkDialog::~BulkDialog() { *stopped_ = true; }

QString BulkDialog::rowText(int row, int column) const
{
    const QTreeWidgetItem* it = rows_->topLevelItem(row);
    return it != nullptr ? it->text(column) : QString();
}

// Q16: each file previewed in turn, off the UI thread, its row filled in as it is read.
void BulkDialog::previewNext()
{
    progress_->setText(tr("Reading %1 of %2…").arg(read_).arg(files_.size()));
    bar_->setValue(read_);
    if (read_ >= files_.size() || adding_) {
        progress_->setVisible(adding_);
        bar_->setVisible(adding_);
        return;
    }
    const QString root = root_, p = files_.at(read_);
    const auto stopped = stopped_;
    AsyncCall::run<QVariantMap>(this, [root, p, stopped] {
        if (*stopped) { return QVariantMap{}; }
        const std::optional<Pdf> pdf = isPdf(p) ? readPdf(p, 64) : std::nullopt;
        ScriviBridge b;
        QVariantMap o = options(pdf);
        o.insert(QStringLiteral("preview"), true);
        QVariantMap r = b.arcadeAdmit(root, p, o);
        if (b.lastCallFailed()) { r.insert(QStringLiteral("failed"), true); }
        removeCover(pdf);
        return r;
    }, [this](QVariantMap r) {
        if (adding_) { return; }
        QTreeWidgetItem* it = rows_->topLevelItem(read_);
        if (r.value(QStringLiteral("failed")).toBool()) {
            it->setText(2, reasonOf(r));
            it->setForeground(2, QColor(0xc0, 0x39, 0x2b));
        } else {
            if (const QString t = r.value(QStringLiteral("title")).toString(); !t.isEmpty()) { it->setText(0, t); }
            QStringList notes;
            if (!r.value(QStringLiteral("alreadyCollected")).toString().isEmpty()) { notes.append(tr("Already in the Arcade")); }
            if (r.value(QStringLiteral("protected")).toBool()) { notes.append(tr("Protected")); }
            notes.append(HallText::formatName(r.value(QStringLiteral("format")).toString()));
            it->setText(2, notes.join(QStringLiteral(" · ")));
        }
        ++read_;
        previewNext();
    }, [this] { ++read_; previewNext(); }, AsyncCall::kDefaultTimeoutMs);
}

// Q16, Q17: all added in the background, in order; then, if asked, made into or added to one Collection.
void BulkDialog::addAll()
{
    adding_ = true;
    rows_->setEnabled(false);
    skip_->setEnabled(false);
    target_->setEnabled(false);
    name_->setEnabled(false);
    add_->setEnabled(false);
    cancel_->hide();
    stop_->show();
    progress_->show();
    bar_->show();
    addNext();
}

void BulkDialog::addNext()
{
    progress_->setText(tr("Adding %1 of %2…").arg(done_).arg(files_.size()));
    bar_->setValue(done_);
    if (done_ >= files_.size() || *stopped_) { place(); return; }
    const QString root = root_, p = files_.at(done_);
    const bool skip = skip_->isChecked();
    AsyncCall::run<QVariantMap>(this, [root, p, skip] {
        const std::optional<Pdf> pdf = isPdf(p) ? readPdf(p) : std::nullopt;
        ScriviBridge b;
        QVariantMap r = b.arcadeAdmit(root, p, options(pdf));
        QString id = r.value(QStringLiteral("work")).toMap().value(QStringLiteral("collectedID")).toString();
        if (!b.lastCallFailed() && id.isEmpty()) {
            const QString already = r.value(QStringLiteral("alreadyCollected")).toString();
            if (skip) {
                id = already;   // Q17: still what was chosen — it joins the Collection
            } else {
                QVariantMap o = options(pdf);
                o.insert(QStringLiteral("force"), true);
                r = b.arcadeAdmit(root, p, o);
                id = r.value(QStringLiteral("work")).toMap().value(QStringLiteral("collectedID")).toString();
            }
        }
        removeCover(pdf);
        QVariantMap out{{QStringLiteral("id"), id}};
        if (b.lastCallFailed() || id.isEmpty()) { out.insert(QStringLiteral("failure"), id.isEmpty() && !b.lastCallFailed() ? tr("nothing was added") : reasonOf(r)); }
        return out;
    }, [this, p](QVariantMap r) {
        if (r.contains(QStringLiteral("failure"))) { failures_.append(QFileInfo(p).fileName() + QStringLiteral(": ") + r.value(QStringLiteral("failure")).toString()); }
        else if (const QString id = r.value(QStringLiteral("id")).toString(); !ids_.contains(id)) { ids_.append(id); }
        ++done_;
        addNext();
    }, [this, p] {
        failures_.append(QFileInfo(p).fileName() + QStringLiteral(": ") + tr("it took too long"));
        ++done_;
        addNext();
    }, AsyncCall::kDefaultTimeoutMs);
}

// Q17: a new Collection of them (in the order added), or an existing one they join; any standing alone moves in. One change.
// Its inverse is kept: the Undo joins the Arcade's (SP-285 Q1). Adding itself is not undone (the Mac's words).
void BulkDialog::place()
{
    const int target = target_->currentIndex();
    if (target == 0 || ids_.isEmpty()) { finish(); return; }
    const QString root = root_, name = name_->text().trimmed();
    const QStringList ids = ids_;
    const QVariantMap existing = target >= 2 ? collections_.value(target - 2).toMap() : QVariantMap();
    AsyncCall::run<QVariantMap>(this, [root, ids, name, existing] {
        ScriviBridge b;
        QStringList standing;
        for (const QVariant& a : b.arcadeArrangement(root).value(QStringLiteral("arches")).toList()) {
            standing.append(a.toMap().value(QStringLiteral("collectedID")).toString());
        }
        QVariantList ops;
        QStringList joining = ids;
        if (existing.isEmpty()) {
            ops.append(QVariantMap{{"op", "collection"}, {"index", 0},
                                   {"collectionOp", QVariantMap{{"op", "create"}, {"name", name}, {"members", ids}}}});
        } else {
            const QString c = existing.value(QStringLiteral("collectionID")).toString();
            const QStringList members = existing.value(QStringLiteral("members")).toStringList();
            joining.clear();
            for (const QString& id : ids) {
                if (members.contains(id)) { continue; }
                joining.append(id);
                ops.append(QVariantMap{{"op", "collection"}, {"collectionOp", QVariantMap{{"op", "add"}, {"collection", c}, {"work", id}}}});
            }
        }
        for (const QString& id : std::as_const(joining)) {
            if (standing.contains(id)) { ops.append(QVariantMap{{"op", "unstand"}, {"work", id}}); }
        }
        if (ops.isEmpty()) { return QVariantMap(); }
        const QVariantMap r = b.arcadeArrange(root, {{"op", "batch"}, {"ops", ops}});
        return b.lastCallFailed() ? QVariantMap{{"failure", reasonOf(r)}} : QVariantMap{{"inverse", r.value(QStringLiteral("inverse"))}};
    }, [this](QVariantMap r) {
        if (const QString failure = r.value(QStringLiteral("failure")).toString(); !failure.isEmpty()) {
            failures_.append(tr("They were added, but not put in the Collection: %1").arg(failure));
        }
        placement_ = r.value(QStringLiteral("inverse")).toMap();
        finish();
    }, [this] { finish(); }, AsyncCall::kDefaultTimeoutMs);
}

QString BulkDialog::placementName() const
{
    return target_->currentIndex() == 1 ? tr("New Collection") : tr("Add to Collection");   // the Mac's names
}

// Q16: what could not be added, listed when the add ends — never silent.
void BulkDialog::finish()
{
    finished_ = true;
    stop_->hide();
    bar_->setValue(done_);
    const QString added = ids_.size() == 1 ? tr("1 work added.") : tr("%1 works added.").arg(ids_.size());
    progress_->setText(failures_.isEmpty() ? added : added + u' ' + tr("These could not be:"));
    if (!failures_.isEmpty()) {
        rows_->clear();
        rows_->setEnabled(true);
        for (const QString& f : std::as_const(failures_)) { rows_->addTopLevelItem(new QTreeWidgetItem({f})); }
    }
    add_->setText(tr("Done"));
    add_->setEnabled(true);
    if (failures_.isEmpty()) { accept(); }
}

}   // namespace ArcadeAdd
