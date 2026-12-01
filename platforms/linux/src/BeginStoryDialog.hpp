#pragma once

#include <QDialog>

class ScriviBridge;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;

// Begin a Story… (EP-066 S1, SP-254 Q2): `NewProjectDialog.qml`'s fields in Widgets — Title, Slug, Author, Location — plus
// the work's Form, Novel by default (SP-246 Q5). Creates the project; the caller admits it to the Keep and opens it.
class BeginStoryDialog : public QDialog
{
    Q_OBJECT

public:
    BeginStoryDialog(ScriviBridge* bridge, QString appSupportRoot, QString startFolder, QWidget* parent = nullptr);

    // Set once Create succeeds.
    [[nodiscard]] QString projectID() const { return projectID_; }
    [[nodiscard]] QString projectPath() const { return projectPath_; }
    [[nodiscard]] QString title() const;

private:
    void create();
    void refresh();
    [[nodiscard]] QString composedPath() const;

    ScriviBridge* bridge_;
    QString       appSupportRoot_;
    QString       folder_;
    QString       projectID_, projectPath_;
    bool          slugEdited_ = false;
    QLineEdit*    titleField_;
    QLineEdit*    slugField_;
    QComboBox*    authorField_;
    QComboBox*    formField_;
    QLabel*       location_;
    QLabel*       error_;
    QPushButton*  createButton_;
};
