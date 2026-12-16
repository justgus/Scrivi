#pragma once

#include "ArcadeReader.hpp"

#include <QPointer>
#include <QStringList>
#include <QTimer>
#include <QVariant>

class QWebEngineProfile;
class QWebEngineView;
class ReaderPage;

// EP-069 S5 (SP-288, T-0875) — the EPUB Reader on Linux: the Mac's `ArcadeEpubController` (ArcadeEpubReader.swift) on Qt
// WebEngine, running the same script (`Resources/Reader/inkwyn-reader.js`, Q3). One chapter at a time, paginated by the script
// (CSS columns one viewport wide, two when wider than tall); a fixed layout scaled to fit, never reflowed (C-03).
// Q4 — a book does nothing on its own: its scripts are off (`JavascriptEnabled` stops the page's world only; ours runs in
// `ApplicationWorld`), the profile is off the record, and every request that is not a file inside the book's unpacked folder
// (or data: / blob:) is refused. Its place is {href, progression}; the whole-book fraction weighs each chapter by its size.
class ArcadeEpubHost : public ArcadeReaderHost
{
    Q_OBJECT

public:
    ArcadeEpubHost(const QVariantMap& epub, QObject* parent);
    ~ArcadeEpubHost() override;

    QWidget* view() override;
    void start(const QVariantMap& at) override;
    void setScale(double scale) override;
    [[nodiscard]] bool offersSize() const override { return !fixed_; }
    void find(const QString& query, bool forward, const std::function<void(bool)>& done) override;
    void turn(int by) override;

    [[nodiscard]] int chapter() const { return chapter_; }
    [[nodiscard]] int page() const { return page_; }
    [[nodiscard]] int pages() const { return pages_; }
    [[nodiscard]] bool busy() const { return busy_; }
    // The Reader's own script, evaluated in its world (tests ask it what the page holds).
    void evaluate(const QString& code, const std::function<void(const QVariant&)>& done);
    // A link in the book was followed: within the book, the chapter (and fragment) it names.
    void follow(const QString& href, const QString& fragment);
    // The same, for a link the writer clicked, asked from inside the engine's navigation check: true when the engine should
    // follow it itself (another chapter, made ready to lay out here); false when it is refused (a target in this chapter,
    // shown a moment later, or a file outside the spine).
    bool followClicked(const QString& href, const QString& fragment);
    // SP-289 (T-0878, Q4): marks — {href, cfi}, a range CFI from the shared script; drawn by it (CSS highlights, or its boxes
    // where the engine has none); a click without a selection opens the marks under it.
    void target(const std::function<void(const QVariantMap&)>& done) override;
    void bookmark(const std::function<void(const QVariantMap&)>& done) override;
    void drawMarks(const QVariantList& marks) override;
    void goTo(const QVariantMap& mark) override;
    void hitAt(const QPoint& at);   // the view's own coordinates

protected:
    bool eventFilter(QObject* o, QEvent* e) override;

private:
    void load(int index, double progression, bool last, const QString& fragment, const std::function<void(bool)>& then);
    void arm(int index, double progression, bool last, const QString& fragment, const std::function<void(bool)>& then);
    void laidOut(const std::function<void(int)>& then, int tries = 0);
    void show(int page, const std::function<void()>& then = {});
    void report();
    void relayout();
    [[nodiscard]] double fractionThrough(double through) const;
    [[nodiscard]] int pageAt(double progression) const;
    [[nodiscard]] bool chapterContains(int index, const QString& query) const;
    void applyMarks(const std::function<void()>& then = {});
    void showCfi(const QString& cfi);
    void findFrom(const QString& query, bool forward, int step, const std::function<void(bool)>& done);
    void selectMatch(const QString& query, int n, const std::function<void(bool)>& done);

    QString root_;
    bool fixed_ = false;
    QStringList hrefs_;
    QList<qint64> bytes_;
    QWebEngineProfile* profile_ = nullptr;
    ReaderPage* page_view_ = nullptr;
    QPointer<QWebEngineView> view_;   // the window's child: it may go first
    double scale_ = 1.0;
    int chapter_ = 0, page_ = 0, pages_ = 1;
    bool busy_ = false;
    int generation_ = 0;
    std::function<void(bool)> loaded_;
    struct LastFind { QString query; int chapter = -1, index = -1; } lastFind_;
    QTimer resizing_;
    int wheel_ = 0;
    QObject* filtered_ = nullptr;
    QVariantList marks_;
    QPoint pressAt_;
};
