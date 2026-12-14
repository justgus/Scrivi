#pragma once

#include <QDialog>
#include <QString>
#include <QStringList>
#include <QVariantMap>

#include <atomic>
#include <functional>
#include <memory>
#include <optional>

class QCheckBox;
class QComboBox;
class QDialogButtonBox;
class QFormLayout;
class QLabel;
class QLineEdit;
class QProgressBar;
class QPushButton;
class QTreeWidget;

// EP-069 S1 (SP-284, T-0862) — Add a Work… on Linux: the Mac's `ArcadeAdmitSheet` and `ArcadeBulkSheet` (ArcadeView.swift), their
// model (`ArcadeModel.admit` …), and `ArcadePDF` (ArcadeDocuments.swift) in Qt PDF (Q2).
namespace ArcadeAdd {

// What a PDF says of itself, and (unless it is locked) its first page as a PNG in the temporary folder, for `arcade_admit`'s
// `pdf` and `coverPath`. nullopt: not a readable PDF. The caller removes the PNG.
struct Pdf {
    QVariantMap facts;   // {title?, author?, subject?, keywords?, pages, encrypted}
    QString coverPath;
};
[[nodiscard]] std::optional<Pdf> readPdf(const QString& path, int coverWidth = 1200);
[[nodiscard]] bool isPdf(const QString& path);

// A folder brings every file inside it, sub-folders too, hidden files skipped; a Scrivener project (.scriv) is one work. In
// file-name order, numbers counted as numbers ("Book 2" before "Book 10") (SP-269 Q17, Q19).
[[nodiscard]] QStringList expand(const QStringList& paths);
[[nodiscard]] bool isFolder(const QString& path);

// The files chosen or dropped (Q6): one file → its own preview dialog; several, or a folder → one dialog for them all.
// `collections` is [{collectionID, name, members}] (where they may go); `done(firstAdded)` after anything was added.
// `placed(inverse, undoName)` when the bulk add put them in a Collection: its Undo joins the Arcade's (SP-285 Q1).
void add(QWidget* parent, const QString& appSupportRoot, const QStringList& paths, const QVariantList& collections,
         const std::function<void(const QString& firstAdded)>& done,
         const std::function<void(const QVariantMap& inverse, const QString& undoName)>& placed = {});

// The file chooser: files, or one folder.
[[nodiscard]] QStringList choose(QWidget* parent, bool folder);

// One file: what Add a Work… found in it, before anything is written; Add (or Add Again) writes it.
class AdmitDialog : public QDialog
{
    Q_OBJECT
public:
    AdmitDialog(QString appSupportRoot, QString path, QWidget* parent);
    ~AdmitDialog() override;
    [[nodiscard]] bool previewed() const { return !preview_.isEmpty(); }
    [[nodiscard]] QVariantMap preview() const { return preview_; }
    [[nodiscard]] QString failure() const;
    [[nodiscard]] QLineEdit* titleField() const { return title_; }
    [[nodiscard]] QPushButton* addButton() const { return add_; }
    [[nodiscard]] QString added() const { return added_; }   // the work's ID once added

private:
    void showPreview(const QVariantMap& p);
    void admit();

    QString root_, path_, added_;
    QVariantMap preview_;
    std::optional<Pdf> pdf_;
    QLabel* cover_ = nullptr;
    QLabel* note_ = nullptr;
    QFormLayout* form_ = nullptr;
    QLineEdit* title_ = nullptr;
    QPushButton* add_ = nullptr;
};

// Several files, or a folder: each previewed in turn, then all added in order, and placed as chosen — one change.
class BulkDialog : public QDialog
{
    Q_OBJECT
public:
    BulkDialog(QString appSupportRoot, QStringList files, QString suggestedName, const QVariantList& collections, QWidget* parent);
    ~BulkDialog() override;
    [[nodiscard]] int read() const { return read_; }
    [[nodiscard]] int count() const { return int(files_.size()); }
    [[nodiscard]] QComboBox* target() const { return target_; }      // 0 their own arches · 1 a new Collection · 2+ existing
    [[nodiscard]] QLineEdit* nameField() const { return name_; }
    [[nodiscard]] QCheckBox* skipDuplicates() const { return skip_; }
    [[nodiscard]] QPushButton* addButton() const { return add_; }
    [[nodiscard]] QPushButton* stopButton() const { return stop_; }
    [[nodiscard]] bool finished() const { return finished_; }
    [[nodiscard]] QStringList added() const { return ids_; }
    [[nodiscard]] QStringList failures() const { return failures_; }
    [[nodiscard]] QVariantMap placement() const { return placement_; }   // the placement's inverse, if it was placed
    [[nodiscard]] QString placementName() const;
    [[nodiscard]] QString rowText(int row, int column) const;

private:
    void previewNext();
    void addAll();
    void addNext();
    void place();
    void finish();

    QString root_;
    QStringList files_;
    QVariantList collections_;
    int read_ = 0, done_ = 0;
    bool adding_ = false, finished_ = false;
    std::shared_ptr<std::atomic<bool>> stopped_ = std::make_shared<std::atomic<bool>>(false);
    QStringList ids_, failures_;
    QVariantMap placement_;
    QLabel* progress_ = nullptr;
    QProgressBar* bar_ = nullptr;
    QTreeWidget* rows_ = nullptr;
    QCheckBox* skip_ = nullptr;
    QComboBox* target_ = nullptr;
    QLineEdit* name_ = nullptr;
    QPushButton* add_ = nullptr;
    QPushButton* stop_ = nullptr;
    QPushButton* cancel_ = nullptr;
};

}   // namespace ArcadeAdd
