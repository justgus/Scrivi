#pragma once

#include <QHash>
#include <QList>
#include <QObject>
#include <QSizeF>
#include <QString>
#include <QTimer>
#include <QVariantMap>

class ScriviBridge;

// KeepModel — the Keep's state on Linux (EP-066 S1, SP-254): the works on this device's Keep (`keep.json`, the core's), each
// work's card (its summary, read without opening it) and its Folio (the core's construction). The Linux counterpart of
// Apple's `KeepModel.swift`; every decision is the core's, this only holds and shows the answers.
//
// Every core call runs off the UI thread (L3). Positions are the core's logical units on its 1600 × 1000 surface.
class KeepModel : public QObject
{
    Q_OBJECT

public:
    struct Work {
        QString projectID;
        QString lastPath;
        double  x = 0, y = 0, scale = 1, z = 0;
    };
    enum class CardState { Loading, Ready, Unavailable };
    struct Card {
        CardState   state = CardState::Loading;
        QVariantMap summary;   // scrivi_get_project_summary, when Ready
        QString     reason;    // why, when Unavailable
    };

    // The Mac's numbers (KeepModel.swift), so the same Keep reads the same on both.
    static constexpr double kSurfaceWidth = 1600, kSurfaceHeight = 1000;
    static constexpr double kCardWidth = 240, kCardHeight = 160;   // a nascent (3:2) Folio
    static constexpr int    kGridWidth = 48, kNascentHeight = 32, kBehindStep = 2;
    static constexpr int    kFrameMs = 33;   // growth, one construction per frame

    // SP-254 Q4: a recents entry whose project could not be read on the first launch has no projectID yet. It is admitted
    // under this prefix + its path, dimmed, and takes its real ID the first time its project can be read.
    static inline const QString kPlaceholderPrefix = QStringLiteral("recent:");

    KeepModel(QString appSupportRoot, QObject* parent = nullptr);

    // Reads the Keep (seeding it from the recents on its first launch — SP-254 Q4) and every work's summary and Folio.
    void load();

    // Back to front (S1 shows no Shelf: a shelved work is not on the surface).
    [[nodiscard]] QList<Work> surfaceWorks() const;
    [[nodiscard]] Card card(const QString& projectID) const { return cards_.value(projectID); }
    [[nodiscard]] QVariantMap folio(const QString& projectID) const { return folios_.value(projectID); }
    [[nodiscard]] QVariantMap ghost(const QString& projectID) const { return ghosts_.value(projectID); }
    [[nodiscard]] QSizeF size(const Work& work) const;
    [[nodiscard]] static int volumeOffset(const QVariantMap& folio);
    [[nodiscard]] static int rowSpan(const QVariantMap& folio);
    [[nodiscard]] bool isLoaded() const { return loaded_; }

    [[nodiscard]] QString selectedID() const { return selected_; }
    // A click selects and brings the work forward (SP-246 Q6) — selection, never an undo entry.
    void select(const QString& projectID);
    void clearSelection();

    // Begin a Story / Add a Work (SP-246 Q4, Q5): at the centre, others jostled aside by the core; already there → nothing moves.
    void admit(const QString& projectID, const QString& path);

    // Literary Form ▸, Change the Bar…, the suggestion (SP-247 Q6): `literary` is scrivi_set_project_literary's input.
    void setLiterary(const QString& projectID, const QVariantMap& literary);

    [[nodiscard]] QString appSupportRoot() const { return appSupportRoot_; }

signals:
    void changed();
    void errorRaised(const QString& message);

private:
    struct Refreshed;
    void apply(const QVariantMap& keep);
    void refresh();
    void finishRefresh(const Refreshed& r);
    void animate(const QString& projectID, const QList<QVariantMap>& frames);
    void advanceFrames();
    void change(const QVariantMap& op, bool thenRefresh);

    QString                    appSupportRoot_;
    QList<Work>                works_;
    QStringList                shelf_;
    QHash<QString, Card>       cards_;
    QHash<QString, QVariantMap> folios_;
    QHash<QString, QVariantMap> ghosts_;
    QHash<QString, QList<QVariantMap>> pendingFrames_;   // growth still to show, per work
    QTimer                     frameTimer_;
    QString                    selected_;
    bool                       loaded_ = false;
    int                        refreshGeneration_ = 0;
};
