#include "SceneInspector.hpp"
#include "FlowLayout.hpp"

#include "GlyphIcon.hpp"
#include "HistorySection.hpp"

#include "AsyncCall.hpp"   // I-0193: core reads off the UI thread

#include "ThemeColours.hpp"
#include "WorldStatusText.hpp"

#include "ObjectDetailDialog.hpp"   // [SP-236]: the citation window, shared with the detail view
#include "ObjectKindScope.hpp"
#include "ScriviBridge.hpp"

#include <QAction>
#include <QComboBox>
#include <QDialog>
#include <QIcon>
#include <QImage>
#include <QKeySequence>
#include <QMap>
#include <QPointer>
#include <QMessageBox>
#include <QPushButton>
#include <QKeyEvent>
#include <QTimer>
#include <QActionGroup>
#include <QFrame>
#include <QHBoxLayout>
#include <QScrollArea>
#include <QToolButton>
#include <QDateTime>
#include <QFileInfo>
#include <QFont>
#include <QFormLayout>
#include <QHeaderView>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <optional>
#include <QApplication>
#include <QLineEdit>
#include <QListWidget>
#include <QLocale>
#include <QMenu>
#include <QSet>
#include <QTabWidget>
#include <QTextEdit>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <QVariantList>
#include <QVariantMap>
#include <QEvent>
#include <QSignalBlocker>
#include <QStringList>

#include <algorithm>

// The panel lives in EditorShell's QSplitter, so the minimum is a hard floor and
// the default is applied by the splitter's initial sizes.
//
// ⚠️ WIDENED 2026-08-30 (user ruling) from 120/200 to 240/400. The earlier
// 120/200 came from a 2026-07-22 preference for a wider writing surface — ⚠️ but
// that predates the THREE-TAB shell, and at 200px the three tab labels truncate
// to "W… / Worldb… / Prop…". ✅ **"You need at least that much to view all three
// tabs without truncating."**
//
// ⚠️ Label elision (setElideMode, below) is still kept as the SAFETY NET, not as
// the answer: a writer may drag the splitter narrower, and the tabs must stay
// clickable rather than collapsing into scroll arrows when she does.
namespace {
constexpr int kMinWidth     = 240;
constexpr int kDefaultWidth = 400;

// Roles carrying an entry's identity on its tree item. A kind GROUP row carries
// none of these, which is what distinguishes it from an object row.
constexpr int kRoleObjectID = Qt::UserRole + 1;
constexpr int kRoleKind     = Qt::UserRole + 2;
constexpr int kRoleWorldID  = Qt::UserRole + 3;
constexpr int kRolePending  = Qt::UserRole + 4;
// ⚠️ The object's display name ALONE. The row's visible text is
// "<name> — <label>" (plus a ⚠ badge when pending), so recovering the name by
// string-surgery on the row text is wrong — and it shipped wrong: a pending
// message read «"Myton at 23 — features" can't be opened», with the EDGE LABEL
// glued to the character's name. ✅ Carry the name as data instead of parsing
// the presentation back apart.
constexpr int kRoleDisplayName = Qt::UserRole + 5;
constexpr int kRoleEdgeID      = Qt::UserRole + 6;   // [SP-234] Remove from Scene deletes this edge, only
constexpr int kRoleImagePath   = Qt::UserRole + 7;
constexpr int kThumb           = 20;                  // Apple's `ObjectRowThumbnail`

// [SP-234] Q5: the relation type to link an object of `kind` to a scene, DERIVED from the project's live vocabulary — a
// type that names this kind with a scene at the other end, else one that takes any kind and has a scene endpoint. No kind
// is named here (the standing rule; the Mac's per-kind table is [I-0367]). Empty when the vocabulary has none.
// ⚠️ Worker thread: the bridge is the worker's own.
QString relationTypeToScene(ScriviBridge& b, const QString& root, const QString& kind)
{
    QString specific, general;
    for (const QVariant& t : b.listRelationTypes(root).value(QStringLiteral("types")).toList()) {
        const QVariantMap m = t.toMap();
        const QString from = m.value(QStringLiteral("sourceKind")).toString();
        const QString to   = m.value(QStringLiteral("targetKind")).toString();
        if (from != QLatin1String("scene") && to != QLatin1String("scene")) { continue; }
        const QString other = from == QLatin1String("scene") ? to : from;
        if (other == kind && specific.isEmpty()) { specific = m.value(QStringLiteral("code")).toString(); }
        if (other.isEmpty() && general.isEmpty()) { general = m.value(QStringLiteral("code")).toString(); }
    }
    return specific.isEmpty() ? general : specific;
}
} // namespace

SceneInspector::SceneInspector(QWidget* parent) : QWidget(parent)
{
    setMinimumWidth(kMinWidth);
    // A preferred width so the enclosing splitter opens the panel at Apple's
    // default; the splitter's setSizes() in EditorShell is the authority, but this
    // gives the widget a sensible sizeHint if that ever changes.
    resize(kDefaultWidth, height());

    tabs_ = new QTabWidget(this);
    // North tab bar mirrors Apple's segmented Picker sitting above the tab body.
    tabs_->setTabPosition(QTabWidget::North);
    tabs_->setDocumentMode(true);

    // ⚠️ ADDED IN DISPLAY ORDER, and the order is Apple's, not a preference:
    // the tab bar iterates `InspectorTab.allCases`, which follows the enum's
    // declaration order `writing, worldbuilding, properties`
    // (InspectorCard.swift:19-22). The indices must match the Tab enum.
    tabs_->addTab(buildWritingTab(),       tr("Writing"));
    tabs_->addTab(buildWorldbuildingTab(), tr("Worldbuilding"));
    tabs_->addTab(buildPropertiesTab(),    tr("Properties"));
    // EP-060 SP-243 Q7, as the Mac's: the tree on Worldbuilding, `info` on Properties; Writing has no Inkwyn glyph.
    tabs_->setTabIcon(TabWorldbuilding, GlyphIcon::icon(QStringLiteral("inkwyn.menu.worlds")));
    tabs_->setTabIcon(TabProperties, GlyphIcon::icon(QStringLiteral("inkwyn.info")));
    tabs_->setCurrentIndex(TabWriting);   // Apple's default until a layout loads

    // ⚠️ At the panel's 200px default width, three full tab labels do NOT fit,
    // and QTabWidget's answer is a pair of ~8px scroll arrows. ⚠️ That makes
    // Properties reachable ONLY by a tiny arrow target — which is a gesture-only
    // affordance in all but name, and fails the same rule as T-0482
    // (`project_linux_vnc_input_constraints`: every action needs a real target,
    // and a remote pass may drop precision as well as modifiers).
    //
    // ✅ Elide the labels instead: all three tabs stay visible and clickable at
    // any width, shortening rather than disappearing. ⚠️ Found by LOOKING at the
    // panel — the build was green and every smoke passed with the tab
    // unreachable, because no test renders a tab bar.
    tabs_->setUsesScrollButtons(false);
    tabs_->setElideMode(Qt::ElideRight);

    connect(tabs_, &QTabWidget::currentChanged, this, &SceneInspector::onTabChanged);

    readCue_ = new QLabel(this);
    readCue_->setObjectName(QStringLiteral("inspectorReadCue"));
    readCue_->setWordWrap(true);
    readCue_->setVisible(false);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->addWidget(readCue_);
    root->addWidget(tabs_);
}

QString SceneInspector::tabID(int index)
{
    switch (index) {
        case TabWriting:       return QStringLiteral("writing");
        case TabWorldbuilding: return QStringLiteral("worldbuilding");
        case TabProperties:    return QStringLiteral("properties");
    }
    return QStringLiteral("writing");
}

int SceneInspector::tabIndex(const QString& id)
{
    if (id == QLatin1String("worldbuilding")) { return TabWorldbuilding; }
    if (id == QLatin1String("properties"))    { return TabProperties; }
    return TabWriting;   // unknown degrades to the ruled default
}

void SceneInspector::onTabChanged(int index)
{
    // ⚠️ PROJECT-level, and deliberately not per-scene: switching scenes reloads
    // the current tab's content, it never changes which tab is showing.
    layout_.setSelectedTab(tabID(index));
}

QWidget* SceneInspector::buildWritingTab()
{
    // T-0487 — the Writing tools: tags, outline, to-do, and History. ✅ [SP-233] (Q1): each is a CARD in the Writing stack,
    // as the Mac's (`WritingToolCards.swift`, `HistoryCard.swift`); the widgets are built once and moved into whichever
    // card shows them. The default stack is Tags, Outline, To-do — History only once added with + (Q1).
    parkedBodies_ = new QWidget(this);
    parkedBodies_->hide();

    // [SP-314] I-0368: the object window's chips and the Mac's (`TagsCard`). Written only when a tag is added or removed.
    tagsBody_ = new QWidget(parkedBodies_);
    auto* tagsCol = new QVBoxLayout(tagsBody_);
    tagsCol->setContentsMargins(0, 0, 0, 0);
    noTags_ = new QLabel(tr("No tags yet."), tagsBody_);
    noTags_->setForegroundRole(QPalette::PlaceholderText);
    tagsCol->addWidget(noTags_);
    tagChips_ = new QWidget(tagsBody_);
    tagChips_->setObjectName(QStringLiteral("sceneTags"));
    new FlowLayout(tagChips_);
    tagsCol->addWidget(tagChips_);
    newTag_ = new QLineEdit(tagsBody_);
    newTag_->setObjectName(QStringLiteral("sceneNewTag"));
    newTag_->setPlaceholderText(tr("Add a tag…"));
    newTag_->setAccessibleName(tr("Add a tag"));
    connect(newTag_, &QLineEdit::returnPressed, this, &SceneInspector::addTag);
    tagsCol->addWidget(newTag_);

    outlineEdit_ = new QTextEdit(parkedBodies_);
    outlineEdit_->setAcceptRichText(false);   // the core stores plain text
    outlineEdit_->setPlaceholderText(tr("What happens in this scene?"));
    outlineEdit_->setMinimumHeight(120);
    // ⚠️ Commit on focus-out — see eventFilter(). QTextEdit has no
    // editingFinished, so without this the note is only saved when the scene
    // changes, and typing then clicking into the manuscript LOSES it.
    outlineEdit_->installEventFilter(this);

    todoEdit_ = new QTextEdit(parkedBodies_);
    todoEdit_->setAcceptRichText(false);
    // ⚠️ One item per line; a leading "[x] " marks it done. The core models todo
    // as {text, done} pairs, so this is a TEXT PRESENTATION of that structure —
    // the parse is explicit in onTodoEdited() rather than implied here.
    todoEdit_->setPlaceholderText(tr("One item per line.\n[x] done item"));
    todoEdit_->setMinimumHeight(120);
    todoEdit_->installEventFilter(this);   // commit on focus-out, as above

    // EP-026 S3 ([SP-204]): the History section. Its own disclosure header is hidden: the CARD's collapse drives it.
    historySection_ = new HistorySection(parkedBodies_);
    historySection_->header()->hide();

    // [SP-236] C4: the Sources card — the sources reached through this scene's objects (scene → objects → cites →
    // source), one row per source with the objects that cite it (Apple: `SourcesCard.swift`). Read-only.
    sourcesBody_ = new QWidget(parkedBodies_);
    sourcesBody_->setObjectName(QStringLiteral("sourcesCard"));
    auto* sourcesCol = new QVBoxLayout(sourcesBody_);
    sourcesCol->setContentsMargins(0, 0, 0, 0);
    sourcesEmpty_ = new QLabel(sourcesBody_);
    sourcesEmpty_->setObjectName(QStringLiteral("sourcesEmpty"));
    sourcesEmpty_->setWordWrap(true);
    sourcesEmpty_->setEnabled(false);
    sourcesCol->addWidget(sourcesEmpty_);
    sourcesList_ = new QListWidget(sourcesBody_);
    sourcesList_->setObjectName(QStringLiteral("sourcesList"));
    sourcesList_->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    sourcesList_->setContextMenuPolicy(Qt::CustomContextMenu);
    sourcesCol->addWidget(sourcesList_);
    sourceClick_ = new QTimer(this);
    sourceClick_->setSingleShot(true);
    sourceClick_->setInterval(QApplication::doubleClickInterval());
    connect(sourcesList_, &QListWidget::itemClicked, this, [this](QListWidgetItem* item) {
        sourceClickRow_ = sourcesList_->row(item);
        sourceClick_->start();
    });
    connect(sourceClick_, &QTimer::timeout, this, [this] {
        if (sourceClickRow_ >= 0 && sourceClickRow_ < sourceRows_.size() && sourceRows_.at(sourceClickRow_).kind == QLatin1String("mark")) {
            openSource(sourceClickRow_);   // a passage has no citation record: it opens in the Reader (SP-290 Q8)
        } else {
            showSourceCitation(sourceClickRow_);
        }
    });
    connect(sourcesList_, &QListWidget::itemActivated, this, [this](QListWidgetItem* item) {
        sourceClick_->stop();
        openSource(sourcesList_->row(item));
    });
    connect(sourcesList_, &QListWidget::customContextMenuRequested, this, [this](const QPoint& pos) {
        QListWidgetItem* item = sourcesList_->itemAt(pos);
        if (item == nullptr) { return; }
        sourcesList_->setCurrentItem(item);
        const int row = sourcesList_->row(item);
        auto* menu = new QMenu(this);
        menu->setObjectName(QStringLiteral("sourcesCardMenu"));
        menu->setAttribute(Qt::WA_DeleteOnClose);
        if (sourceRows_.at(row).kind == QLatin1String("mark")) {
            menu->addAction(tr("Open in Reader"), this, [this, row] { openSource(row); });
        } else {
            menu->addAction(tr("View Detail"), this, [this, row] { openSource(row); });
            menu->addAction(tr("Show Citation"), this, [this, row] { showSourceCitation(row); });
        }
        menu->popup(sourcesList_->viewport()->mapToGlobal(pos));
    });

    writingBodies_ = {{QStringLiteral("tags"), tagsBody_},
                      {QStringLiteral("outline"), outlineEdit_},
                      {QStringLiteral("todo"), todoEdit_},
                      {QStringLiteral("history"), historySection_},
                      {QStringLiteral("sources"), sourcesBody_}};

    writingStack_.stack = QStringLiteral("writing");
    QWidget* tab = buildStack(writingStack_);
    writingStatus_ = new QLabel(tab);
    writingStatus_->setWordWrap(true);
    writingStatus_->setEnabled(false);
    tab->layout()->addWidget(writingStatus_);
    return tab;
}

QWidget* SceneInspector::buildWorldbuildingTab()
{
    // ✅ [SP-233]: the Worldbuilding stack — one card per kind the writer adds (Apple's ships EMPTY, Q3). Each card lists
    // the scene's objects of its kind as SP-125's tree did: the same rows, the same three ways to open, the same states.
    worldStack_.stack = QStringLiteral("worldbuilding");
    QWidget* tab = buildStack(worldStack_);

    // ⚠️ T-0483: the panel's one explanatory line. Empty, unavailable, pending
    // and unreadable-index are DIFFERENT states and each gets its own sentence.
    status_ = new QLabel(tab);
    status_->setWordWrap(true);
    status_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    tab->layout()->addWidget(status_);

    setStatusLine(tr("No project open."), false);
    return tab;
}

// ---- The card stacks ([SP-233]) ----------------------------------------------------------------------------------------
//
// ⚠️ Every action is a BUTTON or a MENU ITEM — no gesture-only path (`project_linux_vnc_input_constraints`, T-0482).

QWidget* SceneInspector::buildStack(StackUI& ui)
{
    auto* tab = new QWidget;
    auto* layout = new QVBoxLayout(tab);
    layout->setContentsMargins(8, 8, 8, 8);
    layout->setSpacing(6);

    auto* header = new QHBoxLayout;
    ui.add = new QToolButton(tab);
    ui.add->setObjectName(ui.stack + QStringLiteral("AddCard"));
    ui.add->setText(QStringLiteral("+"));   // text, not a theme icon: SP-232 found theme icons that draw nothing
    ui.add->setToolTip(tr("Add a card to this stack"));
    ui.add->setAccessibleName(tr("Add Card"));
    ui.add->setPopupMode(QToolButton::InstantPopup);
    ui.add->setMenu(new QMenu(ui.add));
    StackUI* u = &ui;
    connect(ui.add->menu(), &QMenu::aboutToShow, this, [this, u] {
        QMenu* menu = u->add->menu();
        menu->clear();
        const QList<CardInfo> cards = availableCards(u->stack);
        if (cards.isEmpty()) {
            menu->addAction(tr("No cards available yet"))->setEnabled(false);
            return;
        }
        QSet<QString> present;
        for (const auto& c : layout_.cards(sceneID_, u->stack)) { present.insert(c.type); }
        for (const CardInfo& c : cards) {
            QAction* a = menu->addAction(c.title);
            a->setEnabled(!sceneID_.isEmpty() && !present.contains(c.type));
            const QString type = c.type;
            connect(a, &QAction::triggered, this, [this, u, type] {
                layout_.addCard(sceneID_, u->stack, type);
                rebuildStack(*u);
                if (type == QLatin1String("sources")) { reload(); }   // its citations ride the scene's read only when wanted
            });
        }
    });
    header->addWidget(ui.add);
    header->addStretch(1);

    // Sort is per-STACK, not per-card (C6): one setting for the whole column.
    ui.options = new QToolButton(tab);
    ui.options->setObjectName(ui.stack + QStringLiteral("StackOptions"));
    ui.options->setText(QStringLiteral("⋯"));
    ui.options->setToolTip(tr("Sort and layout options for this stack"));
    ui.options->setAccessibleName(tr("Stack Options"));
    ui.options->setPopupMode(QToolButton::InstantPopup);
    ui.options->setMenu(new QMenu(ui.options));
    connect(ui.options->menu(), &QMenu::aboutToShow, this, [this, u] {
        QMenu* menu = u->options->menu();
        menu->clear();
        menu->addSection(tr("Sort"));
        auto* group = new QActionGroup(menu);
        const QString current = layout_.sort(u->stack);
        const std::pair<const char*, QString> sorts[] = {{"manual", tr("Manual")},
                                                         {"name", tr("Name")},
                                                         {"recentlyAdded", tr("Recently Added")}};
        for (const auto& [value, title] : sorts) {
            QAction* a = menu->addAction(title);
            a->setCheckable(true);
            a->setChecked(current == QLatin1String(value));
            group->addAction(a);
            const QString v = QString::fromLatin1(value);
            connect(a, &QAction::triggered, this, [this, u, v] {
                layout_.setSort(u->stack, v);
                rebuildStack(*u);
            });
        }
        menu->addSeparator();
        QAction* all = menu->addAction(tr("Apply Layout to All Scenes…"));
        const QStringList ids = allSceneIDs_ ? allSceneIDs_() : QStringList{};
        all->setEnabled(!sceneID_.isEmpty() && !ids.isEmpty());
        connect(all, &QAction::triggered, this, [this, u, ids] {
            layout_.applyStackToAllScenes(sceneID_, u->stack, ids);
        });
    });
    header->addWidget(ui.options);
    layout->addLayout(header);

    auto* scroll = new QScrollArea(tab);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    ui.cardsHost = new QWidget(scroll);
    ui.cardsHost->setObjectName(ui.stack + QStringLiteral("Cards"));
    ui.cards = new QVBoxLayout(ui.cardsHost);
    ui.cards->setContentsMargins(0, 0, 0, 0);
    ui.cards->setSpacing(8);
    ui.empty = new QLabel(ui.cardsHost);
    ui.empty->setWordWrap(true);
    ui.empty->setAlignment(Qt::AlignCenter);
    ui.cards->addWidget(ui.empty);
    ui.cards->addStretch(1);
    scroll->setWidget(ui.cardsHost);
    layout->addWidget(scroll, 1);
    return tab;
}

QList<SceneInspector::CardInfo> SceneInspector::availableCards(const QString& stack) const
{
    QList<CardInfo> out;
    if (stack == QLatin1String("writing")) {
        // ⚠️ Card typeIDs, not ObjectKinds (Apple's `WritingToolCards.swift` / `HistoryCard.swift` / `SourcesCard.swift`).
        out = {{QStringLiteral("history"), tr("History"), {}},
               {QStringLiteral("outline"), tr("Outline"), {}},
               {QStringLiteral("sources"), tr("Sources"), {}},
               {QStringLiteral("tags"), tr("Tags"), {}},
               {QStringLiteral("todo"), tr("To-do"), {}}};
    } else if (bridge_ != nullptr && ObjectKindScope::isLoaded(bridge_)) {
        // ⚠️ DERIVED (the standing rule): one card per WORLD-scoped kind the core lists, typeID `objects.<subdir>` — the
        // Mac's own typeIDs (`objects.characters` …). `source` is project-scoped: its card is the aggregate Sources (C4).
        for (const ObjectKindScope::KindInfo& k : ObjectKindScope::kinds(bridge_)) {
            if (!k.isWorldScoped || k.subdir.isEmpty()) { continue; }
            QString title = k.subdir;
            title[0] = title[0].toUpper();
            out.append({QStringLiteral("objects.") + k.subdir, title, k.kind});
        }
    }
    std::sort(out.begin(), out.end(), [](const CardInfo& a, const CardInfo& b) {
        return a.title.localeAwareCompare(b.title) < 0;   // the + menu by title, as the Mac's
    });
    return out;
}

void SceneInspector::rebuildStack(StackUI& ui)
{
    if (ui.cards == nullptr) { return; }
    const bool writing = ui.stack == QLatin1String("writing");
    // The Writing widgets outlive their cards: park them before the cards go.
    if (writing) {
        for (QWidget* body : std::as_const(writingBodies_)) { body->setParent(parkedBodies_); }
    }
    for (int i = ui.cards->count() - 1; i >= 0; --i) {
        QWidget* w = ui.cards->itemAt(i)->widget();
        if (w != nullptr && w != ui.empty) {
            ui.cards->takeAt(i);
            w->hide();
            w->deleteLater();   // a card's own ✕ may be what is running
        }
    }

    const bool kindsUnread = !writing && (bridge_ == nullptr || !ObjectKindScope::isLoaded(bridge_));
    ui.add->setEnabled(!sceneID_.isEmpty() && !kindsUnread);
    ui.options->setEnabled(!sceneID_.isEmpty());

    QHash<QString, CardInfo> known;
    for (const CardInfo& c : availableCards(ui.stack)) { known.insert(c.type, c); }
    QList<InspectorLayoutStore::CardEntry> entries;
    QList<InspectorLayoutStore::CardEntry> unknown;
    if (!sceneID_.isEmpty() && !kindsUnread) {   // ⚠️ no kinds read: the status line says so; never "unknown cards"
        for (const auto& e : layout_.cards(sceneID_, ui.stack)) {
            (known.contains(e.type) ? entries : unknown).append(e);
        }
    }
    // Apple's `applySort`: Manual keeps the stored order.
    const QString sort = layout_.sort(ui.stack);
    if (sort == QLatin1String("name")) {
        std::stable_sort(entries.begin(), entries.end(), [&](const auto& a, const auto& b) {
            return known.value(a.type).title.localeAwareCompare(known.value(b.type).title) < 0;
        });
    } else if (sort == QLatin1String("recentlyAdded")) {
        std::reverse(entries.begin(), entries.end());   // appended on add, so the last is the newest
    }

    int at = 0;
    bool historyOpen = false;
    // EP-060 SP-243 Q7: a world card's glyph is `inkwyn.<subdir>`, else `inkwyn.<kind>` (characters … but item, artifact) —
    // DERIVED from the kind the core lists, never a restated kind table; a card with neither has none.
    auto kindGlyph = [](const CardInfo& info) {
        for (const QString& n : {QStringLiteral("inkwyn.") + info.type.section(QLatin1Char('.'), 1),
                                 QStringLiteral("inkwyn.") + info.kind}) {
            if (!info.kind.isEmpty() && GlyphIcon::exists(n)) { return GlyphIcon::icon(n); }
        }
        return QIcon();
    };
    auto addCard = [&](const QString& type, const QString& title, bool collapsed, QWidget* body, bool isUnknown,
                       const QIcon& glyph = QIcon()) {
        auto* frame = new QFrame(ui.cardsHost);
        frame->setObjectName(QStringLiteral("card:") + type);
        frame->setFrameShape(QFrame::StyledPanel);
        auto* v = new QVBoxLayout(frame);
        v->setContentsMargins(6, 4, 6, 6);
        v->setSpacing(4);
        auto* h = new QHBoxLayout;
        auto* toggle = new QToolButton(frame);
        toggle->setObjectName(QStringLiteral("cardCollapse"));
        toggle->setAutoRaise(true);
        // Ruling (b), as the Mac's: the chapter chevrons at Small.
        toggle->setIcon(GlyphIcon::icon(collapsed ? QStringLiteral("inkwyn.chapter.collapsed")
                                                  : QStringLiteral("inkwyn.chapter.expanded.automatic"),
                                        GlyphIcon::Drawing::Small));
        toggle->setToolTip(collapsed ? tr("Expand this card") : tr("Collapse this card"));
        toggle->setVisible(!isUnknown);
        // A mark, not a QLabel pixmap: an icon is drawn at each paint, so it follows a theme switch.
        auto* icon = GlyphIcon::mark(QString(), QSize(24, 18), frame);
        icon->setObjectName(QStringLiteral("cardGlyph"));
        icon->setIcon(glyph);
        icon->setVisible(!glyph.isNull());
        auto* label = new QLabel(title, frame);
        QFont f = label->font();
        f.setBold(true);
        label->setFont(f);
        auto* remove = new QToolButton(frame);
        remove->setObjectName(QStringLiteral("cardRemove"));
        remove->setAutoRaise(true);
        remove->setIcon(GlyphIcon::icon(QStringLiteral("inkwyn.close"), GlyphIcon::Drawing::Small));
        remove->setToolTip(tr("Remove this card from the scene"));
        remove->setAccessibleName(tr("Remove %1").arg(title));
        h->addWidget(toggle);
        h->addWidget(icon);
        h->addWidget(label, 1);
        h->addWidget(remove);
        v->addLayout(h);
        if (isUnknown) {
            auto* why = new QLabel(tr("This card isn't available in this version."), frame);
            why->setWordWrap(true);
            v->addWidget(why);
        } else if (body != nullptr) {
            body->setParent(frame);
            body->setVisible(!collapsed);
            v->addWidget(body);
        }
        StackUI* u = &ui;
        connect(toggle, &QToolButton::clicked, this, [this, u, type, collapsed] {
            layout_.setCollapsed(sceneID_, u->stack, type, !collapsed);
            rebuildStack(*u);
        });
        connect(remove, &QToolButton::clicked, this, [this, u, type] {
            layout_.removeCard(sceneID_, u->stack, type);
            rebuildStack(*u);
        });
        ui.cards->insertWidget(at++, frame);
        if (writing && type == QLatin1String("history")) { historyOpen = !collapsed; }
    };
    for (const auto& e : entries) {
        const CardInfo& info = known.value(e.type);
        QWidget* body = writing ? writingBodies_.value(e.type) : objectCardBody(info.kind, info.title, ui.cardsHost);
        addCard(e.type, info.title, e.collapsed, body, false, kindGlyph(info));
    }
    // Apple's AC11: a card this build lacks is REPORTED and removable, never dropped.
    for (const auto& e : unknown) { addCard(e.type, e.type, false, nullptr, true); }
    // The card's collapse IS the History section's open state (it fetches on open); set ONCE, so a rebuild with the
    // card open does not close and re-open it — that would re-fetch on every scene change ([I-0331]).
    if (writing) { historySection_->header()->setChecked(historyOpen); }

    QString emptyText;
    if (sceneID_.isEmpty()) {
        // Worldbuilding's status line already says it; the Writing stack has no other line to.
        emptyText = writing && bridge_ != nullptr && !projectRootPath_.isEmpty() ? tr("No scene selected.") : QString();
    } else if (at == 0 && !kindsUnread) {
        emptyText = writing ? tr("No cards in this stack. Use + to add one.") : tr("No cards yet. Use + to add one.");
    }
    ui.empty->setText(emptyText);
    ui.empty->setVisible(!emptyText.isEmpty());
}

QWidget* SceneInspector::buildPropertiesTab()
{
    // T-0488 — Apple's Properties tab is a FIXED view, not a card stack
    // (`InspectorTab.stack` returns nil for it), showing derived scene facts.
    //
    // ⚠️ Everything here is READ-ONLY IN FACT, not merely styled. QLabel cannot
    // be edited at all, which is the point: I-0148 recorded a disabled SwiftUI
    // `TextEditor` on Apple that was STILL EDITABLE. A read-only state must be
    // ENFORCED by the widget choice, never by an `setEnabled(false)` that a
    // future refactor can quietly flip.
    //
    // ⚠️ Costs NO extra backend call — every value comes from the same
    // `getSceneNotes` result the Writing tab already reads.
    auto* tab = new QWidget;
    auto* outer = new QVBoxLayout(tab);
    outer->setContentsMargins(12, 12, 12, 12);
    outer->setSpacing(8);

    auto* form = new QFormLayout;
    form->setLabelAlignment(Qt::AlignLeft | Qt::AlignTop);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);

    auto makeValue = [tab]() {
        auto* l = new QLabel(tab);
        l->setWordWrap(true);
        // Selectable so a writer can copy a timestamp; still not editable.
        l->setTextInteractionFlags(Qt::TextSelectableByMouse);
        return l;
    };

    propTitle_    = makeValue();
    propWords_    = makeValue();
    propChars_    = makeValue();
    propCreated_  = makeValue();
    propModified_ = makeValue();
    propLinks_    = makeValue();

    form->addRow(tr("Title"),         propTitle_);
    form->addRow(tr("Words"),         propWords_);
    form->addRow(tr("Characters"),    propChars_);
    form->addRow(tr("Created"),       propCreated_);
    form->addRow(tr("Last modified"), propModified_);
    form->addRow(tr("Links"),         propLinks_);
    outer->addLayout(form);

    originBox_ = new QWidget(tab);   // SP-311 Q8
    originBox_->setObjectName(QStringLiteral("sceneOrigin"));
    auto* ol = new QVBoxLayout(originBox_);
    ol->setContentsMargins(0, 8, 0, 8);
    auto* begun = new QLabel(tr("Begun from"), originBox_);
    QFont bold = begun->font();
    bold.setBold(true);
    begun->setFont(bold);
    originSays_ = makeValue();
    originAway_ = new QLabel(tr("Not available: the work is not in the Keep or the Trunk, or cannot be reached."), originBox_);
    originAway_->setWordWrap(true);
    originLook_ = new QPushButton(tr("See It in the Spyglass"), originBox_);
    originLook_->setAutoDefault(false);
    connect(originLook_, &QPushButton::clicked, this, [this] {
        lookAtOrigin()(origin_, this, [this, asked = origin_](bool there) {
            if (there || asked != origin_) { return; }
            originLook_->hide();
            originAway_->show();
        });
    });
    ol->addWidget(begun);
    ol->addWidget(originSays_);
    ol->addWidget(originAway_);
    ol->addWidget(originLook_, 0, Qt::AlignLeft);
    outer->addWidget(originBox_);
    showOrigin({});

    // T-0647: Project, then one section per bound world — the same sections as Apple's.
    propProject_ = makeValue();
    propProject_->setObjectName(QStringLiteral("propertiesProject"));
    propProject_->setTextFormat(Qt::RichText);
    outer->addWidget(propProject_);
    outer->addStretch(1);

    propStatus_ = new QLabel(tab);
    propStatus_->setWordWrap(true);
    propStatus_->setEnabled(false);
    outer->addWidget(propStatus_);

    return tab;
}

void SceneInspector::setContext(ScriviBridge* bridge, const QString& projectRootPath)
{
    setContext(bridge, projectRootPath, std::nullopt);
}

void SceneInspector::setContext(ScriviBridge* bridge, const QString& projectRootPath, const QVariantMap& layoutRead,
                                bool layoutFailed)
{
    setContext(bridge, projectRootPath, std::make_optional(std::make_pair(layoutRead, layoutFailed)));
}

void SceneInspector::setContext(ScriviBridge* bridge, const QString& projectRootPath,
                                const std::optional<std::pair<QVariantMap, bool>>& layoutRead)
{
    bridge_          = bridge;
    projectRootPath_ = projectRootPath;
    // The scene is set separately, by whichever hook reports the active scene.
    sceneID_.clear();
    entries_.clear();
    worldNames_.clear();
    // ⚠️ I-0182: cleared HERE, on a PROJECT change, because another project's
    // package paths are not ours. ⚠️ It is deliberately NOT cleared on a failed
    // reload -- that is precisely when it is the only readable identity we have.
    worldPaths_.clear();
    loadError_.clear();
    if (fileInfoRoot_ != projectRootPath) {   // [SP-293] T-0663: once per project, before the writer's first save
        fileInfoRoot_ = projectRootPath;
        fileInfo_.clear();
        lastMetrics_.clear();
        AsyncCall::run<QVariantMap>(
            this, [projectRootPath]() { return ScriviBridge::getProjectFileInfo(projectRootPath); },
            [this, projectRootPath](const QVariantMap& f) {
                if (projectRootPath != fileInfoRoot_) { return; }
                fileInfo_ = f;
                renderProject();
            },
            {});
    }

    // T-0486: restore the PROJECT's tab selection. ⚠️ Loading the layout must not
    // itself look like a writer choosing a tab, or opening a project would
    // rewrite the file with the value it just read — so the signal is blocked.
    // ✅ T-0537: THROUGH THE CORE. ⛔ The store no longer opens the file itself.
    if (layoutRead) {
        layout_.load(bridge_, projectRootPath, layoutRead->first, layoutRead->second);
    } else {
        layout_.load(bridge_, projectRootPath);
    }
    if (tabs_ != nullptr) {
        const QSignalBlocker block(tabs_);
        tabs_->setCurrentIndex(tabIndex(layout_.selectedTab()));
    }

    rebuildStack(writingStack_);
    rebuildTree();
    loadSceneNotes();
}

void SceneInspector::setScene(const QString& sceneID)
{
    if (sceneID == sceneID_) {
        return;   // scroll traffic re-reports the same scene constantly
    }
    // ⚠️ Flush BEFORE the scene changes. The Writing tab commits on focus-out,
    // and clicking from a note straight into another scene never fires that —
    // so without this the edit is lost. Same shape as I-0119 on Apple, where a
    // draft completed at a scene boundary attached to the wrong scene.
    flushPendingEdits();

    sceneID_ = sceneID;
    // [SP-234] Q3 (Apple's I-0119): a draft left at a scene BOUNDARY asks — never while writing within a scene. Queued, so
    // the caret move that changed the scene finishes first. An untouched draft has nothing to lose, and just closes.
    if (draft_ && draft_->originSceneID != sceneID_) {
        if ((draft_->isNew() && !draft_->name.trimmed().isEmpty()) || (!draft_->isNew() && draft_->hasUnsavedChanges())) {
            QTimer::singleShot(0, this, [this] { promptUnfinishedDraft(); });
        } else {
            draft_.reset();
        }
    }
    historySection_->setScene(sceneID);   // a re-filter only ([I-0331])
    rebuildStack(writingStack_);          // [SP-233]: each scene has its own cards
    reload();   // ✅ SP-197: the notes come in the same read
}

void SceneInspector::forgetScene(const QString& sceneID)
{
    if (!sceneID.isEmpty() && sceneID == sceneID_) {
        sceneID_.clear();
    }
}

// I-0193 (SP-124): the three core reads below, GATHERED ON A WORKER THREAD.
//
// ⚠️ ALL THREE can touch a world's volume, so all three must move -- not just the
// obvious `listWorlds`. `listEdgesFor` resolves each endpoint's world through
// RelationshipStore -> WorldStore::resolve, and `listObjects` reports each
// object's world the same way. Moving only `listWorlds` would have left the
// freeze in place and looked like a fix.
//
// ⚠️ This runs on a WORKER THREAD: C ABI calls and locals ONLY. No widgets, no
// models, no member writes. Everything it learns comes back in this struct and is
// applied on the UI thread by `applyReload`.
//
// ✅ SP-197 (EP-052 S3): ONE call now — `loadSceneInspector`, the notes included, so a click or a scroll into a scene makes
// no file operation on the UI thread at all (the notes were its last two, Background Writes v0.2 §1b).
struct SceneInspector::ReloadPayload {
    QVariantMap edgesResult;
    QVariantMap objectsResult;
    QVariantMap worldsResult;
    QVariantMap notesResult;
    QVariantMap metricsResult;   // T-0647; empty when the call failed (the last figures stay)
    QVariantMap citationsResult;   // [SP-236]: only when the Sources card is in the scene's Writing stack
    bool citationsFailed = true;
    bool edgesFailed   = true;
    bool objectsFailed = true;
    bool worldsFailed  = true;
    bool notesFailed   = true;
    qint64 revision    = -1;
};

void SceneInspector::reload()
{
    entries_.clear();
    loadError_.clear();
    indexUnreadable_ = false;

    if (bridge_ == nullptr || projectRootPath_.isEmpty()) {
        rebuildTree();
        return;
    }
    if (sceneID_.isEmpty()) {
        rebuildTree();
        return;
    }

    // ✅ SP-197 Q2: the last scene's contents stay, dimmed and taking no edits, while the read is out; "Loading…" after
    // 400 ms. (⚠️ The Writing fields take no edits IN FACT: `loadingNotes_` blocks every commit, so an old scene's notes
    // can never be written into this one.)
    const int generation = ++reloadGeneration_;
    loadingNotes_ = true;
    setWritingEnabled(false);
    if (worldStack_.cardsHost != nullptr) { worldStack_.cardsHost->setEnabled(false); }
    QTimer::singleShot(400, this, [this, generation] {
        if (generation == reloadGeneration_) { setReadCue(tr("Loading…")); }
    });
    if (readInFlight_) {
        rereadWanted_ = true;
        return;
    }
    startRead();
}

void SceneInspector::startRead()
{
    if (bridge_ == nullptr || projectRootPath_.isEmpty() || sceneID_.isEmpty()) {
        return;
    }
    readInFlight_ = true;
    rereadWanted_ = false;

    // ⚠️ Captured BY VALUE for the worker. `bridge_` is a raw pointer owned by the
    // UI thread, but the C ABI it wraps is call-thread-safe and the bridge holds
    // no mutable state across a call except the failure flag, which is PER THREAD
    // (SP-173 D5): read here on the worker, it is the worker's own last call, and
    // it is copied into the payload before returning.
    // ✅ [I-0309]: …and the worker builds its OWN bridge from this handle: the window owning `bridge_` can be closed while
    // the worker is still parked on an unreachable volume.
    const WorkerBridge::Handle bridgeHandle = WorkerBridge::handleFor(bridge_);
    const QString root   = projectRootPath_;
    const QString scene  = sceneID_;
    const int generation = reloadGeneration_;
    const bool citations = wantsCitations();
    // A slow read is waited for, never abandoned: the writer is told, and the cards fill when it lands.
    QTimer::singleShot(AsyncCall::kDefaultTimeoutMs, this, [this, generation] {
        if (readInFlight_ && generation == reloadGeneration_) {
            setReadCue(tr("Still reading this scene — the project may be on a slow or unreachable volume."));
        }
    });

    AsyncCall::run<ReloadPayload>(
        this,
        [bridgeHandle, root, scene, citations]() -> ReloadPayload {
            WorkerBridge bridge(bridgeHandle);
            ReloadPayload p;
            const QVariantMap all = bridge->loadSceneInspector(root, scene, citations);
            if (bridge->lastCallFailed()) { return p; }   // every part failed
            p.revision = bridge->lastRevision();
            auto part = [&all](const char* key, QVariantMap& out, bool& failed) {
                failed = all.contains(QLatin1String(key) + QLatin1String("Error"));
                out = all.value(QLatin1String(key)).toMap();
            };
            part("edges",   p.edgesResult,   p.edgesFailed);
            part("objects", p.objectsResult, p.objectsFailed);
            part("worlds",  p.worldsResult,  p.worldsFailed);
            part("notes",   p.notesResult,   p.notesFailed);
            if (citations) { part("citations", p.citationsResult, p.citationsFailed); }
            return p;
        },
        [this, scene, root, generation](const ReloadPayload& p) {
            readInFlight_ = false;
            // ⚠️ The active scene may have changed while we waited. Applying a
            // stale payload would show one scene's objects under another's name.
            if (rereadWanted_) { return startRead(); }
            if (scene != sceneID_ || generation != reloadGeneration_) { return; }
            // D4: the project changed since it was read — read again. shortcut: after 3 lost races the last read is
            // applied anyway, since autosave can bump the revision faster than a slow share answers.
            if (p.revision >= 0 && reloadAttempts_ < 2 && bridge_ != nullptr
                && bridge_->projectRevision(root) != p.revision) {
                ++reloadAttempts_;
                return startRead();
            }
            reloadAttempts_ = 0;
            ++reloadGeneration_;   // the "Loading…" cue is moot
            setReadCue({});
            if (worldStack_.cardsHost != nullptr) { worldStack_.cardsHost->setEnabled(true); }
            applyReload(p);
            applySources(p);
            applyNotes(p.notesResult, p.notesFailed);
            applyMetrics(p);   // the scene's Links now; the project's figures when readMetrics() lands
            readMetrics();
        },
        [this, scene, generation]() {
            readInFlight_ = false;   // shortcut: the parked worker may still hold the lock; the next read waits behind it
            if (rereadWanted_) { return startRead(); }
            if (scene != sceneID_ || generation != reloadGeneration_) { return; }
            ++reloadGeneration_;
            reloadAttempts_ = 0;
            setReadCue({});
            if (worldStack_.cardsHost != nullptr) { worldStack_.cardsHost->setEnabled(true); }
            applyNotes({}, true, tr("This scene's notes are taking longer than expected to read — the project may be "
                                    "on a disconnected or unreachable volume. Nothing has been lost."));
            // ⚠️ HONEST, and NOT a claim about the data. The world may be
            // perfectly intact on a volume we cannot reach -- saying anything
            // stronger invites the destructive remedies I-0115 warns about.
            loadError_ = tr("This scene's objects are taking longer than expected "
                            "to read — a world may be on a disconnected or "
                            "unreachable volume. Nothing has been lost.");
            entries_.clear();
            rebuildTree();
        }, AsyncCall::kProjectOpenTimeoutMs);   // a backstop only: a slow read is waited for (above)
}

// [I-0337] T-0647's project figures, read on their own once the cards are filled: they used to ride the scene's read, so
// every card waited for a whole-project count (1.4 s over the share). A stale answer is still the project's — it is applied.
void SceneInspector::readMetrics()
{
    if (bridge_ == nullptr || projectRootPath_.isEmpty() || metricsInFlight_) { return; }
    metricsInFlight_ = true;
    const WorkerBridge::Handle bridgeHandle = WorkerBridge::handleFor(bridge_);
    const QString root = projectRootPath_;
    AsyncCall::run<ReloadPayload>(
        this,
        [bridgeHandle, root]() -> ReloadPayload {
            WorkerBridge bridge(bridgeHandle);
            ReloadPayload p;
            p.metricsResult = bridge->getProjectMetrics(root);
            return p;
        },
        [this, root](const ReloadPayload& p) {
            metricsInFlight_ = false;
            if (root == projectRootPath_) { applyMetrics(p); }   // edgesFailed stays true: the scene's Links are kept
        },
        [this] { metricsInFlight_ = false; }, AsyncCall::kProjectOpenTimeoutMs);
}

void SceneInspector::setReadCue(const QString& text)
{
    if (readCue_ == nullptr) { return; }
    readCue_->setText(text);
    readCue_->setVisible(!text.isEmpty());
    ThemeColours::applyTextColour(readCue_, ThemeColours::deemphasised(readCue_->palette()));
}

void SceneInspector::applyReload(const ReloadPayload& payload)
{
    entries_.clear();
    loadError_.clear();
    indexUnreadable_ = false;

    // 1 — the SCENE's edges. Each carries its far endpoint already resolved,
    //     including the label projected for THIS endpoint.
    const QVariantMap& edgesResult = payload.edgesResult;
    // ⚠️ An empty map does NOT mean "no edges". JsonDoc::appendToArray creates
    // the "edges" key only when there is a first element to push, so a scene with
    // no edges produces {"ok":true,"result":{}} — byte-identical to what
    // parseEnvelope returns for a FAILED call. Testing isEmpty() here would
    // report every objectless scene as unreadable, which is the same
    // silent-conflation of states, just inverted. Ask the bridge which it was.
    if (payload.edgesFailed) {
        loadError_ = tr("This scene's objects could not be read.");
        rebuildTree();
        return;
    }

    // 2 — one object listing per load (not a lookup per edge), which also carries
    //     each object's world. Kind filter empty = every kind.
    QSet<QString> knownIDs;
    QHash<QString, QString> worldByObjectID;
    QHash<QString, QString> imageByObjectID;
    indexUnreadable_ = false;
    const QVariantMap& objectsResult = payload.objectsResult;
    const bool objectsReadable = !payload.objectsFailed;
    indexUnreadable_ = !objectsReadable;
    if (objectsReadable) {
        const QVariantList objects = objectsResult.value(QStringLiteral("objects")).toList();
        for (const QVariant& o : objects) {
            const QVariantMap m = o.toMap();
            const QString objectID = m.value(QStringLiteral("objectID")).toString();
            if (objectID.isEmpty()) {
                continue;
            }
            knownIDs.insert(objectID);
            worldByObjectID.insert(objectID, m.value(QStringLiteral("worldID")).toString());
            imageByObjectID.insert(objectID, m.value(QStringLiteral("imagePath")).toString());
        }
    }
    // ⚠️ A failed listing is NOT fatal — the edges already carry enough to draw
    // every row — but it MUST NOT be allowed to look like an empty scene. With
    // knownIDs empty, the confirmation filter below would drop every non-pending
    // edge and the panel would report "no objects are linked to this scene",
    // which is a false claim about the writer's data, not a degraded one. When
    // the index is unreadable the filter is skipped and every edge is drawn from
    // what the graph says.

    // 3 — bound worlds, so a pending world can be NAMED rather than warned about
    //     anonymously.
    const QVariantMap& worldsResult = payload.worldsResult;
    if (!payload.worldsFailed) {
        worldNames_.clear();
        worlds_.clear();
        const QVariantList worlds = worldsResult.value(QStringLiteral("worlds")).toList();
        for (const QVariant& w : worlds) {
            const QVariantMap m = w.toMap();
            const QString wid = m.value(QStringLiteral("worldID")).toString();
            worldNames_.insert(wid, m.value(QStringLiteral("displayName")).toString());
            worlds_.append({wid, m.value(QStringLiteral("displayName")).toString(), m.value(QStringLiteral("status")).toString()});
            // ⚠️ I-0182: remember WHERE we looked, not just what it is called.
            // `lastKnownPackagePath` is carried regardless of status (T-0419), so
            // this is populated on the healthy pass and is still true later, when
            // the volume is gone and the name is what we can no longer read.
            const QString pkg = m.value(QStringLiteral("lastKnownPackagePath")).toString();
            if (!pkg.isEmpty()) { worldPaths_.insert(wid, pkg); }
        }
        // ⚠️ I-0193: hand the names to EditorShell so writerFacingError() can NAME
        // a world without calling the core. ✅ Only on success -- see the signal's
        // declaration: a failed read must not clear names that are still true.
        emit worldNamesResolved(worldNames_);
    }

    const QVariantList edges = edgesResult.value(QStringLiteral("edges")).toList();
    for (const QVariant& e : edges) {
        const QVariantMap m = e.toMap();

        Entry entry;
        entry.edgeID        = m.value(QStringLiteral("edgeID")).toString();
        entry.objectID      = m.value(QStringLiteral("otherID")).toString();
        entry.kind          = m.value(QStringLiteral("otherKind")).toString();
        entry.displayName   = m.value(QStringLiteral("otherDisplayName")).toString();
        // ⚠️ READ, never recompute. The core resolved this label for the scene we
        // asked about; deriving direction in Qt is a known trap for this Epic.
        entry.label         = m.value(QStringLiteral("label")).toString();
        entry.sortIndex     = m.value(QStringLiteral("sortIndex")).toDouble();
        entry.worldID       = m.value(QStringLiteral("otherWorldID")).toString();
        entry.pending       = m.value(QStringLiteral("otherPending")).toBool();
        entry.pendingStatus = m.value(QStringLiteral("otherWorldStatus")).toString();

        if (entry.objectID.isEmpty()) {
            continue;
        }
        // ⚠️ A pending endpoint is ABSENT from the object listing (its world is
        // away), so it cannot be confirmed against the index — and dropping it
        // would silently hide it, which §7.2 forbids. It is admitted on the edge's
        // own cached `otherKind` instead.
        const bool known = knownIDs.contains(entry.objectID);
        if (objectsReadable && !known && !entry.pending) {
            // Neither in the index nor claimed pending: the core does not vouch
            // for this endpoint as an object. A scene-to-scene edge lands here
            // legitimately — this tab lists OBJECTS. Only applied when the index
            // was actually READ; see above.
            continue;
        }
        if (entry.kind.isEmpty()) {
            continue;   // nothing to group it under
        }
        // A confirmed object's world comes from the index, which is authoritative;
        // the edge's copy is the binding's cache and is only what we have when the
        // world is away.
        if (known) {
            entry.worldID = worldByObjectID.value(entry.objectID, entry.worldID);
            entry.imagePath = imageByObjectID.value(entry.objectID);
        }
        entries_.append(entry);
    }

    rebuildTree();
}

QWidget* SceneInspector::objectCardBody(const QString& kind, const QString& title, QWidget* parent)
{
    QList<Entry> rows;
    for (const Entry& e : entries_) {
        if (e.kind == kind) { rows.append(e); }
    }
    // [SP-234] The card's body: its error, its rows (or "none"), the draft, then Add <Kind>… and New (Apple's order).
    auto* body = new QWidget(parent);
    body->setObjectName(QStringLiteral("objectCardBody"));
    auto* column = new QVBoxLayout(body);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(4);
    if (!objectError_.isEmpty() && objectErrorKind_ == kind) {
        auto* error = new QLabel(objectError_, body);
        error->setObjectName(QStringLiteral("objectError"));
        error->setWordWrap(true);
        ThemeColours::applyTextColour(error, ThemeColours::attention(error->palette()));
        column->addWidget(error);
    }
    if (rows.isEmpty()) {
        // ⛔ [I-0262]: "no … in this scene yet" is a claim only a SUCCESSFUL read can make.
        auto* none = new QLabel(loadError_.isEmpty() ? tr("No %1 in this scene yet.").arg(title.toLower()) : QString(),
                                body);
        none->setWordWrap(true);
        ThemeColours::applyTextColour(none, ThemeColours::deemphasised(none->palette()));
        column->addWidget(none);
    } else {
    // The STACK's sort, handed to every card (C6; Apple's `ObjectCardModel.sorted`). Manual is the graph's sortIndex
    // (Object Model §5.2) with the name as a stable tiebreak; Recently Added is the edges' order reversed.
    const QString sort = layout_.sort(QStringLiteral("worldbuilding"));
    if (sort == QLatin1String("name")) {
        std::stable_sort(rows.begin(), rows.end(), [](const Entry& a, const Entry& b) {
            return a.displayName.localeAwareCompare(b.displayName) < 0;
        });
    } else if (sort == QLatin1String("recentlyAdded")) {
        std::reverse(rows.begin(), rows.end());
    } else {
        std::stable_sort(rows.begin(), rows.end(), [](const Entry& a, const Entry& b) {
            if (a.sortIndex != b.sortIndex) { return a.sortIndex < b.sortIndex; }
            return a.displayName.localeAwareCompare(b.displayName) < 0;
        });
    }

    auto* tree = new QTreeWidget(body);
    tree->setObjectName(QStringLiteral("objectRows"));
    tree->setHeaderHidden(true);
    tree->setColumnCount(2);   // the row, then its ⊖ (Apple's per-row Remove from Scene)
    tree->header()->setStretchLastSection(false);
    tree->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    tree->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    tree->setIconSize(QSize(kThumb, kThumb));
    tree->setRootIsDecorated(false);
    tree->setUniformRowHeights(true);
    tree->setSelectionMode(QAbstractItemView::SingleSelection);
    tree->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);   // the stack scrolls, not each card
    // T-0482: the context menu is a FIRST-CLASS path to open, not a convenience duplicate of the double-click; and
    // itemActivated covers Return/Enter — the same open with no pointer at all.
    tree->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(tree, &QTreeWidget::itemDoubleClicked, this, &SceneInspector::onItemActivated);
    connect(tree, &QTreeWidget::itemActivated, this, &SceneInspector::onItemActivated);
    connect(tree, &QTreeWidget::customContextMenuRequested, this, &SceneInspector::onContextMenuRequested);

    for (const Entry& e : rows) {
        auto* item = new QTreeWidgetItem(tree);

        // ✅ THE RELATIONSHIP LABEL IS ON EVERY ROW, as Apple renders it (`ObjectCard.swift`, name then label);
        // I-0180 was CLOSED 2026-10-03 as NOT A DEFECT. The label is the core's projection for the SCENE, and with
        // writer-defined relation types it is what tells rows apart.
        const QString rowText = e.label.isEmpty()
                                    ? e.displayName
                                    : tr("%1 — %2").arg(e.displayName, e.label);
        item->setText(0, rowText);
        // ⚠️ I-0173: in a narrow panel the row ELIDES and the relationship becomes unreadable; a tooltip carries the
        // full text. The name stays the LEADING text, so this supplements a readable row (Apple's T-0389).
        item->setToolTip(0, rowText);
        item->setData(0, kRoleObjectID, e.objectID);
        item->setData(0, kRoleKind,     e.kind);
        item->setData(0, kRoleWorldID,  e.worldID);
        item->setData(0, kRolePending,  e.pending);
        item->setData(0, kRoleDisplayName, e.displayName);
        item->setData(0, kRoleEdgeID,   e.edgeID);
        item->setData(0, kRoleImagePath, e.imagePath);
        // A6: the object's image when the core has one; a row without one is unchanged (no blank gap, as Apple's).
        if (!e.imagePath.isEmpty() && !e.pending) {   // a pending row shows the warning glyph instead (below)
            if (thumbnails_.contains(e.imagePath)) {
                item->setIcon(0, QIcon(thumbnails_.value(e.imagePath)));
            } else {
                loadThumbnail(e.imagePath);
            }
        }
        auto* minus = new QToolButton(tree);
        minus->setObjectName(QStringLiteral("objectRemove"));
        minus->setAutoRaise(true);
        minus->setText(QStringLiteral("⊖"));
        minus->setAccessibleName(e.pending ? tr("Remove %1 from scene — unavailable").arg(e.displayName)
                                           : tr("Remove %1 from scene").arg(e.displayName));
        minus->setToolTip(e.pending ? tr("Held pending — this object's world is %1.").arg(writerDescription(e.pendingStatus))
                                    : tr("Remove from scene"));
        minus->setEnabled(!e.pending);
        tree->setItemWidget(item, 1, minus);
        connect(minus, &QToolButton::clicked, this, [this, item] { removeFromScene(item); });
        if (e.pending) {
            // ⚠️ Shown, named, and not modifiable — never hidden. The sentence
            // in the status line below names the world; this marks the row.
            item->setText(0, e.displayName);
            item->setIcon(0, GlyphIcon::icon(QStringLiteral("inkwyn.warnings")));   // EP-060 SP-243 Q6: was "⚠ " in the text
            // Both facts, not one replacing the other: a pending row still
            // needs its full label readable (I-0173).
            item->setToolTip(0, tr("%1\n\nHeld pending — this object's world is %2.")
                                    .arg(rowText, writerDescription(e.pendingStatus)));
        }
    }
    // Q2: Rename… is F2 on the selected row (and in the row's menu); a single click only selects.
    tree->installEventFilter(this);   // F2 — see eventFilter
    // Every row shown: the stack scrolls, so a card is as tall as its rows.
    tree->setFixedHeight(tree->sizeHintForRow(0) * rows.size() + 2 * tree->frameWidth() + 2);
    column->addWidget(tree);
    }

    if (draft_ && draft_->kind == kind) { column->addWidget(draftEditor(body)); }

    auto* buttons = new QHBoxLayout;
    auto* add = new QToolButton(body);
    add->setObjectName(QStringLiteral("objectAdd"));
    add->setAutoRaise(true);
    add->setText(tr("+ Add %1…").arg(title));
    connect(add, &QToolButton::clicked, this, [this, kind, title] { openPicker(kind, title); });
    buttons->addWidget(add);
    if (!draft_) {
        auto* create = new QToolButton(body);
        create->setObjectName(QStringLiteral("objectNew"));
        create->setAutoRaise(true);
        create->setText(tr("New %1").arg(singular(title)));
        // The writing-as author is adopted on load; until the bridge has an identity, nothing can be authored.
        const bool ready = bridge_ != nullptr && bridge_->ready();
        create->setEnabled(ready);
        create->setToolTip(ready ? tr("Create a new %1 in place").arg(singular(title).toLower())
                                 : tr("Identity is still starting up."));
        connect(create, &QToolButton::clicked, this, [this, kind, title] { startDraft(kind, title, QString()); });
        buttons->addWidget(create);
    }
    buttons->addStretch(1);
    column->addLayout(buttons);
    return body;
}

// ---- [SP-234] The object verbs on a card ----------------------------------------------------------------------------

QString SceneInspector::singular(const QString& title)
{
    return title.endsWith(QLatin1Char('s')) ? title.chopped(1) : title;   // Apple's `singularTitle`
}

bool SceneInspector::kindIsWorldScoped(const QString& kind) const
{
    for (const auto& k : ObjectKindScope::kinds(bridge_)) {
        if (k.kind == kind) { return k.isWorldScoped; }
    }
    return false;
}

QString SceneInspector::originSceneLabel() const
{
    // Apple's: the draft's origin, named ONLY when it is not the scene on screen (I-0119).
    if (!draft_ || draft_->originSceneID.isEmpty() || draft_->originSceneID == sceneID_) { return {}; }
    const QStringList all = allSceneIDs_ ? allSceneIDs_() : QStringList{};
    const qsizetype i = all.indexOf(draft_->originSceneID);
    return i >= 0 ? tr("Scene %1").arg(i + 1) : tr("another scene");
}

void SceneInspector::startDraft(const QString& kind, const QString& title, const QString& name)
{
    if (draft_ || sceneID_.isEmpty()) { return; }
    Draft d;
    d.kind = kind;
    d.title = title;
    d.name = name;
    d.originSceneID = sceneID_;
    if (kindIsWorldScoped(kind)) {   // Apple's `defaultWorldID`: the first AVAILABLE world
        for (const WorldInfo& w : std::as_const(worlds_)) {
            if (WorldStatusText::isAvailable(w.status)) { d.worldID = w.worldID; break; }
        }
    }
    draft_ = d;
    focusDraft_ = true;
    objectError_.clear();
    rebuildStack(worldStack_);
}

void SceneInspector::startRename(QTreeWidgetItem* item)
{
    if (item == nullptr || draft_ || item->data(0, kRolePending).toBool()) { return; }   // a pending row is not editable
    const QString kind = item->data(0, kRoleKind).toString();
    QString title;
    for (const CardInfo& c : availableCards(QStringLiteral("worldbuilding"))) {
        if (c.kind == kind) { title = c.title; }
    }
    Draft d;
    d.kind = kind;
    d.title = title;
    d.objectID = item->data(0, kRoleObjectID).toString();
    d.name = d.originalName = item->data(0, kRoleDisplayName).toString();
    d.worldID = item->data(0, kRoleWorldID).toString();   // I-0142: the object's ACTUAL world
    d.originSceneID = sceneID_;
    draft_ = d;
    focusDraft_ = true;
    objectError_.clear();
    rebuildStack(worldStack_);
}

QWidget* SceneInspector::draftEditor(QWidget* parent)
{
    // Apple's `ObjectDraftEditor`: in the card, never a dialog (§4.6).
    auto* frame = new QFrame(parent);
    frame->setObjectName(QStringLiteral("objectDraft"));
    frame->setFrameShape(QFrame::StyledPanel);
    frame->setFrameShadow(QFrame::Sunken);
    auto* v = new QVBoxLayout(frame);
    v->setContentsMargins(6, 6, 6, 6);
    v->setSpacing(4);

    auto* head = new QHBoxLayout;
    auto* mode = new QLabel(draft_->isNew() ? tr("New") : tr("Editing"), frame);
    ThemeColours::applyTextColour(mode, ThemeColours::deemphasised(mode->palette()));
    head->addWidget(mode);
    head->addStretch(1);
    const QString origin = originSceneLabel();
    if (!origin.isEmpty()) {
        auto* forScene = new QLabel(tr("for: %1").arg(origin), frame);
        forScene->setObjectName(QStringLiteral("draftOrigin"));
        ThemeColours::applyTextColour(forScene, ThemeColours::attention(forScene->palette()));
        head->addWidget(forScene);
    }
    v->addLayout(head);

    auto* name = new QLineEdit(draft_->name, frame);
    name->setObjectName(QStringLiteral("draftName"));
    name->setPlaceholderText(tr("Name"));
    v->addWidget(name);

    const bool worldScoped = kindIsWorldScoped(draft_->kind);
    QComboBox* worldBox = nullptr;
    if (worldScoped) {
        if (!draft_->isNew()) {
            auto* world = new QLabel(tr("World  %1").arg(worldDisplayName(draft_->worldID)), frame);
            world->setToolTip(tr("An object cannot be moved between worlds."));
            v->addWidget(world);
        } else if (worlds_.isEmpty()) {
            auto* none = new QLabel(tr("No world yet — add one from the Worlds menu first."), frame);
            none->setWordWrap(true);
            v->addWidget(none);
        } else {
            worldBox = new QComboBox(frame);
            worldBox->setObjectName(QStringLiteral("draftWorld"));
            for (const WorldInfo& w : std::as_const(worlds_)) { worldBox->addItem(w.name, w.worldID); }
            worldBox->setCurrentIndex(std::max(0, worldBox->findData(draft_->worldID)));
            draft_->worldID = worldBox->currentData().toString();
            connect(worldBox, &QComboBox::currentIndexChanged, this, [this, worldBox] {
                if (draft_) { draft_->worldID = worldBox->currentData().toString(); }
            });
            v->addWidget(worldBox);
        }
    }

    auto* row = new QHBoxLayout;
    auto* commit = new QPushButton(frame);
    commit->setObjectName(QStringLiteral("draftCommit"));
    const QString base = draft_->isNew() ? tr("Create") : tr("Save");
    commit->setText(origin.isEmpty() ? base : tr("%1 in %2").arg(base, origin));
    auto* exit = new QPushButton(frame);
    exit->setObjectName(QStringLiteral("draftExit"));
    row->addWidget(commit);
    row->addWidget(exit);
    row->addStretch(1);
    v->addLayout(row);

    // The buttons follow what is typed: Create needs a name (and a world); the exit says whether work would be lost.
    auto refresh = [this, commit, exit, worldScoped] {
        if (!draft_) { return; }
        const bool needsWorld = worldScoped && draft_->isNew() && draft_->worldID.isEmpty();
        commit->setEnabled(!draft_->name.trimmed().isEmpty() && !needsWorld && bridge_ != nullptr && bridge_->ready()
                           && !promptShown_ && !writingDraft_);
        const bool unsaved = draft_->isNew() ? !draft_->name.trimmed().isEmpty() : draft_->hasUnsavedChanges();
        exit->setText(unsaved ? (draft_->isNew() ? tr("Discard") : tr("Revert"))
                              : (draft_->isNew() ? tr("Cancel") : tr("Done")));
        exit->setToolTip(unsaved ? (draft_->isNew() ? tr("Discard this new %1 without creating it.")
                                                          .arg(singular(draft_->title).toLower())
                                                    : tr("Revert your changes and stop editing. The object is not deleted."))
                                 : (draft_->isNew() ? tr("Close without creating anything.")
                                                    : tr("Stop editing. Nothing is changed and nothing is deleted.")));
    };
    refresh();
    connect(name, &QLineEdit::textEdited, this, [this, refresh](const QString& text) {
        if (draft_) { draft_->name = text; }
        refresh();
    });
    connect(name, &QLineEdit::returnPressed, commit, &QPushButton::click);
    connect(commit, &QPushButton::clicked, this, [this] { commitDraft(); });
    connect(exit, &QPushButton::clicked, this, [this] { discardDraft(); });
    if (focusDraft_) {
        focusDraft_ = false;
        QTimer::singleShot(0, name, [name] { name->setFocus(); });
    }
    return frame;
}

void SceneInspector::discardDraft()
{
    if (writingDraft_) { return; }
    draft_.reset();
    objectError_.clear();   // Apple's I-0126: the notice goes with the draft
    rebuildStack(worldStack_);
}

void SceneInspector::commitDraft()
{
    if (!draft_ || writingDraft_ || bridge_ == nullptr || !bridge_->ready()) { return; }
    const Draft d = *draft_;
    const QString name = d.name.trimmed();
    if (name.isEmpty()) { return; }
    const QString root = projectRootPath_;
    // ⚠️ I-0119: the edge goes to the scene the draft STARTED in, never to the one on screen.
    const QString toScene = d.originSceneID.isEmpty() ? sceneID_ : d.originSceneID;
    // The draft stays until the write lands (Apple's: cleared on success only), so a failure keeps what was typed.
    writingDraft_ = true;
    rebuildStack(worldStack_);
    if (d.isNew()) {
        runObjectWrite(d.kind, [root, d, name, toScene](ScriviBridge& b) -> QString {
            const QString type = relationTypeToScene(b, root, d.kind);
            if (type.isEmpty()) {
                return QObject::tr("This project has no relationship type that links a %1 to a scene.")
                    .arg(singular(d.title).toLower());
            }
            const QString objectID = b.createObject(root, d.kind, name, QString(), d.worldID)
                                         .value(QStringLiteral("objectID")).toString();
            if (b.lastCallFailed() || objectID.isEmpty()) { return QObject::tr("“%1” could not be created.").arg(name); }
            b.createEdge(root, objectID, toScene, type, QString());
            if (b.lastCallFailed()) {
                // ✅ Unlinked objects are normal: keep it, and say exactly what happened.
                return QObject::tr("“%1” was created, but could not be added to the scene. Use Add to add it.").arg(name);
            }
            return {};
        });
    } else {
        runObjectWrite(d.kind, [root, d, name](ScriviBridge& b) -> QString {
            // Patch displayName in the object's own JSON, never reconstruct it: every field this build does not know
            // about survives (Apple's `rename`).
            const QVariantMap opened = b.openObject(root, d.kind, d.objectID, d.worldID);
            const QString json = opened.value(QStringLiteral("objectJson")).toString();
            QJsonObject object = QJsonDocument::fromJson(json.toUtf8()).object();
            if (b.lastCallFailed() || object.isEmpty()) { return QObject::tr("“%1” could not be read.").arg(d.originalName); }
            object.insert(QStringLiteral("displayName"), name);
            b.saveObject(root, d.kind, QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Compact)));
            return b.lastCallFailed() ? QObject::tr("“%1” could not be renamed.").arg(d.originalName) : QString();
        });
    }
}

void SceneInspector::removeFromScene(QTreeWidgetItem* item)
{
    if (item == nullptr || item->data(0, kRolePending).toBool()) { return; }   // the graph is frozen toward an absent world
    const QString edgeID = item->data(0, kRoleEdgeID).toString();
    if (edgeID.isEmpty()) { return; }
    const QString root = projectRootPath_;
    // ⚠️ The EDGE only: the object survives, unlinked, and Add offers it again. Never spelled "Delete".
    runObjectWrite(item->data(0, kRoleKind).toString(), [root, edgeID](ScriviBridge& b) -> QString {
        b.deleteEdge(root, edgeID);
        return b.lastCallFailed() ? QObject::tr("This link could not be removed.") : QString();
    });
}

void SceneInspector::runObjectWrite(const QString& kind, std::function<QString(ScriviBridge&)> work)
{
    if (bridge_ == nullptr) { return; }
    const WorkerBridge::Handle handle = WorkerBridge::handleFor(bridge_);
    AsyncCall::run<QString>(
        this,
        [handle, work]() -> QString {
            WorkerBridge bridge(handle);
            QString pendingWorld;   // a refusal toward an absent world reads as protection, not failure
            QObject::connect(&*bridge, &ScriviBridge::errorOccurred, [&pendingWorld](int, const QString& message) {
                if (message.contains(QLatin1String("worldUnavailable"))) { pendingWorld = message; }
            });
            const QString error = work(*bridge);
            if (!error.isEmpty() && !pendingWorld.isEmpty()) {
                return QObject::tr("This link is held pending — its world is unavailable. Reconnect the world to change it.");
            }
            return error;
        },
        [this, kind](const QString& error) {
            objectError_ = error;
            objectErrorKind_ = kind;
            if (writingDraft_ && error.isEmpty()) { draft_.reset(); }
            writingDraft_ = false;
            reload();   // the cards show what the core now holds
        },
        [this, kind] {
            objectError_ = tr("This change is taking longer than expected — the project may be on a slow or unreachable "
                              "volume. It will appear when it lands.");
            objectErrorKind_ = kind;
            if (writingDraft_) { draft_.reset(); }   // the write is still going: committing again would make a second
            writingDraft_ = false;
            rebuildStack(worldStack_);
        }, AsyncCall::kProjectOpenTimeoutMs);
}

void SceneInspector::promptUnfinishedDraft()
{
    if (!draft_ || promptShown_) { return; }
    promptShown_ = true;
    const Draft d = *draft_;
    const QString name = d.name.trimmed();
    const QString kindWord = singular(d.title).toLower();
    const QString label = name.isEmpty() ? tr("This %1").arg(kindWord) : tr("“%1”").arg(name);
    auto* box = new QMessageBox(this);
    box->setObjectName(QStringLiteral("unfinishedDraftPrompt"));
    box->setAttribute(Qt::WA_DeleteOnClose);
    box->setIcon(QMessageBox::Question);
    box->setWindowTitle(tr("Unfinished %1").arg(kindWord));
    box->setText(tr("Unfinished %1").arg(kindWord));
    box->setInformativeText(d.isNew()
        ? tr("%1 hasn't been created yet. Creating it now files it against the scene you were just in, not the one you're "
             "viewing. Discarding makes it disappear — no %2 and no link are saved.").arg(label, kindWord)
        : tr("%1 has unsaved changes. Reverting undoes your edits; the %2 itself stays exactly as it was.")
              .arg(label, kindWord));
    QPushButton* commit = box->addButton(d.isNew() ? tr("Create in Previous Scene") : tr("Save Changes"),
                                         QMessageBox::AcceptRole);
    QPushButton* keep = box->addButton(tr("Keep Editing"), QMessageBox::RejectRole);
    QPushButton* discard = box->addButton(d.isNew() ? tr("Discard New %1").arg(singular(d.title)) : tr("Revert Changes"),
                                          QMessageBox::DestructiveRole);
    box->setDefaultButton(keep);
    box->setEscapeButton(keep);
    connect(box, &QMessageBox::buttonClicked, this, [this, commit, discard](QAbstractButton* clicked) {
        promptShown_ = false;
        if (clicked == commit) {
            commitDraft();
        } else if (clicked == discard) {
            discardDraft();
        } else {
            focusDraft_ = true;
            rebuildStack(worldStack_);   // Keep Editing: the draft, naming the scene it will be filed in
        }
    });
    box->open();
    rebuildStack(worldStack_);   // the editor's own Create is disabled while the prompt is up (I-0119)
}

void SceneInspector::openPicker(const QString& kind, const QString& title)
{
    if (bridge_ == nullptr || projectRootPath_.isEmpty() || sceneID_.isEmpty()) { return; }
    // Apple's `ObjectPickerView`: every object of the kind, across every world, grouped by world; those already in the
    // scene ticked and disabled; Create new… hands what was typed to the in-card draft.
    QSet<QString> already;
    for (const Entry& e : std::as_const(entries_)) {
        if (e.kind == kind) { already.insert(e.objectID); }
    }
    auto* dialog = new QDialog(this);
    dialog->setObjectName(QStringLiteral("objectPicker"));
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle(tr("Add %1").arg(title));
    auto* v = new QVBoxLayout(dialog);
    auto* search = new QLineEdit(dialog);
    search->setObjectName(QStringLiteral("pickerSearch"));
    search->setPlaceholderText(tr("Search all worlds…"));
    v->addWidget(search);
    QStringList names = worldNames_.values();
    std::sort(names.begin(), names.end());
    auto* scope = new QLabel(!kindIsWorldScoped(kind) ? tr("%1 belong to this project, not to a world.").arg(title)
                             : names.isEmpty()        ? tr("%1 live in a world — add one from the Worlds menu.").arg(title)
                                                      : tr("%1 live in a world: %2.").arg(title, names.join(QStringLiteral(", "))),
                             dialog);
    scope->setWordWrap(true);
    ThemeColours::applyTextColour(scope, ThemeColours::deemphasised(scope->palette()));
    v->addWidget(scope);
    auto* list = new QTreeWidget(dialog);
    list->setObjectName(QStringLiteral("pickerList"));
    list->setHeaderHidden(true);
    list->setRootIsDecorated(false);
    list->setMinimumHeight(180);
    v->addWidget(list);
    auto* status = new QLabel(tr("Loading…"), dialog);
    status->setObjectName(QStringLiteral("pickerStatus"));
    ThemeColours::applyTextColour(status, ThemeColours::deemphasised(status->palette()));
    v->addWidget(status);
    auto* create = new QPushButton(tr("Create new…"), dialog);
    create->setObjectName(QStringLiteral("pickerCreateNew"));
    v->addWidget(create, 0, Qt::AlignLeft);
    auto objects = std::make_shared<QVariantList>();

    auto fill = [this, list, status, search, objects, already, title] {
        list->clear();
        const QString q = search->text().trimmed();
        QMap<QString, QList<QVariantMap>> byWorld;   // "" (the project's own) sorts first
        for (const QVariant& o : std::as_const(*objects)) {
            const QVariantMap m = o.toMap();
            if (q.isEmpty() || m.value(QStringLiteral("displayName")).toString().contains(q, Qt::CaseInsensitive)) {
                byWorld[m.value(QStringLiteral("worldID")).toString()].append(m);
            }
        }
        for (auto it = byWorld.begin(); it != byWorld.end(); ++it) {
            if (!it.key().isEmpty()) {
                auto* head = new QTreeWidgetItem(list, {worldDisplayName(it.key())});
                head->setFlags(Qt::NoItemFlags);
                QFont f = head->font(0);
                f.setBold(true);
                head->setFont(0, f);
            }
            std::sort(it->begin(), it->end(), [](const QVariantMap& a, const QVariantMap& b) {
                return a.value(QStringLiteral("displayName")).toString()
                           .localeAwareCompare(b.value(QStringLiteral("displayName")).toString()) < 0;
            });
            for (const QVariantMap& m : std::as_const(*it)) {
                const QString id = m.value(QStringLiteral("objectID")).toString();
                const bool linked = already.contains(id);
                // Adding it again would be refused as a duplicate by the core (AC21): say so before the click.
                auto* item = new QTreeWidgetItem(list, {linked ? tr("%1  ✓").arg(m.value(QStringLiteral("displayName")).toString())
                                                               : m.value(QStringLiteral("displayName")).toString()});
                item->setData(0, kRoleObjectID, id);
                if (linked) {
                    item->setFlags(Qt::NoItemFlags);
                    item->setToolTip(0, tr("Already in this scene."));
                }
            }
        }
        status->setText(byWorld.isEmpty() ? (objects->isEmpty() ? tr("No %1 in this project yet.").arg(title.toLower())
                                                                 : tr("No match."))
                                          : QString());
        status->setVisible(!status->text().isEmpty());
    };
    connect(search, &QLineEdit::textChanged, dialog, [fill, search, create] {
        const QString typed = search->text().trimmed();
        create->setText(typed.isEmpty() ? QObject::tr("Create new…") : QObject::tr("Create “%1”…").arg(typed));
        fill();
    });
    connect(create, &QPushButton::clicked, dialog, [this, dialog, search, kind, title] {
        const QString typed = search->text().trimmed();
        dialog->close();
        startDraft(kind, title, typed);   // never creates anything itself (§4.6)
    });
    const QString root = projectRootPath_;
    const QString scene = sceneID_;
    auto pick = [this, dialog, kind, root, scene](QTreeWidgetItem* item) {
        if (item == nullptr || !(item->flags() & Qt::ItemIsEnabled)) { return; }
        const QString objectID = item->data(0, kRoleObjectID).toString();
        if (objectID.isEmpty()) { return; }
        dialog->close();
        runObjectWrite(kind, [root, scene, kind, objectID](ScriviBridge& b) -> QString {
            const QString type = relationTypeToScene(b, root, kind);
            if (type.isEmpty()) { return QObject::tr("This project has no relationship type that links this kind to a scene."); }
            // ⚠️ One edge, never two: the inverse is a read-time label (Object Model §5.2).
            b.createEdge(root, objectID, scene, type, QString());
            return b.lastCallFailed() ? QObject::tr("It could not be added to the scene.") : QString();
        });
    };
    connect(list, &QTreeWidget::itemClicked, dialog, pick);
    connect(list, &QTreeWidget::itemActivated, dialog, pick);

    const WorkerBridge::Handle handle = WorkerBridge::handleFor(bridge_);
    QPointer<QDialog> guard(dialog);
    AsyncCall::run<QVariantList>(
        this,
        [handle, root, kind]() -> QVariantList {
            WorkerBridge bridge(handle);
            return bridge->listObjects(root, kind).value(QStringLiteral("objects")).toList();
        },
        [guard, objects, fill](const QVariantList& listed) {
            if (guard.isNull()) { return; }
            *objects = listed;
            fill();
        },
        [guard, status] {
            if (!guard.isNull()) { status->setText(QObject::tr("The objects are taking longer than expected to read — a world "
                                                               "may be on a disconnected or unreachable volume.")); }
        }, AsyncCall::kProjectOpenTimeoutMs);
    dialog->resize(340, 380);
    dialog->open();
    search->setFocus();
}

void SceneInspector::loadThumbnail(const QString& path)
{
    if (thumbnailsLoading_.contains(path)) { return; }
    thumbnailsLoading_.insert(path);
    // Decoded on a worker (Apple's `Task.detached`): an image read can touch a slow volume.
    AsyncCall::run<QImage>(
        this,
        [path]() -> QImage {
            const QImage image(path);
            return image.isNull() ? QImage{}
                                  : image.scaled(kThumb, kThumb, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation)
                                        .copy(0, 0, kThumb, kThumb);
        },
        [this, path](const QImage& image) {
            thumbnailsLoading_.remove(path);
            if (image.isNull()) { return; }   // no file, or not an image: the row stays as it is
            thumbnails_.insert(path, QPixmap::fromImage(image));
            // Set on the rows already drawn — a rebuild would take the focus from a draft being typed.
            for (QTreeWidget* tree : findChildren<QTreeWidget*>(QStringLiteral("objectRows"))) {
                for (int i = 0; i < tree->topLevelItemCount(); ++i) {
                    QTreeWidgetItem* item = tree->topLevelItem(i);
                    if (item->data(0, kRoleImagePath).toString() == path && !item->data(0, kRolePending).toBool()) {
                        item->setIcon(0, QIcon(thumbnails_.value(path)));
                    }
                }
            }
        },
        [this, path] { thumbnailsLoading_.remove(path); });
}

void SceneInspector::rebuildTree()
{
    if (worldStack_.cards == nullptr) {
        return;
    }
    rebuildStack(worldStack_);

    // ---- The explained state (T-0483) -----------------------------------
    // Four conditions, four sentences. None of them is a blank panel.

    if (bridge_ == nullptr || projectRootPath_.isEmpty()) {
        setStatusLine(tr("No project open."), false);
        return;
    }
    if (!loadError_.isEmpty()) {
        setStatusLine(loadError_, true);
        return;
    }
    if (sceneID_.isEmpty()) {
        setStatusLine(tr("No scene selected."), false);
        return;
    }
    if (!ObjectKindScope::isLoaded(bridge_)) {
        // ⚠️ The kind table is the app's only source of kind scope. If the core
        // never answered, say so — an empty list here would read as "this project
        // has no objects", which is a different and false claim.
        setStatusLine(tr("Object kinds could not be read from ScriviCore."), true);
        return;
    }

    // Pending: one line per distinct world, so a scene holding entries from two
    // absent worlds reports both rather than blaming whichever sorted first.
    QHash<QString, QPair<QString, int>> pendingByWorld;   // worldID → (status, count)
    for (const Entry& e : entries_) {
        if (!e.pending) {
            continue;
        }
        auto& slot = pendingByWorld[e.worldID];
        if (slot.first.isEmpty()) {
            slot.first = e.pendingStatus;
        }
        slot.second += 1;
    }

    QStringList sentences;
    if (indexUnreadable_) {
        // ⚠️ Distinct from every other state here: the rows below came from the
        // graph alone, unconfirmed against the object index. Say so rather than
        // presenting them as verified — and rather than presenting an empty list
        // as an empty scene.
        sentences << tr("The object index could not be read; "
                        "this list is unconfirmed.");
    }
    QStringList pendingWorlds = pendingByWorld.keys();
    std::sort(pendingWorlds.begin(), pendingWorlds.end());
    for (const QString& worldID : pendingWorlds) {
        const QPair<QString, int> info = pendingByWorld.value(worldID);
        const QString name = worldDisplayName(worldID);
        const QString world = name.isEmpty() ? tr("That world")
                                             : tr("World “%1”").arg(name);
        const QString links = info.second == 1
                                  ? tr("This link is")
                                  : tr("These %1 links are").arg(info.second);
        // ⚠️ Never implies the links are gone — they are HELD, which is the
        // guarantee the writer most needs to know.
        sentences << tr("%1 is %2. %3 held pending.")
                         .arg(world, writerDescription(info.first), links);
    }

    setStatusLine(sentences.join(QStringLiteral(" ")), !pendingByWorld.isEmpty());
}

void SceneInspector::setStatusLine(const QString& text, bool warning)
{
    if (status_ == nullptr) {
        return;
    }
    status_->setText(text);
    status_->setVisible(!text.isEmpty());
    // Muted for an ordinary empty state; a warning colour when something is
    // actually wrong. The SENTENCE carries the meaning either way — colour alone
    // is never the signal.
    // ⚠️ I-0186: DERIVED, never a named palette role. `palette(link-visited)`
    // resolved to MAGENTA under both Yaru themes, and the muted branch's
    // `setEnabled(false)` below is itself theme-dependent. See ThemeColours.hpp.
    ThemeColours::applyTextColour(
        status_, warning ? ThemeColours::attention(status_->palette())
                         : ThemeColours::deemphasised(status_->palette()));
    // ⚠️ I-0186: previously `setEnabled(false)` was used to MUTE the ordinary
    // state. That routes the label through the palette's DISABLED group, which
    // overrides the colour set above and is itself theme-dependent — the same
    // class of bug. The colour above now carries the emphasis, so the widget
    // stays enabled and its text stays selectable.
    status_->setEnabled(true);
}

QString SceneInspector::writerDescription(const QString& statusName)
{
    // ⚠️ HOISTED to WorldStatusText (SP-127, T-0492) when the Worlds dialog became
    // a second reader. The wording lives in ONE place now; this stays only as the
    // call site the inspector already had.
    return WorldStatusText::writerDescription(statusName);
}

QString SceneInspector::worldDisplayName(const QString& worldID)
{
    if (worldID.isEmpty()) {
        return {};
    }
    const QString name = worldNames_.value(worldID);
    if (!name.isEmpty()) { return name; }

    // ⚠️ I-0182. The ORIGINAL comment here read: "Falling back to the ID is
    // deliberate: an unnamed world is still better than an unattributed
    // warning." ✅ That reasoning is sound for a world that was NEVER named --
    // ⚠️ but it is WRONG in the case that actually reaches this line.
    //
    // ⚠️ `worldNames_` is filled ONLY when `listWorlds` SUCCEEDS (see applyReload).
    // When the volume is down that call FAILS, the map is EMPTY, and every
    // pending world fell through to its raw `worldID` -- ⚠️ so a writer whose
    // share had just died read `World "world_01a0011f-af73-..." is offline`,
    // a UUID in the very sentence whose job is to explain the outage.
    // ⚠️ Found by the USER on the REAL RIG (SP-127 live pass, 2026-09-01).
    //
    // ✅ The package's FOLDER NAME is a far better fallback, and we have it
    // WITHOUT the volume: `lastKnownPackagePath` is where resolution LOOKED,
    // carried regardless of status (T-0419/[I-0137]) and cached here on the last
    // healthy read. ⚠️ It is the name the WRITER chose for the package, so
    // "Eskandar.inkwynworld" identifies the world to the person reading the
    // message in a way a UUID never can.
    const QString pkg = worldPaths_.value(worldID);
    if (!pkg.isEmpty()) {
        // ⚠️ The FOLDER NAME, not the whole path: the status line is one line in
        // a narrow panel, and a six-segment absolute path would swamp the
        // sentence it is meant to clarify. Suffix stripped -- ".inkwynworld" is
        // machinery, and the writer named the thing before it.
        QString leaf = QFileInfo(pkg).fileName();
        if (leaf.endsWith(QStringLiteral(".inkwynworld"), Qt::CaseInsensitive)) {
            leaf.chop(QStringLiteral(".inkwynworld").size());
        }
        if (!leaf.isEmpty()) { return leaf; }
    }

    // ⚠️ LAST resort, and now genuinely last: no cached name, no cached path.
    // Returning the ID keeps the warning ATTRIBUTED, which the original comment
    // was right about -- it is only wrong as a FIRST fallback.
    return worldID;
}

bool SceneInspector::eventFilter(QObject* watched, QEvent* event)
{
    // ⚠️ The ONLY reliable commit point for a QTextEdit. QLineEdit has
    // editingFinished; QTextEdit has nothing equivalent, so focus-out is where
    // an edit becomes a save.
    //
    // ⚠️ Deliberately NOT textChanged: that would write to disk on every
    // keystroke. And deliberately not only-on-scene-change: a writer who types a
    // note and clicks into the manuscript never changes scene, so the note would
    // sit in the widget and be discarded on the next load.
    if (event != nullptr && event->type() == QEvent::FocusOut) {
        if (watched == outlineEdit_) {
            onOutlineEdited();
        } else if (watched == todoEdit_) {
            onTodoEdited();
        }
    }
    // [SP-234] Q2: F2 renames the selected row. A key filter, not a QShortcut: it needs no active window to match.
    if (event != nullptr && event->type() == QEvent::KeyPress && static_cast<QKeyEvent*>(event)->key() == Qt::Key_F2) {
        if (auto* tree = qobject_cast<QTreeWidget*>(watched); tree != nullptr && tree->objectName() == QLatin1String("objectRows")) {
            startRename(tree->currentItem());
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

void SceneInspector::loadSceneNotes()
{
    // ⚠️ ONE read feeds BOTH the Writing and Properties tabs — they are two
    // views of the same `getSceneNotes` result, so reading twice would be waste.
    loadingNotes_ = true;

    auto clearAll = [this](const QString& why) {
        if (tagsBody_)     { newTag_->clear(); showTags({}); }
        if (outlineEdit_)  { outlineEdit_->clear(); }
        if (todoEdit_)     { todoEdit_->clear(); }
        loadedOutline_.clear();
        loadedTodo_.clear();
        for (QLabel* l : {propTitle_, propWords_, propChars_, propCreated_, propModified_}) {
            if (l) { l->clear(); }
        }
        showOrigin({});
        // ⚠️ Never leave both tabs blank and silent — the same rule T-0483
        // applies to the object list applies here.
        if (writingStatus_) { writingStatus_->setText(why); }
        if (propStatus_)    { propStatus_->setText(why); }
    };

    const bool haveContext = bridge_ != nullptr && !projectRootPath_.isEmpty();
    if (!haveContext) {
        clearAll(tr("No project open."));
        setWritingEnabled(false);
        loadingNotes_ = false;
        return;
    }
    if (sceneID_.isEmpty()) {
        clearAll(tr("No scene selected."));
        setWritingEnabled(false);
        loadingNotes_ = false;
        return;
    }

    // ✅ SP-197: a scene's notes arrive with its one read (`reload`), off the UI thread.
    reload();
}

void SceneInspector::applyNotes(const QVariantMap& notes, bool failed, const QString& why)
{
    loadingNotes_ = true;
    if (failed) {
        // ⚠️ Distinguish "could not read" from "nothing written yet" — an empty
        // outline and an unreadable scene must never look the same. And DISABLE
        // editing: writing into fields we could not load would overwrite notes
        // we never saw.
        if (tagsBody_)     { newTag_->clear(); showTags({}); }
        if (outlineEdit_)  { outlineEdit_->clear(); }
        if (todoEdit_)     { todoEdit_->clear(); }
        loadedOutline_.clear();
        loadedTodo_.clear();
        for (QLabel* l : {propTitle_, propWords_, propChars_, propCreated_, propModified_}) {
            if (l) { l->clear(); }
        }
        showOrigin({});
        const QString line = why.isEmpty() ? tr("This scene's notes could not be read.") : why;
        if (writingStatus_) { writingStatus_->setText(line); }
        if (propStatus_)    { propStatus_->setText(line); }
        setWritingEnabled(false);
        loadingNotes_ = false;
        return;
    }
    setWritingEnabled(true);

    // --- Writing tab ------------------------------------------------------
    QStringList tags;
    for (const QVariant& t : notes.value(QStringLiteral("tags")).toList()) {
        tags << t.toString();
    }
    if (tagsBody_) { showTags(tags); }

    if (outlineEdit_) {
        outlineEdit_->setPlainText(notes.value(QStringLiteral("outline")).toString());
        loadedOutline_ = outlineEdit_->toPlainText();
    }

    if (todoEdit_) {
        QStringList lines;
        for (const QVariant& v : notes.value(QStringLiteral("todo")).toList()) {
            const QVariantMap item = v.toMap();
            const QString text = item.value(QStringLiteral("text")).toString();
            lines << (item.value(QStringLiteral("done")).toBool()
                          ? QStringLiteral("[x] ") + text
                          : text);
        }
        todoEdit_->setPlainText(lines.join(QStringLiteral("\n")));
        loadedTodo_ = todoEdit_->toPlainText();
    }
    if (writingStatus_) { writingStatus_->clear(); }

    // --- Properties tab ---------------------------------------------------
    // ⚠️ DERIVED values only. Nothing here is editable, and nothing here is
    // recomputed in Qt — the counts are the core's.
    if (propTitle_)    { propTitle_->setText(notes.value(QStringLiteral("title")).toString()); }
    if (propWords_)    { propWords_->setText(QString::number(notes.value(QStringLiteral("wordCount")).toInt())); }
    if (propChars_)    { propChars_->setText(QString::number(notes.value(QStringLiteral("characterCount")).toInt())); }
    if (propCreated_) {
        const QString by = notes.value(QStringLiteral("createdByDisplayName")).toString();
        const QString at = notes.value(QStringLiteral("createdAt")).toString();
        propCreated_->setText(by.isEmpty() ? at : tr("%1 — %2").arg(at, by));
    }
    if (propModified_) {
        const QString by = notes.value(QStringLiteral("modifiedByDisplayName")).toString();
        const QString at = notes.value(QStringLiteral("modifiedAt")).toString();
        propModified_->setText(by.isEmpty() ? at : tr("%1 — %2").arg(at, by));
    }
    if (propStatus_) { propStatus_->clear(); }
    showOrigin(notes.value(QStringLiteral("origin")).toMap());

    loadingNotes_ = false;
}

SceneInspector::LookAtOrigin& SceneInspector::lookAtOrigin()
{
    static LookAtOrigin look;
    return look;
}

// "From The Road · Chapter 3, 4 Dec 2026"
void SceneInspector::showOrigin(const QVariantMap& origin)
{
    if (originBox_ == nullptr || (origin == origin_ && !origin.isEmpty())) { return; }   // the same scene read again: what is said of it stands
    origin_ = origin;
    originBox_->setVisible(!origin.isEmpty());
    originAway_->hide();
    originLook_->setVisible(bool(lookAtOrigin()));
    if (origin.isEmpty()) { return; }
    const QString work = origin.value(QStringLiteral("workTitle")).toString();
    QStringList place{work.isEmpty() ? tr("Untitled") : work};
    for (const char* key : {"chapterTitle", "sceneTitle"}) {
        if (const QString s = origin.value(QLatin1String(key)).toString(); !s.isEmpty()) { place += s; }
    }
    const QDateTime at = QDateTime::fromString(origin.value(QStringLiteral("takenAt")).toString(), Qt::ISODateWithMs);
    const QString says = place.join(QStringLiteral(" · "));
    originSays_->setTextFormat(Qt::PlainText);
    originSays_->setText(at.isValid() ? tr("From %1, %2").arg(says, QLocale().toString(at.toLocalTime().date(), QStringLiteral("d MMM yyyy")))
                                      : tr("From %1").arg(says));
}

void SceneInspector::applyMetrics(const ReloadPayload& p)
{
    if (propLinks_ && !p.edgesFailed) {
        propLinks_->setText(QLocale().toString(p.edgesResult.value(QStringLiteral("edges")).toList().size()));
    }
    if (!propProject_ || p.metricsResult.isEmpty()) { return; }
    lastMetrics_ = p.metricsResult;
    renderProject();
}

void SceneInspector::renderProject()
{
    if (!propProject_ || lastMetrics_.isEmpty()) { return; }
    const QLocale loc;
    const QVariantMap& m = lastMetrics_;
    auto num = [&loc](const QVariant& v) { return loc.toString(v.toLongLong()); };
    QString html;
    auto section = [&html](const QString& title, const QList<QPair<QString, QString>>& rows) {
        html += QStringLiteral("<p><b>%1</b></p><table>").arg(title.toHtmlEscaped());
        for (const auto& [label, value] : rows) {
            html += QStringLiteral("<tr><td>%1&nbsp;&nbsp;</td><td>%2</td></tr>")
                        .arg(label.toHtmlEscaped(), value.toHtmlEscaped());
        }
        html += QStringLiteral("</table>");
    };
    const QVariantMap links = m.value(QStringLiteral("links")).toMap();
    QList<QPair<QString, QString>> rows = {
        {tr("Folder"),      QFileInfo(projectRootPath_).fileName()},
        {tr("Location"),    projectRootPath_},   // [SP-293] T-0663: which package is open — a copy and its original look alike
    };
    // T-0663 Q1–Q3, Q5: Created, Last modified before this session, Size — "Unknown" when the walk gave up.
    const auto when = [&loc](const QString& iso) {
        const QDateTime t = QDateTime::fromString(iso, Qt::ISODate);
        return t.isValid() ? loc.toString(t.toLocalTime(), QLocale::ShortFormat) : iso;
    };
    if (fileInfo_.isEmpty()) {
        rows.append({tr("Size"), tr("Reading…")});
    } else {
        if (const QString c = fileInfo_.value(QStringLiteral("createdAt")).toString(); !c.isEmpty()) { rows.append({tr("Created"), when(c)}); }
        const bool complete = fileInfo_.value(QStringLiteral("complete")).toBool();
        const QString modified = fileInfo_.value(QStringLiteral("lastModified")).toString();
        rows.append({tr("Last modified before this session"), complete && !modified.isEmpty() ? when(modified) : tr("Unknown")});
        rows.append({tr("Size"), complete ? tr("≈ %1 on disk").arg(loc.formattedDataSize(
                                                fileInfo_.value(QStringLiteral("sizeBytes")).toLongLong(), 1, QLocale::DataSizeSIFormat))
                                          : tr("Unknown")});
    }
    rows += QList<QPair<QString, QString>>{
        {tr("Scenes"),      num(m.value(QStringLiteral("sceneCount")))},
        {tr("Chapters"),    num(m.value(QStringLiteral("chapterCount")))},
        {tr("Links"),       num(links.value(QStringLiteral("total")))},
        {tr("World links"), num(links.value(QStringLiteral("world")))},
    };
    const QVariantMap history = m.value(QStringLiteral("history")).toMap();
    if (history.value(QStringLiteral("open")).toBool()) {
        rows.append({tr("History"), tr("%1 steps · %2").arg(num(history.value(QStringLiteral("steps"))),
                                                              loc.formattedDataSize(history.value(QStringLiteral("bytes")).toLongLong(),
                                                                                    1, QLocale::DataSizeSIFormat))});
    }
    section(tr("Project"), rows);
    for (const QVariant& wv : m.value(QStringLiteral("worlds")).toList()) {
        const QVariantMap w = wv.toMap();
        QString name = w.value(QStringLiteral("displayName")).toString();
        if (name.isEmpty()) { name = w.value(QStringLiteral("worldID")).toString(); }
        const QString title = w.value(QStringLiteral("fromCache")).toBool()
            ? tr("World — %1 (unavailable; last known)").arg(name) : tr("World — %1").arg(name);
        QList<QPair<QString, QString>> kinds;
        if (const QString path = w.value(QStringLiteral("path")).toString(); !path.isEmpty()) { kinds.append({tr("Location"), path}); }   // T-0663 Q4
        kinds.append({tr("Objects"), num(w.value(QStringLiteral("total")))});
        for (const QVariant& kv : w.value(QStringLiteral("kinds")).toList()) {
            const QVariantMap k = kv.toMap();
            QString kind = k.value(QStringLiteral("kind")).toString();
            if (!kind.isEmpty()) { kind[0] = kind[0].toUpper(); }
            kinds.append({kind, num(k.value(QStringLiteral("count")))});
        }
        section(title, kinds);
    }
    propProject_->setText(html);
}

void SceneInspector::setWritingEnabled(bool on)
{
    // ⚠️ The Writing fields are genuinely disabled when the scene could not be
    // read — not merely styled. Typing into a field we failed to load would
    // save over notes we never saw.
    if (tagsBody_)    { tagsBody_->setEnabled(on); }
    if (outlineEdit_) { outlineEdit_->setReadOnly(!on); }
    if (todoEdit_)    { todoEdit_->setReadOnly(!on); }
}

void SceneInspector::flushPendingEdits()
{
    if (loadingNotes_ || bridge_ == nullptr || sceneID_.isEmpty()) {
        return;
    }
    // The two QTextEdits have no editingFinished signal, so their commit happens
    // here and on focus-out. Tags are written as each is added or removed.
    onOutlineEdited();
    onTodoEdited();
}

void SceneInspector::showTags(const QStringList& tags)
{
    tags_ = tags;
    QLayout* flow = tagChips_->layout();
    while (QLayoutItem* item = flow->takeAt(0)) {
        // ⚠️ deleteLater: a chip's own ✕ is still inside its click handler when the chips are rebuilt.
        if (QWidget* old = item->widget()) { old->hide(); old->setObjectName(QString()); old->deleteLater(); }
        delete item;
    }
    for (const QString& tag : tags_) {
        auto* chip = new QFrame(tagChips_);
        chip->setObjectName(QStringLiteral("tagChip"));
        chip->setProperty("tag", tag);
        chip->setFrameShape(QFrame::StyledPanel);
        auto* row = new QHBoxLayout(chip);
        row->setContentsMargins(7, 2, 2, 2);
        row->setSpacing(2);
        auto* name = new QLabel(tag, chip);
        name->setTextFormat(Qt::PlainText);
        row->addWidget(name);
        auto* x = new QToolButton(chip);
        x->setIcon(GlyphIcon::icon(QStringLiteral("inkwyn.close"), GlyphIcon::Drawing::Small));
        x->setAutoRaise(true);
        x->setFocusPolicy(Qt::StrongFocus);   // Tab reaches it, Space presses it
        x->setToolTip(tr("Remove the tag “%1”").arg(tag));
        x->setAccessibleName(x->toolTip());
        connect(x, &QToolButton::clicked, this, [this, tag] {
            QStringList left = tags_;
            left.removeAll(tag);
            newTag_->setFocus();   // the focus would go with the chip
            saveTags(left);
        });
        row->addWidget(x);
        flow->addWidget(chip);
        chip->show();
    }
    noTags_->setVisible(tags_.isEmpty());
    tagChips_->setVisible(!tags_.isEmpty());
}

void SceneInspector::addTag()
{
    const QString tag = newTag_->text().trimmed();
    if (tag.isEmpty() || tags_.contains(tag)) { newTag_->clear(); return; }
    if (saveTags(tags_ + QStringList{tag})) { newTag_->clear(); }
}

// Shown only once written: a tag that could not be saved is not shown as if it were.
bool SceneInspector::saveTags(const QStringList& tags)
{
    if (loadingNotes_ || bridge_ == nullptr || sceneID_.isEmpty()) { return false; }
    bridge_->setSceneTags(projectRootPath_, sceneID_,
                          QString::fromUtf8(QJsonDocument(QJsonArray::fromStringList(tags)).toJson(QJsonDocument::Compact)));
    if (bridge_->lastCallFailed()) { return false; }
    showTags(tags);
    return true;
}

void SceneInspector::onOutlineEdited()
{
    if (loadingNotes_ || bridge_ == nullptr || sceneID_.isEmpty() || outlineEdit_ == nullptr) {
        return;
    }
    const QString text = outlineEdit_->toPlainText();
    if (text == loadedOutline_) {
        return;   // ✅ [I-0315]: unchanged — nothing to write
    }
    bridge_->setSceneOutline(projectRootPath_, sceneID_, text);
    if (!bridge_->lastCallFailed()) {
        loadedOutline_ = text;
    }
}

void SceneInspector::onTodoEdited()
{
    if (loadingNotes_ || bridge_ == nullptr || sceneID_.isEmpty() || todoEdit_ == nullptr) {
        return;
    }
    // One item per line; a leading "[x] " (or "[X] ") marks it done. ⚠️ A blank
    // line is DROPPED rather than stored as an empty todo — otherwise every
    // stray Return would accumulate an invisible item.
    const QString text = todoEdit_->toPlainText();
    if (text == loadedTodo_) {
        return;   // ✅ [I-0315]: unchanged — nothing to write
    }
    QJsonArray arr;
    const QStringList lines = text.split(QLatin1Char('\n'));
    for (const QString& raw : lines) {
        QString line = raw.trimmed();
        if (line.isEmpty()) { continue; }
        bool done = false;
        if (line.startsWith(QLatin1String("[x] "), Qt::CaseInsensitive)) {
            done = true;
            line = line.mid(4).trimmed();
        }
        if (line.isEmpty()) { continue; }
        QJsonObject item;
        item.insert(QStringLiteral("text"), line);
        item.insert(QStringLiteral("done"), done);
        arr.append(item);
    }
    bridge_->setSceneTodo(projectRootPath_, sceneID_,
                          QString::fromUtf8(QJsonDocument(arr).toJson(QJsonDocument::Compact)));
    if (!bridge_->lastCallFailed()) {
        loadedTodo_ = text;
    }
}

void SceneInspector::onItemActivated(QTreeWidgetItem* item, int column)
{
    Q_UNUSED(column);
    if (item == nullptr) {
        return;
    }
    const QString objectID = item->data(0, kRoleObjectID).toString();
    if (objectID.isEmpty()) {
        // A kind heading. Toggling it is the useful thing a double-click can do
        // here, and it keeps the gesture from feeling dead.
        item->setExpanded(!item->isExpanded());
        return;
    }

    // [SP-235] B3: a PENDING row opens too. The detail view names the object and explains its world is away, and it does
    // not call the core for it (the read would wait on a dead volume) — this replaces the status-line refusal (T-0482).
    emit openObjectRequested(item->data(0, kRoleKind).toString(), objectID, item->data(0, kRoleWorldID).toString(),
                             item->data(0, kRoleDisplayName).toString(), item->data(0, kRolePending).toBool());
}

void SceneInspector::onContextMenuRequested(const QPoint& pos)
{
    auto* tree = qobject_cast<QTreeWidget*>(sender());
    if (tree == nullptr) {
        return;
    }
    QTreeWidgetItem* item = tree->itemAt(pos);
    if (item == nullptr) {
        return;
    }
    const QString objectID = item->data(0, kRoleObjectID).toString();
    if (objectID.isEmpty()) {
        return;   // a kind heading has nothing to open
    }

    // ⚠️ T-0482: this is a SEPARATE route to the same outcome, and it is verified
    // separately. On Apple, AC7's two halves needed four Issues before the second
    // one worked (feedback_verify_each_half_separately).
    QMenu menu(tree);
    QAction* open = menu.addAction(tr("View Detail"));   // [SP-235] Q6: Apple's word; a pending row opens read-only (B3)
    const bool pending = item->data(0, kRolePending).toBool();
    if (pending) {
        // The graph is frozen toward an unavailable world: the link verbs are disabled AND EXPLAINED.
        menu.addSeparator();
        QAction* why = menu.addAction(tr("Held pending — its world is unavailable"));
        why->setEnabled(false);
    }
    // [SP-234] Q2: Rename… (F2) and Remove from Scene, as Apple's row menu; a pending row's are disabled, as above.
    menu.addSeparator();
    QAction* rename = menu.addAction(tr("Rename…"));
    rename->setShortcut(QKeySequence(Qt::Key_F2));
    rename->setEnabled(!pending && !draft_);
    QAction* remove = menu.addAction(tr("Remove from Scene"));
    remove->setEnabled(!pending);
    // Select the row the menu was raised on, so the menu and the selection agree.
    tree->setCurrentItem(item);

    QAction* chosen = menu.exec(tree->viewport()->mapToGlobal(pos));
    if (chosen == rename && rename->isEnabled()) {
        startRename(item);
        return;
    }
    if (chosen == remove && remove->isEnabled()) {
        removeFromScene(item);
        return;
    }
    if (chosen == open && open->isEnabled()) {
        emit openObjectRequested(item->data(0, kRoleKind).toString(), objectID, item->data(0, kRoleWorldID).toString(),
                                 item->data(0, kRoleDisplayName).toString(), pending);
    }
}

// ── [SP-236] C4: the Sources card ─────────────────────────────────────────────────────────────────────────────

bool SceneInspector::wantsCitations() const
{
    if (sceneID_.isEmpty()) { return false; }
    for (const auto& e : layout_.cards(sceneID_, QStringLiteral("writing"))) {
        if (e.type == QLatin1String("sources")) { return true; }
    }
    return false;
}

void SceneInspector::applySources(const ReloadPayload& p)
{
    if (sourcesList_ == nullptr || !wantsCitations()) { return; }
    sourceRows_.clear();
    sourcesList_->clear();
    const bool failed = p.edgesFailed || p.citationsFailed;
    if (!failed) {
        QHash<QString, QVariantList> citationsOf;
        for (const QVariant& v : p.citationsResult.value(QStringLiteral("objects")).toList()) {
            const QVariantMap m = v.toMap();
            citationsOf.insert(m.value(QStringLiteral("objectID")).toString(), m.value(QStringLiteral("edges")).toList());
        }
        // Apple's `SourcesCardModel.apply`: a source reached through two objects appears ONCE, naming both; a cited passage
        // (a mark in the Arcade) is listed beside them (SP-290 Q8).
        for (const QVariant& v : p.edgesResult.value(QStringLiteral("edges")).toList()) {
            const QVariantMap objectEdge = v.toMap();
            if (objectEdge.value(QStringLiteral("otherPending")).toBool()) { continue; }   // its edges cannot be read
            const QString objectID = objectEdge.value(QStringLiteral("otherID")).toString();
            const QString objectName = objectEdge.value(QStringLiteral("otherDisplayName")).toString();
            for (const QVariant& c : citationsOf.value(objectID)) {
                const QVariantMap cite = c.toMap();
                const QString farID = cite.value(QStringLiteral("otherID")).toString();
                const QString kind = cite.value(QStringLiteral("otherKind")).toString();
                if (cite.value(QStringLiteral("relationType")).toString() != QLatin1String("cites") || farID == objectID
                    || (kind != QLatin1String("source") && kind != QLatin1String("mark"))) {
                    continue;
                }
                auto it = std::find_if(sourceRows_.begin(), sourceRows_.end(), [&](const SourceRow& r) { return r.sourceID == farID; });
                if (it == sourceRows_.end()) {
                    sourceRows_.append({farID, cite.value(QStringLiteral("otherDisplayName")).toString(), {}, kind});
                    it = sourceRows_.end() - 1;
                }
                if (!it->via.contains(objectName)) { it->via.append(objectName); }
            }
        }
    }
    for (const SourceRow& r : std::as_const(sourceRows_)) {
        const bool mark = r.kind == QLatin1String("mark");
        auto* item = new QListWidgetItem((mark ? QStringLiteral("❝ ") : QString()) + r.name + QLatin1Char('\n')
                                             + tr("via %1").arg(r.via.join(QStringLiteral(", "))),
                                         sourcesList_);
        item->setToolTip(mark ? tr("A passage in the Arcade: click to open it in the Reader")
                              : tr("Click to show the citation; double-click to show the source"));
    }
    sourcesEmpty_->setText(failed ? tr("This scene's sources could not be read.")
                                  : tr("No sources cited by this scene's objects."));
    sourcesEmpty_->setVisible(sourceRows_.isEmpty());
    sourcesList_->setVisible(!sourceRows_.isEmpty());
    if (!sourceRows_.isEmpty()) {   // the card takes its rows' height: one scroll region (I-0159)
        int h = 2 * sourcesList_->frameWidth() + 2;
        for (int i = 0; i < sourcesList_->count(); ++i) { h += sourcesList_->sizeHintForRow(i); }
        sourcesList_->setFixedHeight(h);
    }
}

void SceneInspector::showSourceCitation(int row)
{
    if (row < 0 || row >= sourceRows_.size()) { return; }
    const SourceRow& r = sourceRows_.at(row);
    ObjectDetailDialog::showCitation(this, bridge_, projectRootPath_, r.sourceID, r.name, QString(), QString(),
                                     tr("via %1").arg(r.via.join(QStringLiteral(", "))));
}

void SceneInspector::openSource(int row)
{
    if (row < 0 || row >= sourceRows_.size()) { return; }
    const SourceRow& r = sourceRows_.at(row);
    emit openObjectRequested(r.kind, r.sourceID, QString(), r.name, false);   // project-scoped: no world; a mark → the Reader
}
