// arcade_bridge_smoke — EP-069 S1 (SP-284, T-0860): every Arcade endpoint (26), and SP-286's group_geometry, reached THROUGH ScriviBridge, never the C ABI
// directly (a facade test cannot see a binding gap — I-0113). Writes are checked by reading back; each refusal is one.
//
//   argv[1] = a scratch dir (a project and the files added). $XDG_DATA_HOME drives appSupportRoot; offscreen (the script).

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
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
QString write(const QString& path, const QByteArray& bytes)
{
    QFile f(path);
    check(f.open(QIODevice::WriteOnly), "could not open a file (line 30)");
    f.write(bytes);
    return path;
}
} // namespace

int main(int argc, char* argv[])
{
    QCoreApplication app(argc, argv);
    if (argc < 2) {
        std::fprintf(stderr, "usage: arcade_bridge_smoke <scratchDir>\n");
        return 2;
    }
    const QString dir = QString::fromUtf8(argv[1]);
    QDir().mkpath(dir);
    const QString appSupport = scrivi::linux_app::appSupportRoot();
    QDir().mkpath(appSupport);

    ScriviBridge bridge;
    bridge.bootstrap(QStringLiteral("Arcade Tester"), appSupport);
    const QString projectPath = dir + QStringLiteral("/arcade.inkwyn");
    bridge.createProject(projectPath, appSupport, QStringLiteral("Arcade Project"), QStringLiteral("arcade-project"));

    // list — the Arcade World is made on first use (LA1).
    check(bridge.arcadeList(appSupport).value("works").toList().isEmpty() && !bridge.lastCallFailed(), "an empty Arcade lists nothing");
    check(QFileInfo(appSupport + QStringLiteral("/Arcade.inkwynworld")).isDir(), "the Arcade World is made on first use");

    // admit — a preview writes nothing; then the work; the same file again is already collected.
    const QString notes = write(dir + QStringLiteral("/Field Notes.md"), "# Field Notes\n\nThe heron stood in the reeds at dawn.\n");
    const QVariantMap preview = bridge.arcadeAdmit(appSupport, notes, {{"preview", true}});
    check(preview.value("title").toString() == QStringLiteral("Field Notes") && preview.value("format").toString() == QStringLiteral("markdown"),
          "a preview reads the title and format");
    check(bridge.arcadeList(appSupport).value("works").toList().isEmpty(), "a preview writes nothing");
    const QVariantMap work = bridge.arcadeAdmit(appSupport, notes, {}).value("work").toMap();
    const QString id = work.value("collectedID").toString();
    check(!id.isEmpty() && work.value("cover").toMap().value("kind").toString() == QStringLiteral("generated"), "admit keeps a work, its cover generated");
    check(!bridge.arcadeAdmit(appSupport, notes, {{"preview", true}}).value("alreadyCollected").toString().isEmpty(),
          "the same file again is already collected");
    bridge.arcadeAdmit(appSupport, dir + QStringLiteral("/nothing-here.md"), {});
    check(bridge.lastCallFailed(), "a missing file is refused");

    // get / update / set_cover / history.
    check(bridge.arcadeGet(appSupport, id).value("work").toMap().value("title").toString() == QStringLiteral("Field Notes"), "get reads it back");
    bridge.arcadeUpdate(appSupport, id, {{"subtitle", QStringLiteral("At the Marsh")}});
    check(bridge.arcadeGet(appSupport, id).value("work").toMap().value("subtitle").toString() == QStringLiteral("At the Marsh"), "update writes");
    const QString seed = bridge.arcadeGet(appSupport, id).value("work").toMap().value("cover").toMap().value("seed").toString();
    bridge.arcadeSetCover(appSupport, id, {{"generated", true}});
    check(bridge.arcadeGet(appSupport, id).value("work").toMap().value("cover").toMap().value("seed").toString() != seed, "set_cover makes another");
    const QVariantList history = bridge.arcadeHistory(appSupport, id).value("entries").toList();
    check(history.size() >= 3 && history.at(1).toMap().value("op").toString() == QStringLiteral("update"), "history: admit, update, setCover");
    bridge.arcadeGet(appSupport, QStringLiteral("collected_nope"));
    check(bridge.lastCallFailed(), "an unknown work is refused");

    // collections / collection_apply — a Collection made with the work.
    const QString second = bridge.arcadeAdmit(appSupport, write(dir + QStringLiteral("/Letters.txt"), "Dear friend, the rain has not stopped."), {})
                               .value("work").toMap().value("collectedID").toString();
    const QVariantMap made = bridge.arcadeCollectionApply(appSupport, {{"op", "create"}, {"name", QStringLiteral("Marsh")}, {"members", QStringList{id, second}}});
    const QString collectionID = made.value("collectionID").toString();
    check(!collectionID.isEmpty() && made.contains("inverse"), "collection_apply create gives an ID and an inverse");
    check(bridge.arcadeCollections(appSupport).value("collections").toList().size() == 1, "collections reads it back");
    bridge.arcadeCollectionApply(appSupport, {{"op", "rename"}, {"collection", QStringLiteral("collection_nope")}, {"name", "x"}});
    check(bridge.lastCallFailed(), "a refused Collection op is a failure");

    // arrangement / arrange / find.
    check(!bridge.arcadeArrangement(appSupport).value("arches").toList().isEmpty(), "the arrangement has arches");
    bridge.arcadeArrange(appSupport, {{"op", "setSpacing"}, {"spacing", "spacious"}});
    check(bridge.arcadeArrangement(appSupport).value("spacing").toString() == QStringLiteral("spacious"), "arrange writes the spacing");
    check(bridge.arcadeFind(appSupport, QStringLiteral("field marsh")).value("matches").toList().size() == 1, "find matches every word (title, Collection)");

    // export_collection / import_collection (preview) / associate.
    const QString package = dir + QStringLiteral("/Marsh.inkwyncollection");
    const QVariantMap exported = bridge.arcadeExportCollection(appSupport, collectionID, package, {{"documents", true}});
    check(!bridge.lastCallFailed() && QFileInfo::exists(package) && exported.value("works").toInt() == 2, "export_collection writes a package");
    check(bridge.arcadeImportCollection(appSupport, package, {{"preview", true}}).value("name").toString() == QStringLiteral("Marsh"),
          "import_collection previews it");
    bridge.arcadeAssociate(appSupport, id, notes, {});
    check(bridge.lastCallFailed(), "associate refuses a work that is not missing");

    // open / set_reading.
    const QVariantMap opened = bridge.arcadeOpen(appSupport, id);
    check(opened.value("kind").toString() == QStringLiteral("readable") && QFileInfo::exists(opened.value("path").toString()), "open gives a readable text");
    bridge.arcadeSetReading(appSupport, id, {{"fraction", 0.5}, {"position", QVariantMap{{"offset", 4}}}});
    check(bridge.arcadeGet(appSupport, id).value("work").toMap().value("reading").toMap().value("status").toString() == QStringLiteral("reading"),
          "set_reading makes it reading");

    // marks / mark_apply / mark / quotation / link / mark_links.
    const QVariantMap created = bridge.arcadeMarkApply(appSupport, {{"op", "create"}, {"collectedID", id}, {"kind", "quotation"},
        {"locator", QVariantMap{{"offset", 16}, {"length", 9}}}, {"fraction", 0.3}, {"excerpt", QStringLiteral("The heron")}});
    const QString markID = created.value("mark").toMap().value("markID").toString();
    check(!markID.isEmpty(), "mark_apply creates a mark");
    check(bridge.arcadeMarks(appSupport, id).value("marks").toList().size() == 1, "marks reads it back");
    check(bridge.arcadeMark(appSupport, markID).value("work").toMap().value("collectedID").toString() == id, "mark gives its work");
    check(bridge.arcadeQuotation(appSupport, markID).value("text").toString().contains(QStringLiteral("The heron")), "quotation quotes it");
    bridge.arcadeLink(projectPath, appSupport, {{"op", "create"}, {"markID", markID}, {"fromID", QStringLiteral("scene_nope")}, {"relationTypeCode", "cites"}});
    check(bridge.lastCallFailed(), "link refuses an unknown scene or object");
    const QVariantMap links = bridge.arcadeMarkLinks(appSupport, markID, {projectPath});
    check(links.value("links").toList().isEmpty(), "mark_links finds no link");

    // LA15 (SP-291 Q9): the three other endpoints the Reader uses — the Link to… picker's scenes, the reader's text, the side tabs.
    check(bridge.listScenes(projectPath).contains("scenes") && !bridge.lastCallFailed(), "list_scenes gives the Link to… picker its scenes");
    const ScriviBridge::ReaderText drawnText = ScriviBridge::readerText(QStringLiteral("A **bold** [heron](#marsh) and *more*.\n\n## Marsh\n"));
    check(drawnText.text.startsWith(QStringLiteral("A bold heron and more.")) && drawnText.links.size() == 1 &&
              drawnText.links.value(0).target == QStringLiteral("#marsh") && drawnText.targetOf(QStringLiteral("marsh")) > 0 &&
              drawnText.linkAt(drawnText.links.value(0).drawn) == 0,
          "reader_text draws the words, its link and where the link goes");
    const QList<ScriviBridge::PositionCluster> clusters = ScriviBridge::clusterPositions({10, 12, 900}, 0, 1000, 10);
    check(clusters.size() == 2 && clusters.value(0).members == QList<int>{0, 1} && clusters.value(1).members == QList<int>{2},
          "cluster_positions gathers the side tabs by slice");

    // remove / restore — out and back, its Collection membership too.
    const QVariantMap removed = bridge.arcadeRemove(appSupport, id);
    check(bridge.arcadeList(appSupport).value("works").toList().size() == 1 && removed.contains("inverse"), "remove takes it out");
    bridge.arcadeRestore(appSupport, id);
    check(bridge.arcadeCollections(appSupport).value("collections").toList().value(0).toMap().value("members").toList().size() == 2,
          "restore puts it back in its Collection");

    // sky / sky_places — pure.
    const QVariantMap sky = bridge.arcadeSky({{"instant", "2026-06-21T12:00:00Z"}, {"reference", QVariantMap{{"latitude", 51.5}, {"longitude", -0.1}}}});
    check(!sky.value("bodies").toList().isEmpty() && sky.contains("light"), "sky gives the bodies and the light");
    bridge.arcadeSky({{"instant", "not a time"}});
    check(bridge.lastCallFailed(), "sky refuses a bad instant");
    check(!bridge.arcadeSkyPlaces({{"query", "London"}}).value("places").toList().isEmpty(), "sky_places finds London");

    // group_geometry (SP-286, T-0868) — pure: the presenter's line and ring.
    const QVariantMap group = bridge.groupGeometry({{"widths", QVariantList{80, 80, 80, 80, 80, 80}}, {"gap", 8}, {"maxWidth", 400},
                                                    {"rotation", -1}});
    check(group.value("width").toDouble() == 400 && group.value("step").toDouble() == 64 && group.value("front").toInt() == 5 &&
              !group.value("carouselFromLine").toBool(),
          "group_geometry overlaps six covers evenly; rotation -1 puts the last in front");
    bridge.groupGeometry({{"widths", QVariantList{-1}}, {"gap", 8}, {"maxWidth", 400}});
    check(bridge.lastCallFailed(), "group_geometry refuses a negative width");

    if (failures == 0) { std::printf("arcade-bridge-ok\n"); }
    return failures == 0 ? 0 : 1;
}
