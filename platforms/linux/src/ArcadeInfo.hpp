#pragma once

#include <QDialog>
#include <QList>
#include <QVariantMap>

class QComboBox;
class QFormLayout;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QVBoxLayout;

// EP-069 S1 (SP-284, T-0863) — Get Info… on Linux: the Mac's `ArcadeInfoSheet` (ArcadeView.swift). Every field of a work;
// its cover (Choose an Image…, Generate Another, Use the Book's Own Cover); the file's facts; its History in words. Save
// writes ONE `arcade_update` of what changed; a refusal is said and the dialog stays open (Q7).
class ArcadeInfoDialog : public QDialog
{
    Q_OBJECT

public:
    ArcadeInfoDialog(QString appSupportRoot, const QVariantMap& work, QWidget* parent);

    [[nodiscard]] QVariantMap patch() const;           // what Save would write: only what changed
    [[nodiscard]] QStringList historyLines() const;     // the History as shown, newest first
    [[nodiscard]] QString failure() const;
    [[nodiscard]] QLineEdit* field(const QString& key) const;   // title, subtitle, publisher, …, subjects
    [[nodiscard]] QPlainTextEdit* notesField() const { return notes_; }
    [[nodiscard]] QPushButton* saveButton() const { return save_; }
    [[nodiscard]] QPushButton* generateButton() const { return generate_; }
    void addContributor(const QString& name, const QString& role);
    void addIdentifier(const QString& scheme, const QString& value);

    static QString describe(const QVariantMap& entry);   // the Mac's describe(_:)

signals:
    void changed();   // something was written: the Arcade reloads

private:
    void loadHistory();
    void setCover(const QVariantMap& choice);
    void showWork(const QVariantMap& w);
    void save();

    QString root_, id_;
    QVariantMap work_;
    QVariantList history_;
    QHash<QString, QLineEdit*> fields_;
    QPlainTextEdit* notes_ = nullptr;
    struct Row { QWidget* box; QLineEdit* text; QComboBox* pick; };
    QList<Row> contributors_, identifiers_;
    QVBoxLayout* contributorRows_ = nullptr;
    QVBoxLayout* identifierRows_ = nullptr;
    QLabel* cover_ = nullptr;
    QFormLayout* file_ = nullptr;
    QLabel* history_label_ = nullptr;
    QLabel* failure_ = nullptr;
    QPushButton* save_ = nullptr;
    QPushButton* generate_ = nullptr;
    QPushButton* own_ = nullptr;
};
