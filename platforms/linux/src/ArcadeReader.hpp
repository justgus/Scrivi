#pragma once

#include <QPointer>
#include <QTimer>
#include <QVariantMap>
#include <QWidget>

#include <functional>

class QLabel;
class QLineEdit;
class QPushButton;
class QToolButton;

// EP-069 S5 (SP-288, T-0874) — the Arcade's Reader on Linux: the Mac's `ArcadeReaderSession` / `ArcadeReaderView`
// (ArcadeReaderView.swift) as one top-level window per opening (Q7). A host shows the document — PDF (`QPdfView`, Q5), the
// readable formats (the Linux Hall reader's view, Q6), EPUB (ArcadeEpub.cpp, Q3/Q4) — and reports where it is; the window
// keeps the Mac's rules: Reading writes the place 600 ms after the pages settle and on close, the last page reached makes the
// work read; Reference never writes; Continue Reading from Here writes once and the window reads from then on.

// What a host does for the window. Its `moved` reports the place as the core keeps it (a locator: {page} | {offset} |
// {href, progression}), the whole work's fraction, whether the end is reached, and the window's quiet footer.
class ArcadeReaderHost : public QObject
{
    Q_OBJECT

public:
    using QObject::QObject;
    [[nodiscard]] virtual QWidget* view() = 0;
    virtual void start(const QVariantMap& at) = 0;   // the saved locator, or empty: the beginning
    virtual void setScale(double scale) = 0;         // the text size, or the zoom over the fitted page
    [[nodiscard]] virtual bool offersSize() const { return true; }
    virtual void find(const QString& query, bool forward, const std::function<void(bool)>& done) = 0;
    virtual void turn(int by) { Q_UNUSED(by); }

signals:
    void moved(const QVariantMap& locator, double fraction, bool atEnd, const QString& label);
    void failed(const QString& why);
};

class ArcadeReader : public QWidget
{
    Q_OBJECT

public:
    enum class Mode { Reading, Reference };

    // `opened` is scrivi_arcade_open's result (plus `text` for a readable work); `work` the work as it stands now.
    // `saved` runs on the UI thread after each place written (the Arcade re-reads its ribbon).
    static ArcadeReader* show(const QString& appSupportRoot, const QVariantMap& work, const QVariantMap& opened, Mode mode,
                              const std::function<void()>& saved);
    [[nodiscard]] static ArcadeReader* readingWindow(const QString& collectedID);   // the work's Reading window, if open
    [[nodiscard]] static QList<ArcadeReader*> windows();

    // Reading state's calls, one at a time in order, off the UI thread (a later place never overtaken by an earlier one).
    static void queue(const std::function<QVariantMap()>& work, const std::function<void(const QVariantMap&)>& done);
    static void waitForWrites();   // tests

    // TU-21: five text sizes; a PDF's zoom over its fit (the Mac's).
    static constexpr double kTextScales[5] = {0.8, 0.9, 1.0, 1.15, 1.3};
    static constexpr double kZoomScales[5] = {0.75, 1.0, 1.5, 2.0, 3.0};

    [[nodiscard]] Mode mode() const { return mode_; }
    [[nodiscard]] QString workID() const { return workID_; }
    [[nodiscard]] QString kind() const { return kind_; }
    [[nodiscard]] QVariantMap place() const { return place_; }
    [[nodiscard]] double fraction() const { return fraction_; }
    [[nodiscard]] QString pageLabel() const;
    [[nodiscard]] QString failure() const { return failure_; }
    [[nodiscard]] int step() const { return step_; }
    [[nodiscard]] ArcadeReaderHost* host() const { return host_; }
    [[nodiscard]] QPushButton* modeButton() const { return modeButton_; }

    void toReference();               // Q7: at any time; the place stays where Reading left it
    void continueReadingFromHere();   // Q7: this place written once, and the window reads from now on
    void stepSize(int by);
    void showFind();
    void find(bool forward);
    void findText(const QString& query, bool forward);   // tests
    void flush();                      // the latest place written now

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    ArcadeReader(QString appSupportRoot, const QVariantMap& work, const QVariantMap& opened, Mode mode,
                 std::function<void()> saved);
    void moved(const QVariantMap& locator, double fraction, bool atEnd, const QString& label);
    void save();
    void refresh();
    [[nodiscard]] double scale() const;

    QString appSupportRoot_, workID_, title_, kind_;
    Mode mode_;
    std::function<void()> saved_;
    ArcadeReaderHost* host_ = nullptr;
    QVariantMap place_;
    double fraction_ = 0;
    bool atEnd_ = false, dirty_ = false;
    int step_ = 2;
    QString label_, failure_;
    QTimer pending_;
    QLabel* modeLabel_ = nullptr;
    QLabel* footer_ = nullptr;
    QPushButton* modeButton_ = nullptr;
    QToolButton* smaller_ = nullptr;
    QToolButton* larger_ = nullptr;
    QWidget* findBar_ = nullptr;
    QLineEdit* findField_ = nullptr;
    QLabel* notFound_ = nullptr;
};
