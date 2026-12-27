#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QList>
#include <QStringList>
#include <QString>
#include <QThreadPool>
#include <QVariantMap>

#include <memory>

// InspectorLayoutStore — the inspector layout, THROUGH ScriviCore
// (EP-041 / SP-142, T-0537). Originally EP-035 / SP-126, T-0486.
//
// ## ⛔ THIS CLASS NO LONGER TOUCHES THE FILESYSTEM
//
// ⚠️ It used to read and write `inspector-layout.json` itself, because there was
// no `scrivi_*` endpoint for the schema. ✅ [SP-141] built one
// (`scrivi_get_inspector_layout` / `scrivi_put_inspector_layout`) and converted
// Apple; ✅ T-0537 converts Linux, so ⛔ `scrivi.inspector-layout.v1` now has
// exactly ONE owner.
//
// ⚠️ **THE DUPLICATION WAS NOT THEORETICAL.** [I-0215]: this class preserved keys
// it did not understand and Apple's Swift store DROPPED them — same file, same
// schema, two behaviours. ✅ Linux was the one that had it right.
// ⛔ **DO NOT REINTRODUCE `QFile`/`QSaveFile` HERE.**
// ⚠️ ENFORCED, NOT ADVISORY: `scripts/check-package-boundary.sh` (EP-041 / T-0541)
// fails CI on `QFile`/`QSaveFile` anywhere in `platforms/linux/src/` outside its
// reasoned allow-list.
//
// ## ✅ What this class still owns: MEANING
//
// The core owns atomicity, durability and repair; ⛔ it does NOT interpret the
// document and does not know what a tab is. ✅ So the app still owns:
//   • the DEFAULTS for a project that has no layout yet (Apple's ruled defaults);
//   • which tab strings this build recognises, and the degrade-to-Writing rule;
//   • what to do about an `unreadable` document.
//
// ## ⚠️ PATCH, NEVER RECONSTRUCT — still the rule
//
// ✅ [SP-233]: Linux now reads and edits `stackSort`, `defaultStacks` and per-scene stacks — by patching them.
// ✅ This class keeps the WHOLE decoded document and mutates only the keys it
// understands, so everything else round-trips untouched — including keys a future
// Scrivi adds. ⚠️ The core reinforces this (it never interprets the document), but
// ⛔ it cannot save a caller that reconstructs one.
class ScriviBridge;

class InspectorLayoutStore
{
public:
    // Schema identifier as Apple writes it. A file carrying a different schema is
    // still round-tripped (we never delete what we do not understand), but its
    // `selectedTab` is not trusted.
    static constexpr const char* kSchemaID = "scrivi.inspector-layout.v1";

    // Point the store at a project and load its layout THROUGH THE CORE.
    //
    // ⚠️ `bridge` must outlive this store (the shell owns both).
    // ✅ An ABSENT or UNREADABLE document is NOT an error — it yields Apple's ruled
    // defaults, which is what a project created before this file existed should see.
    // ⛔ An unreadable one additionally leaves the damaged file untouched on disk:
    // the core does not overwrite it, and neither do we until the writer acts.
    void load(ScriviBridge* bridge, const QString& projectRootPath);
    // ✅ [I-0344] The same, from `scrivi_get_inspector_layout`'s result read on the load worker (`failed` = the call
    // failed). Used only for a project this store does not already hold — a reload of the same project may have a save
    // still queued, so it reads again after waiting for it.
    void load(ScriviBridge* bridge, const QString& projectRootPath, const QVariantMap& readOnWorker, bool failed);

    // True when the last load found a document the core could not parse. The
    // layout shown is defaults; ⚠️ the writer's real layout may be recoverable by
    // hand, so a caller may wish to say so rather than silently proceed.
    [[nodiscard]] bool loadWasUnreadable() const { return unreadable_; }

    // The persisted tab selection, or "writing" when absent/unknown.
    //
    // ⚠️ PROJECT-level, and it does NOT follow the scene (Apple parity:
    // "the selection persists at PROJECT level and does NOT follow the scene —
    // switching scenes reloads the current tab's cards for the new scene").
    //
    // ⚠️ An UNRECOGNISED tab string degrades to the default rather than failing
    // the load: a newer Scrivi may have written a tab this build lacks, and
    // refusing to open the project over it would be far worse than showing
    // Writing.
    QString selectedTab() const;

    // Persist a new tab selection, patching the loaded document in place.
    // No-op when nothing is loaded or the value is unchanged.
    void setSelectedTab(const QString& tab);

    // ---- Inspector visibility (EP-043 / SP-145 T-0553, [I-0251]) ---------
    //
    // ⚠️ WHETHER THE INSPECTOR PANE IS HIDDEN — a PROJECT-level property, persisted
    // in this document exactly as Apple persists it.
    //
    // ⛔ THE DEFECT THIS CLOSES: this store WROTE `inspectorHidden: false` into its
    // default document and NOTHING ever read it or wrote it back. ⚠️ Apple's
    // `ProjectSession` writes `setInspectorHidden(!inspectorVisible)` into this same
    // file to satisfy Doc 2 AC4 — *"the hide/show state must persist"* — so a writer
    // who hid the inspector found it back on every launch, on Linux only.
    //
    // ✅ THE FIELD ALREADY ROUND-TRIPPED (patch-never-reconstruct), so this adds a
    // READ and a WRITE-BACK and no new schema.
    //
    // ⚠️ ABSENT means NOT hidden: a project written before this key existed, and
    // Apple's own default, are both "inspector shown". ⛔ Do not treat a missing key
    // as hidden — that would hide the pane on every pre-existing project.
    [[nodiscard]] bool inspectorHidden() const;

    // Persist the pane's hidden state, patching in place. No-op when nothing is
    // loaded or the value is unchanged (so showing an already-shown pane is free).
    void setInspectorHidden(bool hidden);

    // ---- Timeline + Scene Navigator visibility ([I-0255], 2026-10-03) ----
    //
    // ✅ Same rule, same document, same keys as Apple (`timelineHidden`,
    // `navigatorHidden` in `InspectorLayoutStore.swift`). ⚠️ ABSENT means SHOWN,
    // for the same reason as `inspectorHidden` above.
    [[nodiscard]] bool timelineHidden() const;
    void setTimelineHidden(bool hidden);
    [[nodiscard]] bool navigatorHidden() const;
    void setNavigatorHidden(bool hidden);

    // ---- Card stacks ([SP-233], T-0695 / T-0491; Apple: `InspectorLayoutStore.swift`) ----
    //
    // A scene's cards for a stack ("writing" | "worldbuilding"): `scenes[sceneID][stack]` when the scene has a layout,
    // else `defaultStacks[stack]` (Apple's fallback, word for word: a scene object WITHOUT the stack key reads as empty).
    // ✅ Still PATCHED: an edit rewrites only that scene's array, and each entry keeps keys this build does not know
    // (`kindFilter`, anything newer). Unknown card types are returned too — the panel reports them (Apple's AC11).
    struct CardEntry {
        QString type;
        bool    collapsed = false;
    };
    [[nodiscard]] QList<CardEntry> cards(const QString& sceneID, const QString& stack) const;
    // "manual" | "name" | "recentlyAdded" (Apple's `InspectorSort` raw values); absent or unknown → "manual".
    [[nodiscard]] QString sort(const QString& stack) const;
    void setSort(const QString& stack, const QString& sort);
    void addCard(const QString& sceneID, const QString& stack, const QString& type);
    void removeCard(const QString& sceneID, const QString& stack, const QString& type);
    void setCollapsed(const QString& sceneID, const QString& stack, const QString& type, bool collapsed);
    // Apple's "Apply Layout to All Scenes…": this scene's stack to every named scene AND the project default.
    void applyStackToAllScenes(const QString& sceneID, const QString& stack, const QStringList& allSceneIDs);

    // SP-311: a work just made, which has no layout yet: every scene of it starts with these Worldbuilding cards.
    void startWith(ScriviBridge* bridge, const QString& projectRootPath, const QStringList& worldbuilding);

    // ✅ [I-0334] (SP-201, Apple's shape): writes run in order OFF the GUI thread. Blocks until they have landed — a load
    // (a project switch or close) waits for them, and so does destruction.
    void waitForSaves() const;

private:
    void apply(ScriviBridge* bridge, const QString& projectRootPath, const QVariantMap& read, bool failed);
    // One boolean key, patched in place (absent ⇒ false; no write for a no-op).
    [[nodiscard]] bool hiddenKey(const char* key) const;
    void setHiddenKey(const char* key, bool hidden);
    // The raw array behind `cards()`, and its write-back (creating the scene's layout from the defaults, as Apple).
    [[nodiscard]] QJsonArray stackArray(const QString& sceneID, const QString& stack) const;
    void setStackArray(const QString& sceneID, const QString& stack, const QJsonArray& entries);

    // Hand the (patched) document to the core. ✅ ATOMICITY IS THE CORE'S JOB now —
    // it writes a temp and renames, the same discipline this class used to
    // implement itself. ⛔ Do not reintroduce a write here.
    bool save() const;

    ScriviBridge* bridge_ = nullptr;   // not owned
    QString     projectRootPath_;
    QJsonObject document_;  // ⚠️ THE WHOLE DOCUMENT — see "patch, never reconstruct"
    bool        loaded_ = false;
    bool        unreadable_ = false;
    // One thread: the writes land in the order they were made.
    mutable std::unique_ptr<QThreadPool> writes_;
};
