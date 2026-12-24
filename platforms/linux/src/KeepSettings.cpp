#include "KeepSettings.hpp"

#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QRadioButton>
#include <QStackedWidget>
#include <QTabWidget>
#include <QTimeZone>
#include <QCoreApplication>
#include <QSlider>
#include <QVBoxLayout>

#include <cmath>
#include <functional>
#include <memory>
#include <optional>

#include "KeepModel.hpp"
#include "ScriviBridge.hpp"

namespace KeepSettings {
namespace {

QLabel* caption(const QString& text, QWidget* parent)
{
    auto* l = new QLabel(text, parent);
    l->setWordWrap(true);
    l->setEnabled(false);   // the secondary colour
    return l;
}

// A choice kept under `key`; `fallback` when the writer has not chosen.
QComboBox* choice(KeepModel* keep, const QString& key, const QList<QPair<QString, QString>>& options, const QString& fallback,
                  QWidget* parent, QList<std::function<void()>>& reloads)
{
    auto* box = new QComboBox(parent);
    for (const auto& [value, label] : options) { box->addItem(label, value); }
    const auto load = [=] {
        const QSignalBlocker b(box);
        box->setCurrentIndex(std::max(0, box->findData(keep->preference(key, fallback).toString())));
    };
    load();
    reloads.append(load);
    QObject::connect(box, &QComboBox::currentIndexChanged, box, [=] { keep->setPreference(key, box->currentData()); });
    return box;
}

QCheckBox* toggle(KeepModel* keep, const QString& key, const QString& label, QWidget* parent, QList<std::function<void()>>& reloads)
{
    auto* box = new QCheckBox(label, parent);
    const auto load = [=] {
        const QSignalBlocker b(box);
        box->setChecked(keep->preference(key).toBool());
    };
    load();
    reloads.append(load);
    QObject::connect(box, &QCheckBox::toggled, box, [=](bool on) { keep->setPreference(key, on); });
    return box;
}

// [SP-291] Q6: Settings ▸ Arcade ▸ Sky, as the Mac's (`ArcadeSkyReferencePicker` and the Sky section of ArcadeView.swift).
QGroupBox* skyGroup(KeepModel* keep, QWidget* pane, QList<std::function<void()>>& reloads)
{
    const auto key = [](const char* k) { return QString::fromLatin1(k); };
    auto* sky = new QGroupBox(QObject::tr("Sky"), pane);
    sky->setObjectName(QStringLiteral("arcadeSkySettings"));
    auto* form = new QFormLayout(sky);
    form->addRow(QObject::tr("Celestial Environment:"), new QLabel(QObject::tr("Earth"), sky));

    // Geographic Reference: none (the simplified sky, the default), a place from the tz database's cities, or coordinates.
    auto* mode = new QComboBox(sky);
    mode->setObjectName(QStringLiteral("arcadeSkyReferenceMode"));
    mode->addItem(QObject::tr("None — Simplified"), QStringLiteral("none"));
    mode->addItem(QObject::tr("A Place"), QStringLiteral("place"));
    mode->addItem(QObject::tr("Coordinates"), QStringLiteral("coordinates"));
    form->addRow(QObject::tr("Geographic Reference:"), mode);
    auto* pages = new QStackedWidget(sky);
    form->addRow(pages);
    const auto store = [keep](const std::optional<QPair<double, double>>& at, const QString& place) {
        const QString json = at ? QString::fromUtf8(QJsonDocument(QJsonObject{{"latitude", at->first}, {"longitude", at->second}})
                                                        .toJson(QJsonDocument::Compact))
                                : QString();
        keep->setPreference(QString::fromLatin1(kArcadeSkyReference), json);
        keep->setPreference(QString::fromLatin1(kArcadeSkyPlace), at ? place : QString());
    };
    static ScriviBridge places;   // pure: the tz database's cities, matched on the name
    const auto lookup = [](const QString& q) { return places.arcadeSkyPlaces({{"query", q}}).value(QStringLiteral("places")).toList(); };

    auto* none = new QWidget(pages);
    auto* nv = new QVBoxLayout(none);
    nv->setContentsMargins(0, 0, 0, 0);
    nv->addWidget(caption(QObject::tr("Simplified: sunrise 06:00, sunset 18:00, the Moon's real phase."), none));
    // This computer's zone offered in one click, never assumed.
    const QString zone = QString::fromUtf8(QTimeZone::systemTimeZoneId());
    QVariantMap local;
    for (const QVariant& v : lookup(zone.section(QLatin1Char('/'), -1).replace(QLatin1Char('_'), QLatin1Char(' ')))) {
        if (v.toMap().value(QStringLiteral("zone")).toString() == zone) { local = v.toMap(); break; }
    }
    if (!local.isEmpty()) {
        auto* use = new QPushButton(QObject::tr("Use %1").arg(local.value(QStringLiteral("name")).toString()), none);
        use->setObjectName(QStringLiteral("arcadeSkyUseLocal"));
        QObject::connect(use, &QPushButton::clicked, none, [=] {
            store(QPair<double, double>{local.value(QStringLiteral("latitude")).toDouble(), local.value(QStringLiteral("longitude")).toDouble()},
                  local.value(QStringLiteral("name")).toString());
            mode->setCurrentIndex(1);
        });
        nv->addWidget(use, 0, Qt::AlignLeft);
    }
    pages->addWidget(none);

    auto* place = new QWidget(pages);
    auto* pv = new QVBoxLayout(place);
    pv->setContentsMargins(0, 0, 0, 0);
    auto* chosen = new QLabel(place);
    auto* search = new QLineEdit(place);
    search->setObjectName(QStringLiteral("arcadeSkyPlaceSearch"));
    search->setPlaceholderText(QObject::tr("Search Cities"));
    auto* found = new QListWidget(place);
    found->setObjectName(QStringLiteral("arcadeSkyPlaces"));
    found->setMaximumHeight(150);
    pv->addWidget(chosen);
    pv->addWidget(search);
    pv->addWidget(found);
    QObject::connect(search, &QLineEdit::textChanged, found, [=](const QString& q) {
        found->clear();
        if (q.trimmed().isEmpty()) { return; }
        for (const QVariant& v : lookup(q).mid(0, 8)) {
            const QVariantMap p = v.toMap();
            auto* item = new QListWidgetItem(QStringLiteral("%1 — %2").arg(p.value(QStringLiteral("name")).toString(),
                                                                           p.value(QStringLiteral("zone")).toString()), found);
            item->setData(Qt::UserRole, p);
        }
    });
    QObject::connect(found, &QListWidget::itemActivated, found, [=](QListWidgetItem* item) {
        const QVariantMap p = item->data(Qt::UserRole).toMap();
        store(QPair<double, double>{p.value(QStringLiteral("latitude")).toDouble(), p.value(QStringLiteral("longitude")).toDouble()},
              p.value(QStringLiteral("name")).toString());
        search->clear();
    });
    pages->addWidget(place);

    auto* coords = new QWidget(pages);
    auto* cv = new QFormLayout(coords);
    cv->setContentsMargins(0, 0, 0, 0);
    auto* lat = new QLineEdit(coords);
    lat->setObjectName(QStringLiteral("arcadeSkyLatitude"));
    lat->setPlaceholderText(QObject::tr("−90 to 90"));
    auto* lon = new QLineEdit(coords);
    lon->setObjectName(QStringLiteral("arcadeSkyLongitude"));
    lon->setPlaceholderText(QObject::tr("−180 to 180"));
    auto* useCoords = new QPushButton(QObject::tr("Use These Coordinates"), coords);
    useCoords->setObjectName(QStringLiteral("arcadeSkyUseCoordinates"));
    auto* refused = caption(QObject::tr("Latitude runs from −90 to 90, longitude from −180 to 180."), coords);
    cv->addRow(QObject::tr("Latitude:"), lat);
    cv->addRow(QObject::tr("Longitude:"), lon);
    cv->addRow(useCoords);
    cv->addRow(refused);
    // Refused outside ±90°, ±180° (the core refuses them too).
    const auto parsed = [=]() -> std::optional<QPair<double, double>> {
        bool okA = false, okO = false;
        const double a = lat->text().trimmed().replace(QChar(0x2212), QLatin1Char('-')).toDouble(&okA);
        const double o = lon->text().trimmed().replace(QChar(0x2212), QLatin1Char('-')).toDouble(&okO);
        if (!okA || !okO || std::abs(a) > 90 || std::abs(o) > 180) { return std::nullopt; }
        return QPair<double, double>{a, o};
    };
    const auto validate = [=] {
        useCoords->setEnabled(parsed().has_value());
        refused->setVisible(!parsed() && !(lat->text().isEmpty() && lon->text().isEmpty()));
    };
    QObject::connect(lat, &QLineEdit::textChanged, coords, validate);
    QObject::connect(lon, &QLineEdit::textChanged, coords, validate);
    QObject::connect(useCoords, &QPushButton::clicked, coords, [=] { store(parsed(), QString()); });
    pages->addWidget(coords);

    QObject::connect(mode, &QComboBox::currentIndexChanged, pages, [=](int i) {
        pages->setCurrentIndex(i);
        if (i == 0) { store(std::nullopt, QString()); }
    });
    const auto load = [=] {   // from the store: a place, coordinates, or none (Restore Defaults clears it)
        const QJsonObject r = QJsonDocument::fromJson(keep->preference(QString::fromLatin1(kArcadeSkyReference)).toString().toUtf8()).object();
        const QString name = keep->preference(QString::fromLatin1(kArcadeSkyPlace)).toString();
        const int i = r.isEmpty() ? 0 : name.isEmpty() ? 2 : 1;
        if (mode->currentIndex() != i) {
            const QSignalBlocker b(mode);
            mode->setCurrentIndex(i);
            pages->setCurrentIndex(i);
        }
        chosen->setText(name.isEmpty() ? QString() : QObject::tr("Place: %1").arg(name));
        chosen->setVisible(!name.isEmpty());
        if (i == 2 && lat->text().isEmpty() && lon->text().isEmpty()) {
            lat->setText(QString::number(r.value(QStringLiteral("latitude")).toDouble()));
            lon->setText(QString::number(r.value(QStringLiteral("longitude")).toDouble()));
        }
        if (i == 0) { lat->clear(); lon->clear(); }
        validate();
    };
    load();
    reloads.append(load);

    const QList<QPair<QString, QString>> strengths{{QStringLiteral("off"), QObject::tr("Off")}, {QStringLiteral("low"), QObject::tr("Low")},
                                                   {QStringLiteral("normal"), QObject::tr("Normal")}, {QStringLiteral("high"), QObject::tr("High")}};
    form->addRow(QObject::tr("Celestial Prominence:"),
                 choice(keep, key(kArcadeSkyProminence),
                        {{QStringLiteral("subtle"), QObject::tr("Subtle")}, {QStringLiteral("normal"), QObject::tr("Normal")},
                         {QStringLiteral("vivid"), QObject::tr("Vivid")}},
                        QStringLiteral("normal"), sky, reloads));
    form->addRow(QObject::tr("Illumination Strength:"), choice(keep, key(kArcadeSkyIllumination), strengths, QStringLiteral("normal"), sky, reloads));
    form->addRow(QObject::tr("Shadow Strength:"), choice(keep, key(kArcadeSkyShadow), strengths, QStringLiteral("normal"), sky, reloads));
    form->addRow(toggle(keep, key(kArcadeSkyConstellations), QObject::tr("Show Constellations"), sky, reloads));
    return sky;
}

QWidget* generalPane(KeepModel* keep, QWidget* parent)
{
    auto* pane = new QWidget(parent);
    pane->setObjectName(QStringLiteral("generalSettings"));
    auto* form = new QFormLayout(pane);
    auto* column = new QVBoxLayout;
    auto* group = new QButtonGroup(pane);
    const QList<QPair<QString, QString>> options{
        {QStringLiteral("resumeWorkspace"), QObject::tr("Resume previous workspace")},
        {QStringLiteral("previousDestination"), QObject::tr("Return to previous destination")},
        {QStringLiteral("keep"), QObject::tr("Always begin in the Keep")}};
    for (const auto& [value, label] : options) {
        auto* b = new QRadioButton(label, pane);
        b->setObjectName(value);
        b->setChecked(keep->startupBehavior() == value);
        group->addButton(b);
        column->addWidget(b);
        QObject::connect(b, &QRadioButton::toggled, b, [keep, value](bool on) {
            if (on) { keep->setPreference(QStringLiteral("startup"), value); }
        });
    }
    form->addRow(QObject::tr("At startup:"), column);
    return pane;
}

QWidget* keepPane(KeepModel* keep, QWidget* parent)
{
    auto* pane = new QWidget(parent);
    pane->setObjectName(QStringLiteral("keepSettings"));
    auto* layout = new QVBoxLayout(pane);
    auto reloads = std::make_shared<QList<std::function<void()>>>();

    auto* ground = new QGroupBox(QObject::tr("Ground"), pane);
    auto* gf = new QFormLayout(ground);
    const QList<QPair<QString, QString>> activity{
        {QStringLiteral("still"), QObject::tr("Still")}, {QStringLiteral("calm"), QObject::tr("Calm")},
        {QStringLiteral("lively"), QObject::tr("Lively")}};
    gf->addRow(QObject::tr("Activity:"), choice(keep, QStringLiteral("groundActivity"), activity, QStringLiteral("calm"), ground, *reloads));
    gf->addRow(QObject::tr("Prominence:"),
               choice(keep, QStringLiteral("groundProminence"),
                      {{QStringLiteral("faint"), QObject::tr("Faint")}, {QStringLiteral("normal"), QObject::tr("Normal")},
                       {QStringLiteral("strong"), QObject::tr("Strong")}},
                      QStringLiteral("normal"), ground, *reloads));
    gf->addRow(QObject::tr("Complexity:"),
               choice(keep, QStringLiteral("groundComplexity"),
                      {{QStringLiteral("simple"), QObject::tr("Simple")}, {QStringLiteral("balanced"), QObject::tr("Balanced")},
                       {QStringLiteral("rich"), QObject::tr("Rich")}},
                      QStringLiteral("balanced"), ground, *reloads));
    layout->addWidget(ground);

    // SP-259 Q7: the Weave — its motion, how many threads (never the number of works), how far it answers the hand.
    auto* weave = new QGroupBox(QObject::tr("Weave"), pane);
    weave->setObjectName(QStringLiteral("weaveSettings"));
    auto* wf = new QFormLayout(weave);
    wf->addRow(QObject::tr("Activity:"), choice(keep, QStringLiteral("weaveActivity"), activity, QStringLiteral("calm"), weave, *reloads));
    wf->addRow(QObject::tr("Density:"),
               choice(keep, QStringLiteral("weaveDensity"),
                      {{QStringLiteral("sparse"), QObject::tr("Sparse")}, {QStringLiteral("normal"), QObject::tr("Normal")},
                       {QStringLiteral("dense"), QObject::tr("Dense")}},
                      QStringLiteral("normal"), weave, *reloads));
    wf->addRow(QObject::tr("Responsiveness:"),
               choice(keep, QStringLiteral("weaveResponsiveness"),
                      {{QStringLiteral("off"), QObject::tr("Off")}, {QStringLiteral("gentle"), QObject::tr("Gentle")},
                       {QStringLiteral("lively"), QObject::tr("Lively")}},
                      QStringLiteral("gentle"), weave, *reloads));
    layout->addWidget(weave);

    auto* motion = new QGroupBox(QObject::tr("Motion"), pane);
    auto* mv = new QVBoxLayout(motion);
    mv->addWidget(toggle(keep, QStringLiteral("rest"), QObject::tr("Rest"), motion, *reloads));
    mv->addWidget(caption(QObject::tr("Rest stills the Ground's and the Weave's ambient motion. A change to the works on the Keep still shows."), motion));
    mv->addWidget(toggle(keep, QStringLiteral("reduceMotion"), QObject::tr("Reduce Motion"), motion, *reloads));
    mv->addWidget(caption(QObject::tr("Shows every change at once, without animating. Also on when the desktop's animations are "
                                      "turned off."), motion));
    layout->addWidget(motion);

    auto* other = new QGroupBox(QObject::tr("Shelf and Artwork"), pane);
    auto* of = new QFormLayout(other);
    auto* side = new QComboBox(other);
    side->addItem(QObject::tr("On the Left"), QStringLiteral("left"));
    side->addItem(QObject::tr("On the Right"), QStringLiteral("right"));
    const auto loadSide = [keep, side] {
        const QSignalBlocker b(side);
        side->setCurrentIndex(std::max(0, side->findData(keep->shelfSide())));
    };
    loadSide();
    reloads->append(loadSide);
    QObject::connect(side, &QComboBox::currentIndexChanged, side, [keep, side] { keep->setShelfSide(side->currentData().toString()); });
    of->addRow(QObject::tr("Shelf:"), side);
    of->addRow(QObject::tr("Glyph Style:"),
               choice(keep, QStringLiteral("artworkStyle"),
                      {{QStringLiteral("any"), QObject::tr("Any")}, {QStringLiteral("mixed"), QObject::tr("Mixed")},
                       {QStringLiteral("kanji"), QObject::tr("Kanji")}, {QStringLiteral("rune"), QObject::tr("Rune")}},
                      QStringLiteral("any"), other, *reloads));
    of->addRow(caption(QObject::tr("New glyphs, and Another Symbol, are drawn in this style. A work keeps the glyph it has."), other));
    layout->addWidget(other);

    auto* restore = new QPushButton(QObject::tr("Restore Keep Defaults"), pane);
    restore->setObjectName(QStringLiteral("restoreKeepDefaults"));
    QObject::connect(restore, &QPushButton::clicked, pane, [keep, reloads] {
        keep->restoreKeepDefaults();
        for (const auto& load : *reloads) { load(); }
    });
    // The Shelf's side is the core's (keep.json): it lands a moment later, so the box follows the model.
    QObject::connect(keep, &KeepModel::changed, side, loadSide);
    QObject::connect(keep, &KeepModel::changed, pane, [reloads] { for (const auto& load : *reloads) { load(); } });   // SP-282 Q8
    layout->addWidget(restore, 0, Qt::AlignLeft);
    layout->addWidget(caption(QObject::tr("Resets only these settings. Your works, their arrangement and their artwork are "
                                          "untouched."), pane));
    layout->addStretch();
    return pane;
}

}   // namespace

void addHallSettings(QVBoxLayout* layout, KeepModel* keep, QWidget* pane)
{
    if (keep == nullptr) { return; }
    auto reloads = std::make_shared<QList<std::function<void()>>>();
    const auto key = [](const char* k) { return QString::fromLatin1(k); };

    auto* tree = new QGroupBox(QObject::tr("Tree"), pane);
    tree->setObjectName(QStringLiteral("hallTreeSettings"));
    auto* tf = new QFormLayout(tree);
    tf->addRow(QObject::tr("Prominence:"),
               choice(keep, key(kHallProminence),
                      {{QStringLiteral("subtle"), QObject::tr("Subtle")}, {QStringLiteral("normal"), QObject::tr("Normal")},
                       {QStringLiteral("bold"), QObject::tr("Bold")}},
                      QStringLiteral("normal"), tree, *reloads));
    tf->addRow(QObject::tr("Botanical Detail:"),
               choice(keep, key(kHallDetail),
                      {{QStringLiteral("simple"), QObject::tr("Simple")}, {QStringLiteral("balanced"), QObject::tr("Balanced")},
                       {QStringLiteral("rich"), QObject::tr("Rich")}},
                      QStringLiteral("balanced"), tree, *reloads));
    tf->addRow(QObject::tr("Hemisphere:"),
               choice(keep, key(kHallHemisphere),
                      {{QStringLiteral("northern"), QObject::tr("Northern")}, {QStringLiteral("southern"), QObject::tr("Southern")}},
                      QStringLiteral("northern"), tree, *reloads));
    tf->addRow(QObject::tr("Ambient Activity:"),   // SP-283 Q7: the breeze
               choice(keep, key(kHallTreeActivity),
                      {{QStringLiteral("still"), QObject::tr("Still")}, {QStringLiteral("calm"), QObject::tr("Calm")},
                       {QStringLiteral("lively"), QObject::tr("Lively")}},
                      QStringLiteral("calm"), tree, *reloads));
    layout->addWidget(tree);

    auto* weave = new QGroupBox(QObject::tr("Weave"), pane);
    weave->setObjectName(QStringLiteral("hallWeaveSettings"));
    auto* wf = new QFormLayout(weave);
    wf->addRow(QObject::tr("Activity:"),
               choice(keep, key(kHallWeaveActivity),
                      {{QStringLiteral("still"), QObject::tr("Still")}, {QStringLiteral("calm"), QObject::tr("Calm")},
                       {QStringLiteral("lively"), QObject::tr("Lively")}},
                      QStringLiteral("calm"), weave, *reloads));
    wf->addRow(QObject::tr("Density:"),
               choice(keep, key(kHallWeaveDensity),
                      {{QStringLiteral("sparse"), QObject::tr("Sparse")}, {QStringLiteral("normal"), QObject::tr("Normal")},
                       {QStringLiteral("dense"), QObject::tr("Dense")}},
                      QStringLiteral("normal"), weave, *reloads));
    wf->addRow(QObject::tr("Responsiveness:"),
               choice(keep, key(kHallWeaveResponsiveness),
                      {{QStringLiteral("off"), QObject::tr("Off")}, {QStringLiteral("gentle"), QObject::tr("Gentle")},
                       {QStringLiteral("lively"), QObject::tr("Lively")}},
                      QStringLiteral("gentle"), weave, *reloads));
    layout->addWidget(weave);

    auto* motion = new QGroupBox(QObject::tr("Motion"), pane);
    auto* mv = new QVBoxLayout(motion);
    mv->addWidget(toggle(keep, key(kHallRest), QObject::tr("Rest"), motion, *reloads));
    mv->addWidget(caption(QObject::tr("Rest stills the tree's breeze and the Weave's ambient motion. The seasons keep turning."), motion));
    mv->addWidget(toggle(keep, QStringLiteral("reduceMotion"), QObject::tr("Reduce Motion"), motion, *reloads));
    mv->addWidget(caption(QObject::tr("The same setting as the Keep's. Shows every change at once, without animating. Also on when "
                                      "the desktop's animations are turned off."), motion));
    layout->addWidget(motion);

    auto* restore = new QPushButton(QObject::tr("Restore Hall Defaults"), pane);
    restore->setObjectName(QStringLiteral("restoreHallDefaults"));
    QObject::connect(restore, &QPushButton::clicked, pane, [keep, reloads] {
        for (const char* k : {kHallProminence, kHallDetail, kHallHemisphere, kHallTreeActivity, kHallWeaveActivity,
                              kHallWeaveDensity, kHallWeaveResponsiveness, kHallRest}) {
            keep->setPreference(QString::fromLatin1(k), {});
        }
        for (const auto& load : *reloads) { load(); }
    });
    // Reduce Motion is shared: a change in the Keep's tab shows here.
    QObject::connect(keep, &KeepModel::changed, pane, [reloads] { for (const auto& load : *reloads) { load(); } });
    layout->addWidget(restore, 0, Qt::AlignLeft);
    layout->addWidget(caption(QObject::tr("Resets only these settings, not Reduce Motion or the editions folder. Your editions and "
                                          "their arrangement are untouched."), pane));
}

void addArcadeSettings(QVBoxLayout* layout, KeepModel* keep, QWidget* pane, QWidget* arches, const std::function<void()>& restoreSpacing)
{
    if (keep == nullptr) { return; }
    auto reloads = std::make_shared<QList<std::function<void()>>>();
    const auto key = [](const char* k) { return QString::fromLatin1(k); };

    layout->addWidget(skyGroup(keep, pane, *reloads));

    auto* weave = new QGroupBox(QObject::tr("Weave"), pane);
    weave->setObjectName(QStringLiteral("arcadeWeaveSettings"));
    auto* wf = new QFormLayout(weave);
    wf->addRow(QObject::tr("Activity:"),
               choice(keep, key(kArcadeWeaveActivity),
                      {{QStringLiteral("still"), QObject::tr("Still")}, {QStringLiteral("calm"), QObject::tr("Calm")},
                       {QStringLiteral("lively"), QObject::tr("Lively")}},
                      QStringLiteral("calm"), weave, *reloads));
    wf->addRow(QObject::tr("Density:"),
               choice(keep, key(kArcadeWeaveDensity),
                      {{QStringLiteral("sparse"), QObject::tr("Sparse")}, {QStringLiteral("normal"), QObject::tr("Normal")},
                       {QStringLiteral("dense"), QObject::tr("Dense")}},
                      QStringLiteral("normal"), weave, *reloads));
    wf->addRow(QObject::tr("Responsiveness:"),
               choice(keep, key(kArcadeWeaveResponsiveness),
                      {{QStringLiteral("off"), QObject::tr("Off")}, {QStringLiteral("gentle"), QObject::tr("Gentle")},
                       {QStringLiteral("lively"), QObject::tr("Lively")}},
                      QStringLiteral("gentle"), weave, *reloads));
    layout->addWidget(weave);
    layout->addWidget(arches);

    auto* motion = new QGroupBox(QObject::tr("Motion"), pane);
    auto* mv = new QVBoxLayout(motion);
    mv->addWidget(toggle(keep, key(kArcadeRest), QObject::tr("Rest"), motion, *reloads));
    mv->addWidget(caption(QObject::tr("Rest stills the stars' twinkle and the Weave's ambient motion. The sky keeps following the clock."),
                          motion));
    layout->addWidget(motion);

    auto* restore = new QPushButton(QObject::tr("Restore Arcade Defaults"), pane);
    restore->setObjectName(QStringLiteral("restoreArcadeDefaults"));
    QObject::connect(restore, &QPushButton::clicked, pane, [keep, reloads, restoreSpacing] {
        for (const char* k : {kArcadeWeaveActivity, kArcadeWeaveDensity, kArcadeWeaveResponsiveness, kArcadeRest, kArcadeSkyReference,
                              kArcadeSkyPlace, kArcadeSkyProminence, kArcadeSkyIllumination, kArcadeSkyShadow, kArcadeSkyConstellations}) {
            keep->setPreference(QString::fromLatin1(k), {});
        }
        if (restoreSpacing) { restoreSpacing(); }
        for (const auto& load : *reloads) { load(); }
    });
    QObject::connect(keep, &KeepModel::changed, pane, [reloads] { for (const auto& load : *reloads) { load(); } });
    layout->addWidget(restore, 0, Qt::AlignLeft);
    layout->addWidget(caption(QObject::tr("Resets only these settings. Your works, Collections and their arrangement are untouched."), pane));
}

QWidget* trunkPane(KeepModel* keep, QWidget* parent)
{
    auto* pane = new QWidget(parent);
    pane->setObjectName(QStringLiteral("trunkSettings"));
    auto* layout = new QVBoxLayout(pane);
    auto reloads = std::make_shared<QList<std::function<void()>>>();
    const auto key = [](const char* k) { return QString::fromLatin1(k); };

    auto* discovery = new QGroupBox(QObject::tr("Discovery"), pane);
    auto* df = new QFormLayout(discovery);
    for (const TrunkWeight& w : kTrunkWeights) {
        auto* slider = new QSlider(Qt::Horizontal, discovery);
        slider->setObjectName(key(w.key));
        slider->setRange(0, 100);
        slider->setPageStep(10);
        slider->setTracking(false);   // each value kept is a file written: at the end of a drag, not along it
        const auto load = [=] {
            const QSignalBlocker b(slider);
            slider->setValue(keep->preference(key(w.key), w.fallback).toInt());
        };
        load();
        reloads->append(load);
        QObject::connect(slider, &QSlider::valueChanged, slider, [=](int v) { keep->setPreference(key(w.key), v); });
        df->addRow(QCoreApplication::translate("QObject", w.name) + u':', slider);
    }
    df->addRow(caption(QObject::tr("How much shared World objects, shared words and chance decide what sits together. All at zero arranges by date."),
                       discovery));
    layout->addWidget(discovery);

    auto* ground = new QGroupBox(QObject::tr("Ground"), pane);
    auto* gf = new QFormLayout(ground);
    gf->addRow(QObject::tr("Activity:"),
               choice(keep, key(kTrunkActivity),
                      {{QStringLiteral("still"), QObject::tr("Still")}, {QStringLiteral("calm"), QObject::tr("Calm")},
                       {QStringLiteral("lively"), QObject::tr("Lively")}},
                      QStringLiteral("calm"), ground, *reloads));
    gf->addRow(QObject::tr("Prominence:"),
               choice(keep, key(kTrunkProminence),
                      {{QStringLiteral("faint"), QObject::tr("Faint")}, {QStringLiteral("normal"), QObject::tr("Normal")},
                       {QStringLiteral("strong"), QObject::tr("Strong")}},
                      QStringLiteral("normal"), ground, *reloads));
    gf->addRow(QObject::tr("Complexity:"),
               choice(keep, key(kTrunkComplexity),
                      {{QStringLiteral("simple"), QObject::tr("Simple")}, {QStringLiteral("balanced"), QObject::tr("Balanced")},
                       {QStringLiteral("rich"), QObject::tr("Rich")}},
                      keep->preference(QStringLiteral("groundComplexity"), QStringLiteral("balanced")).toString(), ground, *reloads));   // unset: the Keep's
    gf->addRow(toggle(keep, key(kTrunkRest), QObject::tr("Rest"), ground, *reloads));
    gf->addRow(caption(QObject::tr("Rest stills the Ground's ambient motion."), ground));
    layout->addWidget(ground);

    auto* restore = new QPushButton(QObject::tr("Restore Trunk Defaults"), pane);
    restore->setObjectName(QStringLiteral("restoreTrunkDefaults"));
    QObject::connect(restore, &QPushButton::clicked, pane, [keep, reloads] {
        for (const char* k : {kTrunkActivity, kTrunkProminence, kTrunkComplexity, kTrunkRest}) { keep->setPreference(QString::fromLatin1(k), {}); }
        for (const TrunkWeight& w : kTrunkWeights) { keep->setPreference(QString::fromLatin1(w.key), {}); }
        for (const auto& load : *reloads) { load(); }
    });
    layout->addWidget(restore, 0, Qt::AlignLeft);
    layout->addWidget(caption(QObject::tr("Resets only these settings. What rests in the Trunk is untouched."), pane));
    layout->addStretch();
    return pane;
}

void addTabs(QTabWidget* tabs, KeepModel* keep)
{
    if (tabs == nullptr || keep == nullptr) { return; }
    tabs->insertTab(0, generalPane(keep, tabs), QObject::tr("General"));
    tabs->addTab(keepPane(keep, tabs), QObject::tr("Keep"));
    tabs->setCurrentIndex(0);
}

}   // namespace KeepSettings
