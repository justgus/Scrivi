#pragma once

#include <QTimer>
#include <QWidget>

#include <functional>

#include "MosaicModel.hpp"

class MosaicSurface;
class QButtonGroup;
class Inscription;
class QFrame;
class QLabel;
class QMenu;
class QPushButton;
class QScrollArea;
class QStackedWidget;
class QToolButton;
class TrunkSurface;

// What Edit ▸ Undo and Redo do in the Landing Page now; each null when there is nothing (T-0960, Q4).
struct UndoCommands {
    QString undoText, redoText;
    std::function<void()> undo, redo;
};

// TrunkPage — the Trunk and the writer's Mosaics, a tab each (EP-070 S5, SP-309 Q2, Q3; T-0959): the Mac's `TrunkTabs`, `MosaicNotice` and
// Build a Mosaic. The Trunk's tab first and always in view; then every Mosaic, oldest first; where they do not fit, that row scrolls.
class TrunkPage : public QWidget
{
    Q_OBJECT

public:
    TrunkPage(const QString& appSupportRoot, KeepModel* keep, QWidget* parent = nullptr);
    ~TrunkPage() override;

    [[nodiscard]] TrunkSurface* trunk() const { return trunk_; }
    [[nodiscard]] MosaicModel* mosaics() const { return model_; }
    [[nodiscard]] MosaicSurface* surface() const { return surface_; }
    void load();
    void focusSearch();                              // the Trunk's tab has the field
    void addDestinationCommands(QMenu* menu);
    [[nodiscard]] UndoCommands undoCommands() const;   // the typing's while a note is typed, else the open Mosaic's; on the Trunk's tab, a deleted one's
    void say(const QString& mosaicID, const QString& name);   // “Added to …”, with Open, for a few seconds
    [[nodiscard]] QList<QRect> atFoot() const;       // the words and what stands about them, in this page
    void showMosaic(const QString& mosaicID);        // from the Spyglass: the Landing Page comes to it

signals:
    void beginRequested();   // SP-311: the open Mosaic's Begin a Story…
    void errorRaised(const QString& message);
    void surfaceMenuRequested(const QPoint& globalPos);
    void shownRequested();
    void footChanged();

protected:
    void resizeEvent(QResizeEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void fillTabs();
    void showOpen();                                 // the model's: which tab, which surface, what is said at the foot
    void place();
    QToolButton* tab(const QString& name, const QString& id);
    void ask(const QString& id, void (MosaicSurface::*what)());   // shown first: the writer sees what she renames or deletes

    MosaicModel*    model_;
    QStackedWidget* stack_ = nullptr;
    TrunkSurface*   trunk_ = nullptr;
    MosaicSurface*  surface_ = nullptr;
    QFrame*         tabs_ = nullptr;
    QToolButton*    trunkTab_ = nullptr;
    QScrollArea*    scroll_ = nullptr;
    QWidget*        row_ = nullptr;
    QButtonGroup*   group_ = nullptr;
    QString         shows_;                          // the tabs as last made
    Inscription*    build_ = nullptr;
    QFrame*         notice_ = nullptr;
    QLabel*         noticeText_ = nullptr;
    QPushButton*    noticeButton_ = nullptr;
    QToolButton*    noticeClose_ = nullptr;
    QString         addedID_, addedName_;
    QTimer          addedFor_;
};
