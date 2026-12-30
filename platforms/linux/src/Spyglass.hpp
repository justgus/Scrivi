#pragma once

#include <QByteArray>
#include <QPointer>
#include <QTextDocument>
#include <QTimer>
#include <QVariantMap>
#include <QWidget>

#include <functional>
#include <memory>
#include <optional>

#include "ScriviBridge.hpp"

class ManuscriptPresenter;
class ReaderLinks;
class QLabel;
class QLineEdit;
class QMenu;
class QPlainTextEdit;
class QPushButton;
class QSplitter;
class QToolButton;
class TrunkPage;

// EP-070 S4 (SP-308, T-0956–T-0958) — THE SPYGLASS on Linux: a whole work read as it stood at any revision and branch, in its own window
// (the Mac's `PalimpsestView.swift`; ⛔ writers never see that word). Read-only: nothing here writes the work, its history or its branch.

// Where to open: a revision (none: where the writer last was in the work, else as it is now) and a passage in one of its scenes, in UTF-8
// bytes of that scene's text at the revision.
struct SpyglassTarget {
    QString eventID;
    QString sceneID;
    qint64  offsetUtf8 = 0;
    qint64  lengthUtf8 = 0;
    QString through;      // the tip of the branch being read; none: the one `eventID` is on
    int     place = -1;   // a character of the text, instead of a scene
    bool    mark = false; // the passage is marked
    bool    change = false;   // go to the words this revision changed: in `sceneID` if it changed there, else the first
    QString against;          // with `change`: the revision to compare with; none: the writing session before it
    bool    beside = false;   // with `change`: the two are side by side
};

// The passage a provenance or a scene's origin names (scrivi.h).
inline SpyglassTarget spyglassTargetOf(const QVariantMap& from)
{
    SpyglassTarget at;
    at.eventID = from.value(QStringLiteral("eventID")).toString();
    at.sceneID = from.value(QStringLiteral("sceneID")).toString();
    at.offsetUtf8 = from.value(QStringLiteral("offsetUtf8")).toLongLong();
    at.lengthUtf8 = from.value(QStringLiteral("length")).toLongLong();
    return at;
}

// One revision's page.
class SpyglassPage : public QWidget
{
    Q_OBJECT

public:
    explicit SpyglassPage(QWidget* parent = nullptr);
    ~SpyglassPage() override;

    void setWork(const QString& path, const QString& title);
    void load(const SpyglassTarget& t, const std::optional<SpyglassTarget>& otherwise = {});   // `otherwise`: where, if `t`'s revision is gone

    [[nodiscard]] bool isLoading() const { return loading_; }
    [[nodiscard]] QString failure() const { return failure_; }
    [[nodiscard]] QString eventID() const { return eventID_; }
    [[nodiscard]] QString tip() const { return revisions_.value(QStringLiteral("tip")).toString(); }
    [[nodiscard]] QVariantList sessions() const { return revisions_.value(QStringLiteral("sessions")).toList(); }
    [[nodiscard]] QVariantList branches() const { return revisions_.value(QStringLiteral("branches")).toList(); }
    [[nodiscard]] int sessionIndex() const;            // the writing session this revision falls in, or -1
    [[nodiscard]] QString step(int by) const;          // Earlier (-1), Later (+1): that stop; empty at the end
    [[nodiscard]] QString before(const QString& eventID) const;   // the stop before it, or empty
    // The revision the window opened at is a stop too, when it is inside a writing session: words written and deleted in one sitting are at
    // no session's end.
    void setStop(const QString& eventID);
    [[nodiscard]] QString stop() const { return stop_; }
    [[nodiscard]] QString heading() const;             // “As it was …”, and another branch when it is not the work's own
    [[nodiscard]] int place() const;                   // the character at the top of the page
    [[nodiscard]] SpyglassTarget here() const;         // the scene at the top of the page
    [[nodiscard]] QString changedScene() const { return changedScene_; }   // where the last `change` went, and its place there
    [[nodiscard]] qint64 changedAt() const { return changedAt_; }
    void goToScene(const QString& sceneID, qint64 offsetUtf8);
    [[nodiscard]] QPlainTextEdit* view() const { return view_; }
    [[nodiscard]] const ScriviBridge::ReaderText& drawn() const { return drawn_; }
    [[nodiscard]] QVariantMap passage(const QString& projectID) const;   // SP-309 Q6: what is selected, as a Mosaic's tile; empty: no words of a scene
    bool find(const QString& query, bool forward);     // in what is drawn, round to the other end

signals:
    void loaded();   // or failed
    void moved();

private:
    struct Scene { QString id; qint64 startUtf8 = 0, lengthUtf8 = 0; int start = 0; };
    struct Loaded;
    void show(Loaded& l);
    void scrollTo(int at);
    [[nodiscard]] QStringList stops() const;           // along the branch being read: each session's last revision, and `stop_`
    [[nodiscard]] int positionOf(const Scene& s, qint64 utf8) const;

    QString                  path_, title_, eventID_, at_, text_, failure_, change_, changedScene_, stop_, stopSession_, stopTip_;
    qint64                   changedAt_ = 0;
    QVariantMap              revisions_;
    QList<Scene>             scenes_;
    QByteArray               utf8_;
    ScriviBridge::ReaderText drawn_;
    QTextDocument            doc_;
    QPlainTextEdit*          view_ = nullptr;
    QLabel*                  said_ = nullptr;
    ManuscriptPresenter*     presenter_ = nullptr;
    ReaderLinks*             links_ = nullptr;
    bool                     loading_ = false;
    int                      generation_ = 0;
};

class Spyglass : public QWidget
{
    Q_OBJECT

public:
    // One window per work, brought forward and moved to the new place when opened again. SP-314: of a work with several versions, one
    // for each: `version`, and its `folder` to tell it by.
    static Spyglass* open(const QString& projectID, const QString& title, const QString& path, const SpyglassTarget& target,
                          const QString& version = {}, const QString& folder = {});
    [[nodiscard]] static Spyglass* find(const QString& key);   // a version, else a projectID

    [[nodiscard]] SpyglassPage* page() const { return page_; }
    [[nodiscard]] SpyglassPage* compared() const { return compared_; }   // while two are side by side

    static void setMosaics(TrunkPage* page);           // whose Mosaics a selection can join (T-0961)

    // At the words that revision changed since `against` (none: since the writing session before it).
    void goTo(const QString& eventID, const QString& through, const QString& against = {});
    void earlier();
    void later();
    void returnToStart();
    void compareWith(const QString& eventID);
    void closeComparison();
    void showRevisions();
    void showBranches();
    void showCompare();
    void findNext(bool forward = true);

protected:
    void closeEvent(QCloseEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    Spyglass(QString projectID, const QString& title);
    void start(const SpyglassTarget& target);
    void step(int by);
    void refresh();
    void fold();
    void keep();
    void watch(SpyglassPage* page);                    // its selection, and its menu
    [[nodiscard]] SpyglassPage* selecting() const;     // the page whose selection Add to Mosaic… takes
    void fillAdd(QMenu* menu, SpyglassPage* from);
    void say(const QString& message, const QString& mosaicID = {});
    void choose(const QString& title, const QString& verb, const QVariantList& rows, const char* idKey, const QString& current,
                const std::function<void(const QVariantMap&)>& chosen);

    QString        projectID_, title_, path_, key_;   // `key_`: its version, else its projectID
    std::optional<SpyglassTarget> start_;   // where this window opened; none until its first page is shown
    SpyglassTarget asked_;
    SpyglassPage*  page_ = nullptr;
    QSplitter*     split_ = nullptr;
    QWidget*       side_ = nullptr;
    QLabel*        sideHeading_ = nullptr;
    SpyglassPage*  compared_ = nullptr;
    QLabel*        heading_ = nullptr;
    QLabel*        notFound_ = nullptr;
    QLineEdit*     find_ = nullptr;
    QWidget*       bar_ = nullptr;
    QPushButton*   earlier_ = nullptr;
    QPushButton*   later_ = nullptr;
    QList<QPushButton*> more_;       // Revisions, Branches, Compare With…, Return to the Start
    QToolButton*   folded_ = nullptr;   // the same four, where they do not fit
    QPushButton*   add_ = nullptr;
    QPointer<SpyglassPage> selectedLast_;
    bool           adding_ = false;
    QWidget*       notice_ = nullptr;
    QLabel*        noticeText_ = nullptr;
    QPushButton*   noticeOpen_ = nullptr;
    QString        noticeID_;
    QTimer         remember_, noticeFor_;
};
