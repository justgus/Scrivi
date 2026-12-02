#pragma once

#include <QColor>
#include <QSizeF>
#include <QString>
#include <QVariantMap>

#include <optional>

class QPainter;

// EP-066 S5a (SP-258, T-0758): the Keep's Ground — the Mac's GroundRenderer, GroundStyle and GroundClock (KeepGround.swift) in
// QPainter, their constants named alike. The core makes the base (scrivi_keep_ground); this draws it at a time. Nothing per
// frame is kept: the motion is a function of the time.
namespace KeepGround {

// Settings ▸ Keep ▸ Ground (SP-258 Q7): Prominence's opacity, Activity's scale.
[[nodiscard]] double prominenceOpacity(const QString& prominence);   // faint 0.22 · normal 0.34 · strong 0.48
[[nodiscard]] double activityScale(const QString& activity);         // still 0 · calm 1 · lively 2.5

struct Style {
    double opacity = 0.34;   // Prominence
    bool dark = false;
    double activity = 1.0;   // 0 stills it
};

// Parchment: a soft sepia; dark: a muted pale green (VIS-01). The empty Keep a step stronger (SP-252 Q6).
[[nodiscard]] QColor ink(const Style& style, bool empty);

// SP-252 Q5: real time, except that every 240 s it RESTS for the last 30 — counted from 2001-01-01 UTC (the Mac's reference
// date), so both platforms show the same phase at the same moment.
inline constexpr double kCycle = 240.0, kRest = 30.0;
[[nodiscard]] double clock(double secondsSinceReference);
[[nodiscard]] double clockNow();
// Whether the clock is in its rest now (nothing moves).
[[nodiscard]] bool resting(double secondsSinceReference);
[[nodiscard]] double secondsSinceReference();

// `ground` as scrivi_keep_ground returns it, at time `t`, filling `size`. `awakening` 0…1 (T-0759): each shape traced as far as
// it has got, the centre first.
void draw(QPainter& g, const QVariantMap& ground, double t, const Style& style, const QSizeF& size,
          std::optional<double> awakening = std::nullopt);

// SP-258 Q4: the old Ground turning into the new, `progress` 0…1 — a shape that persists (the same kind at the same index)
// glides to its new place and size; the others fade, the new growing as it comes.
void drawChange(QPainter& g, const QVariantMap& from, const QVariantMap& to, double progress, double t, const Style& style,
                const QSizeF& size);

}   // namespace KeepGround
