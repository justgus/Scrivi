#pragma once

#include <QDialog>
#include <QVariantMap>

class MosaicModel;
class ScriviBridge;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;

// Begin a Story… (EP-066 S1, SP-254 Q2): `NewProjectDialog.qml`'s fields in Widgets — Title, Slug, Author, Location — plus
// the work's Form, Novel by default (SP-246 Q5). Creates the project; the caller admits it to the Keep and opens it.
// `from` (SP-311, T-0968): the new work is a Mosaic's order instead — what goes in is said above. Begin only checks the place and closes;
// the Landing Page makes it, in the background ([I-0450]).
class BeginStoryDialog : public QDialog
{
    Q_OBJECT

public:
    BeginStoryDialog(ScriviBridge* bridge, QString appSupportRoot, QString startFolder, QWidget* parent = nullptr, MosaicModel* from = nullptr);

    // Set once Create succeeds.
    [[nodiscard]] QString projectID() const { return projectID_; }
    [[nodiscard]] QString projectPath() const { return projectPath_; }
    [[nodiscard]] QString title() const;
    [[nodiscard]] QVariantMap newProject() const { return newProject_; }   // `from`: what to make, once accepted

    // What a begun work could not be linked to.
    static void showSkipped(QWidget* parent, const QString& title, const QVariantList& skipped);

private:
    void beginFromMosaic();
    void fail(const QString& message);
    void fit();   // as tall as what it now says: a wrapped label does not make a window grow
    void create();
    void refresh();
    [[nodiscard]] QString composedPath() const;

    ScriviBridge* bridge_;
    QString       appSupportRoot_;
    QString       folder_;
    QString       projectID_, projectPath_;
    QVariantMap   newProject_;
    bool          slugEdited_ = false, ready_;   // all that goes in can be read
    MosaicModel*  from_;
    QWidget*      fields_;
    QLabel*       summary_;
    QLineEdit*    titleField_;
    QLineEdit*    slugField_;
    QComboBox*    authorField_;
    QComboBox*    formField_;
    QLabel*       location_;
    QLabel*       error_;
    QPushButton*  createButton_;
};
