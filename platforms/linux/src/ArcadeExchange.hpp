#pragma once

#include <QDialog>
#include <QString>
#include <QVariantMap>

class ArcadeSurface;
class QCheckBox;
class QComboBox;
class QLabel;
class QProgressBar;
class QPushButton;
class QTreeWidget;

// EP-069 S4 (SP-287, T-0871, T-0872) — Export Collection… and Import Collection… on Linux: the Mac's `ArcadeExportSheet` and
// `ArcadeImportSheet` (ArcadeView.swift) over the core's `scrivi_arcade_export_collection` / `_import_collection` /
// `_associate` (SP-270). The commands themselves are ArcadeSurface's (ArcadeExchange.cpp).

// Q2, Q3: the Collection (a picker only when none was chosen, I-0396), History and Documents, what would be left out; Export…
// asks where, then writes the package off the UI thread with no timeout. Accepted once written; `result()` is the core's.
class ArcadeExportDialog : public QDialog
{
    Q_OBJECT
public:
    ArcadeExportDialog(ArcadeSurface* arcade, const QString& collectionID, QWidget* parent);
    [[nodiscard]] QComboBox* collection() const { return collection_; }
    [[nodiscard]] QComboBox* history() const { return history_; }
    [[nodiscard]] QComboBox* documents() const { return documents_; }
    [[nodiscard]] QString leftOutText() const;
    [[nodiscard]] QPushButton* exportButton() const { return export_; }
    [[nodiscard]] QVariantMap result() const { return result_; }
    [[nodiscard]] QString failure() const;

private:
    [[nodiscard]] QString chosen() const;
    void update();
    void run();

    ArcadeSurface* arcade_;
    QVariantMap result_;
    QComboBox* collection_ = nullptr;
    QComboBox* history_ = nullptr;
    QComboBox* documents_ = nullptr;
    QLabel* leftOut_ = nullptr;
    QLabel* rights_ = nullptr;
    QLabel* note_ = nullptr;
    QProgressBar* bar_ = nullptr;
    QPushButton* export_ = nullptr;
};

// Q5: what a package would bring, before anything is written — each work new, already in the Arcade, or without its document.
class ArcadeImportDialog : public QDialog
{
    Q_OBJECT
public:
    ArcadeImportDialog(const QVariantMap& preview, QWidget* parent);
    [[nodiscard]] QCheckBox* copies() const { return copies_; }   // shown only when a work is already in the Arcade
    [[nodiscard]] QPushButton* importButton() const { return import_; }
    [[nodiscard]] QString rowText(int row, int column) const;

private:
    void fill();

    QVariantList works_;
    QTreeWidget* rows_ = nullptr;
    QCheckBox* copies_ = nullptr;
    QPushButton* import_ = nullptr;
};
