#include "InspectorLayoutStore.hpp"

#include "ScriviBridge.hpp"

#include <QJsonArray>
#include <QJsonDocument>
// ⛔ NO <QFile>, <QSaveFile> or <QDir>: T-0537 moved every byte of this file's I/O
// into ScriviCore. Reintroducing one of these includes is the tell that the
// [I-0197] bypass is coming back.

namespace {

// The tabs this build understands. ⚠️ These are TAB identifiers, not ObjectKind
// names — the standing "derive, never restate" rule is about `ObjectKind` and
// does not apply here. There is no endpoint that enumerates inspector tabs; they
// are a UI concept Apple defines in `InspectorTab` (InspectorCard.swift:19).
constexpr const char* kTabWriting       = "writing";
constexpr const char* kTabWorldbuilding = "worldbuilding";
constexpr const char* kTabProperties    = "properties";

bool isKnownTab(const QString& tab)
{
    return tab == QLatin1String(kTabWriting)
        || tab == QLatin1String(kTabWorldbuilding)
        || tab == QLatin1String(kTabProperties);
}

// Apple's ruled defaults for a fresh project (InspectorLayoutStore.swift:75):
// Worldbuilding ships EMPTY; Writing ships with empty tags/outline/todo cards.
//
// ⚠️ Written ONLY when no file exists. An existing file is never "upgraded" to
// this shape — that would be reconstruction by another name.
QJsonObject makeDefaultDocument()
{
    QJsonObject writingStack;
    QJsonArray writingCards;
    for (const char* type : {"tags", "outline", "todo"}) {
        QJsonObject card;
        card.insert(QStringLiteral("type"), QLatin1String(type));
        card.insert(QStringLiteral("collapsed"), false);
        writingCards.append(card);
    }

    QJsonObject defaultStacks;
    defaultStacks.insert(QLatin1String(kTabWriting), writingCards);
    defaultStacks.insert(QLatin1String(kTabWorldbuilding), QJsonArray{});

    QJsonObject stackSort;
    stackSort.insert(QLatin1String(kTabWriting), QStringLiteral("manual"));
    stackSort.insert(QLatin1String(kTabWorldbuilding), QStringLiteral("manual"));

    QJsonObject doc;
    doc.insert(QStringLiteral("schema"), QLatin1String(InspectorLayoutStore::kSchemaID));
    doc.insert(QStringLiteral("selectedTab"), QLatin1String(kTabWriting));
    doc.insert(QStringLiteral("inspectorHidden"), false);
    doc.insert(QStringLiteral("timelineHidden"), false);    // [I-0255] — Apple writes both
    doc.insert(QStringLiteral("navigatorHidden"), false);
    doc.insert(QStringLiteral("defaultStacks"), defaultStacks);
    doc.insert(QStringLiteral("stackSort"), stackSort);
    doc.insert(QStringLiteral("scenes"), QJsonObject{});
    return doc;
}

} // namespace

void InspectorLayoutStore::load(ScriviBridge* bridge, const QString& projectRootPath)
{
    waitForSaves();   // the previous project's layout reaches its file first
    if (!bridge || projectRootPath.isEmpty()) {
        apply(bridge, projectRootPath, {}, true);   // nothing to read: reset
        return;
    }
    const QVariantMap r = bridge->getInspectorLayout(projectRootPath);
    apply(bridge, projectRootPath, r, bridge->lastCallFailed());
}

void InspectorLayoutStore::load(ScriviBridge* bridge, const QString& projectRootPath, const QVariantMap& readOnWorker,
                                bool failed)
{
    if (projectRootPath == projectRootPath_) {
        load(bridge, projectRootPath);   // the same project: its own queued save may be newer than the worker's read
        return;
    }
    waitForSaves();   // the previous project's layout reaches its file first
    apply(bridge, projectRootPath, readOnWorker, failed);
}

void InspectorLayoutStore::apply(ScriviBridge* bridge, const QString& projectRootPath, const QVariantMap& r, bool failed)
{
    bridge_ = bridge;
    projectRootPath_ = projectRootPath;
    document_ = QJsonObject{};
    loaded_ = false;
    unreadable_ = false;

    if (!bridge_ || projectRootPath.isEmpty()) {
        return;
    }

    if (failed) {
        // ⚠️ The CALL failed, not the document. Defaults in memory, and ⛔ `loaded_`
        // stays false so no setter can write over a layout we never saw.
        document_ = makeDefaultDocument();
        return;
    }

    const QString status = r.value(QStringLiteral("status")).toString();

    if (status == QLatin1String("absent")) {
        // ✅ NORMAL, NOT AN ERROR. A project created before this file existed has
        // no layout; so does one whose inspector has never been touched. Defaults
        // are held in memory and only reach disk if something is actually set.
        document_ = makeDefaultDocument();
        loaded_ = true;
        return;
    }

    if (status != QLatin1String("ok")) {
        // ⚠️ "unreadable" (or anything unrecognised). ⛔ `loaded_` STAYS FALSE, which
        // makes every setter a no-op — so a damaged layout is left exactly as found
        // for a human to look at. The core did not overwrite it either.
        // ✅ Losing a layout is annoying; destroying the evidence of how it broke is
        // worse.
        document_ = makeDefaultDocument();
        unreadable_ = (status == QLatin1String("unreadable"));
        return;
    }

    // ⚠️ THE WHOLE DOCUMENT is kept, including every key this build does not
    // understand (`stackSort`, `defaultStacks`, `scenes`, and anything a future
    // Scrivi adds). This is what makes the round trip lossless.
    // ✅ The core hands it back verbatim — it never interprets it.
    const QVariantMap doc = r.value(QStringLiteral("document")).toMap();
    document_ = QJsonObject::fromVariantMap(doc);
    loaded_ = true;
}

QString InspectorLayoutStore::selectedTab() const
{
    const QString tab = document_.value(QStringLiteral("selectedTab")).toString();
    // ⚠️ Unknown or absent degrades to Writing — Apple's ruled default — rather
    // than failing. A newer Scrivi may name a tab this build does not have.
    return isKnownTab(tab) ? tab : QString::fromLatin1(kTabWriting);
}

void InspectorLayoutStore::setSelectedTab(const QString& tab)
{
    if (!loaded_ || !isKnownTab(tab)) {
        return;
    }
    if (document_.value(QStringLiteral("selectedTab")).toString() == tab) {
        return;   // no write for a no-op selection
    }
    // ⚠️ ONE key is touched. Everything else in `document_` is carried through
    // byte-for-byte by the serialiser.
    document_.insert(QStringLiteral("selectedTab"), tab);
    // Keep the schema stamp honest for a file we created from defaults.
    if (!document_.contains(QStringLiteral("schema"))) {
        document_.insert(QStringLiteral("schema"), QLatin1String(kSchemaID));
    }
    save();
}

bool InspectorLayoutStore::inspectorHidden() const
{
    // ⚠️ ABSENT → false (shown). ✅ That is Apple's default AND the right answer for
    // a project written before this key existed. ⛔ Defaulting to `true` would hide
    // the pane on every pre-existing project on first open after this ships.
    // ⚠️ `toBool(false)` also covers a non-boolean value written by something else:
    // a corrupt type degrades to "shown", never to a hidden pane the writer cannot
    // explain.
    return document_.value(QStringLiteral("inspectorHidden")).toBool(false);
}

void InspectorLayoutStore::setInspectorHidden(bool hidden)
{
    if (!loaded_) {
        return;
    }
    if (inspectorHidden() == hidden) {
        return;   // no write for a no-op toggle
    }
    // ⚠️ ONE key is touched — same discipline as setSelectedTab. Everything else in
    // `document_` is carried through untouched, including keys this build has never
    // heard of ([I-0215] is what dropping them cost).
    document_.insert(QStringLiteral("inspectorHidden"), hidden);
    if (!document_.contains(QStringLiteral("schema"))) {
        document_.insert(QStringLiteral("schema"), QLatin1String(kSchemaID));
    }
    save();
}

bool InspectorLayoutStore::hiddenKey(const char* key) const
{
    return document_.value(QLatin1String(key)).toBool(false);
}

void InspectorLayoutStore::setHiddenKey(const char* key, bool hidden)
{
    if (!loaded_ || hiddenKey(key) == hidden) {
        return;
    }
    // ⚠️ ONE key is touched; everything else round-trips ([I-0215]).
    document_.insert(QLatin1String(key), hidden);
    if (!document_.contains(QStringLiteral("schema"))) {
        document_.insert(QStringLiteral("schema"), QLatin1String(kSchemaID));
    }
    save();
}

bool InspectorLayoutStore::timelineHidden() const { return hiddenKey("timelineHidden"); }
void InspectorLayoutStore::setTimelineHidden(bool hidden) { setHiddenKey("timelineHidden", hidden); }
bool InspectorLayoutStore::navigatorHidden() const { return hiddenKey("navigatorHidden"); }
void InspectorLayoutStore::setNavigatorHidden(bool hidden) { setHiddenKey("navigatorHidden", hidden); }

// ---- Card stacks ([SP-233]) — Apple's operations, on the decoded document ----

QJsonArray InspectorLayoutStore::stackArray(const QString& sceneID, const QString& stack) const
{
    const QJsonObject scenes = document_.value(QStringLiteral("scenes")).toObject();
    if (scenes.contains(sceneID)) {
        return scenes.value(sceneID).toObject().value(stack).toArray();   // a missing key reads empty, as Apple
    }
    // Apple decodes a missing or mistyped `defaultStacks` as its defaults.
    QJsonValue defaults = document_.value(QStringLiteral("defaultStacks"));
    if (!defaults.isObject()) { defaults = makeDefaultDocument().value(QStringLiteral("defaultStacks")); }
    return defaults.toObject().value(stack).toArray();
}

void InspectorLayoutStore::setStackArray(const QString& sceneID, const QString& stack, const QJsonArray& entries)
{
    if (!loaded_ || sceneID.isEmpty()) { return; }
    QJsonObject scenes = document_.value(QStringLiteral("scenes")).toObject();
    QJsonObject scene;
    if (scenes.contains(sceneID)) {
        scene = scenes.value(sceneID).toObject();   // ✅ keeps the other stack and any unknown key
    } else {
        scene.insert(QStringLiteral("writing"), stackArray(sceneID, QStringLiteral("writing")));
        scene.insert(QStringLiteral("worldbuilding"), stackArray(sceneID, QStringLiteral("worldbuilding")));
    }
    scene.insert(stack, entries);
    scenes.insert(sceneID, scene);
    document_.insert(QStringLiteral("scenes"), scenes);
    if (!document_.contains(QStringLiteral("schema"))) {
        document_.insert(QStringLiteral("schema"), QLatin1String(kSchemaID));
    }
    save();
}

QList<InspectorLayoutStore::CardEntry> InspectorLayoutStore::cards(const QString& sceneID, const QString& stack) const
{
    QList<CardEntry> out;
    for (const QJsonValue& v : stackArray(sceneID, stack)) {
        const QJsonObject o = v.toObject();
        const QString type = o.value(QStringLiteral("type")).toString();
        if (!type.isEmpty()) { out.append({type, o.value(QStringLiteral("collapsed")).toBool(false)}); }
    }
    return out;
}

QString InspectorLayoutStore::sort(const QString& stack) const
{
    const QString s = document_.value(QStringLiteral("stackSort")).toObject().value(stack).toString();
    return (s == QLatin1String("name") || s == QLatin1String("recentlyAdded")) ? s : QStringLiteral("manual");
}

void InspectorLayoutStore::setSort(const QString& stack, const QString& value)
{
    if (!loaded_ || sort(stack) == value) { return; }
    QJsonObject sorts = document_.value(QStringLiteral("stackSort")).toObject();
    sorts.insert(stack, value);
    document_.insert(QStringLiteral("stackSort"), sorts);
    save();
}

void InspectorLayoutStore::addCard(const QString& sceneID, const QString& stack, const QString& type)
{
    QJsonArray entries = stackArray(sceneID, stack);
    for (const QJsonValue& v : entries) {
        if (v.toObject().value(QStringLiteral("type")).toString() == type) { return; }
    }
    entries.append(QJsonObject{{QStringLiteral("type"), type}, {QStringLiteral("collapsed"), false}});
    setStackArray(sceneID, stack, entries);
}

void InspectorLayoutStore::removeCard(const QString& sceneID, const QString& stack, const QString& type)
{
    QJsonArray kept;
    for (const QJsonValue& v : stackArray(sceneID, stack)) {
        if (v.toObject().value(QStringLiteral("type")).toString() != type) { kept.append(v); }
    }
    setStackArray(sceneID, stack, kept);
}

void InspectorLayoutStore::setCollapsed(const QString& sceneID, const QString& stack, const QString& type,
                                        bool collapsed)
{
    QJsonArray entries = stackArray(sceneID, stack);
    for (int i = 0; i < entries.size(); ++i) {
        QJsonObject o = entries.at(i).toObject();
        if (o.value(QStringLiteral("type")).toString() != type) { continue; }
        if (o.value(QStringLiteral("collapsed")).toBool(false) == collapsed) { return; }
        o.insert(QStringLiteral("collapsed"), collapsed);   // ✅ the entry's other keys stay
        entries.replace(i, o);
        setStackArray(sceneID, stack, entries);
        return;
    }
}

void InspectorLayoutStore::applyStackToAllScenes(const QString& sceneID, const QString& stack,
                                                 const QStringList& allSceneIDs)
{
    if (!loaded_ || sceneID.isEmpty()) { return; }
    const QJsonArray entries = stackArray(sceneID, stack);
    QJsonObject scenes = document_.value(QStringLiteral("scenes")).toObject();
    for (const QString& id : allSceneIDs) {
        QJsonObject scene;
        if (scenes.contains(id)) {
            scene = scenes.value(id).toObject();
        } else {
            scene.insert(QStringLiteral("writing"), stackArray(id, QStringLiteral("writing")));
            scene.insert(QStringLiteral("worldbuilding"), stackArray(id, QStringLiteral("worldbuilding")));
        }
        scene.insert(stack, entries);
        scenes.insert(id, scene);
    }
    document_.insert(QStringLiteral("scenes"), scenes);
    QJsonValue defaults = document_.value(QStringLiteral("defaultStacks"));
    if (!defaults.isObject()) { defaults = makeDefaultDocument().value(QStringLiteral("defaultStacks")); }
    QJsonObject d = defaults.toObject();
    d.insert(stack, entries);   // scenes made later inherit it too (Apple)
    document_.insert(QStringLiteral("defaultStacks"), d);
    save();
}

void InspectorLayoutStore::startWith(ScriviBridge* bridge, const QString& projectRootPath, const QStringList& worldbuilding)
{
    load(bridge, projectRootPath);
    QJsonArray cards;
    for (const QString& type : worldbuilding) { cards.append(QJsonObject{{QStringLiteral("type"), type}, {QStringLiteral("collapsed"), false}}); }
    QJsonObject d = document_.value(QStringLiteral("defaultStacks")).toObject();
    d.insert(QLatin1String(kTabWorldbuilding), cards);
    document_.insert(QStringLiteral("defaultStacks"), d);
    save();
}

bool InspectorLayoutStore::save() const
{
    if (!bridge_ || projectRootPath_.isEmpty() || !loaded_) {
        return false;
    }
    // ✅ ATOMICITY IS THE CORE'S JOB (EP-041): it writes a temp and renames, the
    // same discipline `QSaveFile` gave us here before T-0537.
    // ⛔ Do not reintroduce a write — that is the [I-0197] bypass.
    const QString json =
        QString::fromUtf8(QJsonDocument(document_).toJson(QJsonDocument::Compact));
    // ✅ [I-0334]: off the GUI thread — on it, a write waited for the project's lock behind queued saves. Errors reach
    // the shell's bridge through the worker bridge's relay.
    if (!writes_) {
        writes_ = std::make_unique<QThreadPool>();
        writes_->setMaxThreadCount(1);
    }
    const WorkerBridge::Handle handle = WorkerBridge::handleFor(bridge_);
    const QString root = projectRootPath_;
    writes_->start([handle, root, json] {
        WorkerBridge bridge(handle);
        bridge->putInspectorLayout(root, json);
    });
    return true;
}

void InspectorLayoutStore::waitForSaves() const
{
    if (writes_) { writes_->waitForDone(); }
}
