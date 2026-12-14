#pragma once

#include <QColor>
#include <QList>
#include <QSet>
#include <QSizeF>
#include <QString>
#include <QVariantMap>

#include <cstdint>
#include <functional>
#include <optional>

class QPainter;

// EP-068 S4 (SP-282, T-0855): Yggdrasil drawn on Linux — the Mac's TreeRenderer and its Palette (HallTree.swift) in QPainter,
// their constants and names alike (SP-282 Q2). The core makes the tree (scrivi_hall_tree) and the season (scrivi_hall_season);
// this draws them. S5 (SP-283, T-0858/T-0859): the Mac's `Breeze` and `TreeMotion` — the breeze, the fall, the awakening —
// their constants and names alike (SP-283 Q1). The motion rule: "HOW THE TREE MOVES", ScriviCore/src/hall/HallTree.hpp.
namespace HallTree {

struct Limb {
    int parent = -1;
    double at = 0, angle = 0, length = 0, width = 0, tip = 0, curve = 0;
    bool root = false;
    QList<double> bark;
    int level = 0;
    double phase = 0, flex = 0;   // the breeze's (SP-266 Q2)
};

// Each leaf and what it may carry, as parallel arrays.
struct Sites {
    QList<double> limb, at, angle, size, shade, hue, emerge, turn, drop, blossom;
};

struct Tree {
    QString penNameID, detail;
    double minX = 0, minY = 0, maxX = 0, maxY = 0;
    QList<Limb> limbs;
    Sites sites;
    [[nodiscard]] bool isEmpty() const { return limbs.isEmpty(); }
};

struct Season {
    double position = 0, bud = 0, leafOut = 0, blossom = 0, turn = 0, fall = 0;
};

// SP-266 Q3: the breeze, on elapsed time — never the date. Time is cut into slots, and each slot's own hash says whether a gust
// comes in it, when, for how long, how strongly and which way: nothing is stored and nothing runs while the Hall is hidden.
// The Mac's `Breeze`, number for number: the same moment brings the same gust on both (SP-283 AC1).
struct Breeze {
    double activity = 0;   // Ambient Activity: Still 0, Calm 1, Lively 2.5. Rest and Reduce Motion pass 0.
    bool bare = false;     // winter: most slots pass in stillness, and a gust is a brief shiver of the bare twigs
    bool often = false;    // SCRIVI_HALL_BREEZE=often (SP-266 Q12): a gust in every eight seconds, for judging. Never a setting.

    struct Gust {
        double start = 0, duration = 0, strength = 0, direction = 0;
        bool shiver = false;
        [[nodiscard]] double end() const { return start + duration; }
    };

    [[nodiscard]] double slot() const { return often ? 8 : activity > 1 ? 30 : 80; }
    [[nodiscard]] std::optional<Gust> gust(std::int64_t n) const;    // slot n's gust, if any
    [[nodiscard]] std::optional<Gust> gustAt(double t) const;        // the gust blowing at t
    [[nodiscard]] std::optional<Gust> next(double t) const;          // blowing at t or the next to come, within a dozen slots

    static constexpr double crossing = 0.8;   // the far side of the crown answers this much later (s)
    [[nodiscard]] static double envelope(double x);   // 0…1 through a gust: rises over its first third, dies away, no rebound
    [[nodiscard]] static std::uint64_t hash(std::uint64_t x);   // SplitMix64's mix
    [[nodiscard]] static double unit(std::uint64_t x);
};

// A tree in motion (SP-266): the breeze over it, its awakening, and what has let go of it this showing. Never stored — a new
// showing starts at rest with every leaf the season holds. Times are seconds since 2001-01-01 (the Mac's reference date).
class Motion
{
public:
    explicit Motion(const Tree& tree);

    Breeze breeze;
    std::optional<Season> today, tomorrow;   // a leaf out today and gone tomorrow is LOOSE (Q4)
    std::optional<double> awakenedAt;        // Q6: when the awakening began
    static constexpr double awakeningDuration = 2.4;

    struct Flight {
        int site = 0;
        bool petal = false;
        double x = 0, y = 0, turn = 0, size = 0;
        QColor colour;
        double start = 0, drift = 0, duration = 0;
    };
    struct Placed { double x, y, turn, opacity; };

    [[nodiscard]] const Tree& tree() const { return tree_; }
    [[nodiscard]] const QSet<int>& fallen() const { return fallen_; }
    [[nodiscard]] const QSet<int>& shed() const { return shed_; }
    [[nodiscard]] const QList<Flight>& flights() const { return flights_; }
    [[nodiscard]] double rank(int i) const { return rank_[i]; }

    [[nodiscard]] std::optional<double> awakening(double t) const;   // 0… through it, nil when none is playing
    [[nodiscard]] static double glow(double rank, double a);
    [[nodiscard]] double reach(int i, double t, const Breeze::Gust& g) const;
    [[nodiscard]] double sway(int i, double t, const std::optional<Breeze::Gust>& gust, std::optional<double> awake) const;
    [[nodiscard]] double flutter(int i, int limb, double t, const std::optional<Breeze::Gust>& gust, double glow) const;
    [[nodiscard]] bool lets(int leaf, int limb, double t, const std::optional<Breeze::Gust>& gust, std::optional<double> awake) const;
    [[nodiscard]] bool sheds(int i, int limb, double t, const std::optional<Breeze::Gust>& gust) const;
    bool loosens(int petal, double glow);
    void detach(int i, bool petal, double x, double y, double turn, double size, const QColor& colour, double t,
                const std::optional<Breeze::Gust>& gust, bool keep = false);
    [[nodiscard]] std::optional<Placed> position(const Flight& fl, double t) const;
    double busyUntil(double t);   // the end of what moves now — the gust, the awakening, the last falling leaf — or t

    // Q5: a frame's draw time. Ten in a row averaging over 28 ms is pressure: `onPressure` is called, once.
    void record(double seconds);
    std::function<void()> onPressure;
    double lastMeanMs = 0;   // the last ten frames' mean (SP-283 Q4's measurement)

private:
    [[nodiscard]] double unitOf(int i, double salt) const;
    Tree tree_;
    QList<double> across_, rank_;
    QSet<int> fallen_, shed_, loosened_;
    QList<Flight> flights_;
    QList<double> costs_;
};

[[nodiscard]] Tree treeFrom(const QVariantMap& json);
[[nodiscard]] Season seasonFrom(const QVariantMap& json);

// Settings ▸ Hall ▸ Tree Prominence: subtle 0.55 · normal 0.8 · bold 0.95.
[[nodiscard]] double prominenceOpacity(const QString& prominence);

// The whole tree, roots to crown, aspect-fit into `size` with a 5 % margin, drawn as ONE layer and composited once at
// `opacity` (so wood never darkens where a branch meets its parent — SP-265 round 4).
// `motion` (SP-266): the breeze, the fall and the awakening at `time`; without a time the tree is at rest, less whatever has let
// go of it.
void draw(QPainter& g, const Tree& tree, const Season& season, double opacity, bool dark, const QSizeF& size,
          Motion* motion = nullptr, std::optional<double> time = std::nullopt);

}   // namespace HallTree
