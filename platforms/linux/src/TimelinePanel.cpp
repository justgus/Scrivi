#include "TimelinePanel.hpp"
#include <QFileInfo>

#include <QContextMenuEvent>
#include <QFrame>
#include <QLabel>
#include <QScrollArea>
#include <QTimer>
#include <QVBoxLayout>
#include <QCursor>
#include <QHelpEvent>
#include <QMenu>
#include <QFont>
#include <QMouseEvent>
#include <QPainter>
#include <QPalette>
#include <QResizeEvent>
#include <QScrollBar>
#include <QSet>
#include <QToolButton>
#include <QToolTip>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>
#include <iterator>
#include <limits>

namespace {
// Geometry. The strip is short; dots sit on a horizontal baseline centred
// vertically. Insets keep the first/last dot off the panel edges. Matches the
// spirit of Apple's TimelineStripView spacing (not pixel-identical).
constexpr int    kMinHeight    = 96;   // 80 + the T-0641 scale row
constexpr double kSideInset    = 28.0;   // left/right padding for the baseline
constexpr double kDotRadius    = 6.0;
constexpr double kHitRadius    = 12.0;   // generous click/hover target
constexpr double kDragThreshold = 4.0;   // px of movement before a press becomes a drag
constexpr double kImportedRowHeight = 26.0;   // height per imported-timeline row (T-0342)
// The bottom band occupied by the +/- zoom buttons + the horizontal scrollbar
// (layoutControls): kBtn(20) + kMargin(4). Content (imported rows, baseline) must stay
// ABOVE this so the lowest imported row isn't hidden behind the scrollbar (I-0090).
constexpr double kBottomControlsHeight = 24.0;
constexpr double kScaleHeight = 16.0;   // the T-0641 tick row along the top

constexpr qint64 kMsPerSecond = 1000;
constexpr qint64 kMsPerMinute = 60 * kMsPerSecond;
constexpr qint64 kMsPerHour   = 60 * kMsPerMinute;
constexpr qint64 kMsPerDay    = 24 * kMsPerHour;
} // namespace

TimelinePanel::TimelinePanel(QWidget* parent) : QWidget(parent)
{
    setMinimumHeight(kMinHeight);
    setMouseTracking(true);   // hover tooltips without a pressed button

    // [SP-314] I-0361: the three marks are drawn, not typed — a font without ◎ borrowed it from another, at another size.
    class MarkButton : public QToolButton
    {
    public:
        MarkButton(QChar mark, QWidget* parent) : QToolButton(parent), mark_(mark) {}

    protected:
        void paintEvent(QPaintEvent* e) override
        {
            QToolButton::paintEvent(e);
            QPainter p(this);
            p.setRenderHint(QPainter::Antialiasing);
            p.setPen(QPen(palette().color(isEnabled() ? QPalette::Active : QPalette::Disabled, QPalette::ButtonText), 1.5, Qt::SolidLine, Qt::RoundCap));
            const QPointF c = QRectF(rect()).center();
            if (mark_ == QChar(0x25CE)) { p.drawEllipse(c, 5, 5); p.drawEllipse(c, 1.75, 1.75); return; }
            p.drawLine(c - QPointF(4.5, 0), c + QPointF(4.5, 0));
            if (mark_ == u'+') { p.drawLine(c - QPointF(0, 4.5), c + QPointF(0, 4.5)); }
        }

    private:
        QChar mark_;
    };

    // T-0640: zoom to the active scene, left of the +/- control.
    zoomSceneBtn_ = new MarkButton(QChar(0x25CE), this);
    zoomSceneBtn_->setToolTip(tr("Zoom to Current Scene"));
    zoomSceneBtn_->setAccessibleName(tr("Zoom to Current Scene"));
    zoomSceneBtn_->setFocusPolicy(Qt::NoFocus);
    zoomSceneBtn_->setEnabled(false);
    connect(zoomSceneBtn_, &QToolButton::clicked, this, &TimelinePanel::zoomToActiveScene);

    // --- SP-083 zoom control (bottom-right): + on the left, − on the right ---
    // Plain-click buttons = the guaranteed VNC-safe zoom path (a Mac Magic
    // Mouse/trackpad may not emit a discrete wheel x11vnc forwards).
    zoomInBtn_  = new MarkButton(u'+', this);
    zoomInBtn_->setAccessibleName(tr("Zoom in"));
    zoomInBtn_->setToolTip(tr("Zoom in (Ctrl+wheel also zooms)"));
    zoomInBtn_->setFocusPolicy(Qt::NoFocus);
    connect(zoomInBtn_, &QToolButton::clicked, this, &TimelinePanel::zoomInStep);

    zoomOutBtn_ = new MarkButton(u'-', this);
    zoomOutBtn_->setAccessibleName(tr("Zoom out"));
    zoomOutBtn_->setToolTip(tr("Zoom out"));
    zoomOutBtn_->setFocusPolicy(Qt::NoFocus);
    connect(zoomOutBtn_, &QToolButton::clicked, this, &TimelinePanel::zoomOutStep);

    // Horizontal scrollbar to pan when zoomed (hidden at zoom 1).
    hScroll_ = new QScrollBar(Qt::Horizontal, this);
    hScroll_->setFocusPolicy(Qt::NoFocus);
    hScroll_->hide();
    connect(hScroll_, &QScrollBar::valueChanged, this, [this](int v) {
        // Map the bar value back to panFraction_ (0..maxPan scaled to the bar range).
        const double maxPan = std::max(0.0, 1.0 - 1.0 / zoom_);
        const int span = hScroll_->maximum() - hScroll_->minimum();
        panFraction_ = span > 0 ? maxPan * (double(v - hScroll_->minimum()) / span) : 0.0;
        clampPan();
        update();
        emit viewStateChanged(zoom_, panFraction_);   // persist (T-0338)
    });

    // [SP-231] Q4: the rejected-imports banner (hidden until a file fails to load).
    rejectedBanner_ = new QLabel(this);
    rejectedBanner_->setObjectName(QStringLiteral("rejectedImportsBanner"));
    rejectedBanner_->setWordWrap(true);
    rejectedBanner_->setTextFormat(Qt::RichText);
    rejectedBanner_->setContentsMargins(10, 4, 10, 4);
    rejectedBanner_->setAutoFillBackground(true);
    {
        QPalette pal = rejectedBanner_->palette();
        const QColor base = pal.color(QPalette::Window);
        pal.setColor(QPalette::Window, QColor::fromRgbF(base.redF() * 0.9 + 0.1, base.greenF() * 0.9 + 0.058,
                                                        base.blueF() * 0.9));   // a tenth amber, as Apple's
        rejectedBanner_->setPalette(pal);
    }
    rejectedBanner_->hide();

    // Keep the control + scrollbar in step with zoom changes.
    connect(this, &TimelinePanel::zoomChanged, this, &TimelinePanel::syncScrollBar);
}

void TimelinePanel::layoutControls()
{
    constexpr int kBtn = 20;
    constexpr int kMargin = 4;
    const int y = height() - kBtn - kMargin;
    // + on the left, − on the right (user spec).
    zoomInBtn_->setGeometry(width() - 2 * kBtn - kMargin - 2, y, kBtn, kBtn);
    zoomOutBtn_->setGeometry(width() - kBtn - kMargin, y, kBtn, kBtn);
    zoomSceneBtn_->setGeometry(width() - 3 * kBtn - kMargin - 4, y, kBtn, kBtn);
    if (rejectedBanner_ != nullptr && rejectedBanner_->isVisible()) {
        rejectedBanner_->setGeometry(0, 0, width(), rejectedBanner_->heightForWidth(width()));
    }
    // Scrollbar runs along the bottom, left of the buttons.
    hScroll_->setGeometry(kMargin, height() - kBtn - kMargin,
                          width() - 3 * kBtn - 3 * kMargin - 6, kBtn - 6);
}

void TimelinePanel::setRejectedImports(const QList<QPair<QString, QString>>& rejected)
{
    if (rejected.isEmpty()) {
        rejectedBanner_->hide();
        return;
    }
    // ⚠️ It names the FILE: "an import failed" is unactionable (Apple). Nothing here offers to delete it.
    QString html = QStringLiteral("<b>▲ %1</b>").arg(rejected.size() == 1
        ? tr("1 imported timeline could not be loaded")
        : tr("%1 imported timelines could not be loaded").arg(rejected.size()));
    for (const auto& [path, reason] : rejected) {
        html += QStringLiteral("<br>%1 — %2").arg(QFileInfo(path).fileName().toHtmlEscaped(), reason.toHtmlEscaped());
    }
    rejectedBanner_->setText(html);
    rejectedBanner_->show();
    rejectedBanner_->raise();
    layoutControls();
}

void TimelinePanel::syncScrollBar()
{
    if (hScroll_ == nullptr) {
        return;
    }
    if (zoom_ <= 1.0) {
        hScroll_->hide();
        zoomOutBtn_->setEnabled(false);
        return;
    }
    zoomOutBtn_->setEnabled(true);
    // Model the bar as a 0..1000 range whose page = visible fraction (1/zoom_).
    const QSignalBlocker block(hScroll_);
    constexpr int kRange = 1000;
    const double maxPan = std::max(1e-6, 1.0 - 1.0 / zoom_);
    hScroll_->setRange(0, kRange);
    hScroll_->setPageStep(int(kRange / zoom_));
    hScroll_->setValue(int(kRange * (panFraction_ / maxPan)));
    hScroll_->show();
}

void TimelinePanel::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    layoutControls();
    syncScrollBar();
}

void TimelinePanel::setTimeline(const QString& epochLabel, const QList<Dot>& dots)
{
    epochLabel_ = epochLabel.isEmpty() ? QStringLiteral("Story Open") : epochLabel;
    dots_       = dots;
    recomputeWindow();
    update();
}

void TimelinePanel::setHistoricalEvents(const QList<HistDot>& events)
{
    histDots_ = events;
    recomputeWindow();   // a historical event may extend the window past the scenes
    update();
}

void TimelinePanel::setImportedTimelines(const QList<ImportedRow>& rows)
{
    importedRows_ = rows;
    // The panel's minimum height grows by one row per VISIBLE import (FR-064) so a
    // resized-small strip still shows every row ABOVE the bottom controls band (I-0090).
    // Base = the scene-row min (already includes room for the controls); each visible
    // imported row adds kImportedRowHeight.
    const int visibleCount = static_cast<int>(visibleImportedRowIndices().size());
    setMinimumHeight(kMinHeight + visibleCount * static_cast<int>(kImportedRowHeight));
    recomputeWindow();   // SP-173 (Apple's I-0211): visible imported timelines FRAME the main timeline
    update();
}

QList<int> TimelinePanel::visibleImportedRowIndices() const
{
    QList<int> out;
    for (int i = 0; i < importedRows_.size(); ++i) {
        if (importedRows_.at(i).visible) {
            out.append(i);
        }
    }
    return out;
}

double TimelinePanel::projectRowY() const
{
    // Reserve the bottom of the strip for the visible imported rows AND the zoom
    // controls/scrollbar band; the project (scene/historical) row centres in the space
    // that remains above them. With no imported rows this is (height-controls)/2 — the
    // baseline sits a touch above centre, clear of the controls.
    const int visibleCount = static_cast<int>(visibleImportedRowIndices().size());
    const double reserved = visibleCount * kImportedRowHeight + kBottomControlsHeight;
    const double top = kScaleHeight + bandLabelRowHeight();
    return top + (height() - top - reserved) / 2.0;
}

double TimelinePanel::importedRowY(int slot) const
{
    // Visible imported rows stack upward from ABOVE the bottom controls band (so the
    // lowest row isn't hidden behind the scrollbar, I-0090); slot 0 is the topmost
    // imported row (directly under the project row).
    const double bottom = height() - kBottomControlsHeight;
    return bottom - (slot + 0.5) * kImportedRowHeight;
}

int TimelinePanel::importedRowAt(const QPoint& p) const
{
    const QList<int> vis = visibleImportedRowIndices();
    for (int slot = 0; slot < vis.size(); ++slot) {
        const double cy = importedRowY(slot);
        if (std::abs(p.y() - cy) <= kImportedRowHeight / 2.0) {
            return vis.at(slot);
        }
    }
    return -1;
}

bool TimelinePanel::importedEventTooltipAt(const QPoint& p, const QPoint& globalPos) const
{
    // An imported dot under `p` → show {title, source name, computed story-time}
    // (§7.8/FR-063). Only visible rows + window-clipped events are hit-testable (they're
    // the only ones drawn). Returns true if a tooltip was shown.
    const QList<int> vis = visibleImportedRowIndices();
    for (int slot = 0; slot < vis.size(); ++slot) {
        const ImportedRow& row = importedRows_.at(vis.at(slot));
        const double ry = importedRowY(slot);
        for (const ImportedEvent& ev : row.events) {
            if (ev.projectOffsetMs < minMs_ || ev.projectOffsetMs > maxMs_) {
                continue;
            }
            const double cx = xForOffset(ev.projectOffsetMs);
            const double dx = p.x() - cx;
            const double dy = p.y() - ry;
            if (dx * dx + dy * dy <= kHitRadius * kHitRadius) {
                QString text = ev.title;
                if (!row.sourceName.isEmpty()) {
                    text += QStringLiteral("\n") + row.sourceName;
                }
                text += QStringLiteral("\n") + humanStoryTime(ev.projectOffsetMs);
                QToolTip::showText(globalPos, text, const_cast<TimelinePanel*>(this));
                return true;
            }
        }
    }
    return false;
}

void TimelinePanel::recomputeWindow()
{
    // Window over story-time: from the earliest event's offset to the latest event's
    // end, so the whole span maps across the strip. Both scene dots (offset+duration)
    // and historical dots (a point, offset) participate — a historical event before the
    // first scene or after the last must not be clipped. Guard against a zero-width
    // window (single scene / all-coincident / empty) so xForOffset never /0.
    bool     any = false;
    qint64   lo  = 0;
    qint64   hi  = 1;
    for (const Dot& d : dots_) {
        const qint64 end = d.offsetMs + std::max<qint64>(d.durationMs, 1);
        if (!any) { lo = d.offsetMs; hi = end; any = true; }
        else      { lo = std::min(lo, d.offsetMs); hi = std::max(hi, end); }
    }
    for (const HistDot& h : histDots_) {
        if (!any) { lo = h.offsetMs; hi = h.offsetMs + 1; any = true; }
        else      { lo = std::min(lo, h.offsetMs); hi = std::max(hi, h.offsetMs + 1); }
    }
    // ✅ SP-173 — Apple's I-0211 rule (user ruling 2026-09-14), which Linux never adopted: once a timeline is imported it
    // FRAMES the main timeline — the earliest event across all VISIBLE imported rows is the start, the latest the end, and
    // the manuscript's scenes sit WITHIN that frame. ⛔ Without it, dumas's scenes (default story time: 1,186 × 1 h ≈ 49
    // days) defined the window and every imported event (years to centuries away) fell off the strip: the four rows drew
    // as bare lines (user, SP-173 live pass). ⚠️ VISIBLE rows only: hiding a row must narrow the frame.
    for (const ImportedRow& row : importedRows_) {
        if (!row.visible) { continue; }
        for (const ImportedEvent& e : row.events) {
            if (!any) { lo = e.projectOffsetMs; hi = e.projectOffsetMs + 1; any = true; }
            else      { lo = std::min(lo, e.projectOffsetMs); hi = std::max(hi, e.projectOffsetMs + 1); }
        }
    }
    if (!any) { lo = 0; hi = 1; }
    if (hi <= lo) { hi = lo + 1; }
    minMs_ = lo;
    maxMs_ = hi;

    // ✅ [I-0340] Apple's I-0045 rule (`TimelineStripView.maxZoom`): zoom reaches far enough to separate the two closest
    // project-row dots (floor 1 h). A fixed 500× left dumas's hour-apart scenes in ~78-scene aggregates once imported
    // history (centuries) framed the strip.
    QList<qint64> offsets;
    offsets.reserve(dots_.size() + histDots_.size());
    for (const Dot& d : dots_) { offsets.append(d.offsetMs); }
    for (const HistDot& h : histDots_) { offsets.append(h.offsetMs); }
    std::sort(offsets.begin(), offsets.end());
    qint64 gap = std::numeric_limits<qint64>::max();
    for (int i = 1; i < offsets.size(); ++i) {
        if (offsets.at(i) != offsets.at(i - 1)) { gap = std::min(gap, offsets.at(i) - offsets.at(i - 1)); }
    }
    constexpr qint64 kMinVisibleSpanMs = kMsPerHour;   // the finest useful window
    constexpr double kMaxZoomCeiling = 100000.0;       // safety bound
    const qint64 target = gap == std::numeric_limits<qint64>::max() ? (hi - lo) : std::max(kMinVisibleSpanMs, gap);
    maxZoom_ = std::clamp(static_cast<double>(hi - lo) / static_cast<double>(std::max<qint64>(target, 1)), 1.0, kMaxZoomCeiling);

    // Story-structure bands wrap the MAIN storyline only: story-time [0, last-scene-end],
    // NOT the flashback region left of the epoch (user decision 2026-07-23). Use the
    // scene span (not historical) for the storyline end so a distant historical event
    // doesn't stretch the acts. Guard against a zero-width span.
    qint64 sceneEnd = 1;
    for (const Dot& d : dots_) {
        sceneEnd = std::max<qint64>(sceneEnd, d.offsetMs + std::max<qint64>(d.durationMs, 1));
    }
    storyEndMs_ = std::max<qint64>(sceneEnd, 1);
}

namespace {
// ✅ [I-0286] The aggregate's members open in their OWN window, as Apple's popover (`AggregateMembersPopover`), never painted
// inside the strip, which clipped them at its edges. Bounded as Apple's ([I-0208] defect 2): up to 12 members a ring, beyond
// that a scrollable grid 300 px wide and at most 260 tall. A caption names the member under the pointer ([I-0212]).
constexpr int kPopupMaxRingMembers = 12;    // Apple: kAggregatePopoverMaxRingMembers
constexpr int kPopupMaxGridHeight  = 260;   // Apple: kAggregatePopoverMaxGridHeight
constexpr int kPopupGridWidth      = 300;

struct PopupMember { QString title; QColor fill; bool active = false; QString sceneID; };

class MemberDots : public QWidget {
public:
    MemberDots(QList<PopupMember> members, std::function<void(int)> hovered, std::function<void(int)> clicked)
        : members_(std::move(members)), hovered_(std::move(hovered)), clicked_(std::move(clicked))
    {
        setMouseTracking(true);
        const int n = int(members_.size());
        if (n <= kPopupMaxRingMembers) {
            const double spacing = 2.0 * kDotRadius + 8.0;
            const double ringR = std::max(spacing, n * spacing / 6.283185307179586);
            const double canvas = 2.0 * (ringR + spacing);
            for (int i = 0; i < n; ++i) {   // clockwise from 12 o'clock, as Apple's
                const double a = -1.5707963267948966 + 6.283185307179586 * i / n;
                centres_.append({canvas / 2 + ringR * std::cos(a), canvas / 2 + ringR * std::sin(a)});
            }
            setFixedSize(int(canvas), int(canvas));
        } else {
            const int cell = int(2.0 * kDotRadius + 10.0), gap = 6;
            const int cols = std::max(1, (kPopupGridWidth - 20 + gap) / (cell + gap));
            for (int i = 0; i < n; ++i) {
                centres_.append({(i % cols) * (cell + gap) + cell / 2.0, (i / cols) * (cell + gap) + cell / 2.0});
            }
            setFixedSize(cols * (cell + gap), ((n + cols - 1) / cols) * (cell + gap));
        }
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const QColor ring = palette().color(QPalette::Highlight);
        for (int i = 0; i < members_.size(); ++i) {
            const double r = i == hover_ ? kDotRadius + 2.0 : kDotRadius;   // grows on hover, as Apple's
            painter.setPen(Qt::NoPen);
            painter.setBrush(members_.at(i).fill);
            painter.drawEllipse(centres_.at(i), r, r);
            if (members_.at(i).active) {
                painter.setPen(QPen(ring, 1.5));
                painter.setBrush(Qt::NoBrush);
                painter.drawEllipse(centres_.at(i), r + 3.0, r + 3.0);
            }
        }
    }
    void mouseMoveEvent(QMouseEvent* e) override { setHover(at(e->position())); }
    void leaveEvent(QEvent*) override { setHover(-1); }
    void mouseReleaseEvent(QMouseEvent* e) override
    {
        if (e->button() == Qt::LeftButton) {
            if (const int i = at(e->position()); i >= 0) { clicked_(i); }
        }
    }

private:
    int at(const QPointF& p) const
    {
        for (int i = 0; i < centres_.size(); ++i) {
            if (QLineF(p, centres_.at(i)).length() <= kDotRadius + 4.0) { return i; }
        }
        return -1;
    }
    void setHover(int i)
    {
        if (i == hover_) { return; }
        hover_ = i;
        hovered_(i);
        update();
    }
    QList<PopupMember> members_;
    QList<QPointF> centres_;
    std::function<void(int)> hovered_;
    std::function<void(int)> clicked_;
    int hover_ = -1;
};

// A tool window, not a grabbing popup: it takes no focus and no click, so the writer's next click elsewhere still lands.
// It closes once the pointer has been away from both it and its aggregate for a moment (`closeTimer`).
class AggregatePopup : public QFrame {
public:
    AggregatePopup(QWidget* owner, QTimer* closeTimer)
        : QFrame(owner, Qt::ToolTip | Qt::FramelessWindowHint), closeTimer_(closeTimer)
    {
        setAttribute(Qt::WA_ShowWithoutActivating);
        setFrameShape(QFrame::StyledPanel);
        setAutoFillBackground(true);
        setObjectName(QStringLiteral("timelineAggregatePopup"));
    }
    void setMembers(const QList<PopupMember>& members, std::function<void(const QString&)> chose)
    {
        delete layout();
        qDeleteAll(findChildren<QWidget*>(Qt::FindDirectChildrenOnly));
        auto* box = new QVBoxLayout(this);
        box->setContentsMargins(12, 12, 12, 12);
        box->setSpacing(8);
        const QString idle = tr("%n items — hover to read, click to go", "", int(members.size()));
        auto* caption = new QLabel(idle, this);
        caption->setWordWrap(true);
        caption->setAlignment(Qt::AlignCenter);
        caption->setFixedWidth(kPopupGridWidth - 24);
        caption->setMinimumHeight(2 * caption->fontMetrics().lineSpacing());   // the size never chases the pointer
        auto* dots = new MemberDots(
            members,
            [caption, members, idle](int i) { caption->setText(i < 0 ? idle : members.at(i).title); },
            [members, chose](int i) { chose(members.at(i).sceneID); });
        if (members.size() <= kPopupMaxRingMembers) {
            box->addWidget(dots, 0, Qt::AlignHCenter);
        } else {
            auto* scroll = new QScrollArea(this);
            scroll->setWidget(dots);
            scroll->setFrameShape(QFrame::NoFrame);
            scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
            scroll->setFixedWidth(kPopupGridWidth - 24);
            scroll->setFixedHeight(std::min(kPopupMaxGridHeight, dots->height() + 2));
            box->addWidget(scroll);
        }
        box->addWidget(caption);
        adjustSize();
    }

protected:
    void enterEvent(QEnterEvent*) override { closeTimer_->stop(); }
    void leaveEvent(QEvent*) override { closeTimer_->start(); }

private:
    QTimer* closeTimer_;
};
}   // namespace

double TimelinePanel::memberX(const ClusterMember& m) const
{
    return xForOffset(m.offsetMs);
}

QList<TimelinePanel::Aggregate> TimelinePanel::computeClusters() const
{
    // ✅ [I-0338] Apple's [I-0208] rule (`TimelineStripView.buildClusters`; Scrivi_Timeline_Clustering_Design_v0_1.md R1–R3):
    // the WHOLE story is cut into equal story-time slices, as many as aggregates fit across the zoomed width, and each slice
    // holding ≥2 members is one aggregate at the slice's centre. ⚠️ It replaces proximity chaining, which was transitive: on
    // dumas (1,175 scenes) every scene chained into ONE aggregate at any zoom, so Zoom to Current Scene could not separate it.
    // The partition never reads the pan, so panning slides across it and never re-forms it (the user's ruling, [I-0208]).
    QList<ClusterMember> members;
    members.reserve(dots_.size() + histDots_.size());
    for (int i = 0; i < dots_.size(); ++i) {
        members.append({true, i, dots_.at(i).offsetMs});
    }
    for (int i = 0; i < histDots_.size(); ++i) {
        members.append({false, i, histDots_.at(i).offsetMs});
    }
    std::sort(members.begin(), members.end(),
              [](const ClusterMember& a, const ClusterMember& b) {
                  return a.offsetMs < b.offsetMs;
              });

    // ⚠️ [I-0210]: the pitch is the aggregate's HIT size (`hitAggregate`'s core + 4, each side), never its drawn size, or
    // neighbouring aggregates cover each other's hover area.
    constexpr double kAggregateHit = 2.0 * (kDotRadius + 2.0 + 4.0);
    constexpr double kBucketGap = 4.0;
    const double usable = std::max(1.0, width() - 2.0 * kSideInset);
    const qint64 sliceCount = std::max<qint64>(1, static_cast<qint64>(usable * zoom_ / (kAggregateHit + kBucketGap)));
    // ✅ [SP-289] Q8 (T-0880): the partition is the core's (`scrivi_cluster_positions`), as the Mac's has been since [SP-272]:
    // equal integer slices of [minMs_, maxMs_], the last catching the end, each at its centre. A slice of one is a dot, not
    // an aggregate. Asked again only when the members, the span or the slice count change (it runs on every paint and hover).
    QList<qint64> at;
    at.reserve(members.size());
    for (const ClusterMember& m : members) { at.append(m.offsetMs); }
    if (at != clusterAt_ || minMs_ != clusterMin_ || maxMs_ != clusterMax_ || sliceCount != clusterSlices_) {
        clusterAt_ = at;
        clusterMin_ = minMs_;
        clusterMax_ = maxMs_;
        clusterSlices_ = sliceCount;
        clusterCache_ = ScriviBridge::clusterPositions(at, minMs_, maxMs_, sliceCount);
    }

    QList<Aggregate> aggregates;
    for (const ScriviBridge::PositionCluster& c : clusterCache_) {
        if (c.members.size() < 2) { continue; }
        Aggregate agg;
        agg.centerOffsetMs = c.anchor;   // the slice's centre: it never drifts with membership
        for (const int k : c.members) { agg.members.append(members.at(k)); }
        aggregates.append(agg);
    }
    return aggregates;
}

void TimelinePanel::paintAggregate(QPainter& painter, const Aggregate& agg,
                                   double ax, double cy) const
{
    const QPalette& pal = palette();
    const int n = static_cast<int>(agg.members.size());
    const double core = kDotRadius + 2.0;    // slightly larger than a single dot (FR-031)
    const double ringR = core + 4.0;         // the segmented arc sits just outside the core

    // Segmented arc ring: one 360°/N wedge per member, in story order (the members are
    // already sorted). Qt angles are in 1/16-degree units, 0° at 3 o'clock, CCW+. We lay
    // segments clockwise from 12 o'clock to match the fan-out order. A small gap between
    // wedges keeps them legible.
    const QColor sceneTint = pal.color(QPalette::Text);
    const QColor histTint(0xC8, 0xA9, 0x7A);
    const QColor selColor  = pal.color(QPalette::Highlight);
    const double perSeg = 360.0 / n;
    const QRectF ringRect(ax - ringR, cy - ringR, 2.0 * ringR, 2.0 * ringR);
    for (int s = 0; s < n; ++s) {
        const ClusterMember& m = agg.members.at(s);
        const bool activeMember =
            m.isScene && dots_.at(m.index).sceneID == activeSceneID_;
        QColor c = m.isScene ? sceneTint : histTint;
        if (activeMember) { c = selColor; }             // selection arc (FR-031a)
        // Clockwise-from-12: startAngle in Qt units. 90° is 12 o'clock; subtract to go CW.
        const double startDeg = 90.0 - (s + 1) * perSeg + 1.0;   // +1° gap
        const double spanDeg  = perSeg - 2.0;                    // 2° total gap
        painter.setPen(QPen(c, 2.5));
        painter.setBrush(Qt::NoBrush);
        painter.drawArc(ringRect,
                        static_cast<int>(startDeg * 16.0),
                        static_cast<int>(spanDeg * 16.0));
    }

    // Larger core.
    painter.setPen(Qt::NoPen);
    painter.setBrush(pal.color(QPalette::Mid));
    painter.drawEllipse(QPointF(ax, cy), core, core);

    // Member count centred on the core (the only text allowed on the line, FR-031).
    painter.setPen(pal.color(QPalette::Text));
    QFont f = painter.font();
    f.setPointSizeF(std::max(6.0, f.pointSizeF() - 1.0));
    f.setBold(true);
    painter.setFont(f);
    // [I-0338] unclipped, as Apple's `Text`: a 16 px box shows "1175" as "17".
    painter.drawText(QRectF(ax - core, cy - core, 2.0 * core, 2.0 * core),
                     Qt::AlignCenter | Qt::TextDontClip, QString::number(n));
}

int TimelinePanel::aggregateAtPoint(const QList<Aggregate>& aggs, const QPoint& p) const
{
    const double cy = projectRowY();
    const double core = kDotRadius + 2.0;
    const double hit = core + 4.0;   // core + arc ring, generous
    for (int a = 0; a < aggs.size(); ++a) {
        const double ax = xForOffset(aggs.at(a).centerOffsetMs);
        const double dx = p.x() - ax;
        const double dy = p.y() - cy;
        if (dx * dx + dy * dy <= hit * hit) {
            return a;
        }
    }
    return -1;
}

void TimelinePanel::showMemberPopup(const Aggregate& agg)
{
    if (popupCloseTimer_ == nullptr) {
        popupCloseTimer_ = new QTimer(this);
        popupCloseTimer_->setSingleShot(true);
        popupCloseTimer_->setInterval(350);
        connect(popupCloseTimer_, &QTimer::timeout, this, [this] {
            if (popup_ != nullptr && !popup_->underMouse()) {
                popup_->hide();
                popupCentreMs_ = std::numeric_limits<qint64>::min();
            }
        });
    }
    popupCloseTimer_->stop();
    if (popup_ != nullptr && popup_->isVisible() && popupCentreMs_ == agg.centerOffsetMs) {
        return;   // already showing this aggregate
    }
    if (popup_ == nullptr) {
        popup_ = new AggregatePopup(this, popupCloseTimer_);
    }
    const QPalette& pal = palette();
    QList<PopupMember> members;
    for (const ClusterMember& m : agg.members) {
        if (m.isScene) {
            const Dot& d = dots_.at(m.index);
            QString title = d.title;
            if (!d.chapterTitle.isEmpty()) { title += QStringLiteral(" — ") + d.chapterTitle; }
            members.append({title + QStringLiteral("\n") + humanStoryTime(d.offsetMs),
                            d.sceneID == activeSceneID_ ? pal.color(QPalette::Highlight) : pal.color(QPalette::Text),
                            d.sceneID == activeSceneID_, d.sceneID});
        } else {
            const HistDot& h = histDots_.at(m.index);
            members.append({h.title + QStringLiteral("\n") + tr("Historical event") + QStringLiteral(" · ")
                                + humanStoryTime(h.offsetMs),
                            QColor(0xC8, 0xA9, 0x7A), false, QString()});
        }
    }
    static_cast<AggregatePopup*>(popup_)->setMembers(members, [this](const QString& sceneID) {
        if (sceneID.isEmpty()) { return; }   // a historical event: read, not navigated to
        popup_->hide();
        popupCentreMs_ = std::numeric_limits<qint64>::min();
        emit sceneClicked(sceneID);
    });
    popupCentreMs_ = agg.centerOffsetMs;
    // Above the aggregate, centred on it (the compositor keeps it on screen).
    const QPoint at = mapToGlobal(QPoint(int(xForOffset(agg.centerOffsetMs)), int(projectRowY())));
    popup_->move(at.x() - popup_->width() / 2, at.y() - popup_->height() - int(kDotRadius) - 10);
    popup_->show();
}

void TimelinePanel::leaveEvent(QEvent* event)
{
    if (popup_ != nullptr && popup_->isVisible()) {
        popupCloseTimer_->start();   // unless the pointer went into the popup (its enterEvent stops it)
    }
    QWidget::leaveEvent(event);
}

void TimelinePanel::setBands(const QList<Band>& bands,
                             const QHash<QString, QString>& sceneBands)
{
    bands_      = bands;
    sceneBands_ = sceneBands;
    update();
}

void TimelinePanel::setActiveScene(const QString& sceneID)
{
    if (activeSceneID_ == sceneID) {
        return;
    }
    activeSceneID_ = sceneID;
    zoomSceneBtn_->setEnabled(!sceneID.isEmpty());
    update();
}

// --- SP-081 band geometry -------------------------------------------------

double TimelinePanel::bandLabelRowHeight() const
{
    // A short row along the top for band labels + the assignment drop target.
    return bands_.isEmpty() ? 0.0 : 22.0;
}

QList<double> TimelinePanel::effectiveProportions() const
{
    if (draggingBorder_ >= 0 && dragProportions_.size() == bands_.size()) {
        return dragProportions_;
    }
    QList<double> props;
    props.reserve(bands_.size());
    for (const Band& b : bands_) {
        props.append(b.proportion);
    }
    return props;
}

double TimelinePanel::bandRegionLeftX() const
{
    // The band region starts at the epoch (offset 0), mapped through zoom/pan.
    return xForOffset(0);
}

double TimelinePanel::bandRegionRightX() const
{
    // …and ends at the last scene's end. So bands wrap the main storyline and expand /
    // contract with zoom, instead of filling the whole strip (which would drag them out
    // into the flashback region left of the epoch).
    return xForOffset(storyEndMs_);
}

double TimelinePanel::bandLeftX(int i) const
{
    const double left  = bandRegionLeftX();
    const double span  = bandRegionRightX() - left;
    const QList<double> props = effectiveProportions();
    double acc = 0.0;
    for (int k = 0; k < i && k < props.size(); ++k) {
        acc += props.at(k);
    }
    return left + acc * span;
}

double TimelinePanel::bandRightX(int i) const
{
    const double left  = bandRegionLeftX();
    const double span  = bandRegionRightX() - left;
    const QList<double> props = effectiveProportions();
    double acc = 0.0;
    for (int k = 0; k <= i && k < props.size(); ++k) {
        acc += props.at(k);
    }
    return left + acc * span;
}

int TimelinePanel::bandIndexAtX(double x) const
{
    if (bands_.isEmpty()) {
        return -1;
    }
    for (int i = 0; i < bands_.size(); ++i) {
        if (x >= bandLeftX(i) && x < bandRightX(i)) {
            return i;
        }
    }
    // Outside the band region (bands now wrap only [0, last-end], so a flashback dot
    // sits LEFT of band 0): snap to the nearer end so a scene before Story Open can still
    // be assigned by dragging its dot straight up onto the label row.
    return x < bandRegionLeftX() ? 0 : bands_.size() - 1;
}

int TimelinePanel::borderIndexNearX(double x) const
{
    // Borders between adjacent bands (i .. i+1) sit at bandRightX(i). Grab within 5px.
    constexpr double kGrab = 5.0;
    for (int i = 0; i < bands_.size() - 1; ++i) {
        if (std::abs(x - bandRightX(i)) <= kGrab) {
            return i;
        }
    }
    return -1;
}

double TimelinePanel::xForOffset(qint64 offsetMs) const
{
    // Story-time → x, through the zoom/pan window (SP-083). `frac` is the offset's
    // position in the FULL [minMs_, maxMs_] window (0..1). The VISIBLE window is a
    // slice of width 1/zoom_ starting at panFraction_, mapped across the usable width:
    //   visibleFrac = (frac - panFraction_) * zoom_.
    // zoom_ = 1, panFraction_ = 0 → the original full-fit mapping.
    const double usable = std::max(1.0, width() - 2.0 * kSideInset);
    const double frac =
        static_cast<double>(offsetMs - minMs_) / static_cast<double>(maxMs_ - minMs_);
    const double visibleFrac = (frac - panFraction_) * zoom_;
    return kSideInset + visibleFrac * usable;
}

qint64 TimelinePanel::offsetForX(double x) const
{
    // Inverse of xForOffset through the zoom/pan window. The offset MAY be negative: a
    // scene can start before the epoch (a flashback before Story Open). frac is NOT
    // clamped to [0,1] so a drag can carry a dot to an offset just off the visible edge.
    const double usable = std::max(1.0, width() - 2.0 * kSideInset);
    const double visibleFrac = (x - kSideInset) / usable;
    const double frac = panFraction_ + visibleFrac / zoom_;
    return minMs_ + static_cast<qint64>(frac * static_cast<double>(maxMs_ - minMs_));
}

void TimelinePanel::clampPan()
{
    // The visible window (width 1/zoom_) must stay within [0,1] of the full window.
    const double maxPan = std::max(0.0, 1.0 - 1.0 / zoom_);
    panFraction_ = std::clamp(panFraction_, 0.0, maxPan);
}

void TimelinePanel::zoomAbout(double factor, double anchorX)
{
    // Zoom by `factor` keeping the story-time under anchorX fixed on screen.
    const double usable = std::max(1.0, width() - 2.0 * kSideInset);
    const double anchorVisibleFrac = (anchorX - kSideInset) / usable;   // 0..1 on screen
    const double anchorFullFrac = panFraction_ + anchorVisibleFrac / zoom_;   // in full window

    const double newZoom = std::clamp(zoom_ * factor, 1.0, maxZoom_);
    if (newZoom == zoom_) {
        return;
    }
    zoom_ = newZoom;
    // Solve panFraction_ so anchorFullFrac still lands at anchorVisibleFrac on screen.
    panFraction_ = anchorFullFrac - anchorVisibleFrac / zoom_;
    clampPan();
    update();
    emit zoomChanged();
    emit viewStateChanged(zoom_, panFraction_);   // persist (T-0338)
}

void TimelinePanel::zoomToActiveScene()
{
    const auto it = std::find_if(dots_.cbegin(), dots_.cend(),
                                 [this](const Dot& d) { return d.sceneID == activeSceneID_; });
    if (activeSceneID_.isEmpty() || it == dots_.cend()) {
        return;
    }
    const qint64 at = it->offsetMs;
    qint64 gap = std::numeric_limits<qint64>::max();
    for (const Dot& d : dots_) {
        if (d.offsetMs != at) { gap = std::min(gap, std::abs(d.offsetMs - at)); }
    }
    for (const HistDot& h : histDots_) {
        if (h.offsetMs != at) { gap = std::min(gap, std::abs(h.offsetMs - at)); }
    }
    const double span = static_cast<double>(maxMs_ - minMs_);
    const double window = gap == std::numeric_limits<qint64>::max() ? span : 12.0 * static_cast<double>(gap);
    zoom_ = std::clamp(span / std::max(1.0, window), 1.0, maxZoom_);
    panFraction_ = static_cast<double>(at - minMs_) / span - 0.5 / zoom_;
    clampPan();
    syncScrollBar();
    update();
    emit zoomChanged();
    emit viewStateChanged(zoom_, panFraction_);   // persist (T-0338)
}

namespace {
qint64 floorDiv(qint64 a, qint64 b)
{
    const qint64 q = a / b;
    return (a % b != 0 && (a < 0) != (b < 0)) ? q - 1 : q;
}
} // namespace

QList<TimelinePanel::Tick> TimelinePanel::scaleTicks(qint64 visibleMinMs, qint64 visibleSpanMs, double usable,
                                                     double minSpacing)
{
    constexpr qint64 m = kMsPerMinute, h = kMsPerHour, d = kMsPerDay, w = 7 * d, mo = 30 * d, y = 365 * d;
    static constexpr qint64 kSteps[] = {m, 5 * m, 15 * m, 30 * m, h, 2 * h, 3 * h, 6 * h, 12 * h, d, 2 * d, w, 2 * w,
                                        mo, 3 * mo, 6 * mo, y, 2 * y, 5 * y, 10 * y, 25 * y, 50 * y, 100 * y,
                                        250 * y, 500 * y, 1000 * y};
    QList<Tick> out;
    if (visibleSpanMs <= 0 || usable <= 0) {
        return out;
    }
    const double msPerPx = static_cast<double>(visibleSpanMs) / usable;
    qint64 step = kSteps[std::size(kSteps) - 1];
    for (qint64 s : kSteps) {
        if (static_cast<double>(s) / msPerPx >= minSpacing) { step = s; break; }
    }
    for (qint64 k = floorDiv(visibleMinMs, step); k * step <= visibleMinMs + visibleSpanMs && out.size() < 200; ++k) {
        if (k * step >= visibleMinMs) { out.append({k * step, scaleLabel(k * step, step)}); }
    }
    return out;
}

QString TimelinePanel::scaleLabel(qint64 ms, qint64 step)
{
    const auto nth = [ms](qint64 unit) { const qint64 k = floorDiv(ms, unit); return k >= 0 ? k + 1 : k; };
    if (step < kMsPerDay) {
        const qint64 intoDay = ms - floorDiv(ms, kMsPerDay) * kMsPerDay;
        return QStringLiteral("Day %1 %2:%3").arg(nth(kMsPerDay))
            .arg(intoDay / kMsPerHour, 2, 10, QLatin1Char('0'))
            .arg(intoDay % kMsPerHour / kMsPerMinute, 2, 10, QLatin1Char('0'));
    }
    if (step < 7 * kMsPerDay)   { return QStringLiteral("Day %1").arg(nth(kMsPerDay)); }
    if (step < 30 * kMsPerDay)  { return QStringLiteral("Week %1").arg(nth(7 * kMsPerDay)); }
    if (step < 365 * kMsPerDay) { return QStringLiteral("Month %1").arg(nth(30 * kMsPerDay)); }
    return QStringLiteral("Year %1").arg(nth(365 * kMsPerDay));
}

void TimelinePanel::setViewState(double zoom, double panFraction)
{
    // Apply persisted state without re-emitting viewStateChanged (that would echo a save).
    zoom_ = std::clamp(zoom, 1.0, maxZoom_);
    panFraction_ = panFraction;
    clampPan();
    syncScrollBar();
    update();
    emit zoomChanged();   // let the +/- control + scrollbar reflect the restored zoom
}

void TimelinePanel::wheelEvent(QWheelEvent* event)
{
    // Ctrl+wheel = zoom about the pointer (the universal X11/Linux zoom idiom). Plain
    // wheel is left for the enclosing scroll area / future pan. angleDelta().y() > 0 =
    // wheel up = zoom in.
    if (event->modifiers() & Qt::ControlModifier) {
        const double steps = event->angleDelta().y() / 120.0;   // one notch = 120
        if (steps != 0.0) {
            const double factor = std::pow(1.2, steps);
            zoomAbout(factor, event->position().x());
        }
        event->accept();
        return;
    }
    QWidget::wheelEvent(event);
}

void TimelinePanel::zoomInStep()
{
    // The +/- buttons zoom about the current pointer, or the strip center if the pointer
    // is outside the panel (user spec).
    const QPoint g = mapFromGlobal(QCursor::pos());
    const double anchor = rect().contains(g) ? g.x() : width() / 2.0;
    zoomAbout(1.25, anchor);
}

void TimelinePanel::zoomOutStep()
{
    const QPoint g = mapFromGlobal(QCursor::pos());
    const double anchor = rect().contains(g) ? g.x() : width() / 2.0;
    zoomAbout(1.0 / 1.25, anchor);
}

int TimelinePanel::dotIndexAt(const QPoint& p) const
{
    const double cy = projectRowY();
    for (int i = 0; i < dots_.size(); ++i) {
        const double cx = xForOffset(dots_.at(i).offsetMs);
        const double dx = p.x() - cx;
        const double dy = p.y() - cy;
        if (dx * dx + dy * dy <= kHitRadius * kHitRadius) {
            return i;
        }
    }
    return -1;
}

int TimelinePanel::histDotIndexAt(const QPoint& p) const
{
    const double cy = projectRowY();
    for (int i = 0; i < histDots_.size(); ++i) {
        const double cx = xForOffset(histDots_.at(i).offsetMs);
        const double dx = p.x() - cx;
        const double dy = p.y() - cy;
        if (dx * dx + dy * dy <= kHitRadius * kHitRadius) {
            return i;
        }
    }
    return -1;
}

QString TimelinePanel::humanStoryTime(qint64 offsetMs) const
{
    // Measured from the EPOCH (offset 0 = Story Open), not from the earliest dot: a
    // flashback reads "2 years before Story Open", and the Story Open scene reads
    // "at Story Open" — regardless of what else is on the strip.
    const qint64 rel = offsetMs;   // signed: negative = before the epoch
    if (rel == 0) {
        return tr("at %1").arg(epochLabel_);
    }
    const bool before = rel < 0;

    // Largest two non-zero units (days, hours, minutes, seconds), like Apple's
    // human-readable duration.
    struct Unit { qint64 ms; const char* one; const char* many; };
    const Unit units[] = {
        {kMsPerDay,    QT_TR_NOOP("day"),    QT_TR_NOOP("days")},
        {kMsPerHour,   QT_TR_NOOP("hour"),   QT_TR_NOOP("hours")},
        {kMsPerMinute, QT_TR_NOOP("minute"), QT_TR_NOOP("minutes")},
        {kMsPerSecond, QT_TR_NOOP("second"), QT_TR_NOOP("seconds")},
    };

    QStringList parts;
    qint64 remaining = before ? -rel : rel;
    for (const Unit& u : units) {
        if (parts.size() >= 2) {
            break;
        }
        const qint64 n = remaining / u.ms;
        if (n > 0) {
            parts << tr("%1 %2").arg(n).arg(n == 1 ? tr(u.one) : tr(u.many));
            remaining -= n * u.ms;
        }
    }
    if (parts.isEmpty()) {
        return tr("at %1").arg(epochLabel_);
    }
    return before
        ? tr("%1 before %2").arg(parts.join(QStringLiteral(", ")), epochLabel_)
        : tr("%1 after %2").arg(parts.join(QStringLiteral(", ")), epochLabel_);
}

void TimelinePanel::paintEvent(QPaintEvent* /*event*/)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const QPalette& pal = palette();

    // Empty-state: no scenes AND no historical events → centred hint, no baseline.
    // (A project with only historical events still draws the baseline + those dots.)
    if (dots_.isEmpty() && histDots_.isEmpty()) {
        painter.setPen(pal.color(QPalette::Disabled, QPalette::Text));
        painter.drawText(rect(), Qt::AlignCenter,
                         tr("No scenes yet — the timeline is empty."));
        return;
    }

    const double cy = projectRowY();

    // --- Story-structure bands (behind everything, SP-081) ----------------
    // Translucent colored proportional slices + a label near the top; a subtle
    // separator at each border. Painted first so dots + baseline sit on top.
    if (!bands_.isEmpty()) {
        const double top    = kScaleHeight;   // the scale row sits above the bands (T-0641)
        const double bottom = height() - 1.0;
        for (int i = 0; i < bands_.size(); ++i) {
            const double left  = bandLeftX(i);
            const double right = bandRightX(i);
            QColor c(bands_.at(i).color);
            if (!c.isValid()) { c = pal.color(QPalette::Mid); }
            c.setAlpha(48);   // translucent so the dots read clearly over it
            painter.fillRect(QRectF(left, top, right - left, bottom - top), c);

            // Band label near the top-left of its slice, elided to the slice width.
            painter.setPen(pal.color(QPalette::Text));
            const QRectF labelRect(left + 4.0, top, right - left - 8.0,
                                   bandLabelRowHeight());
            const QString elided = painter.fontMetrics().elidedText(
                bands_.at(i).label, Qt::ElideRight,
                static_cast<int>(labelRect.width()));
            painter.drawText(labelRect, Qt::AlignVCenter | Qt::AlignLeft, elided);

            // Border separator (skip the outer right edge).
            if (i < bands_.size() - 1) {
                QColor border = pal.color(QPalette::Mid);
                if (draggingBorder_ == i) { border = pal.color(QPalette::Highlight); }
                painter.setPen(QPen(border, draggingBorder_ == i ? 2.0 : 1.0));
                painter.drawLine(QPointF(right, top), QPointF(right, bottom));
            }
        }

        // Assignment cue (T-0332 / I-0089): during a drag-up-to-band, outline the target
        // band and draw a leader line from the dragged dot to it, so the writer can see
        // they're in assignment mode and which act they'll drop into.
        if (dragMode_ == DragMode::DotToBand && dragBandTarget_ >= 0
            && dragBandTarget_ < bands_.size() && pressedDot_ >= 0) {
            const double bl = bandLeftX(dragBandTarget_);
            const double br = bandRightX(dragBandTarget_);
            const QColor hi = pal.color(QPalette::Highlight);
            painter.setPen(QPen(hi, 2.0));
            painter.setBrush(Qt::NoBrush);
            painter.drawRect(QRectF(bl, top, br - bl, bottom - top));
            // Leader from the dragged dot's baseline position up to the band label row.
            const double dotX = xForOffset(dots_.at(pressedDot_).offsetMs);
            painter.setPen(QPen(hi, 1.5, Qt::DashLine));
            painter.drawLine(QPointF(dotX, cy),
                             QPointF(dragPos_.x(), kScaleHeight + bandLabelRowHeight() + 2.0));
        }
    }

    // --- T-0641 time scale along the top, in the dots' x mapping ----------
    {
        const double usable = std::max(1.0, width() - 2.0 * kSideInset);
        const qint64 vMin = offsetForX(kSideInset);
        const qint64 vSpan = std::max<qint64>(1, offsetForX(width() - kSideInset) - vMin);
        QFont small = painter.font();
        small.setPointSizeF(std::max(6.0, small.pointSizeF() - 2.0));
        painter.save();
        painter.setFont(small);
        painter.setPen(pal.color(QPalette::Disabled, QPalette::Text));
        for (const Tick& t : scaleTicks(vMin, vSpan, usable)) {
            const double x = xForOffset(t.ms);
            painter.drawLine(QPointF(x, kScaleHeight - 5.0), QPointF(x, kScaleHeight));
            painter.drawText(QPointF(x + 3.0, kScaleHeight - 5.0), t.label);
        }
        painter.restore();
    }

    // Baseline (a faint horizontal rule, theme-aware).
    painter.setPen(QPen(pal.color(QPalette::Mid), 1.0));
    painter.drawLine(QPointF(kSideInset, cy),
                     QPointF(width() - kSideInset, cy));

    // --- SP-084 clustering (T-0346/0347): collapse co-located members ------
    // Every aggregate member is drawn only as part of its aggregate (and listed in its window, [I-0286]), NEVER by the
    // per-dot baseline loops — so ALL members go in the skip-sets.
    const QList<Aggregate> aggregates = computeClusters();
    QSet<int> skipScene;
    QSet<int> skipHist;
    for (const Aggregate& agg : aggregates) {
        for (const ClusterMember& m : agg.members) {
            if (m.isScene) { skipScene.insert(m.index); }
            else           { skipHist.insert(m.index); }
        }
    }

    // Dots. The active scene's dot is drawn filled with the highlight colour and a
    // ring; the rest use the text colour. An ASSIGNED dot (SP-081) shows a ring in its
    // band's color. While dragging, the dragged dot follows the live pointer x (dragX_)
    // for a horizontal drag, or the pointer for a drag-to-band.
    const QColor dotColor    = pal.color(QPalette::Text);
    const QColor activeColor = pal.color(QPalette::Highlight);
    for (int i = 0; i < dots_.size(); ++i) {
        if (skipScene.contains(i)) { continue; }   // collapsed into an aggregate (T-0347)
        const Dot& d = dots_.at(i);
        const bool isHDrag = (dragMode_ == DragMode::DotHorizontal && i == pressedDot_);
        const double cx = isHDrag ? dragX_ : xForOffset(d.offsetMs);
        const bool active = (d.sceneID == activeSceneID_);
        painter.setPen(Qt::NoPen);
        painter.setBrush((active || isHDrag) ? activeColor : dotColor);
        painter.drawEllipse(QPointF(cx, cy), kDotRadius, kDotRadius);
        if (active || isHDrag) {
            painter.setPen(QPen(activeColor, 1.5));
            painter.setBrush(Qt::NoBrush);
            painter.drawEllipse(QPointF(cx, cy), kDotRadius + 3.0, kDotRadius + 3.0);
        }
        // Band-assignment ring (SP-081) in the assigned band's color.
        const QString bandID = sceneBands_.value(d.sceneID);
        if (!bandID.isEmpty()) {
            QColor ringColor = pal.color(QPalette::Text);
            for (const Band& b : bands_) {
                if (b.bandID == bandID) { ringColor = QColor(b.color); break; }
            }
            painter.setPen(QPen(ringColor, 2.0));
            painter.setBrush(Qt::NoBrush);
            painter.drawEllipse(QPointF(cx, cy), kDotRadius + 5.0, kDotRadius + 5.0);
        }
    }

    // Historical-event dots (SP-082, T-0341): muted warm tone (#C8A97A, spec §7.2),
    // on the same baseline, visually distinct from scene (accent) + imported (grey)
    // dots. Draggable in story time; the dragged one follows the live pointer x.
    const QColor histColor(0xC8, 0xA9, 0x7A);
    for (int i = 0; i < histDots_.size(); ++i) {
        if (skipHist.contains(i)) { continue; }   // collapsed into an aggregate (T-0347)
        const HistDot& h = histDots_.at(i);
        const bool isDrag = (dragMode_ == DragMode::HistHorizontal && i == pressedHist_);
        const double cx = isDrag ? dragX_ : xForOffset(h.offsetMs);
        painter.setPen(Qt::NoPen);
        painter.setBrush(histColor);
        painter.drawEllipse(QPointF(cx, cy), kDotRadius, kDotRadius);
        if (isDrag) {
            painter.setPen(QPen(histColor, 1.5));
            painter.setBrush(Qt::NoBrush);
            painter.drawEllipse(QPointF(cx, cy), kDotRadius + 3.0, kDotRadius + 3.0);
        }
    }

    // --- SP-084 aggregate dots (T-0347); their members' window [I-0286] ---
    // Each aggregate collapses ≥2 co-located members into one compact mark: a slightly
    // larger core (FR-031) with the member count centred, and a segmented arc ring —
    // one 360°/N wedge per member in story order, tinted by member type (scene =
    // accent-ish text tone, historical = warm), the active scene's wedge lit in the
    // selection colour (FR-031a). The arc is display-only. Hovering one opens its members in a window of their own
    // ([I-0286], `showMemberPopup`).
    for (const Aggregate& agg : aggregates) {
        paintAggregate(painter, agg, xForOffset(agg.centerOffsetMs), cy);
    }

    // --- Imported-timeline rows (SP-082, T-0342) --------------------------
    // Each VISIBLE imported timeline is a grey row below the project row: a faint
    // baseline, the source name at the left, and read-only grey dots. Only events whose
    // computed project story-time falls within the window are drawn (window-clipped,
    // §6.7/FR-061) — the rest are silently omitted. Each source uses its own grey shade.
    {
        const QList<int> vis = visibleImportedRowIndices();
        for (int slot = 0; slot < vis.size(); ++slot) {
            const ImportedRow& row = importedRows_.at(vis.at(slot));
            const double ry = importedRowY(slot);

            // Row baseline (fainter than the project baseline).
            painter.setPen(QPen(pal.color(QPalette::Mid), 1.0, Qt::DotLine));
            painter.drawLine(QPointF(kSideInset, ry), QPointF(width() - kSideInset, ry));

            // Source-name label at the left, elided so it never overruns the first dot.
            painter.setPen(pal.color(QPalette::Disabled, QPalette::Text));
            const QString label = painter.fontMetrics().elidedText(
                row.sourceName, Qt::ElideRight, 120);
            painter.drawText(QPointF(kSideInset, ry - kDotRadius - 3.0), label);

            // Grey dots, window-clipped.
            QColor grey(row.greyShade);
            if (!grey.isValid()) { grey = QColor(0x8A, 0x8A, 0x8A); }
            painter.setPen(Qt::NoPen);
            painter.setBrush(grey);
            for (const ImportedEvent& ev : row.events) {
                if (ev.projectOffsetMs < minMs_ || ev.projectOffsetMs > maxMs_) {
                    continue;   // outside the current window → clipped
                }
                painter.drawEllipse(QPointF(xForOffset(ev.projectOffsetMs), ry),
                                    kDotRadius - 1.0, kDotRadius - 1.0);
            }
        }
    }

    // Epoch marker: the origin (offset 0 = Story Open) is anchored to its REAL story-time
    // position through the zoom/pan window, so it tracks scroll/zoom and sits where the
    // epoch actually is — which is no longer the left edge once scenes exist before it
    // (flashbacks at negative offsets). A short vertical tick marks the origin; the label
    // sits just right of it. When the origin scrolls off-screen, pin the label to the
    // nearer edge with a ‹/› hint so the writer still knows which way Story Open lies.
    const double originX = xForOffset(0);
    const double leftEdge  = kSideInset;
    const double rightEdge = width() - kSideInset;
    painter.setPen(pal.color(QPalette::Disabled, QPalette::Text));
    if (originX >= leftEdge && originX <= rightEdge) {
        // Origin tick across the strip's dot band.
        painter.setPen(QPen(pal.color(QPalette::Mid), 1.0, Qt::DashLine));
        painter.drawLine(QPointF(originX, cy - kDotRadius - 6.0),
                         QPointF(originX, cy + kDotRadius + 6.0));
        painter.setPen(pal.color(QPalette::Disabled, QPalette::Text));
        painter.drawText(QPointF(originX + 4.0, cy + kDotRadius + 16.0), epochLabel_);
    } else if (originX < leftEdge) {
        // Origin is off the left → Story Open lies to the left.
        painter.drawText(QPointF(leftEdge, cy + kDotRadius + 16.0),
                         tr("‹ %1").arg(epochLabel_));
    } else {
        // Origin is off the right → Story Open lies to the right.
        const QString txt = tr("%1 ›").arg(epochLabel_);
        const double w = painter.fontMetrics().horizontalAdvance(txt);
        painter.drawText(QPointF(rightEdge - w, cy + kDotRadius + 16.0), txt);
    }
}

void TimelinePanel::mousePressEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton) {
        pressPos_    = event->position();
        pressedDot_  = -1;
        pressedHist_ = -1;
        dragMode_    = DragMode::None;
        draggingBorder_ = -1;

        // Priority: a band border (T-0331) wins over a dot, since borders sit in the
        // band gutters where a stray dot could also be. Then a dot (mode decided by
        // the first drag direction). Background press → nothing (reserved for pan).
        const int border = borderIndexNearX(pressPos_.x());
        if (border >= 0) {
            draggingBorder_  = border;
            dragMode_        = DragMode::Border;
            dragProportions_ = effectiveProportions();
            event->accept();
            return;
        }

        pressedDot_ = dotIndexAt(event->pos());
        if (pressedDot_ >= 0) {
            dragX_ = xForOffset(dots_.at(pressedDot_).offsetMs);
            event->accept();
            return;
        }
        // Historical-event dot (T-0341): press it → a horizontal story-time drag on
        // release (no band assignment, no navigate). Same dragX_ live-preview path.
        pressedHist_ = histDotIndexAt(event->pos());
        if (pressedHist_ >= 0) {
            dragX_ = xForOffset(histDots_.at(pressedHist_).offsetMs);
            event->accept();
            return;
        }
        // Empty area (no dot, no border): pan when zoomed in (SP-083, T-0335). At
        // zoom 1 there's nothing to pan, so leave it to the base class.
        if (zoom_ > 1.0) {
            dragMode_ = DragMode::Pan;
            panStartFraction_ = panFraction_;
            setCursor(Qt::ClosedHandCursor);
            event->accept();
            return;
        }
    }
    QWidget::mousePressEvent(event);
}

void TimelinePanel::mouseMoveEvent(QMouseEvent* event)
{
    if (!(event->buttons() & Qt::LeftButton)) {
        // ✅ [I-0286] With no button held, hovering an aggregate opens its members' window; moving off it starts the close.
        const QList<Aggregate> aggs = computeClusters();
        const int a = aggregateAtPoint(aggs, event->pos());
        if (a >= 0) {
            showMemberPopup(aggs.at(a));
        } else if (popup_ != nullptr && popup_->isVisible()) {
            popupCloseTimer_->start();
        }
        QWidget::mouseMoveEvent(event);
        return;
    }
    const QPointF p = event->position();

    // --- Pan drag (SP-083, T-0335) ----------------------------------------
    if (dragMode_ == DragMode::Pan) {
        const double usable = std::max(1.0, width() - 2.0 * kSideInset);
        // Dragging right moves the content right → the visible window moves left (pan
        // decreases). Convert the pixel delta to a full-window-fraction delta (÷ zoom_).
        const double deltaFrac = (p.x() - pressPos_.x()) / usable / zoom_;
        panFraction_ = panStartFraction_ - deltaFrac;
        clampPan();
        update();
        event->accept();
        return;
    }

    // --- Border re-proportion drag (T-0331) -------------------------------
    if (dragMode_ == DragMode::Border && draggingBorder_ >= 0
        && draggingBorder_ + 1 < bands_.size()) {
        // Proportions are fractions of the BAND REGION ([0, last-scene-end] on screen),
        // not the whole strip — so re-proportioning stays correct now that bands wrap
        // only the main storyline and move with zoom/pan.
        const double regionLeft = bandRegionLeftX();
        const double regionSpan = std::max(1.0, bandRegionRightX() - regionLeft);
        const int i = draggingBorder_;
        // Move proportion between band i and i+1: band i's new width runs from its left
        // edge to the pointer. Keep each above a 0.05 floor; their pair-sum is constant
        // so no other band shifts.
        const double pairSum = dragProportions_.at(i) + dragProportions_.at(i + 1);
        const double bandStartFrac = (bandLeftX(i) - regionLeft) / regionSpan;
        const double leftProp = std::clamp((p.x() - regionLeft) / regionSpan - bandStartFrac,
                                           0.05, pairSum - 0.05);
        dragProportions_[i]     = leftProp;
        dragProportions_[i + 1] = pairSum - leftProp;
        update();
        event->accept();
        return;
    }

    // --- Dot drag: classify by DOMINANT DIRECTION, re-evaluated while still
    // ambiguous (I-0089) -------------------------------------------------------
    // The old code decided the mode on the FIRST 4px move and latched it. But the dots sit
    // at the strip's vertical centre (~60px) while the band label row is the top ~22px, so
    // on that first micro-move the pointer is nowhere near the row → it always latched to
    // DotHorizontal and the drag-up assignment could NEVER trigger. Instead: an UPWARD
    // drag (dy dominant, moving up) with a structure present → DotToBand; a sideways drag →
    // DotHorizontal. Keep re-evaluating until one axis clearly wins, so a drag that starts
    // slightly sideways but then heads up still becomes an assignment.
    if (pressedDot_ >= 0) {
        const double dx = p.x() - pressPos_.x();
        const double dy = p.y() - pressPos_.y();
        const bool pastThreshold =
            std::abs(dx) > kDragThreshold || std::abs(dy) > kDragThreshold;
        // (Re)classify while the mode isn't locked to a horizontal story-time drag. Once
        // DotHorizontal is chosen we keep it (the picker preview is live); DotToBand may be
        // revised back to horizontal only if the drag turns clearly sideways.
        if (pastThreshold && dragMode_ != DragMode::DotHorizontal) {
            const bool upward = dy < 0 && std::abs(dy) > std::abs(dx);
            if (!bands_.isEmpty() && upward) {
                dragMode_ = DragMode::DotToBand;
            } else if (std::abs(dx) >= std::abs(dy)) {
                dragMode_ = DragMode::DotHorizontal;
            }
            // else: still ambiguous (small, diagonal) — leave as-is until it resolves.
        }
        if (dragMode_ == DragMode::DotHorizontal) {
            dragX_ = std::clamp(p.x(), kSideInset, width() - kSideInset);
            update();
            event->accept();
            return;
        }
        if (dragMode_ == DragMode::DotToBand) {
            // Track the pointer + the band it currently targets so paint can show a cue
            // (a highlighted band + a leader line from the dot), making "assignment mode"
            // legible — the drop resolves on release via bandIndexAtX(release x).
            dragPos_         = p;
            dragBandTarget_  = bandIndexAtX(p.x());
            update();
            event->accept();
            return;
        }
    }

    // --- Historical-event dot drag (T-0341): horizontal only ---------------
    if (pressedHist_ >= 0) {
        const double dx = p.x() - pressPos_.x();
        const double dy = p.y() - pressPos_.y();
        if (std::abs(dx) > kDragThreshold || std::abs(dy) > kDragThreshold) {
            dragMode_ = DragMode::HistHorizontal;
        }
        if (dragMode_ == DragMode::HistHorizontal) {
            dragX_ = std::clamp(p.x(), kSideInset, width() - kSideInset);
            update();
            event->accept();
            return;
        }
    }
    QWidget::mouseMoveEvent(event);
}

void TimelinePanel::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton) {
        QWidget::mouseReleaseEvent(event);
        return;
    }

    if (dragMode_ == DragMode::Pan) {
        dragMode_ = DragMode::None;
        unsetCursor();
        emit viewStateChanged(zoom_, panFraction_);   // persist the panned position (T-0338)
        event->accept();
        return;
    }

    if (dragMode_ == DragMode::Border && draggingBorder_ >= 0) {
        emit bandProportionsChanged(dragProportions_);   // shell persists via update_band_layout
        draggingBorder_ = -1;
        dragMode_ = DragMode::None;
        update();
        event->accept();
        return;
    }

    if (pressedDot_ >= 0) {
        const QString sceneID = dots_.at(pressedDot_).sceneID;
        if (dragMode_ == DragMode::DotHorizontal) {
            emit dotDragged(sceneID, offsetForX(dragX_));   // → Time Delta Picker (SP-080)
        } else if (dragMode_ == DragMode::DotToBand) {
            const int bi = bandIndexAtX(event->position().x());
            if (bi >= 0) {
                emit sceneAssignedToBand(sceneID, bands_.at(bi).bandID);
            }
        } else {
            emit sceneClicked(sceneID);   // no drag — navigate (SP-079)
        }
        pressedDot_ = -1;
        dragMode_ = DragMode::None;
        dragBandTarget_ = -1;
        update();
        event->accept();
        return;
    }

    // Historical-event dot release (T-0341): a horizontal drag re-times it; a plain
    // press does nothing (historical events have no manuscript to navigate to — edit is
    // via the context menu, §7.7).
    if (pressedHist_ >= 0) {
        if (dragMode_ == DragMode::HistHorizontal) {
            emit historicalEventDragged(histDots_.at(pressedHist_).eventID,
                                        offsetForX(dragX_));
        }
        pressedHist_ = -1;
        dragMode_ = DragMode::None;
        update();
        event->accept();
        return;
    }
    QWidget::mouseReleaseEvent(event);
}

void TimelinePanel::contextMenuEvent(QContextMenuEvent* event)
{
    const int i = dotIndexAt(event->pos());
    if (i >= 0) {
        // --- Scene-dot menu (SP-080/SP-081) ---
        const QString sceneID = dots_.at(i).sceneID;
        QMenu menu(this);
        QAction* setDelta = menu.addAction(tr("Set Time Delta…"));   // SP-080

        // SP-081: band assignment entries when a structure is present. The shell owns
        // the band submenu (it knows the current bands), so we just signal intent.
        QAction* assign = nullptr;
        QAction* unassign = nullptr;
        if (!bands_.isEmpty()) {
            menu.addSeparator();
            assign = menu.addAction(tr("Assign to Act…"));
            if (!sceneBands_.value(sceneID).isEmpty()) {
                unassign = menu.addAction(tr("Unassign"));
            }
        }

        QAction* chosen = menu.exec(event->globalPos());
        if (chosen == setDelta) {
            emit setTimeDeltaRequested(sceneID);
        } else if (chosen != nullptr && chosen == assign) {
            emit assignBandRequested(sceneID);
        } else if (chosen != nullptr && chosen == unassign) {
            emit unassignBandRequested(sceneID);
        }
        event->accept();
        return;
    }

    const int hi = histDotIndexAt(event->pos());
    if (hi >= 0) {
        // --- Historical-event menu (SP-082, §7.7) ---
        const QString eventID = histDots_.at(hi).eventID;
        QMenu menu(this);
        QAction* edit = menu.addAction(tr("Edit Historical Event…"));
        menu.addSeparator();
        QAction* del = menu.addAction(tr("Delete Historical Event"));
        QAction* chosen = menu.exec(event->globalPos());
        if (chosen == edit) {
            emit editHistoricalEventRequested(eventID);
        } else if (chosen == del) {
            emit deleteHistoricalEventRequested(eventID);
        }
        event->accept();
        return;
    }

    const int ri = importedRowAt(event->pos());
    if (ri >= 0) {
        // --- Imported-row menu (SP-082, §7.8) ---
        const ImportedRow& row = importedRows_.at(ri);
        QMenu menu(this);
        QAction* editOffset = menu.addAction(tr("Edit Epoch Offset…"));
        QAction* hide = menu.addAction(tr("Hide This Timeline"));
        menu.addSeparator();
        QAction* remove = menu.addAction(tr("Remove Imported Timeline"));
        QAction* chosen = menu.exec(event->globalPos());
        if (chosen == editOffset) {
            emit editImportedOffsetRequested(row.timelineID);
        } else if (chosen == hide) {
            emit setImportedTimelineVisibleRequested(row.timelineID, false);
        } else if (chosen == remove) {
            emit removeImportedTimelineRequested(row.timelineID);
        }
        event->accept();
        return;
    }

    // --- Empty-area menu (SP-082, §7.9) ---
    // "New Historical Event Here" seeds the new event at the story-time under the click;
    // Import/Export are the file-dialog flows (T-0342/T-0343). A hidden imported row can
    // no longer be right-clicked (it isn't drawn), so a "Show Hidden Timelines" submenu
    // here is the un-hide path (FR-065's "via the panel menu"). The shell owns all flows.
    QMenu menu(this);
    QAction* newHist = menu.addAction(tr("New Historical Event Here"));
    menu.addSeparator();
    QAction* import = menu.addAction(tr("Import Timeline…"));
    QAction* exportT = menu.addAction(tr("Export Timeline…"));

    QHash<QAction*, QString> showActions;   // action → hidden timelineID
    QList<int> hidden;
    for (int i = 0; i < importedRows_.size(); ++i) {
        if (!importedRows_.at(i).visible) { hidden.append(i); }
    }
    if (!hidden.isEmpty()) {
        menu.addSeparator();
        QMenu* showMenu = menu.addMenu(tr("Show Hidden Timelines"));
        for (int i : hidden) {
            const ImportedRow& row = importedRows_.at(i);
            QAction* a = showMenu->addAction(
                row.sourceName.isEmpty() ? tr("(untitled timeline)") : row.sourceName);
            showActions.insert(a, row.timelineID);
        }
    }

    QAction* chosen = menu.exec(event->globalPos());
    if (chosen == newHist) {
        emit newHistoricalEventRequested(offsetForX(event->pos().x()));
    } else if (chosen == import) {
        emit importTimelineRequested();
    } else if (chosen == exportT) {
        emit exportTimelineRequested();
    } else if (chosen != nullptr && showActions.contains(chosen)) {
        emit setImportedTimelineVisibleRequested(showActions.value(chosen), true);
    }
    event->accept();
}

bool TimelinePanel::event(QEvent* event)
{
    if (event->type() == QEvent::ToolTip) {
        auto* help = static_cast<QHelpEvent*>(event);

        // ✅ [I-0286] Over an aggregate its members' window is open: no tooltip on top of it.
        if (aggregateAtPoint(computeClusters(), help->pos()) >= 0) {
            QToolTip::hideText();
            return true;
        }

        const int i = dotIndexAt(help->pos());
        const int hi = (i < 0) ? histDotIndexAt(help->pos()) : -1;
        if (i >= 0) {
            const Dot& d = dots_.at(i);
            QString text = d.title;
            if (!d.chapterTitle.isEmpty()) {
                text += QStringLiteral("\n") + d.chapterTitle;
            }
            text += QStringLiteral("\n") + humanStoryTime(d.offsetMs);
            QToolTip::showText(help->globalPos(), text, this);
        } else if (hi >= 0) {
            const HistDot& h = histDots_.at(hi);
            QString text = h.title;
            text += QStringLiteral("\n") + tr("Historical event");
            text += QStringLiteral("\n") + humanStoryTime(h.offsetMs);
            QToolTip::showText(help->globalPos(), text, this);
        } else if (importedEventTooltipAt(help->pos(), help->globalPos())) {
            // handled inside the helper (imported dot: title + source + story-time)
        } else {
            QToolTip::hideText();
            event->ignore();
        }
        return true;
    }
    return QWidget::event(event);
}
