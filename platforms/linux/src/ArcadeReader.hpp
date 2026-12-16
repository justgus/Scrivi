#pragma once

#include <QColor>
#include <QDialog>
#include <QPointer>
#include <QTimer>
#include <QVariantMap>
#include <QWidget>

#include <functional>

class QLabel;
class QLineEdit;

class QMenu;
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

    // EP-069 S6a (SP-289, T-0878) — marks, as the Mac's hosts keep them (Q2–Q4). `target` answers the selection as
    // {locator, fraction, excerpt}, or nothing; `bookmark` the place shown as a bookmark's locator, or nothing (the window's
    // place then); `drawMarks` shows the work's marks (scrivi_arcade_marks' `marks`); `goTo` shows one.
    virtual void target(const std::function<void(const QVariantMap&)>& done) { done({}); }
    virtual void bookmark(const std::function<void(const QVariantMap&)>& done) { done({}); }
    virtual void drawMarks(const QVariantList& marks) { Q_UNUSED(marks); }
    virtual void goTo(const QVariantMap& mark) { Q_UNUSED(mark); }
    virtual void back() {}   // SP-291 (I-0423): the page a followed link left

signals:
    void moved(const QVariantMap& locator, double fraction, bool atEnd, const QString& label);
    void failed(const QString& why);
    void marksHit(const QStringList& markIDs, const QPoint& global);   // Q6: a click on a marked passage
    void backChanged(const QString& label);   // the Back button's words; empty: no way back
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
    [[nodiscard]] QString appSupportRoot() const { return appSupportRoot_; }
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

    // SP-289 (T-0879) — the Reader's marks (Q5–Q7).
    [[nodiscard]] QVariantList marks() const { return marks_; }
    [[nodiscard]] QVariantMap mark(const QString& markID) const;
    void reloadMarks();                                   // this work's marks read again, in every window showing it
    QVariantMap make(const QString& kind, const QVariantMap& target, bool open = false);   // the mark (an existing same one)
    void markSelection(const QString& kind, bool open = false);
    void addBookmark();
    void update(const QVariantMap& mark, const QString& kind, const QString& note, const QString& label);   // "" kind: unchanged
    void remove(const QVariantMap& mark);
    void undoMark();
    void redoMark();
    [[nodiscard]] bool canUndoMark() const { return !undo_.isEmpty(); }
    [[nodiscard]] bool canRedoMark() const { return !redo_.isEmpty(); }
    void goTo(const QVariantMap& mark);
    void stepMark(int by);
    void inspect(const QStringList& markIDs, const QPoint& global);   // Q6: the popup (a choice first, for several)
    [[nodiscard]] QWidget* popup() const { return popup_.data(); }
    [[nodiscard]] QMenu* markMenu(const QVariantMap& target);         // the selection's commands, or Add Bookmark; caller owns
    void showMarks();                                                 // Q7: the Marks list
    [[nodiscard]] QWidget* marksList() const { return list_.data(); }
    [[nodiscard]] QWidget* tabs() const { return tabs_; }
    [[nodiscard]] QToolButton* marksButton() const { return marksButton_; }
    [[nodiscard]] QPoint pagePoint(const QPointF& onPage) const;     // tests: a PDF page's point (top-left points) in its viewport

    // ── SP-290 (T-0883): a mark linked into a project on the Keep (the Mac's SP-273) ──
    struct LinkProject { QString projectID, title, path; };
    // Set by the Landing window, which holds the Keep: every readable project on it by title (Link to… reaches each, open or
    // not — SP-273 Q4 amended), and opening a project at a link's far end (Q7: the Landing Page hides, the Reader stays).
    static std::function<QList<LinkProject>()>& keepProjects();
    static std::function<void(const QVariantMap& link)>& openLinked();
    // A mark's links in every project on the Keep: list_edges_for's edges + projectPath, projectID, projectTitle.
    [[nodiscard]] QVariantList links(const QString& markID) const;
    // The link written (the Arcade World bound on the first); "" when made, else why not.
    QString link(const QString& markID, const QString& projectPath, const QString& fromID, const QString& type);
    bool unlink(const QVariantMap& link);
    void copyQuotation(const QString& markID);       // “excerpt” — Author, Title, label: plain text and Markdown
    void linkTo(const QString& markID);              // the picker: project → scene or object → relation
    [[nodiscard]] QDialog* linkPicker() const { return picker_.data(); }
    // SP-290 Q8 (T-0884, the Mac's SP-273 Q6): Open in Reader from a project — the mark's work, FOR REFERENCE (the reading
    // place unmoved), at the mark. `done` (tests) gets the window, or nullptr when it could not be opened.
    static void openMark(const QString& appSupportRoot, const QString& markID, QWidget* parent,
                         const std::function<void(ArcadeReader*)>& done = {});
    // What the Mac calls a mark: its label, else its excerpt's start, else its kind; and what a screen reader says.
    [[nodiscard]] static QString kindTitle(const QString& kind);
    [[nodiscard]] static QString markName(const QVariantMap& mark);
    [[nodiscard]] static QString spoken(const QVariantMap& mark);
    [[nodiscard]] static QString tabSpoken(const QVariantList& members);
    [[nodiscard]] static QColor kindColor(const QString& kind);
    [[nodiscard]] static QString kindFill(const QString& kind);       // the Mac's CSS fill, for EPUB

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    ArcadeReader(QString appSupportRoot, const QVariantMap& work, const QVariantMap& opened, Mode mode,
                 std::function<void()> saved);
    void moved(const QVariantMap& locator, double fraction, bool atEnd, const QString& label);
    void save();
    void refresh();
    void popMenu(const QPoint& global);
    QVariantMap apply(const QVariantMap& op);   // one op written; its result (with `inverse`), or empty when refused
    void perform(const QVariantMap& op);
    void refreshList();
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
    QPushButton* backButton_ = nullptr;   // SP-291 (I-0423): back to the page a followed link left
    QToolButton* smaller_ = nullptr;
    QToolButton* larger_ = nullptr;
    QWidget* findBar_ = nullptr;
    QLineEdit* findField_ = nullptr;
    QLabel* notFound_ = nullptr;
    QVariantList marks_;
    QList<QVariantMap> undo_, redo_;   // inverses: Undo applies the last, and its own inverse becomes the Redo
    QString cursor_;                   // the last mark gone to: Next and Previous step from it
    QToolButton* marksButton_ = nullptr;
    QWidget* tabs_ = nullptr;
    QPointer<QWidget> popup_, list_;
    QPointer<QDialog> picker_;
};
