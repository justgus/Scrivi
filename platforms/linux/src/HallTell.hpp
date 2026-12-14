#pragma once

#include <QDialog>
#include <QVariantMap>

#include "ScriviBridge.hpp"

class KeepModel;
class QDialogButtonBox;
class QLabel;
class QListWidget;
class QPushButton;

// EP-068 S1 (SP-276, T-0837) — Tell this Story… on Linux, as the Mac's `TellSheet` (SP-261 Q4, Q8; SP-276 Q5): what the Tell
// will preserve — title, subtitle, words, the credited authors and the tabs it joins — then Cancel or Tell. Quiet afterwards:
// a word and Done, no navigation. ⚠️ Every core call off the UI thread; a failure is reported and leaves no edition.
class TellDialog : public QDialog
{
    Q_OBJECT

public:
    TellDialog(ScriviBridge* source, QString appSupportRoot, QString projectPath, QWidget* parent = nullptr);

    [[nodiscard]] QPushButton* tellButton() const { return tell_; }
    [[nodiscard]] QString message() const;   // what the dialog says now (tests)
    [[nodiscard]] bool hasSummary() const { return !summary_.isEmpty(); }

    // The tabs a Tell joins: each credited name (trimmed), else Uncredited.
    [[nodiscard]] static QString joins(const QStringList& named);

signals:
    void told(bool unchanged, const QString& editionID);

private:
    void tellNow();
    void finish(const QString& words);

    WorkerBridge::Handle handle_;
    QString     root_;
    QString     path_;
    QVariantMap summary_;
    QLabel*     body_ = nullptr;
    QLabel*     failure_ = nullptr;
    QDialogButtonBox* buttons_ = nullptr;
    QPushButton* tell_ = nullptr;
};

// The Hall's Tell a Story (SP-261 Q8, amended): the Keep's works — the Shelf's included — to choose one to tell.
class KeepWorkChooser : public QDialog
{
    Q_OBJECT

public:
    KeepWorkChooser(KeepModel* keep, QWidget* parent = nullptr);
    [[nodiscard]] QString chosenPath() const { return chosen_; }
    [[nodiscard]] QListWidget* list() const { return list_; }

private:
    QListWidget* list_ = nullptr;
    QString      chosen_;
};
