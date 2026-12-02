#include "KeepSettings.hpp"

#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QPushButton>
#include <QRadioButton>
#include <QTabWidget>
#include <QVBoxLayout>

#include <functional>
#include <memory>

#include "KeepModel.hpp"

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
    layout->addWidget(restore, 0, Qt::AlignLeft);
    layout->addWidget(caption(QObject::tr("Resets only these settings. Your works, their arrangement and their artwork are "
                                          "untouched."), pane));
    layout->addStretch();
    return pane;
}

}   // namespace

void addTabs(QTabWidget* tabs, KeepModel* keep)
{
    if (tabs == nullptr || keep == nullptr) { return; }
    tabs->insertTab(0, generalPane(keep, tabs), QObject::tr("General"));
    tabs->addTab(keepPane(keep, tabs), QObject::tr("Keep"));
    tabs->setCurrentIndex(0);
}

}   // namespace KeepSettings
