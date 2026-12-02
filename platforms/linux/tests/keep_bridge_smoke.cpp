// keep_bridge_smoke — EP-066 S1 (SP-254, T-0741): every Keep endpoint reached THROUGH ScriviBridge, never the C ABI
// directly (a facade test cannot see a binding gap — I-0113). Writes are checked by reading back.
//
//   argv[1] = project dir to create. $XDG_DATA_HOME drives appSupportRoot; offscreen (set by the script).

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QVariantList>
#include <QVariantMap>

#include <cstdio>

#include "AppSupport.hpp"
#include "KeepArtwork.hpp"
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
QVariantMap m(std::initializer_list<std::pair<QString, QVariant>> kv)
{
    QVariantMap r;
    for (const auto& [k, v] : kv) r.insert(k, v);
    return r;
}
} // namespace

int main(int argc, char* argv[])
{
    QCoreApplication app(argc, argv);
    if (argc < 2) {
        std::fprintf(stderr, "usage: keep_bridge_smoke <projectDir>\n");
        return 2;
    }
    const QString projectPath = QString::fromUtf8(argv[1]);
    const QString appSupport  = scrivi::linux_app::appSupportRoot();
    QDir().mkpath(appSupport);

    ScriviBridge bridge;
    bridge.bootstrap(QStringLiteral("Keep Tester"), appSupport);
    const QString projectID = bridge.createProject(projectPath, appSupport, QStringLiteral("Keep Project"),
                                                   QStringLiteral("keep-project")).value(QStringLiteral("projectID")).toString();
    if (projectID.isEmpty()) {
        std::fprintf(stderr, "FAIL: create returned no projectID\n");
        return 1;
    }

    // keep_get / keep_apply — admit, read back, undo with the inverse, read back.
    check(!bridge.keepGet(appSupport).isEmpty() && !bridge.lastCallFailed(), "keepGet on an empty Keep");
    const QVariantMap admitted = bridge.keepApply(appSupport, m({{"op", "admit"}, {"projectID", projectID},
                                                                 {"lastPath", projectPath}, {"x", 100}, {"y", 200}}));
    check(!bridge.lastCallFailed() && admitted.contains(QStringLiteral("inverse")), "keepApply admit returns an inverse");
    QVariantList works = bridge.keepGet(appSupport).value("keep").toMap().value("works").toList();
    check(works.size() == 1 && works.at(0).toMap().value("projectID").toString() == projectID, "admitted work read back");
    bridge.keepApply(appSupport, admitted.value(QStringLiteral("inverse")).toMap());
    works = bridge.keepGet(appSupport).value("keep").toMap().value("works").toList();
    check(works.isEmpty(), "the inverse undoes the admit");
    bridge.keepApply(appSupport, m({{"op", "move"}, {"projectID", QStringLiteral("no-such-work")}, {"x", 1}, {"y", 1}}));
    check(bridge.lastCallFailed(), "a refused op reports failure");

    // get_project_summary / set_project_literary — read back through the summary.
    QVariantMap summary = bridge.getProjectSummary(projectPath);
    check(summary.value("projectID").toString() == projectID && summary.value("form").toString() == QStringLiteral("novel"),
          "summary of a new project: its ID, a novel");
    bridge.setProjectLiterary(projectPath, m({{"form", "novella"}, {"bar", 25000}}));
    check(!bridge.lastCallFailed(), "setProjectLiterary");
    summary = bridge.getProjectSummary(projectPath);
    check(summary.value("form").toString() == QStringLiteral("novella") && summary.value("bar").toInt() == 25000,
          "the literary change read back");

    // The pure endpoints.
    const QVariantMap folio = bridge.folioConstruction(m({{"projectID", projectID}, {"form", "novella"}, {"words", 1000}, {"bar", 25000}}));
    check(folio.value("primary").toMap().value("notches").toList().size() == 1, "folioConstruction: a novella has one notch");
    const QVariantList sized{m({{"projectID", projectID}, {"width", 120}, {"height", 80}})};
    check(bridge.keepOrganize(m({{"order", "title"}, {"group", "none"}, {"spacing", "balanced"}, {"works", sized}}))
              .value("positions").toList().size() == 1, "keepOrganize places the work");
    check(bridge.keepMakeRoom(m({{"works", QVariantList{}}, {"incoming", sized.at(0)}})).contains("position"),
          "keepMakeRoom gives a position");
    // SP-255 Q1: rummaging's push — a work dead-centre under the dragged one goes right by a quarter of its shorter side.
    const QVariantMap pushed = bridge.keepRummage(m({{"dragged", m({{"projectID", "d"}, {"x", 0}, {"y", 0}, {"width", 100}, {"height", 100}})},
        {"works", QVariantList{m({{"projectID", "u"}, {"x", 0}, {"y", 0}, {"width", 100}, {"height", 100}})}}}));
    check(pushed.value("moves").toList().value(0).toMap().value("x").toDouble() == 25, "keepRummage pushes aside");
    const QVariantList membership{projectID};
    check(!bridge.keepGround(m({{"membership", membership}})).value("primitives").toList().isEmpty(), "keepGround");
    check(!bridge.keepWeave(m({{"membership", membership}})).value("paths").toList().isEmpty(), "keepWeave");
    const QVariantMap crossed = bridge.keepWeaveCrossings(m({{"threads", QVariantList{
        m({{"points", QVariantList{0, 10, 100, 10}}, {"closed", false}}), m({{"points", QVariantList{50, 0, 50, 20}}, {"closed", false}})}}}));
    check(crossed.value("crossings").toList().size() == 1, "keepWeaveCrossings");   // SP-259 T-0762
    const QVariantMap design = bridge.artworkGenerate(m({{"seed", "keep-smoke"}}));
    check(!design.value("strokes").toList().isEmpty(), "artworkGenerate draws strokes");
    // SP-257 T-0754: KeepArtwork draws it as the Mac's GlyphArt — the field behind, the strokes in ink.
    {
        const QImage art = KeepArtwork::render(design, 128);
        const QVariantMap colour = design.value("colour").toMap();
        check(art.size() == QSize(128, 128), "KeepArtwork renders the square asked for");
        check(art.pixelColor(0, 0) == QColor(colour.value("field").toString()), "KeepArtwork: the field fills the square");
        bool inked = false;
        const QColor ink(colour.value("ink").toString());
        for (int y = 0; y < art.height() && !inked; ++y)
            for (int x = 0; x < art.width() && !inked; ++x) inked = art.pixelColor(x, y) == ink;
        check(inked, "KeepArtwork: the strokes are drawn in ink");
    }

    // artwork_commit / _history / _restore — the image is the caller's; any PNG serves the binding.
    const QString png = QDir::temp().filePath(QStringLiteral("keep_bridge_smoke.png"));
    QImage img(8, 8, QImage::Format_ARGB32);
    img.fill(Qt::white);
    img.save(png);
    const QVariantMap committed = bridge.artworkCommit(projectPath, m({{"mode", "glyph"}, {"design", design}}), png);
    const QString entryID = committed.value("entry").toMap().value("entryID").toString();
    check(!entryID.isEmpty(), "artworkCommit makes an entry");
    bridge.artworkRestore(projectPath, entryID);
    check(bridge.artworkHistory(projectPath).value("entries").toList().size() == 2, "history: the commit and its restore");
    QFile::remove(png);

    if (failures) return 1;
    std::printf("%s\n", qPrintable(projectID));
    return 0;
}
