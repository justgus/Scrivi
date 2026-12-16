#pragma once

#include <QTextDocument>
#include <QTimer>
#include <QVariantMap>
#include <QWidget>

#include "ScriviBridge.hpp"

class ManuscriptPresenter;
class ReaderLinks;
class QPlainTextEdit;

// EP-068 S1 (SP-276, T-0838) — Read this Work on Linux (SP-276 Q4; the Mac's reader, SP-261 Q5–Q6): an edition's preserved
// text in its OWN top-level window, read-only, drawn by the manuscript's presenter (headings and emphasis drawn, markers
// hidden) in the edition's typography, else the defaults. One window per edition: a second open brings it forward.
// Its place — the character at the top of the page — is kept on this device in QSettings, by edition ID (the Mac keeps the
// same in UserDefaults, `HallModel.readerPlaceKey`).
class HallReader : public QWidget
{
    Q_OBJECT

public:
    // Reads the edition off the UI thread, then shows its window (or brings the open one forward).
    static void open(const QString& appSupportRoot, const QString& editionID);
    // The window open on `editionID`, if any (tests).
    [[nodiscard]] static HallReader* find(const QString& editionID);

    [[nodiscard]] static int place(const QString& editionID);
    static void setPlace(const QString& editionID, int position);

    ~HallReader() override;

    [[nodiscard]] QPlainTextEdit* view() const { return view_; }
    [[nodiscard]] int topPosition() const;   // the character at the top of the page now
    [[nodiscard]] ReaderLinks* links() const { return links_; }   // SP-290 Q5 (tests)

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    HallReader(const QVariantMap& edition, const QString& text);
    void restorePlace();
    void scrollTo(int at);   // `at`'s line to the top of the page

    QString              editionID_;
    ScriviBridge::ReaderText drawnText_;   // SP-290 Q4: what the core draws; the presenter and the links read it
    QTextDocument        doc_;
    QPlainTextEdit*      view_ = nullptr;
    ManuscriptPresenter* presenter_ = nullptr;
    ReaderLinks*         links_ = nullptr;
    QTimer               remember_;
};
