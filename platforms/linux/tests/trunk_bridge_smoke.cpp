// trunk_bridge_smoke — EP-070 S1 (SP-304, T-0939): every Trunk (16) and Mosaic (11) endpoint reached THROUGH ScriviBridge, never the
// C ABI directly (a facade test cannot see a binding gap — I-0113). Writes are checked by reading back, and each endpoint is
// refused once: a failure answers with its error, never a crash.
//
//   argv[1] = project dir to create. $XDG_DATA_HOME drives appSupportRoot; offscreen (set by the script).

#include <QCoreApplication>
#include <QDir>
#include <QVariantList>
#include <QVariantMap>

#include <cstdio>

#include "AppSupport.hpp"
#include "ScriviBridge.hpp"

namespace {
int failures = 0;
void check(bool cond, const char* what)
{
    if (!cond) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}
} // namespace

int main(int argc, char* argv[])
{
    QCoreApplication app(argc, argv);
    if (argc < 2) {
        std::fprintf(stderr, "usage: trunk_bridge_smoke <projectDir>\n");
        return 2;
    }
    const QString work = QString::fromUtf8(argv[1]);
    const QString root = scrivi::linux_app::appSupportRoot();
    QDir().mkpath(root);

    ScriviBridge b;
    b.bootstrap(QStringLiteral("Trunk Tester"), root);
    const QString projectID = b.createProject(work, root, QStringLiteral("Trunk Project"), QStringLiteral("trunk-project"))
                                  .value("projectID").toString();
    const QVariantMap scene = b.openProject(work, root).value("scenes").toList().value(0).toMap();
    const QString sceneID = scene.value("sceneID").toString();
    check(!projectID.isEmpty() && !sceneID.isEmpty(), "a work with one scene");

    // Two sentences written, as the editor writes them: a history to search, follow and stand at.
    const QString first = QStringLiteral("The lantern swung."), both = first + QStringLiteral(" Nobody came.");
    ScriviBridge::historyOpen(work);
    ScriviBridge::historyValidateScene(work, sceneID, QString());
    ScriviBridge::captureNoteEdit(work, sceneID, first, int(first.size()), QString(), 1000);
    ScriviBridge::captureFlush(work, QStringLiteral("test"));
    ScriviBridge::captureNoteEdit(work, sceneID, both, int(both.size()), first, 2000);
    ScriviBridge::captureFlush(work, QStringLiteral("test"));
    b.saveScene(projectID, work, root, sceneID, scene.value("metadataPath").toString(), scene.value("contentPath").toString(), both, 0, 0, 0);
    ScriviBridge::historyNoteScenePersisted(work, sceneID, both);
    ScriviBridge::historyClose(work);
    b.closeProject(work);

    // ---- Searching a work --------------------------------------------------------------------------------------------------
    check(b.trunkIndexStatus(work).value("state").toString() == QLatin1String("missing"), "index_status: no index yet");
    const QVariantMap found = b.trunkSearchWork(work, {{"query", "lantern"}});
    const QVariantMap hit = found.value("results").toList().value(0).toMap();
    const QString eventID = hit.value("match").toMap().value("eventID").toString();
    check(!b.lastCallFailed() && hit.value("sceneID").toString() == sceneID && !eventID.isEmpty(), "search_work finds the words");
    check(b.trunkIndexStatus(work).value("state").toString() == QLatin1String("built"), "index_status: built by the search");
    check(b.trunkSearchWork(work, {{"query", "\"open"}}).contains("error") && !b.lastCallFailed(), "a malformed query is an answer");
    check(b.trunkParseQuery({{"query", "lantern NOT nobody"}}).value("valid").toBool(), "parse_query: valid");
    check(!b.trunkParseQuery({{"query", "(lantern"}}).value("error").toMap().value("message").toString().isEmpty(), "parse_query: its error");
    check(b.trunkWorkProfile(work).value("words").toMap().contains("lantern"), "work_profile counts the words");
    check(b.trunkWorkAt(work, eventID).value("text").toString().contains(first), "work_at: the text at the event");
    check(!b.trunkRevisions(work, {}).value("sessions").toList().isEmpty(), "revisions: the sessions");

    // ---- The Trunk World's entries -----------------------------------------------------------------------------------------
    check(b.trunkList(root).value("entries").toList().isEmpty() && !b.lastCallFailed(), "list: an empty Trunk");
    const QVariantMap from{{"projectID", projectID}, {"workTitle", "Trunk Project"}, {"eventID", eventID}, {"sceneID", sceneID},
                           {"offsetUtf8", 0}, {"length", int(first.size())}};
    QVariantMap entry = from;
    entry.insert("mode", "copy");
    entry.insert("text", first);
    const QVariantMap admitted = b.trunkAdmit(root, entry);
    const QString id = admitted.value("entry").toMap().value("entryID").toString();
    check(!id.isEmpty() && admitted.value("inverse").toMap().value("op").toString() == QLatin1String("remove"), "admit");
    check(b.trunkList(root).value("entries").toList().size() == 1, "list reads it back");
    check(b.trunkGet(root, id).value("entry").toMap().value("text").toString() == first, "get");
    check(b.trunkSearchEntries(root, {{"query", "lantern"}}).value("total").toInt() == 1, "search_entries");
    b.trunkRemove(root, id);
    check(!b.lastCallFailed() && b.trunkList(root).value("entries").toList().isEmpty(), "remove");
    b.trunkRestore(root, id);
    check(!b.lastCallFailed() && b.trunkList(root).value("entries").toList().size() == 1, "restore");
    check(b.trunkHistory(root, id).value("entries").toList().size() == 3, "history: made, removed, restored");
    check(b.trunkFollow(work, {{"passages", QVariantList{from}}}).value("passages").toList().value(0).toMap().value("state").toString()
              == QLatin1String("same"), "follow: the words stand as taken");
    const QVariantList two{QVariantMap{{"id", "a"}, {"text", "x"}}, QVariantMap{{"id", "b"}, {"text", "y"}}};
    check(b.trunkDiscover({{"objects", two}, {"seed", "s"}}).value("order").toList().size() == 2, "discover orders what it is given");
    const QVariantMap ground = b.trunkGround({{"seed", "s"}, {"complexity", "rich"}});
    check(!ground.value("primitives").toList().isEmpty() && ground == b.trunkGround({{"seed", "s"}, {"complexity", "rich"}}),
          "ground: one seed, one Ground");

    // ---- Mosaics -----------------------------------------------------------------------------------------------------------
    check(b.mosaicList(root).value("mosaics").toList().isEmpty() && !b.lastCallFailed(), "mosaic_list: none");
    const QString mosaic = b.mosaicCreate(root, QStringLiteral("Lanterns")).value("mosaic").toMap().value("mosaicID").toString();
    check(!mosaic.isEmpty() && b.mosaicList(root).value("mosaics").toList().size() == 1, "mosaic_create");
    const QVariantMap start = b.mosaicGet(root, mosaic).value("mosaic").toMap();
    check(start.value("name").toString() == QLatin1String("Lanterns"), "mosaic_get");
    const QString begun = work + QStringLiteral("-begun.inkwyn");
    const QVariantMap options{{"sources", QVariantMap{{projectID, work}}},
                              {"newProject", QVariantMap{{"projectRootPath", begun}, {"title", "Begun"}, {"identityID", b.identityID()},
                                                         {"personaID", b.personaID()}, {"displayName", "Trunk Tester"}}}};
    check(b.mosaicBegin(root, mosaic, options).value("errorDetail").toString() == QLatin1String("nothingOrdered") && b.lastCallFailed()
              && !QDir(begun).exists(), "mosaic_begin: nothing in the order is refused, its detail carried");
    const QVariantMap tile{{"kind", "passage"}, {"text", first}, {"provenance", from}, {"x", 10}, {"y", 20}};
    const QStringList made = b.mosaicApply(root, mosaic, {{"ops", QVariantList{QVariantMap{{"op", "add"}, {"tiles", QVariantList{tile}}}}}})
                                 .value("made").toStringList();
    check(made.size() == 1, "mosaic_apply: a passage placed");
    b.mosaicApply(root, mosaic, {{"ops", QVariantList{QVariantMap{{"op", "order"}, {"ids", made}}}}});
    check(!b.lastCallFailed(), "mosaic_apply: ordered");
    const auto ordered = [&] { return b.mosaicGet(root, mosaic).value("mosaic").toMap().value("order").toList().size(); };
    check(b.mosaicUndo(root, mosaic).value("moved").toBool() && ordered() == 0, "mosaic_undo");
    check(b.mosaicRedo(root, mosaic).value("moved").toBool() && ordered() == 1, "mosaic_redo");
    check(b.mosaicStates(root, mosaic).value("states").toList().size() == 3, "mosaic_states: made, placed, ordered");
    const QString now = b.mosaicGet(root, mosaic).value("mosaic").toMap().value("eventID").toString();
    check(b.mosaicGoTo(root, mosaic, start.value("eventID").toString()).value("mosaic").toMap().value("tiles").toList().isEmpty()
              && !b.lastCallFailed(), "mosaic_go_to: the state it began in");
    b.mosaicGoTo(root, mosaic, now);
    check(b.mosaicBegin(root, mosaic, {{"preview", true}}).value("sceneCount").toInt() == 1, "mosaic_begin: the preview");
    check(!b.mosaicBegin(root, mosaic, options).value("projectID").toString().isEmpty() && QDir(begun).exists(), "mosaic_begin: a new work");
    b.mosaicDelete(root, mosaic);
    check(!b.lastCallFailed() && b.mosaicList(root).value("mosaics").toList().isEmpty(), "mosaic_delete");
    b.mosaicRestore(root, mosaic);
    check(!b.lastCallFailed() && b.mosaicList(root).value("mosaics").toList().size() == 1, "mosaic_restore");

    // ---- Each refusal ------------------------------------------------------------------------------------------------------
    const auto refused = [&](const char* name, const QVariantMap& r) {
        check(b.lastCallFailed() && !r.value("errorMessage").toString().isEmpty(), name);
    };
    const QString no = QStringLiteral("no-such-id"), none;
    refused("admit refused", b.trunkAdmit(root, {{"mode", "copy"}}));
    refused("list refused", b.trunkList(none));
    refused("get refused", b.trunkGet(root, no));
    refused("remove refused", b.trunkRemove(root, no));
    refused("restore refused", b.trunkRestore(root, no));
    refused("history refused", b.trunkHistory(root, no));
    refused("search_work refused", b.trunkSearchWork(none, {{"query", "x"}}));
    refused("search_entries refused", b.trunkSearchEntries(none, {{"query", "x"}}));
    refused("index_status refused", b.trunkIndexStatus(none));
    refused("work_profile refused", b.trunkWorkProfile(none));
    refused("work_at refused", b.trunkWorkAt(work, no));
    refused("revisions refused", b.trunkRevisions(work, {{"through", no}}));
    refused("follow refused", b.trunkFollow(none, {{"passages", QVariantList{from}}}));
    refused("mosaic_list refused", b.mosaicList(none));
    refused("mosaic_create refused", b.mosaicCreate(none, no));
    refused("mosaic_get refused", b.mosaicGet(root, no));
    refused("mosaic_apply refused", b.mosaicApply(root, mosaic, {{"ops", QVariantList{QVariantMap{{"op", "no-such-op"}}}}}));
    refused("mosaic_undo refused", b.mosaicUndo(root, no));
    refused("mosaic_redo refused", b.mosaicRedo(root, no));
    refused("mosaic_states refused", b.mosaicStates(root, no));
    refused("mosaic_go_to refused", b.mosaicGoTo(root, mosaic, no));
    refused("mosaic_delete refused", b.mosaicDelete(root, no));
    refused("mosaic_restore refused", b.mosaicRestore(root, no));
    check(b.mosaicBegin(root, mosaic, options).value("errorDetail").toString() == QLatin1String("exists"), "mosaic_begin: a taken path is refused");
    // trunk_parse_query, trunk_discover, trunk_ground: pure; the bridge can only send them an object, which they accept or answer.
    refused("discover refused", b.trunkDiscover({{"objects", "not a list"}}));
    refused("ground refused", b.trunkGround({{"complexity", "no-such"}}));

    if (failures != 0) { return 1; }
    std::puts("trunk-bridge-ok");
    return 0;
}
